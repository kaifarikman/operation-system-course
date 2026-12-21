#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>

namespace bullscows {

template <typename Item, std::uint32_t Capacity>
class RingBuffer {
  static_assert(std::is_trivially_copyable_v<Item>);
  static_assert(Capacity != 0 && (Capacity & (Capacity - 1)) == 0);
  static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

 public:
  bool tryPush(const Item& item) {
    const std::uint32_t written = written_.load(std::memory_order_relaxed);
    if (written - consumed_.load(std::memory_order_acquire) >= Capacity) {
      return false;
    }
    items_[written % Capacity] = item;
    written_.store(written + 1, std::memory_order_release);
    return true;
  }

  std::optional<Item> tryPop() {
    const std::uint32_t consumed = consumed_.load(std::memory_order_relaxed);
    if (written_.load(std::memory_order_acquire) == consumed) {
      return std::nullopt;
    }
    const Item item = items_[consumed % Capacity];
    consumed_.store(consumed + 1, std::memory_order_release);
    return item;
  }

  std::uint32_t freeSpace() const {
    const std::uint32_t used = written_.load(std::memory_order_relaxed) -
                               consumed_.load(std::memory_order_acquire);
    return used < Capacity ? Capacity - used : 0;
  }

  void clear() {
    written_.store(0, std::memory_order_relaxed);
    consumed_.store(0, std::memory_order_relaxed);
  }

 private:
  static constexpr std::size_t kCacheLineSize = 64;

  alignas(kCacheLineSize) std::atomic<std::uint32_t> written_{0};
  alignas(kCacheLineSize) std::atomic<std::uint32_t> consumed_{0};
  alignas(kCacheLineSize) Item items_[Capacity]{};
};

}
