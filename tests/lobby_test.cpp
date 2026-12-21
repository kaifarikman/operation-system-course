#include "game/lobby.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "game/word.hpp"
#include "test_runner.hpp"

namespace {

using namespace bullscows;
using testing::require;

class LobbyFixture {
 public:
  LobbyFixture() : lobby_([] { return parseWord("слон").value(); }) {}

  void request(PlayerId player, RequestType type, std::string_view text = {},
               std::uint32_t capacity = 0) {
    events_ = lobby_.handle(player, {type, capacity, Text::from(text).value()});
  }

  void disconnect(PlayerId player) { events_ = lobby_.disconnect(player); }

  void startGame(std::uint32_t playerCount) {
    for (PlayerId player = 0; player < playerCount; ++player) {
      request(player, RequestType::Login, "p" + std::to_string(player));
    }
    request(0, RequestType::CreateGame, "game", playerCount);
    for (PlayerId player = 1; player < playerCount; ++player) {
      request(player, RequestType::JoinGame, "game");
    }
  }

  std::size_t count(EventType type) const {
    return static_cast<std::size_t>(std::count_if(
        events_.begin(), events_.end(),
        [type](const OutgoingEvent& outgoing) { return outgoing.event.type == type; }));
  }

  const Event& eventFor(PlayerId recipient, EventType type) const {
    const auto found = std::find_if(events_.begin(), events_.end(), [&](const auto& outgoing) {
      return outgoing.recipient == recipient && outgoing.event.type == type;
    });
    require(found != events_.end(), "event is delivered to the recipient");
    return found->event;
  }

  void requireRefusal(PlayerId player, Refusal refusal) const {
    require(events_.size() == 1, "refusal is the only event");
    require(eventFor(player, EventType::Refused).refusal == refusal, "refusal reason matches");
  }

  void requireTurn(std::string_view login, std::size_t recipientCount) const {
    require(count(EventType::TurnStarted) == recipientCount, "every participant learns the turn");
    const auto turn = std::find_if(events_.begin(), events_.end(), [](const auto& outgoing) {
      return outgoing.event.type == EventType::TurnStarted;
    });
    require(turn->event.player.view() == login, "turn belongs to " + std::string(login));
  }

