#include "game/dictionary.hpp"

#include <fstream>
#include <stdexcept>
#include <utility>

#include "game/word.hpp"

namespace bullscows {

Dictionary::Dictionary(std::vector<std::u32string> words) : words_(std::move(words)) {}

Dictionary Dictionary::load(const std::filesystem::path& path) {
  std::ifstream file(path);
  if (!file) {
    throw std::runtime_error("не удалось открыть словарь " + path.string());
  }
  std::vector<std::u32string> words;
  std::string line;
  for (std::size_t lineNumber = 1; std::getline(file, line); ++lineNumber) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (line.empty()) {
      continue;
    }
    auto word = parseWord(line);
    if (!word) {
      throw std::runtime_error("некорректное слово в словаре " + path.string() + ", строка " +
                               std::to_string(lineNumber));
    }
    words.push_back(std::move(*word));
  }
  if (file.bad()) {
    throw std::runtime_error("ошибка чтения словаря " + path.string());
  }
  if (words.empty()) {
    throw std::runtime_error("словарь " + path.string() + " не содержит слов");
  }
  return Dictionary(std::move(words));
}

const std::u32string& Dictionary::pickRandom(std::mt19937& generator) const {
  std::uniform_int_distribution<std::size_t> distribution(0, words_.size() - 1);
  return words_[distribution(generator)];
}

}
