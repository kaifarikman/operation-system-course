#include "server/server.hpp"

#include <chrono>
#include <iostream>
#include <string>
#include <utility>

#include "server/heartbeat.hpp"
#include "support/termination.hpp"

namespace bullscows {
namespace {

constexpr std::chrono::milliseconds kHeartbeatPeriod{100};
constexpr std::uint32_t kLargestReply = kMaxPlayersOnline + 1;
static_assert(kLargestReply < kEventCapacity);

void logEvent(const Event& event, const std::string& login) {
  switch (event.type) {
    case EventType::LoginAccepted:
      std::cout << "Вошёл игрок " << login << std::endl;
      break;
    case EventType::GameCreated:
      std::cout << "Игрок " << login << " создал игру " << event.game.view() << std::endl;
      break;
    case EventType::GameJoined:
      std::cout << "Игрок " << login << " вошёл в игру " << event.game.view() << std::endl;
      break;
    case EventType::GameLeft:
      std::cout << "Игрок " << login << " вышел из игры " << event.game.view() << std::endl;
      break;
    case EventType::GameFinished:
      if (event.player.view() == login) {
        std::cout << "Игрок " << login << " победил в игре " << event.game.view() << std::endl;
      }
      break;
    default:
      break;
  }
}

}

void Server::run() {
  const Heartbeat heartbeat(kHeartbeatPeriod, [this] { channel_.wake(); });
  while (!isTerminationRequested()) {
    channel_.wait();
    for (std::size_t slot = 0; slot < kMaxPlayersOnline; ++slot) {
      serveSlot(slot);
    }
  }
}

void Server::serveSlot(std::size_t slot) {
  if (channel_.state(slot) == SlotState::Free) {
    return;
  }
  const bool wasAlive = channel_.isClientAlive(slot);
  serveRequests(slot);
  if (!wasAlive) {
    disconnect(slot);
    channel_.release(slot);
  }
}

void Server::serveRequests(std::size_t slot) {
  for (std::uint32_t served = 0; served < kRequestCapacity; ++served) {
    if (channel_.state(slot) != SlotState::Connected ||
        channel_.freeEventSpace(slot) < kLargestReply) {
      return;
    }
    const auto request = channel_.receive(slot);
    if (!request) {
      return;
    }
    deliver(lobby_.handle(slot, *request));
  }
}

void Server::disconnect(std::size_t slot) {
  if (const auto login = lobby_.loginOf(slot)) {
    std::cout << "Отключился игрок " << *login << std::endl;
  }
  deliver(lobby_.disconnect(slot));
}

void Server::deliver(std::vector<OutgoingEvent> events) {
  for (std::size_t next = 0; next < events.size(); ++next) {
    const auto [recipient, event] = events[next];
    if (channel_.state(recipient) != SlotState::Connected) {
      continue;
    }
    if (const auto login = lobby_.loginOf(recipient)) {
      logEvent(event, *login);
    }
    if (!channel_.trySend(recipient, event)) {
      channel_.evict(recipient);
      const auto consequences = lobby_.disconnect(recipient);
      events.insert(events.end(), consequences.begin(), consequences.end());
    }
  }
}

}
