#include "ipc/client_channel.hpp"

#include <fcntl.h>

#include <new>
#include <stdexcept>
#include <string>
#include <utility>

namespace bullscows {
namespace {

FileDescriptor openChannelFile(const std::filesystem::path& path) {
  auto file = FileDescriptor::open(path, O_RDWR);
  if (!file || !file->isByteLockedByOther(kServerLockOffset)) {
    throw std::runtime_error("сервер не запущен на канале " + path.string());
  }
  if (file->size() != static_cast<off_t>(sizeof(SharedMemory))) {
    throw std::runtime_error("несовместимый файл обмена " + path.string());
  }
  return std::move(*file);
}

std::size_t claimSlot(const FileDescriptor& file, SharedMemory& memory) {
  for (std::size_t index = 0; index < memory.slots.size(); ++index) {
    auto& state = memory.slots.at(index).state;
    if (state.load(std::memory_order_acquire) != SlotState::Free ||
        !file.tryLockByte(slotLockOffset(index))) {
      continue;
    }
    if (state.load(std::memory_order_acquire) == SlotState::Free) {
      state.store(SlotState::Connected, std::memory_order_release);
      return index;
    }
    file.unlockByte(slotLockOffset(index));
  }
  throw std::runtime_error("на сервере нет свободных мест");
}

NamedSemaphore openSignal(const std::string& name) {
  auto signal = NamedSemaphore::open(name);
  if (!signal) {
    throw std::runtime_error("сервер завершает работу");
  }
  return std::move(*signal);
}

}

ClientChannel ClientChannel::connect(const std::filesystem::path& path) {
  FileDescriptor file = openChannelFile(path);
  MappedRegion region(file, sizeof(SharedMemory));
  auto& memory = *std::launder(static_cast<SharedMemory*>(region.address()));
  if (memory.signature != kLayoutSignature) {
    throw std::runtime_error("несовместимый файл обмена " + path.string());
  }
  const std::size_t slot = claimSlot(file, memory);
  NamedSemaphore serverSignal = openSignal(serverSignalName(path));
  NamedSemaphore clientSignal = openSignal(clientSignalName(path, slot));
  return ClientChannel(std::move(file), std::move(region), memory.slots.at(slot),
                       std::move(serverSignal), std::move(clientSignal));
}

ClientChannel::ClientChannel(FileDescriptor file, MappedRegion region, ClientSlot& slot,
                             NamedSemaphore serverSignal, NamedSemaphore clientSignal)
    : file_(std::move(file)),
      region_(std::move(region)),
      slot_(&slot),
      serverSignal_(std::move(serverSignal)),
      clientSignal_(std::move(clientSignal)) {}

bool ClientChannel::isServerAlive() const {
  return file_.isByteLockedByOther(kServerLockOffset);
}

bool ClientChannel::isEvicted() const {
  return slot_->state.load(std::memory_order_acquire) == SlotState::Evicted;
}

bool ClientChannel::trySend(const Request& request) {
  if (!slot_->requests.tryPush(request)) {
    return false;
  }
  serverSignal_.post();
  return true;
}

std::optional<Event> ClientChannel::receive() {
  return slot_->events.tryPop();
}

}
