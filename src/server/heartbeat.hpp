#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace bullscows {

class Heartbeat {
 public:
  Heartbeat(std::chrono::milliseconds period, std::function<void()> beat);
  Heartbeat(const Heartbeat&) = delete;
  Heartbeat& operator=(const Heartbeat&) = delete;
  ~Heartbeat();

 private:
  void run();

  std::chrono::milliseconds period_;
  std::function<void()> beat_;
  std::mutex mutex_;
  std::condition_variable stopSignal_;
  bool isStopping_ = false;
  std::thread thread_;
};

}
