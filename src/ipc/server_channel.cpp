#include "ipc/server_channel.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <new>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace bullscows {
namespace {

FileDescriptor acquireServerRole(const std::filesystem::path& path) {
  while (true) {
    auto file = FileDescriptor::open(path, O_RDWR | O_CREAT);
    if (!file) {
      throw std::runtime_error("каталог для файла обмена не существует: " + path.string());
    }
    if (!file->tryLockByte(kServerLockOffset)) {
      throw std::runtime_error("сервер уже запущен на канале " + path.string());
    }
    if (identityOf(path) != file->identity()) {
      continue;
    }
    if (file->size() != 0 && file->size() != static_cast<off_t>(sizeof(SharedMemory))) {
      throw std::runtime_error("файл не является каналом обмена: " + path.string());
    }
    return std::move(*file);
  }
}

FileDescriptor createStagingFile(const std::filesystem::path& path) {
  std::filesystem::remove(path);
  auto file = FileDescriptor::open(path, O_RDWR | O_CREAT | O_EXCL);
  if (!file) {
    throw std::runtime_error("не удалось создать файл обмена " + path.string());
  }
  file->resize(static_cast<off_t>(sizeof(SharedMemory)));
  if (!file->tryLockByte(kServerLockOffset)) {
    throw std::runtime_error("не удалось заблокировать файл обмена " + path.string());
  }
  return std::move(*file);
}

}

ServerChannel::ChannelFile::~ChannelFile() {
  if (!path_.empty()) {
    ::unlink(path_.c_str());
  }
}

void ServerChannel::ChannelFile::publishAs(const std::filesystem::path& path) {
  std::filesystem::rename(path_, path);
  path_ = path;
}

ServerChannel ServerChannel::create(const std::filesystem::path& path) {
  const FileDescriptor serverRole = acquireServerRole(path);
  auto stagingPath = path;
  stagingPath += ".new";
  FileDescriptor file = createStagingFile(stagingPath);
  ChannelFile channelFile(stagingPath);
  MappedRegion region(file, sizeof(SharedMemory));
  auto* const memory = new (region.address()) SharedMemory;

  NamedSemaphore serverSignal = NamedSemaphore::create(serverSignalName(path));
  std::vector<NamedSemaphore> clientSignals;
  clientSignals.reserve(kMaxPlayersOnline);
  for (std::size_t slot = 0; slot < kMaxPlayersOnline; ++slot) {
    clientSignals.push_back(NamedSemaphore::create(clientSignalName(path, slot)));
  }
  channelFile.publishAs(path);
  return ServerChannel(std::move(file), std::move(region), memory, std::move(channelFile),
                       std::move(serverSignal), std::move(clientSignals));
}

ServerChannel::ServerChannel(FileDescriptor file, MappedRegion region, SharedMemory* memory,
                             ChannelFile channelFile, NamedSemaphore serverSignal,
                             std::vector<NamedSemaphore> clientSignals)
    : file_(std::move(file)),
      region_(std::move(region)),
      memory_(memory),
      channelFile_(std::move(channelFile)),
      serverSignal_(std::move(serverSignal)),
      clientSignals_(std::move(clientSignals)) {}

SlotState ServerChannel::state(std::size_t slot) const {
  return memory_->slots.at(slot).state.load(std::memory_order_acquire);
}

bool ServerChannel::isClientAlive(std::size_t slot) const {
  return file_.isByteLockedByOther(slotLockOffset(slot));
}

std::uint32_t ServerChannel::freeEventSpace(std::size_t slot) const {
  return memory_->slots.at(slot).events.freeSpace();
}

std::optional<Request> ServerChannel::receive(std::size_t slot) {
  return memory_->slots.at(slot).requests.tryPop();
}

bool ServerChannel::trySend(std::size_t slot, const Event& event) {
  if (!memory_->slots.at(slot).events.tryPush(event)) {
    return false;
  }
  clientSignals_.at(slot).post();
  return true;
}

void ServerChannel::evict(std::size_t slot) {
  memory_->slots.at(slot).state.store(SlotState::Evicted, std::memory_order_release);
  clientSignals_.at(slot).post();
}

void ServerChannel::release(std::size_t slot) {
  ClientSlot& client = memory_->slots.at(slot);
  client.requests.clear();
  client.events.clear();
  client.state.store(SlotState::Free, std::memory_order_release);
}

}
