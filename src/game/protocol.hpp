#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>

namespace bullscows {

inline constexpr std::size_t kMaxPlayersOnline = 32;
inline constexpr std::uint32_t kMinPlayersPerGame = 2;
inline constexpr std::uint32_t kMaxPlayersPerGame = 8;
inline constexpr std::size_t kMaxNameLength = 16;
inline constexpr std::size_t kMinWordLength = 3;
inline constexpr std::size_t kMaxWordLength = 16;

class Text {
 public:
  static constexpr std::size_t kCapacity = 64;

  static std::optional<Text> from(std::string_view source) {
    if (source.size() > kCapacity) {
      return std::nullopt;
    }
    Text text;
    std::copy(source.begin(), source.end(), text.bytes_);
    return text;
  }

  std::string_view view() const {
    return {bytes_, strnlen(bytes_, kCapacity)};
  }

 private:
  char bytes_[kCapacity]{};
};

enum class RequestType : std::uint32_t {
  Login = 1,
  CreateGame,
  JoinGame,
  ListGames,
  Guess,
  LeaveGame,
};

struct Request {
  RequestType type{};
  std::uint32_t capacity{};
  Text text;
};

enum class EventType : std::uint32_t {
  LoginAccepted = 1,
  Refused,
  GameCreated,
  GameJoined,
  PlayerJoined,
  GameListed,
  GameListCompleted,
  GameStarted,
  TurnStarted,
  GuessMade,
  GameFinished,
  PlayerLeft,
  GameLeft,
};

enum class Refusal : std::uint32_t {
  None,
  UnknownRequest,
  InvalidName,
  LoginTaken,
  AlreadyLoggedIn,
  NotLoggedIn,
  GameExists,
  GameNotFound,
  GameAlreadyStarted,
  InvalidPlayerCount,
  AlreadyInGame,
  NotInGame,
  GameNotStarted,
  NotYourTurn,
  InvalidWord,
  WrongWordLength,
};

struct Event {
  EventType type{};
  Refusal refusal{};
  std::uint32_t players{};
  std::uint32_t capacity{};
  std::uint32_t started{};
  std::uint32_t gameCount{};
  std::uint32_t wordLength{};
  std::uint32_t bulls{};
  std::uint32_t cows{};
  Text player;
  Text game;
  Text word;
};

}
