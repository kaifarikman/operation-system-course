#pragma once

#include <string>
#include <string_view>
#include <variant>

#include "game/protocol.hpp"

namespace bullscows {

struct HelpCommand {};
struct QuitCommand {};
struct InvalidCommand {
  std::string reason;
};

using Command = std::variant<Request, HelpCommand, QuitCommand, InvalidCommand>;

Command parseCommand(std::string_view line);
Command makeRequest(RequestType type, std::string_view text = {}, std::uint32_t capacity = 0);

}
