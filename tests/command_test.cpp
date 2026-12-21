#include "client/command.hpp"

#include <string>
#include <variant>

#include "test_runner.hpp"

namespace {

using namespace bullscows;
using testing::require;

void parsesRequests() {
  const auto create = std::get<Request>(parseCommand("  create  игра 3 "));
  require(create.type == RequestType::CreateGame, "create is recognized");
  require(create.text.view() == "игра" && create.capacity == 3, "create arguments are parsed");
  const auto join = std::get<Request>(parseCommand("join игра"));
  require(join.type == RequestType::JoinGame && join.text.view() == "игра", "join is parsed");
  const auto guess = std::get<Request>(parseCommand("Слон"));
  require(guess.type == RequestType::Guess && guess.text.view() == "Слон", "word is a guess");
  require(std::get<Request>(parseCommand("list")).type == RequestType::ListGames, "list is parsed");
  require(std::get<Request>(parseCommand("leave")).type == RequestType::LeaveGame,
          "leave is parsed");
  require(std::holds_alternative<HelpCommand>(parseCommand("help")), "help is parsed");
  require(std::holds_alternative<QuitCommand>(parseCommand("quit\r")), "quit is parsed");
}

void rejectsMalformedInput() {
  const std::string longName(Text::kCapacity + 1, 'a');
  for (const std::string& line :
       {std::string(), std::string("create"), std::string("create a"), std::string("create a -1"),
        std::string("create a 2x"), std::string("create a 99999999999"), std::string("join"),
        std::string("join a b"), std::string("elephant"), std::string("слон снег"),
        "join " + longName}) {
    require(std::holds_alternative<InvalidCommand>(parseCommand(line)), "rejected: " + line);
  }
}

}

int main(int argc, char* argv[]) {
  return testing::runTestCase(argc, argv,
                              {{"command_parses_requests", parsesRequests},
                               {"command_rejects_malformed_input", rejectsMalformedInput}});
}
