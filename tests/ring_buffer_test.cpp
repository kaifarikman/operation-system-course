#include "ipc/ring_buffer.hpp"

#include <cstdint>
#include <thread>

#include "test_runner.hpp"

namespace {

using bullscows::RingBuffer;
using bullscows::testing::require;

void respectsCapacity() {
  RingBuffer<int, 4> ring;
  require(!ring.tryPop(), "new ring is empty");
  for (int value = 0; value < 4; ++value) {
    require(ring.tryPush(value), "ring accepts items up to its capacity");
  }
  require(!ring.tryPush(4) && ring.freeSpace() == 0, "full ring rejects items");
  require(ring.tryPop() == 0 && ring.tryPush(4), "consumed place is reused");
  for (int value = 1; value <= 4; ++value) {
    require(ring.tryPop() == value, "order is preserved across the boundary");
  }
  require(!ring.tryPop() && ring.freeSpace() == 4, "drained ring is empty");
}

void transfersBetweenThreads() {
  constexpr std::uint64_t kItemCount = 200'000;
  struct Item {
    std::uint64_t value;
    std::uint64_t complement;
  };
  RingBuffer<Item, 64> ring;
  std::thread producer([&ring] {
    for (std::uint64_t value = 0; value < kItemCount; ++value) {
      while (!ring.tryPush({value, ~value})) {
        std::this_thread::yield();
      }
    }
  });
  bool isIntact = true;
  for (std::uint64_t expected = 0; expected < kItemCount;) {
    if (const auto item = ring.tryPop()) {
      isIntact = isIntact && item->value == expected && item->complement == ~expected;
      ++expected;
    } else {
      std::this_thread::yield();
    }
  }
  producer.join();
  require(isIntact, "items arrive complete and in order");
}

}

int main(int argc, char* argv[]) {
  return bullscows::testing::runTestCase(
      argc, argv,
      {{"ring_buffer_respects_capacity", respectsCapacity},
       {"ring_buffer_transfers_between_threads", transfersBetweenThreads}});
}
