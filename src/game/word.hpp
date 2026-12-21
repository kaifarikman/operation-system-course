#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace bullscows {

struct Score {
  std::uint32_t bulls;
  std::uint32_t cows;

  bool operator==(const Score&) const = default;
};

std::optional<std::u32string> parseWord(std::string_view utf8);
bool isValidName(std::string_view utf8);
Score scoreGuess(std::u32string_view secret, std::u32string_view guess);

}
