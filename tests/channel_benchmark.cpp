#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "ipc/client_channel.hpp"

namespace {

using namespace bullscows;
using Clock = std::chrono::steady_clock;
using Microseconds = std::chrono::duration<double, std::micro>;

constexpr int kRoundTripCount = 100'000;
constexpr int kDisconnectCount = 50;

void sendRequest(ClientChannel& channel, RequestType type, const std::string& text = {},
                 std::uint32_t capacity = 0) {
  if (!channel.trySend({type, capacity, Text::from(text).value()})) {
    throw std::runtime_error("request queue is full");
  }
}

Event awaitEvent(ClientChannel& channel, EventType type) {
  while (channel.isServerAlive()) {
    while (const auto event = channel.receive()) {
      if (event->type == type) {
        return *event;
      }
      if (event->type == EventType::Refused) {
        throw std::runtime_error("request was refused");
      }
    }
    channel.wait();
  }
  throw std::runtime_error("server is not running");
}

void printStatistics(const std::string& name, std::vector<double> samples) {
  std::sort(samples.begin(), samples.end());
  const auto percentile = [&samples](double share) {
    return samples[static_cast<std::size_t>(share * static_cast<double>(samples.size() - 1))];
  };
  std::cout << name << ", us: samples=" << samples.size() << " min=" << samples.front()
            << " p50=" << percentile(0.5) << " p95=" << percentile(0.95)
            << " p99=" << percentile(0.99) << " max=" << samples.back() << std::endl;
}

void measureRoundTrips(ClientChannel& channel) {
  std::vector<double> samples;
  samples.reserve(kRoundTripCount);
  for (int round = 0; round < kRoundTripCount; ++round) {
    const auto start = Clock::now();
    sendRequest(channel, RequestType::ListGames);
    awaitEvent(channel, EventType::GameListCompleted);
    samples.push_back(Microseconds(Clock::now() - start).count());
  }
  printStatistics("round trip", std::move(samples));
}

[[noreturn]] void runVictim(const std::string& path) {
  try {
    auto channel = ClientChannel::connect(path);
    sendRequest(channel, RequestType::Login, "victim");
    awaitEvent(channel, EventType::LoginAccepted);
    sendRequest(channel, RequestType::JoinGame, "benchmark");
    awaitEvent(channel, EventType::GameStarted);
    while (true) {
      ::pause();
    }
  } catch (const std::exception& error) {
    std::cerr << "victim: " << error.what() << std::endl;
    ::_exit(EXIT_FAILURE);
  }
}

void measureDisconnects(ClientChannel& channel, const std::string& path) {
  std::vector<double> samples;
  for (int round = 0; round < kDisconnectCount; ++round) {
    sendRequest(channel, RequestType::CreateGame, "benchmark", 2);
    awaitEvent(channel, EventType::GameCreated);
    const pid_t victim = ::fork();
    if (victim == -1) {
      throw std::runtime_error("fork failed");
    }
    if (victim == 0) {
      runVictim(path);
    }
    awaitEvent(channel, EventType::GameStarted);
    const auto start = Clock::now();
    ::kill(victim, SIGKILL);
    awaitEvent(channel, EventType::PlayerLeft);
    samples.push_back(Microseconds(Clock::now() - start).count());
    ::waitpid(victim, nullptr, 0);
    sendRequest(channel, RequestType::LeaveGame);
    awaitEvent(channel, EventType::GameLeft);
  }
  printStatistics("crash detection", std::move(samples));
}

}

int main(int argc, char* argv[]) {
  if (argc != 2) {
    std::cerr << "usage: channel_benchmark <channel path>" << std::endl;
    return EXIT_FAILURE;
  }
  try {
    std::cout << std::fixed << std::setprecision(1);
    auto channel = ClientChannel::connect(argv[1]);
    sendRequest(channel, RequestType::Login, "bench" + std::to_string(::getpid()));
    awaitEvent(channel, EventType::LoginAccepted);
    measureRoundTrips(channel);
    measureDisconnects(channel, argv[1]);
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "error: " << error.what() << std::endl;
    return EXIT_FAILURE;
  }
}
