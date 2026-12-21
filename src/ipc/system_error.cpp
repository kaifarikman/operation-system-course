#include "ipc/system_error.hpp"

#include <cerrno>
#include <system_error>

namespace bullscows {

void throwSystemError(const std::string& operation) {
  throw std::system_error(errno, std::generic_category(), operation);
}

}
