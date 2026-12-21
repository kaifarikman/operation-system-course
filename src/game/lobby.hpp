#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game/game.hpp"
#include "game/protocol.hpp"

namespace bullscows {

struct OutgoingEvent {
  PlayerId recipient;
  Event event;
};

class Lobby {
 public:
  using SecretSource = std::function<std::u32string()>;

  explicit Lobby(SecretSource secretSource);

  std::vector<OutgoingEvent> handle(PlayerId player, const Request& request);
  std::vector<OutgoingEvent> disconnect(PlayerId player);
  std::optional<std::string> loginOf(PlayerId player) const;

 private:
  struct Player {
    std::string login;
    std::optional<std::string> gameName;
  };
  using Players = std::map<PlayerId, Player>;
  using Games = std::map<std::string, Game, std::less<>>;

  Refusal login(PlayerId id, std::string_view login);
  Refusal dispatch(PlayerId id, Player& player, const Request& request);
  Refusal createGame(PlayerId id, Player& player, std::string_view name, std::uint32_t capacity);
  Refusal joinGame(PlayerId id, Player& player, std::string_view name);
  Refusal listGames(PlayerId id);
  Refusal guess(PlayerId id, Player& player, std::string_view text);
  Refusal leaveGame(PlayerId id, Player& player);

  void removeFromGame(PlayerId id, Player& player);
  void finishGame(Games::iterator game, const Player& winner);
  void announceTurn(Games::const_iterator game);
  void send(PlayerId recipient, const Event& event);
  void broadcast(const Game& game, const Event& event);
  std::vector<OutgoingEvent> takeOutbox();

  SecretSource secretSource_;
  Players players_;
  Games games_;
  std::vector<OutgoingEvent> outbox_;
};

}
