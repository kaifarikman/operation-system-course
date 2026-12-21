#include "game/word.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>

#include "game/protocol.hpp"
#include "game/utf8.hpp"

namespace bullscows {
namespace {

constexpr char32_t kFirstLetter = U'а';
constexpr char32_t kLastLetter = U'я';
constexpr std::size_t kAlphabetSize = kLastLetter - kFirstLetter + 1;

std::optional<char32_t> normalizeLetter(char32_t letter) {
  if (letter >= U'А' && letter <= U'Я') {
    return letter - U'А' + kFirstLetter;
  }
  if (letter == U'Ё' || letter == U'ё') {
    return U'е';
  }
  if (letter >= kFirstLetter && letter <= kLastLetter) {
    return letter;
  }
  return std::nullopt;
}

bool isPrintableNonSpace(char32_t codePoint) {
  const bool isAsciiControlOrSpace = codePoint <= 0x20 || codePoint == 0x7F;
  const bool isExtendedControlOrSpace = codePoint >= 0x80 && codePoint <= 0xA0;
  const bool isFormatting = (codePoint >= 0x2000 && codePoint <= 0x200F) ||
                            (codePoint >= 0x2028 && codePoint <= 0x202F) ||
                            (codePoint >= 0x205F && codePoint <= 0x206F) ||
                            codePoint == 0x3000 || codePoint == 0xFEFF;
  return !isAsciiControlOrSpace && !isExtendedControlOrSpace && !isFormatting;
}

}

std::optional<std::u32string> parseWord(std::string_view utf8) {
  auto letters = decodeUtf8(utf8);
  if (!letters || letters->size() < kMinWordLength || letters->size() > kMaxWordLength) {
    return std::nullopt;
  }
  for (char32_t& letter : *letters) {
    const auto normalized = normalizeLetter(letter);
    if (!normalized) {
      return std::nullopt;
    }
    letter = *normalized;
  }
  return letters;
}

bool isValidName(std::string_view utf8) {
  const auto characters = decodeUtf8(utf8);
  return characters && !characters->empty() && characters->size() <= kMaxNameLength &&
         std::all_of(characters->begin(), characters->end(), isPrintableNonSpace);
}

Score scoreGuess(std::u32string_view secret, std::u32string_view guess) {
  if (secret.size() != guess.size()) {
    throw std::invalid_argument("secret and guess must have equal lengths");
  }
  std::array<std::uint32_t, kAlphabetSize> unmatchedSecret{};
  std::array<std::uint32_t, kAlphabetSize> unmatchedGuess{};
  Score score{};
  for (std::size_t position = 0; position < secret.size(); ++position) {
    if (secret[position] == guess[position]) {
      ++score.bulls;
    } else {
      ++unmatchedSecret.at(secret[position] - kFirstLetter);
      ++unmatchedGuess.at(guess[position] - kFirstLetter);
    }
  }
  for (std::size_t letter = 0; letter < kAlphabetSize; ++letter) {
    score.cows += std::min(unmatchedSecret[letter], unmatchedGuess[letter]);
  }
  return score;
}

}
