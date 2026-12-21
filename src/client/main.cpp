#include <unistd.h>

#include <cstdlib>
#include <exception>
#include <iostream>
#include <span>

#include "client/client.hpp"
#include "ipc/client_channel.hpp"
#include "support/options.hpp"
#include "support/termination.hpp"

int main(int argc, char* argv[]) {
  try {
    using namespace bullscows;
    const auto options = parseOptions(std::span(argv, static_cast<std::size_t>(argc)).subspan(1),
                                      {{"--channel", defaultChannelPath().string()}});
    installTerminationHandlers();
    auto channel = ClientChannel::connect(options.at("--channel"));
    switch (Client(channel, STDIN_FILENO).run()) {
      case ExitReason::UserQuit:
        std::cout << "До свидания!" << std::endl;
        return EXIT_SUCCESS;
      case ExitReason::ServerLost:
        std::cerr << "Сервер завершил работу" << std::endl;
        return EXIT_FAILURE;
      case ExitReason::Evicted:
        std::cerr << "Сервер закрыл соединение: клиент слишком долго не читал события" << std::endl;
        return EXIT_FAILURE;
    }
    return EXIT_FAILURE;
  } catch (const std::exception& error) {
    std::cerr << "Ошибка: " << error.what() << std::endl;
    return EXIT_FAILURE;
  }
}
