#include "ipc/shared_memory.hpp"

#include <iomanip>
#include <sstream>

namespace bullscows {
namespace {

std::uint64_t fnv1a(const std::string& text) {
  std::uint64_t hash = 0xCBF29CE484222325;
  for (const char character : text) {
    hash ^= static_cast<unsigned char>(character);
    hash *= 0x100000001B3;
  }
  return hash;
}

std::string signalName(const std::filesystem::path& channelPath, const std::string& suffix) {
  const auto canonical = std::filesystem::weakly_canonical(std::filesystem::absolute(channelPath));
  std::ostringstream name;
  name << "/bc-" << std::hex << std::setfill('0') << std::setw(16) << fnv1a(canonical.string())
       << '-' << suffix;
  return name.str();
}

}

std::filesystem::path defaultChannelPath() {
  return std::filesystem::temp_directory_path() / "bulls_cows.mmap";
}

std::string serverSignalName(const std::filesystem::path& channelPath) {
  return signalName(channelPath, "srv");
}

std::string clientSignalName(const std::filesystem::path& channelPath, std::size_t slot) {
  return signalName(channelPath, std::to_string(slot));
}

}
