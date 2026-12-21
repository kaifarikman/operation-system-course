#pragma once

#include <filesystem>
#include <random>
#include <string>
#include <vector>

namespace bullscows {

class Dictionary {
 public:
  static Dictionary load(const std::filesystem::path& path);

  std::size_t size() const { return words_.size(); }
  const std::u32string& pickRandom(std::mt19937& generator) const;

 private:
  explicit Dictionary(std::vector<std::u32string> words);

  std::vector<std::u32string> words_;
};

}
