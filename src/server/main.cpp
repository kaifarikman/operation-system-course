#include <cstdlib>
#include <exception>
#include <iostream>
#include <random>
#include <span>

#include "game/dictionary.hpp"
#include "game/lobby.hpp"
#include "ipc/server_channel.hpp"
#include "server/server.hpp"
#include "support/options.hpp"
#include "support/termination.hpp"

int main(int argc, char* argv[]) {
  try {
    using namespace bullscows;
    const auto options = parseOptions(
        std::span(argv, static_cast<std::size_t>(argc)).subspan(1),
        {{"--channel", defaultChannelPath().string()}, {"--words", DEFAULT_DICTIONARY_PATH}});
    installTerminationHandlers();
    const auto dictionary = Dictionary::load(options.at("--words"));
    std::mt19937 generator(std::random_device{}());
    Lobby lobby([&] { return dictionary.pickRandom(generator); });
    auto channel = ServerChannel::create(options.at("--channel"));
    std::cout << "Сервер запущен. Канал: " << options.at("--channel")
              << ", слов в словаре: " << dictionary.size() << std::endl;
    Server(channel, lobby).run();
    std::cout << "Сервер остановлен" << std::endl;
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "Ошибка: " << error.what() << std::endl;
    return EXIT_FAILURE;
  }
}
