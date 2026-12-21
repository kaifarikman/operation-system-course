#pragma once

#include <string>
#include <string_view>

#include "game/protocol.hpp"

namespace bullscows {

std::string_view helpText();
std::string describeEvent(const Event& event, std::string_view ownLogin);

}
