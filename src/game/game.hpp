#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "game/word.hpp"

namespace bullscows {

using PlayerId = std::size_t;

class Game {
 public:
  Game(std::uint32_t capacity, std::u32string secret);

  void addPlayer(PlayerId player);
  void removePlayer(PlayerId player);
  Score guess(std::u32string_view word);

  bool started() const { return started_; }
  bool isWinning(const Score& score) const { return score.bulls == secret_.size(); }
  PlayerId currentPlayer() const { return players_.at(turn_); }
  const std::vector<PlayerId>& players() const { return players_; }
  std::uint32_t capacity() const { return capacity_; }
  const std::u32string& secret() const { return secret_; }

 private:
  std::uint32_t capacity_;
  std::u32string secret_;
  std::vector<PlayerId> players_;
  std::size_t turn_ = 0;
  bool started_ = false;
};

}
