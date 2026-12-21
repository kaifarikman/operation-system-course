#include "game/utf8.hpp"

#include <cstddef>

namespace bullscows {
namespace {

struct LeadByte {
  std::size_t sequenceLength;
  char32_t payload;
  char32_t smallestCodePoint;
};

std::optional<LeadByte> parseLeadByte(unsigned char byte) {
  if (byte < 0x80) {
    return LeadByte{1, byte, 0};
  }
  if ((byte & 0xE0) == 0xC0) {
    return LeadByte{2, static_cast<char32_t>(byte & 0x1F), 0x80};
  }
  if ((byte & 0xF0) == 0xE0) {
    return LeadByte{3, static_cast<char32_t>(byte & 0x0F), 0x800};
  }
  if ((byte & 0xF8) == 0xF0) {
    return LeadByte{4, static_cast<char32_t>(byte & 0x07), 0x10000};
  }
  return std::nullopt;
}

bool isUnicodeScalar(char32_t codePoint) {
  return codePoint <= 0x10FFFF && (codePoint < 0xD800 || codePoint > 0xDFFF);
}

}

std::optional<std::u32string> decodeUtf8(std::string_view bytes) {
  std::u32string text;
  std::size_t position = 0;
  while (position < bytes.size()) {
    const auto lead = parseLeadByte(static_cast<unsigned char>(bytes[position]));
    if (!lead || lead->sequenceLength > bytes.size() - position) {
      return std::nullopt;
    }
    char32_t codePoint = lead->payload;
    for (std::size_t offset = 1; offset < lead->sequenceLength; ++offset) {
      const auto byte = static_cast<unsigned char>(bytes[position + offset]);
      if ((byte & 0xC0) != 0x80) {
        return std::nullopt;
      }
      codePoint = (codePoint << 6) | (byte & 0x3F);
    }
    if (codePoint < lead->smallestCodePoint || !isUnicodeScalar(codePoint)) {
      return std::nullopt;
    }
    text.push_back(codePoint);
    position += lead->sequenceLength;
  }
  return text;
}

std::string encodeUtf8(std::u32string_view text) {
  std::string bytes;
  for (const char32_t codePoint : text) {
    if (codePoint < 0x80) {
      bytes.push_back(static_cast<char>(codePoint));
    } else if (codePoint < 0x800) {
      bytes.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
      bytes.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    } else if (codePoint < 0x10000) {
      bytes.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
      bytes.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
      bytes.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    } else {
      bytes.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
      bytes.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
      bytes.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
      bytes.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }
  }
  return bytes;
}

}
