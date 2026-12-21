#include "server/heartbeat.hpp"

#include <utility>

namespace bullscows {

Heartbeat::Heartbeat(std::chrono::milliseconds period, std::function<void()> beat)
    : period_(period), beat_(std::move(beat)), thread_([this] { run(); }) {}

Heartbeat::~Heartbeat() {
  {
    const std::lock_guard lock(mutex_);
    isStopping_ = true;
  }
  stopSignal_.notify_one();
  thread_.join();
}

void Heartbeat::run() {
  std::unique_lock lock(mutex_);
  while (!stopSignal_.wait_for(lock, period_, [this] { return isStopping_; })) {
    beat_();
  }
}

}
