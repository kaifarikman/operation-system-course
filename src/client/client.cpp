#include "client/client.hpp"

#include <future>
#include <iostream>
#include <thread>
#include <variant>

#include "client/command.hpp"
#include "client/messages.hpp"
#include "support/termination.hpp"

namespace bullscows {
namespace {

constexpr std::chrono::milliseconds kConnectionCheckPeriod{100};
constexpr std::chrono::milliseconds kSendRetryPeriod{5};
constexpr std::string_view kLoginPrompt = "Введите логин:";

}

ExitReason Client::run() {
  show(kLoginPrompt);
  auto receiver = std::async(std::launch::async, [this] { receiveEvents(); });
  struct ReceiverStop {
    Client& client;
    ~ReceiverStop() {
      client.isStopping_ = true;
      client.channel_.wake();
    }
  };
  ExitReason reason{};
  {
    const ReceiverStop stop{*this};
    reason = processInput();
  }
  receiver.get();
  return reason;
}

void Client::receiveEvents() {
  while (true) {
    const bool isLastPass = isStopping_;
    while (const auto event = channel_.receive()) {
      processEvent(*event);
    }
    if (isLastPass) {
      return;
    }
    channel_.wait();
  }
}

void Client::processEvent(const Event& event) {
  const std::lock_guard lock(mutex_);
  std::cout << describeEvent(event, login_) << std::endl;
  if (loginState_ != LoginState::Pending) {
    return;
  }
  if (event.type == EventType::LoginAccepted) {
    loginState_ = LoginState::Accepted;
  } else if (event.type == EventType::Refused) {
    loginState_ = LoginState::Required;
    std::cout << kLoginPrompt << std::endl;
  }
  loginResolved_.notify_one();
}

ExitReason Client::processInput() {
  while (!isTerminationRequested()) {
    if (channel_.isEvicted()) {
      return ExitReason::Evicted;
    }
    if (!channel_.isServerAlive()) {
      return ExitReason::ServerLost;
    }
    if (awaitLoginOutcome(kConnectionCheckPeriod) == LoginState::Pending) {
      continue;
    }
    const auto line = input_.next(kConnectionCheckPeriod);
    if (line ? !processLine(*line) : input_.isExhausted()) {
      return ExitReason::UserQuit;
    }
  }
  return ExitReason::UserQuit;
}

bool Client::processLine(const std::string& line) {
  if (awaitLoginOutcome(std::chrono::milliseconds::zero()) == LoginState::Required) {
    submitLogin(line);
    return true;
  }
  const auto command = parseCommand(line);
  if (std::holds_alternative<QuitCommand>(command)) {
    return false;
  }
  if (std::holds_alternative<HelpCommand>(command)) {
    show(helpText());
  } else if (const auto* invalid = std::get_if<InvalidCommand>(&command)) {
    show(invalid->reason);
  } else if (const auto* request = std::get_if<Request>(&command)) {
    submit(*request);
  }
  return true;
}

void Client::submitLogin(const std::string& login) {
  const auto command = makeRequest(RequestType::Login, login);
  if (const auto* invalid = std::get_if<InvalidCommand>(&command)) {
    show(invalid->reason);
    show(kLoginPrompt);
    return;
  }
  {
    const std::lock_guard lock(mutex_);
    login_ = login;
    loginState_ = LoginState::Pending;
  }
  submit(std::get<Request>(command));
}

void Client::submit(const Request& request) {
  while (!channel_.trySend(request) && isConnected() && !isTerminationRequested()) {
    std::this_thread::sleep_for(kSendRetryPeriod);
  }
}

bool Client::isConnected() const {
  return channel_.isServerAlive() && !channel_.isEvicted();
}

Client::LoginState Client::awaitLoginOutcome(std::chrono::milliseconds timeout) {
  std::unique_lock lock(mutex_);
  loginResolved_.wait_for(lock, timeout, [this] { return loginState_ != LoginState::Pending; });
  return loginState_;
}

void Client::show(std::string_view text) {
  const std::lock_guard lock(mutex_);
  std::cout << text << std::endl;
}

}
