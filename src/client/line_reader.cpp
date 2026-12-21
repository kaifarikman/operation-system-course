#include "client/line_reader.hpp"

#include <poll.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <system_error>
#include <utility>

namespace bullscows {

std::optional<std::string> LineReader::next(std::chrono::milliseconds timeout) {
  if (auto line = takeLine()) {
    return line;
  }
  if (!isClosed_) {
    fill(timeout);
  }
  return takeLine();
}

std::optional<std::string> LineReader::takeLine() {
  const auto lineEnd = buffer_.find('\n');
  if (lineEnd != std::string::npos) {
    std::string line = buffer_.substr(0, lineEnd);
    buffer_.erase(0, lineEnd + 1);
    return line;
  }
  if (isClosed_ && !buffer_.empty()) {
    return std::exchange(buffer_, {});
  }
  return std::nullopt;
}

void LineReader::fill(std::chrono::milliseconds timeout) {
  pollfd input{descriptor_, POLLIN, 0};
  const int readyCount = ::poll(&input, 1, static_cast<int>(timeout.count()));
  if (readyCount == 0 || (readyCount == -1 && errno == EINTR)) {
    return;
  }
  if (readyCount == -1) {
    throw std::system_error(errno, std::generic_category(), "poll");
  }
  std::array<char, 4096> chunk{};
  const ssize_t received = ::read(descriptor_, chunk.data(), chunk.size());
  if (received > 0) {
    buffer_.append(chunk.data(), static_cast<std::size_t>(received));
  } else if (received == 0) {
    isClosed_ = true;
  } else if (errno != EINTR) {
    throw std::system_error(errno, std::generic_category(), "read");
  }
}

}
