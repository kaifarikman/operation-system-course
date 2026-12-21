#pragma once

#include <map>
#include <span>
#include <string>

namespace bullscows {

using Options = std::map<std::string, std::string, std::less<>>;

Options parseOptions(std::span<char* const> arguments, Options defaults);

}
