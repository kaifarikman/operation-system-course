#pragma once

#include <filesystem>
#include <optional>

#include "game/protocol.hpp"
#include "ipc/file_descriptor.hpp"
#include "ipc/mapped_region.hpp"
#include "ipc/named_semaphore.hpp"
#include "ipc/shared_memory.hpp"

namespace bullscows {

class ClientChannel {
 public:
  static ClientChannel connect(const std::filesystem::path& path);

  void wait() const { clientSignal_.wait(); }
  void wake() const { clientSignal_.post(); }

  bool isServerAlive() const;
  bool isEvicted() const;

  bool trySend(const Request& request);
  std::optional<Event> receive();

 private:
  ClientChannel(FileDescriptor file, MappedRegion region, ClientSlot& slot,
                NamedSemaphore serverSignal, NamedSemaphore clientSignal);

  FileDescriptor file_;
  MappedRegion region_;
  ClientSlot* slot_;
  NamedSemaphore serverSignal_;
  NamedSemaphore clientSignal_;
};

}