 private:
  Lobby lobby_;
  std::vector<OutgoingEvent> events_;
};

void validatesLogin() {
  LobbyFixture lobby;
  lobby.request(0, RequestType::ListGames);
  lobby.requireRefusal(0, Refusal::NotLoggedIn);
  lobby.request(0, RequestType::Login, "two words");
  lobby.requireRefusal(0, Refusal::InvalidName);
  lobby.request(0, RequestType::Login, "alice");
  require(lobby.count(EventType::LoginAccepted) == 1, "login is accepted");
  lobby.request(0, RequestType::Login, "other");
  lobby.requireRefusal(0, Refusal::AlreadyLoggedIn);
  lobby.request(1, RequestType::Login, "alice");
  lobby.requireRefusal(1, Refusal::LoginTaken);
  lobby.disconnect(0);
  lobby.request(1, RequestType::Login, "alice");
  require(lobby.count(EventType::LoginAccepted) == 1, "login is released on disconnect");
}

void validatesGameCreation() {
  LobbyFixture lobby;
  lobby.request(0, RequestType::Login, "alice");
  lobby.request(1, RequestType::Login, "bob");
  for (const std::uint32_t capacity : {0U, 1U, 9U, 4294967295U}) {
    lobby.request(0, RequestType::CreateGame, "game", capacity);
    lobby.requireRefusal(0, Refusal::InvalidPlayerCount);
  }
  lobby.request(0, RequestType::CreateGame, "", 2);
  lobby.requireRefusal(0, Refusal::InvalidName);
  lobby.request(0, RequestType::CreateGame, "game", 2);
  require(lobby.eventFor(0, EventType::GameCreated).capacity == 2, "game is created");
  lobby.request(0, RequestType::CreateGame, "second", 2);
  lobby.requireRefusal(0, Refusal::AlreadyInGame);
  lobby.request(1, RequestType::CreateGame, "game", 2);
  lobby.requireRefusal(1, Refusal::GameExists);
  lobby.request(1, RequestType::JoinGame, "missing");
  lobby.requireRefusal(1, Refusal::GameNotFound);
}

void startsWhenGameIsFull() {
  LobbyFixture lobby;
  lobby.request(0, RequestType::Login, "alice");
  lobby.request(1, RequestType::Login, "bob");
  lobby.request(2, RequestType::Login, "carol");
  lobby.request(0, RequestType::CreateGame, "game", 2);
  lobby.request(0, RequestType::Guess, "слон");
  lobby.requireRefusal(0, Refusal::GameNotStarted);
  lobby.request(1, RequestType::JoinGame, "game");
  require(lobby.eventFor(0, EventType::GameStarted).wordLength == 4, "word length is announced");
  lobby.requireTurn("alice", 2);
  lobby.request(2, RequestType::JoinGame, "game");
  lobby.requireRefusal(2, Refusal::GameAlreadyStarted);
  lobby.request(2, RequestType::ListGames);
  require(lobby.eventFor(2, EventType::GameListed).started == 1, "started game is listed");
  require(lobby.eventFor(2, EventType::GameListCompleted).gameCount == 1, "games are counted");
}

void alternatesTurnsUntilVictory() {
  LobbyFixture lobby;
  lobby.startGame(2);
  lobby.request(1, RequestType::Guess, "снег");
  lobby.requireRefusal(1, Refusal::NotYourTurn);
  lobby.request(0, RequestType::Guess, "elephant");
  lobby.requireRefusal(0, Refusal::InvalidWord);
  lobby.request(0, RequestType::Guess, "лимон");
  lobby.requireRefusal(0, Refusal::WrongWordLength);
  lobby.request(0, RequestType::Guess, "СНЕГ");
  const Event& guess = lobby.eventFor(1, EventType::GuessMade);
  require(guess.bulls == 1 && guess.cows == 1, "score is announced to the opponent");
  lobby.requireTurn("p1", 2);
  lobby.request(1, RequestType::Guess, "слон");
  require(lobby.eventFor(0, EventType::GameFinished).player.view() == "p1", "winner is announced");
  require(lobby.count(EventType::TurnStarted) == 0, "finished game has no next turn");
  lobby.request(0, RequestType::CreateGame, "game", 2);
  require(lobby.count(EventType::GameCreated) == 1, "players and name are released after victory");
}

void continuesAfterCurrentPlayerLeaves() {
  LobbyFixture lobby;
  lobby.startGame(3);
  lobby.disconnect(0);
  require(lobby.count(EventType::PlayerLeft) == 2, "remaining players are notified");
  lobby.requireTurn("p1", 2);
  lobby.request(1, RequestType::Guess, "снег");
  lobby.requireTurn("p2", 2);
  lobby.request(2, RequestType::LeaveGame);
  lobby.requireTurn("p1", 1);
  lobby.request(1, RequestType::Guess, "слон");
  require(lobby.count(EventType::GameFinished) == 1, "last player can finish the game");
}

void keepsTurnWhenAnotherPlayerLeaves() {
  LobbyFixture lobby;
  lobby.startGame(3);
  lobby.request(0, RequestType::Guess, "снег");
  lobby.disconnect(0);
  require(lobby.count(EventType::TurnStarted) == 0, "turn is not announced again");
  lobby.request(1, RequestType::Guess, "снег");
  lobby.requireTurn("p2", 2);
  lobby.request(2, RequestType::Guess, "снег");
  lobby.requireTurn("p1", 2);
}

void removesAbandonedGame() {
  LobbyFixture lobby;
  lobby.startGame(2);
  lobby.disconnect(0);
  lobby.request(1, RequestType::LeaveGame);
  require(lobby.count(EventType::GameLeft) == 1, "leaving is confirmed");
  lobby.request(1, RequestType::ListGames);
  require(lobby.count(EventType::GameListed) == 0, "abandoned game is removed");
  lobby.request(1, RequestType::LeaveGame);
  lobby.requireRefusal(1, Refusal::NotInGame);
}

void reopensPlaceInWaitingGame() {
  LobbyFixture lobby;
  for (PlayerId player = 0; player < 3; ++player) {
    lobby.request(player, RequestType::Login, "p" + std::to_string(player));
  }
  lobby.request(0, RequestType::CreateGame, "game", 3);
  lobby.request(1, RequestType::JoinGame, "game");
  lobby.request(0, RequestType::LeaveGame);
  require(lobby.count(EventType::TurnStarted) == 0, "waiting game has no turns");
  lobby.request(2, RequestType::JoinGame, "game");
  require(lobby.count(EventType::GameStarted) == 0, "game waits for the declared player count");
  lobby.request(0, RequestType::JoinGame, "game");
  require(lobby.count(EventType::GameStarted) == 3, "game starts when the place is taken");
}

void refusesUnknownRequest() {
  LobbyFixture lobby;
  lobby.request(0, RequestType::Login, "alice");
  lobby.request(0, static_cast<RequestType>(77));
  lobby.requireRefusal(0, Refusal::UnknownRequest);
}

}

int main(int argc, char* argv[]) {
  return testing::runTestCase(
      argc, argv,
      {{"lobby_validates_login", validatesLogin},
       {"lobby_validates_game_creation", validatesGameCreation},
       {"lobby_starts_when_game_is_full", startsWhenGameIsFull},
       {"lobby_alternates_turns_until_victory", alternatesTurnsUntilVictory},
       {"lobby_continues_after_current_player_leaves", continuesAfterCurrentPlayerLeaves},
       {"lobby_keeps_turn_when_another_player_leaves", keepsTurnWhenAnotherPlayerLeaves},
       {"lobby_removes_abandoned_game", removesAbandonedGame},
       {"lobby_reopens_place_in_waiting_game", reopensPlaceInWaitingGame},
       {"lobby_refuses_unknown_request", refusesUnknownRequest}});
}
