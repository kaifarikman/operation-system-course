#pragma once

#include <sys/types.h>

#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace bullscows::testing {

class ChildProcess {
 public:
  explicit ChildProcess(const std::vector<std::string>& command);
  ChildProcess(ChildProcess&& other) noexcept;
  ChildProcess& operator=(ChildProcess&&) = delete;
  ~ChildProcess();

  void sendLine(const std::string& line) const;
  void expect(const std::string& text);
  void signal(int signalNumber) const;
  int waitForExit();

 private:
  std::optional<int> tryReap(std::chrono::milliseconds timeout);
  bool readOutput(std::chrono::steady_clock::time_point deadline);

  pid_t pid_ = -1;
  int input_ = -1;
  int output_ = -1;
  std::string pending_;
};

}
