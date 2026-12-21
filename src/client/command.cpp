#include "client/command.hpp"

#include <charconv>
#include <optional>
#include <sstream>
#include <vector>

#include "game/word.hpp"

namespace bullscows {
namespace {

std::vector<std::string> splitTokens(std::string_view line) {
  std::istringstream stream{std::string(line)};
  std::vector<std::string> tokens;
  for (std::string token; stream >> token;) {
    tokens.push_back(std::move(token));
  }
  return tokens;
}

std::optional<std::uint32_t> parseCount(const std::string& text) {
  std::uint32_t value = 0;
  const char* const end = text.data() + text.size();
  const auto [parsedEnd, error] = std::from_chars(text.data(), end, value);
  if (error != std::errc{} || parsedEnd != end) {
    return std::nullopt;
  }
  return value;
}

Command parseCreate(const std::vector<std::string>& tokens) {
  const auto capacity = tokens.size() == 3 ? parseCount(tokens[2]) : std::nullopt;
  if (!capacity) {
    return InvalidCommand{"Формат: create <имя игры> <число игроков>"};
  }
  return makeRequest(RequestType::CreateGame, tokens[1], *capacity);
}

Command parseJoin(const std::vector<std::string>& tokens) {
  if (tokens.size() != 2) {
    return InvalidCommand{"Формат: join <имя игры>"};
  }
  return makeRequest(RequestType::JoinGame, tokens[1]);
}

}

Command makeRequest(RequestType type, std::string_view text, std::uint32_t capacity) {
  const auto field = Text::from(text);
  if (!field) {
    return InvalidCommand{"Слишком длинный текст"};
  }
  return Request{type, capacity, *field};
}

Command parseCommand(std::string_view line) {
  const auto tokens = splitTokens(line);
  if (tokens.empty()) {
    return InvalidCommand{"Введите команду или слово, help — справка"};
  }
  const std::string& name = tokens.front();
  if (name == "create") {
    return parseCreate(tokens);
  }
  if (name == "join") {
    return parseJoin(tokens);
  }
  if (tokens.size() == 1) {
    if (name == "list") {
      return makeRequest(RequestType::ListGames);
    }
    if (name == "leave") {
      return makeRequest(RequestType::LeaveGame);
    }
    if (name == "help") {
      return HelpCommand{};
    }
    if (name == "quit") {
      return QuitCommand{};
    }
    if (parseWord(name)) {
      return makeRequest(RequestType::Guess, name);
    }
  }
  return InvalidCommand{"Неизвестная команда, help — справка"};
}

}
