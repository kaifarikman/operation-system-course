#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace bullscows {

std::optional<std::u32string> decodeUtf8(std::string_view bytes);
std::string encodeUtf8(std::u32string_view text);

}
