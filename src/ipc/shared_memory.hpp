#pragma once

#include <sys/types.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

#include "game/protocol.hpp"
#include "ipc/ring_buffer.hpp"

namespace bullscows {

inline constexpr std::uint32_t kRequestCapacity = 16;
inline constexpr std::uint32_t kEventCapacity = 256;
inline constexpr std::uint64_t kLayoutSignature = 0x42554C4C434F5731;
inline constexpr off_t kServerLockOffset = 0;

enum class SlotState : std::uint32_t { Free, Connected, Evicted };

struct ClientSlot {
  std::atomic<SlotState> state{SlotState::Free};
  RingBuffer<Request, kRequestCapacity> requests;
  RingBuffer<Event, kEventCapacity> events;
};

struct SharedMemory {
  std::uint64_t signature = kLayoutSignature;
  std::array<ClientSlot, kMaxPlayersOnline> slots;
};

static_assert(std::atomic<SlotState>::is_always_lock_free);

constexpr off_t slotLockOffset(std::size_t slot) {
  return static_cast<off_t>(slot) + 1;
}

std::filesystem::path defaultChannelPath();
std::string serverSignalName(const std::filesystem::path& channelPath);
std::string clientSignalName(const std::filesystem::path& channelPath, std::size_t slot);

}
