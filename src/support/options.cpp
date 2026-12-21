#include "support/options.hpp"

#include <stdexcept>
#include <utility>

namespace bullscows {

Options parseOptions(std::span<char* const> arguments, Options defaults) {
  Options options = std::move(defaults);
  for (std::size_t index = 0; index < arguments.size(); index += 2) {
    const std::string name = arguments[index];
    const auto option = options.find(name);
    if (option == options.end()) {
      throw std::invalid_argument("неизвестный параметр " + name);
    }
    if (index + 1 == arguments.size()) {
      throw std::invalid_argument("не указано значение параметра " + name);
    }
    option->second = arguments[index + 1];
  }
  return options;
}

}
