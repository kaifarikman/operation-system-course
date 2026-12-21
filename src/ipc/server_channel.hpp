#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

#include "game/protocol.hpp"
#include "ipc/file_descriptor.hpp"
#include "ipc/mapped_region.hpp"
#include "ipc/named_semaphore.hpp"
#include "ipc/shared_memory.hpp"

namespace bullscows {

class ServerChannel {
 public:
  static ServerChannel create(const std::filesystem::path& path);

  void wait() const { serverSignal_.wait(); }
  void wake() const { serverSignal_.post(); }

  SlotState state(std::size_t slot) const;
  bool isClientAlive(std::size_t slot) const;
  std::uint32_t freeEventSpace(std::size_t slot) const;

  std::optional<Request> receive(std::size_t slot);
  bool trySend(std::size_t slot, const Event& event);
  void evict(std::size_t slot);
  void release(std::size_t slot);

 private:
  class ChannelFile {
   public:
    explicit ChannelFile(std::filesystem::path path) : path_(std::move(path)) {}
    ChannelFile(ChannelFile&& other) noexcept : path_(std::move(other.path_)) { other.path_.clear(); }
    ChannelFile& operator=(ChannelFile&&) = delete;
    ~ChannelFile();

    void publishAs(const std::filesystem::path& path);

   private:
    std::filesystem::path path_;
  };

  ServerChannel(FileDescriptor file, MappedRegion region, SharedMemory* memory,
                ChannelFile channelFile, NamedSemaphore serverSignal,
                std::vector<NamedSemaphore> clientSignals);

  FileDescriptor file_;
  MappedRegion region_;
  SharedMemory* memory_;
  ChannelFile channelFile_;
  NamedSemaphore serverSignal_;
  std::vector<NamedSemaphore> clientSignals_;
};

}
