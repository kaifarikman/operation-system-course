#include "child_process.hpp"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <utility>

extern char** environ;

namespace bullscows::testing {
namespace {

constexpr std::chrono::seconds kTimeout{20};
constexpr std::chrono::seconds kTerminationTimeout{5};

void requireSuccess(int errorCode, const char* operation) {
  if (errorCode != 0) {
    throw std::system_error(errorCode, std::generic_category(), operation);
  }
}

std::array<int, 2> openPipe() {
  std::array<int, 2> ends{};
  requireSuccess(::pipe(ends.data()) == -1 ? errno : 0, "pipe");
  for (const int end : ends) {
    requireSuccess(::fcntl(end, F_SETFD, FD_CLOEXEC) == -1 ? errno : 0, "fcntl");
  }
  return ends;
}

}

ChildProcess::ChildProcess(const std::vector<std::string>& command) {
  const auto input = openPipe();
  const auto output = openPipe();
  posix_spawn_file_actions_t actions;
  requireSuccess(::posix_spawn_file_actions_init(&actions), "posix_spawn_file_actions_init");
  ::posix_spawn_file_actions_adddup2(&actions, input[0], STDIN_FILENO);
  ::posix_spawn_file_actions_adddup2(&actions, output[1], STDOUT_FILENO);
  ::posix_spawn_file_actions_adddup2(&actions, output[1], STDERR_FILENO);
  std::vector<char*> arguments;
  for (const std::string& argument : command) {
    arguments.push_back(const_cast<char*>(argument.c_str()));
  }
  arguments.push_back(nullptr);
  const int result =
      ::posix_spawn(&pid_, arguments.front(), &actions, nullptr, arguments.data(), environ);
  ::posix_spawn_file_actions_destroy(&actions);
  ::close(input[0]);
  ::close(output[1]);
  input_ = input[1];
  output_ = output[0];
  requireSuccess(result, "posix_spawn");
}

ChildProcess::ChildProcess(ChildProcess&& other) noexcept
    : pid_(std::exchange(other.pid_, -1)),
      input_(std::exchange(other.input_, -1)),
      output_(std::exchange(other.output_, -1)),
      pending_(std::move(other.pending_)) {}

ChildProcess::~ChildProcess() {
  if (pid_ != -1) {
    ::kill(pid_, SIGTERM);
    ::kill(pid_, SIGCONT);
    if (!tryReap(kTerminationTimeout)) {
      ::kill(pid_, SIGKILL);
      ::waitpid(pid_, nullptr, 0);
    }
  }
  if (input_ != -1) {
    ::close(input_);
  }
  if (output_ != -1) {
    ::close(output_);
  }
}

void ChildProcess::sendLine(const std::string& line) const {
  const std::string data = line + "\n";
  if (::write(input_, data.data(), data.size()) != static_cast<ssize_t>(data.size())) {
    throw std::runtime_error("cannot write to the child process");
  }
}

void ChildProcess::expect(const std::string& text) {
  const auto deadline = std::chrono::steady_clock::now() + kTimeout;
  while (true) {
    const auto position = pending_.find(text);
    if (position != std::string::npos) {
      pending_.erase(0, position + text.size());
      return;
    }
    if (!readOutput(deadline)) {
      throw std::runtime_error("expected output '" + text + "', received '" + pending_ + "'");
    }
  }
}

void ChildProcess::signal(int signalNumber) const {
  requireSuccess(::kill(pid_, signalNumber) == -1 ? errno : 0, "kill");
}

int ChildProcess::waitForExit() {
  const auto status = tryReap(kTimeout);
  if (!status) {
    throw std::runtime_error("child process did not exit");
  }
  return WIFEXITED(*status) ? WEXITSTATUS(*status) : -WTERMSIG(*status);
}

std::optional<int> ChildProcess::tryReap(std::chrono::milliseconds timeout) {
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline) {
    int status = 0;
    if (::waitpid(pid_, &status, WNOHANG) == pid_) {
      pid_ = -1;
      return status;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return std::nullopt;
}

bool ChildProcess::readOutput(std::chrono::steady_clock::time_point deadline) {
  const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
      deadline - std::chrono::steady_clock::now());
  pollfd output{output_, POLLIN, 0};
  if (remaining.count() <= 0 || ::poll(&output, 1, static_cast<int>(remaining.count())) <= 0) {
    return false;
  }
  std::array<char, 4096> chunk{};
  const ssize_t received = ::read(output_, chunk.data(), chunk.size());
  if (received <= 0) {
    return false;
  }
  pending_.append(chunk.data(), static_cast<std::size_t>(received));
  return true;
}

}
