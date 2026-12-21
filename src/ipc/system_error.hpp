#pragma once

#include <string>

namespace bullscows {

[[noreturn]] void throwSystemError(const std::string& operation);

}
