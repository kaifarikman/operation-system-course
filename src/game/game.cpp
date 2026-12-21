#include "game/game.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace bullscows {

Game::Game(std::uint32_t capacity, std::u32string secret)
    : capacity_(capacity), secret_(std::move(secret)) {}

void Game::addPlayer(PlayerId player) {
  if (started_) {
    throw std::logic_error("cannot add a player to a started game");
  }
  players_.push_back(player);
  started_ = players_.size() == capacity_;
}

void Game::removePlayer(PlayerId player) {
  const auto position = std::find(players_.begin(), players_.end(), player);
  if (position == players_.end()) {
    return;
  }
  const auto index = static_cast<std::size_t>(position - players_.begin());
  players_.erase(position);
  if (index < turn_) {
    --turn_;
  }
  if (turn_ == players_.size()) {
    turn_ = 0;
  }
}

Score Game::guess(std::u32string_view word) {
  if (!started_ || players_.empty()) {
    throw std::logic_error("cannot guess in a game that is not running");
  }
  const Score score = scoreGuess(secret_, word);
  turn_ = (turn_ + 1) % players_.size();
  return score;
}

}
