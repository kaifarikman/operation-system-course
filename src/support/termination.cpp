#include "support/termination.hpp"

#include <signal.h>

#include <array>
#include <atomic>
#include <cerrno>
#include <system_error>

namespace bullscows {
namespace {

std::atomic<bool> terminationRequested{false};
static_assert(std::atomic<bool>::is_always_lock_free);

void requestTermination(int) {
  terminationRequested.store(true);
}

}

void installTerminationHandlers() {
  struct sigaction action {};
  action.sa_handler = requestTermination;
  sigemptyset(&action.sa_mask);
  for (const int signalNumber : std::array{SIGINT, SIGTERM, SIGHUP}) {
    if (::sigaction(signalNumber, &action, nullptr) == -1) {
      throw std::system_error(errno, std::generic_category(), "sigaction");
    }
  }
}

bool isTerminationRequested() {
  return terminationRequested.load();
}

}
