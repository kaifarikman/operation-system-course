#include "game/word.hpp"

#include <filesystem>
#include <fstream>
#include <string>

#include "game/dictionary.hpp"
#include "game/utf8.hpp"
#include "test_runner.hpp"

namespace {

using namespace bullscows;
using testing::require;

void requireScore(const char* secret, const char* guess, Score expected) {
  const auto score = scoreGuess(parseWord(secret).value(), parseWord(guess).value());
  require(score == expected, std::string(secret) + " / " + guess + " scored as specified");
}

void countsBullsAndCows() {
  requireScore("слон", "слон", {4, 0});
  requireScore("слон", "снег", {1, 1});
  requireScore("кабан", "банка", {1, 4});
  requireScore("лимон", "гараж", {0, 0});
}

void countsRepeatedLettersOnce() {
  requireScore("молоко", "оооооо", {3, 0});
  requireScore("банан", "аббат", {1, 2});
  requireScore("ворона", "оолллл", {1, 1});
}

void normalizesWords() {
  require(parseWord("ЁЛКА") == parseWord("елка"), "letter case and yo are normalized");
  require(encodeUtf8(parseWord("СЛОН").value()) == "слон", "word is lowercased");
}

void rejectsInvalidWords() {
  for (const char* text : {"", "ёж", "слон1", "word", "сл он", "абвгдежзиклмнопрс", "\xD0", "\xC0\x80\xC0\x80\xC0\x80"}) {
    require(!parseWord(text), "invalid word is rejected");
  }
}

void validatesNames() {
  for (const char* name : {"a", "Игрок_1", "шестнадцатьбукв1"}) {
    require(isValidName(name), "valid name is accepted");
  }
  for (const char* name : {"", "a b", "\x1B[31m", "seventeen-letters", "\xFF", "a\xE2\x80\xAE"}) {
    require(!isValidName(name), "invalid name is rejected");
  }
}

void decodesUtf8Strictly() {
  const std::string text = "aя€😀";
  require(decodeUtf8(text) == std::u32string(U"aя€😀"), "all sequence lengths are decoded");
  require(encodeUtf8(U"aя€😀") == text, "all sequence lengths are encoded");
  for (const char* bytes : {"\x80", "\xE0\x80\x80", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xE2\x82"}) {
    require(!decodeUtf8(bytes), "malformed sequence is rejected");
  }
}

void requireDictionaryRejected(const std::filesystem::path& path) {
  bool isRejected = false;
  try {
    Dictionary::load(path);
  } catch (const std::runtime_error&) {
    isRejected = true;
  }
  require(isRejected, "invalid dictionary is rejected");
}

void loadsDictionary() {
  require(Dictionary::load(DEFAULT_DICTIONARY_PATH).size() >= 200, "bundled dictionary is loaded");
  const auto path = std::filesystem::temp_directory_path() / "bulls_cows_dictionary_test.txt";
  std::filesystem::remove(path);
  requireDictionaryRejected(path);
  std::ofstream(path) << "\n\n";
  requireDictionaryRejected(path);
  std::ofstream(path) << "слон\nelephant\n";
  requireDictionaryRejected(path);
  std::filesystem::remove(path);
}

}

int main(int argc, char* argv[]) {
  return testing::runTestCase(argc, argv,
                              {{"word_counts_bulls_and_cows", countsBullsAndCows},
                               {"word_counts_repeated_letters_once", countsRepeatedLettersOnce},
                               {"word_normalizes_letters", normalizesWords},
                               {"word_rejects_invalid_input", rejectsInvalidWords},
                               {"name_validates_characters", validatesNames},
                               {"utf8_decodes_strictly", decodesUtf8Strictly},
                               {"dictionary_rejects_invalid_files", loadsDictionary}});
}
