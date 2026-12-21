#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <string_view>

#include "client/line_reader.hpp"
#include "game/protocol.hpp"
#include "ipc/client_channel.hpp"

namespace bullscows {

enum class ExitReason { UserQuit, ServerLost, Evicted };

class Client {
 public:
  Client(ClientChannel& channel, int inputDescriptor) : channel_(channel), input_(inputDescriptor) {}

  ExitReason run();

 private:
  enum class LoginState { Required, Pending, Accepted };

  void receiveEvents();
  void processEvent(const Event& event);
  ExitReason processInput();
  bool processLine(const std::string& line);
  void submitLogin(const std::string& login);
  void submit(const Request& request);
  bool isConnected() const;
  LoginState awaitLoginOutcome(std::chrono::milliseconds timeout);
  void show(std::string_view text);

  ClientChannel& channel_;
  LineReader input_;
  std::atomic<bool> isStopping_{false};
  std::mutex mutex_;
  std::condition_variable loginResolved_;
  LoginState loginState_ = LoginState::Required;
  std::string login_;
};

}
