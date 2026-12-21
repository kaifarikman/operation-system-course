#pragma once

#include <cstddef>
#include <vector>

#include "game/lobby.hpp"
#include "ipc/server_channel.hpp"

namespace bullscows {

class Server {
 public:
  Server(ServerChannel& channel, Lobby& lobby) : channel_(channel), lobby_(lobby) {}

  void run();

 private:
  void serveSlot(std::size_t slot);
  void serveRequests(std::size_t slot);
  void disconnect(std::size_t slot);
  void deliver(std::vector<OutgoingEvent> events);

  ServerChannel& channel_;
  Lobby& lobby_;
};

}
