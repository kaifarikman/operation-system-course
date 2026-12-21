#pragma once

#include <chrono>
#include <optional>
#include <string>

namespace bullscows {

class LineReader {
 public:
  explicit LineReader(int descriptor) : descriptor_(descriptor) {}

  std::optional<std::string> next(std::chrono::milliseconds timeout);
  bool isExhausted() const { return isClosed_ && buffer_.empty(); }

 private:
  std::optional<std::string> takeLine();
  void fill(std::chrono::milliseconds timeout);

  int descriptor_;
  std::string buffer_;
  bool isClosed_ = false;
};

}
