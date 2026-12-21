#include "game/lobby.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "game/utf8.hpp"
#include "game/word.hpp"

namespace bullscows {
namespace {

Text toText(std::string_view source) {
  const auto text = Text::from(source);
  if (!text) {
    throw std::length_error("text does not fit into a protocol field");
  }
  return *text;
}

Event gameEvent(EventType type, std::string_view name, const Game& game) {
  Event event;
  event.type = type;
  event.game = toText(name);
  event.players = static_cast<std::uint32_t>(game.players().size());
  event.capacity = game.capacity();
  event.started = game.started() ? 1 : 0;
  return event;
}

}

Lobby::Lobby(SecretSource secretSource) : secretSource_(std::move(secretSource)) {}

std::vector<OutgoingEvent> Lobby::handle(PlayerId id, const Request& request) {
  Refusal refusal = Refusal::None;
  const auto player = players_.find(id);
  if (request.type == RequestType::Login) {
    refusal = login(id, request.text.view());
  } else if (player == players_.end()) {
    refusal = Refusal::NotLoggedIn;
  } else {
    refusal = dispatch(id, player->second, request);
  }
  if (refusal != Refusal::None) {
    Event event;
    event.type = EventType::Refused;
    event.refusal = refusal;
    send(id, event);
  }
  return takeOutbox();
}

std::vector<OutgoingEvent> Lobby::disconnect(PlayerId id) {
  const auto player = players_.find(id);
  if (player != players_.end()) {
    removeFromGame(id, player->second);
    players_.erase(player);
  }
  return takeOutbox();
}

std::optional<std::string> Lobby::loginOf(PlayerId id) const {
  const auto player = players_.find(id);
  if (player == players_.end()) {
    return std::nullopt;
  }
  return player->second.login;
}

Refusal Lobby::login(PlayerId id, std::string_view login) {
  if (players_.contains(id)) {
    return Refusal::AlreadyLoggedIn;
  }
  if (!isValidName(login)) {
    return Refusal::InvalidName;
  }
  const bool isTaken = std::any_of(players_.begin(), players_.end(), [&](const auto& entry) {
    return entry.second.login == login;
  });
  if (isTaken) {
    return Refusal::LoginTaken;
  }
  players_.emplace(id, Player{std::string(login), std::nullopt});
  Event event;
  event.type = EventType::LoginAccepted;
  event.player = toText(login);
  send(id, event);
  return Refusal::None;
}

Refusal Lobby::dispatch(PlayerId id, Player& player, const Request& request) {
  switch (request.type) {
    case RequestType::CreateGame:
      return createGame(id, player, request.text.view(), request.capacity);
    case RequestType::JoinGame:
      return joinGame(id, player, request.text.view());
    case RequestType::ListGames:
      return listGames(id);
    case RequestType::Guess:
      return guess(id, player, request.text.view());
    case RequestType::LeaveGame:
      return leaveGame(id, player);
    case RequestType::Login:
      break;
  }
  return Refusal::UnknownRequest;
}

Refusal Lobby::createGame(PlayerId id, Player& player, std::string_view name,
                          std::uint32_t capacity) {
  if (player.gameName) {
    return Refusal::AlreadyInGame;
  }
  if (!isValidName(name)) {
    return Refusal::InvalidName;
  }
  if (capacity < kMinPlayersPerGame || capacity > kMaxPlayersPerGame) {
    return Refusal::InvalidPlayerCount;
  }
  if (games_.contains(name)) {
    return Refusal::GameExists;
  }
  const auto game = games_.emplace(std::string(name), Game(capacity, secretSource_())).first;
  game->second.addPlayer(id);
  player.gameName = game->first;
  send(id, gameEvent(EventType::GameCreated, game->first, game->second));
  return Refusal::None;
}

Refusal Lobby::joinGame(PlayerId id, Player& player, std::string_view name) {
  if (player.gameName) {
    return Refusal::AlreadyInGame;
  }
  const auto position = games_.find(name);
  if (position == games_.end()) {
    return Refusal::GameNotFound;
  }
  Game& game = position->second;
  if (game.started()) {
    return Refusal::GameAlreadyStarted;
  }
  game.addPlayer(id);
  player.gameName = position->first;
  send(id, gameEvent(EventType::GameJoined, position->first, game));
  Event joined = gameEvent(EventType::PlayerJoined, position->first, game);
  joined.player = toText(player.login);
  for (const PlayerId participant : game.players()) {
    if (participant != id) {
      send(participant, joined);
    }
  }
  if (game.started()) {
    Event started = gameEvent(EventType::GameStarted, position->first, game);
    started.wordLength = static_cast<std::uint32_t>(game.secret().size());
    broadcast(game, started);
    announceTurn(position);
  }
  return Refusal::None;
}

Refusal Lobby::listGames(PlayerId id) {
  for (const auto& [name, game] : games_) {
    send(id, gameEvent(EventType::GameListed, name, game));
  }
  Event completed;
  completed.type = EventType::GameListCompleted;
  completed.gameCount = static_cast<std::uint32_t>(games_.size());
  send(id, completed);
  return Refusal::None;
}

Refusal Lobby::guess(PlayerId id, Player& player, std::string_view text) {
  if (!player.gameName) {
    return Refusal::NotInGame;
  }
  const auto position = games_.find(*player.gameName);
  Game& game = position->second;
  if (!game.started()) {
    return Refusal::GameNotStarted;
  }
  if (game.currentPlayer() != id) {
    return Refusal::NotYourTurn;
  }
  const auto word = parseWord(text);
  if (!word) {
    return Refusal::InvalidWord;
  }
  if (word->size() != game.secret().size()) {
    return Refusal::WrongWordLength;
  }
  const Score score = game.guess(*word);
  Event guessed = gameEvent(EventType::GuessMade, position->first, game);
  guessed.player = toText(player.login);
  guessed.word = toText(encodeUtf8(*word));
  guessed.bulls = score.bulls;
  guessed.cows = score.cows;
  broadcast(game, guessed);
  if (game.isWinning(score)) {
    finishGame(position, player);
  } else {
    announceTurn(position);
  }
  return Refusal::None;
}

Refusal Lobby::leaveGame(PlayerId id, Player& player) {
  if (!player.gameName) {
    return Refusal::NotInGame;
  }
  Event left;
  left.type = EventType::GameLeft;
  left.game = toText(*player.gameName);
  send(id, left);
  removeFromGame(id, player);
  return Refusal::None;
}

void Lobby::removeFromGame(PlayerId id, Player& player) {
  if (!player.gameName) {
    return;
  }
  const auto position = games_.find(*player.gameName);
  player.gameName.reset();
  Game& game = position->second;
  const bool wasCurrent = game.started() && game.currentPlayer() == id;
  game.removePlayer(id);
  if (game.players().empty()) {
    games_.erase(position);
    return;
  }
  Event left = gameEvent(EventType::PlayerLeft, position->first, game);
  left.player = toText(player.login);
  broadcast(game, left);
  if (wasCurrent) {
    announceTurn(position);
  }
}

void Lobby::finishGame(Games::iterator position, const Player& winner) {
  const Game& game = position->second;
  Event finished = gameEvent(EventType::GameFinished, position->first, game);
  finished.player = toText(winner.login);
  finished.word = toText(encodeUtf8(game.secret()));
  broadcast(game, finished);
  for (const PlayerId participant : game.players()) {
    players_.at(participant).gameName.reset();
  }
  games_.erase(position);
}

void Lobby::announceTurn(Games::const_iterator position) {
  const Game& game = position->second;
  Event turn = gameEvent(EventType::TurnStarted, position->first, game);
  turn.player = toText(players_.at(game.currentPlayer()).login);
  broadcast(game, turn);
}

void Lobby::send(PlayerId recipient, const Event& event) {
  outbox_.push_back({recipient, event});
}

void Lobby::broadcast(const Game& game, const Event& event) {
  for (const PlayerId participant : game.players()) {
    send(participant, event);
  }
}

std::vector<OutgoingEvent> Lobby::takeOutbox() {
  return std::exchange(outbox_, {});
}

}
