#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "child_process.hpp"
#include "ipc/shared_memory.hpp"
#include "test_runner.hpp"

namespace {

using bullscows::kEventCapacity;
using bullscows::kMaxPlayersOnline;
using bullscows::testing::ChildProcess;
using bullscows::testing::require;

class Environment {
 public:
  Environment() {
    std::string pattern = (std::filesystem::temp_directory_path() / "bulls_cows_XXXXXX").string();
    require(::mkdtemp(pattern.data()) != nullptr, "temporary directory is created");
    directory_ = pattern;
    std::ofstream(directory_ / "words.txt") << "слон\n";
  }
  Environment(const Environment&) = delete;
  Environment& operator=(const Environment&) = delete;
  ~Environment() {
    std::error_code ignored;
    std::filesystem::remove_all(directory_, ignored);
  }

  std::filesystem::path channel() const { return directory_ / "channel"; }

  ChildProcess spawnServer() const {
    return ChildProcess({SERVER_PATH, "--channel", channel().string(), "--words",
                         (directory_ / "words.txt").string()});
  }

  ChildProcess startServer() const {
    auto server = spawnServer();
    server.expect("Сервер запущен");
    return server;
  }

  ChildProcess spawnClient() const {
    return ChildProcess({CLIENT_PATH, "--channel", channel().string()});
  }

  ChildProcess login(const std::string& name) const {
    auto client = spawnClient();
    client.expect("Введите логин:");
    client.sendLine(name);
    client.expect("Добро пожаловать, " + name);
    return client;
  }

 private:
  std::filesystem::path directory_;
};

void joinGame(ChildProcess& player, const std::string& name) {
  player.sendLine("join " + name);
  player.expect("Вы вошли в игру " + name);
}

void reportsMissingServer() {
  const Environment environment;
  auto client = environment.spawnClient();
  client.expect("сервер не запущен");
  require(client.waitForExit() == EXIT_FAILURE, "client exits with an error");
}

void rejectsSecondServer() {
  const Environment environment;
  auto first = environment.startServer();
  auto second = environment.spawnServer();
  second.expect("сервер уже запущен");
  require(second.waitForExit() == EXIT_FAILURE, "second server exits with an error");
  auto client = environment.login("alice");
}

void preservesForeignFile() {
  const Environment environment;
  std::ofstream(environment.channel()) << "document";
  auto server = environment.spawnServer();
  server.expect("файл не является каналом обмена");
  require(server.waitForExit() == EXIT_FAILURE, "server exits with an error");
  require(std::filesystem::file_size(environment.channel()) == 8, "foreign file is preserved");
}

void playsCompleteGame() {
  const Environment environment;
  auto server = environment.startServer();
  auto alice = environment.login("alice");
  auto bob = environment.login("bob");
  alice.sendLine("create лес 2");
  alice.expect("Игра лес создана. Игроков: 1 из 2");
  bob.sendLine("list");
  bob.expect("лес: игроков 1 из 2, ожидает игроков");
  bob.expect("Всего игр: 1");
  joinGame(bob, "лес");
  alice.expect("К игре присоединился bob");
  alice.expect("букв: 4");
  alice.expect("Ваш ход");
  bob.expect("Ходит alice");
  bob.sendLine("слон");
  bob.expect("сейчас ход другого игрока");
  alice.sendLine("снег");
  bob.expect("alice: снег — быков: 1, коров: 1");
  bob.expect("Ваш ход");
  bob.sendLine("СЛОН");
  bob.expect("Вы победили! Загаданное слово: слон");
  alice.expect("Победил bob. Загаданное слово: слон");
  alice.sendLine("quit");
  alice.expect("До свидания!");
  require(alice.waitForExit() == EXIT_SUCCESS, "client quits successfully");
}

void continuesAfterPlayerIsKilled() {
  const Environment environment;
  auto server = environment.startServer();
  auto alice = environment.login("alice");
  auto bob = environment.login("bob");
  auto carol = environment.login("carol");
  alice.sendLine("create лес 3");
  alice.expect("создана");
  joinGame(bob, "лес");
  joinGame(carol, "лес");
  alice.expect("Ваш ход");
  alice.signal(SIGKILL);
  require(alice.waitForExit() == -SIGKILL, "player is killed");
  bob.expect("alice вышел из игры, игра продолжается. Осталось игроков: 2");
  bob.expect("Ваш ход");
  carol.expect("Ходит bob");
  bob.sendLine("снег");
  carol.expect("Ваш ход");
  bob.sendLine("quit");
  carol.expect("bob вышел из игры, игра продолжается. Осталось игроков: 1");
  carol.sendLine("слон");
  carol.expect("Вы победили!");
  auto returned = environment.login("alice");
}

void repeatsLoginPrompt() {
  const Environment environment;
  auto server = environment.startServer();
  auto alice = environment.login("alice");
  auto other = environment.spawnClient();
  other.expect("Введите логин:");
  other.sendLine("alice");
  other.expect("этот логин уже занят");
  other.expect("Введите логин:");
  other.sendLine("bob");
  other.expect("Добро пожаловать, bob");
}

void recoversAfterServerCrash() {
  const Environment environment;
  auto server = environment.startServer();
  auto alice = environment.login("alice");
  server.signal(SIGKILL);
  require(server.waitForExit() == -SIGKILL, "server is killed");
  auto restarted = environment.startServer();
  alice.expect("Сервер завершил работу");
  require(alice.waitForExit() == EXIT_FAILURE, "orphaned client exits with an error");
  auto returned = environment.login("alice");
}

void cleansUpOnTermination() {
  const Environment environment;
  auto server = environment.startServer();
  auto alice = environment.login("alice");
  server.signal(SIGTERM);
  server.expect("Сервер остановлен");
  require(server.waitForExit() == EXIT_SUCCESS, "server stops successfully");
  require(!std::filesystem::exists(environment.channel()), "channel file is removed");
  alice.expect("Сервер завершил работу");
}

void evictsStalledClient() {
  const Environment environment;
  auto server = environment.startServer();
  auto stalled = environment.login("stalled");
  auto active = environment.login("active");
  stalled.sendLine("create лес 3");
  stalled.expect("создана");
  stalled.signal(SIGSTOP);
  constexpr std::uint32_t kEventsPerVisit = 2;
  for (std::uint32_t visit = 0; visit < kEventCapacity / kEventsPerVisit; ++visit) {
    joinGame(active, "лес");
    active.sendLine("leave");
    active.expect("Вы вышли из игры");
  }
  joinGame(active, "лес");
  active.expect("stalled вышел из игры, игра продолжается. Осталось игроков: 1");
  stalled.signal(SIGCONT);
  stalled.expect("Сервер закрыл соединение");
  require(stalled.waitForExit() == EXIT_FAILURE, "evicted client exits with an error");
}

void limitsConnections() {
  const Environment environment;
  auto server = environment.startServer();
  std::vector<ChildProcess> clients;
  for (std::size_t index = 0; index < kMaxPlayersOnline; ++index) {
    clients.push_back(environment.login("p" + std::to_string(index)));
  }
  auto extra = environment.spawnClient();
  extra.expect("нет свободных мест");
  require(extra.waitForExit() == EXIT_FAILURE, "extra client exits with an error");
  clients.back().signal(SIGKILL);
  clients.back().waitForExit();
  server.expect("Отключился игрок");
  auto replacement = environment.login("replacement");
}

}

int main(int argc, char* argv[]) {
  ::signal(SIGPIPE, SIG_IGN);
  return bullscows::testing::runTestCase(
      argc, argv,
      {{"client_reports_missing_server", reportsMissingServer},
       {"server_rejects_second_instance", rejectsSecondServer},
       {"server_preserves_foreign_file", preservesForeignFile},
       {"players_complete_game", playsCompleteGame},
       {"game_continues_after_player_is_killed", continuesAfterPlayerIsKilled},
       {"client_repeats_login_prompt", repeatsLoginPrompt},
       {"server_recovers_after_crash", recoversAfterServerCrash},
       {"server_cleans_up_on_termination", cleansUpOnTermination},
       {"server_evicts_stalled_client", evictsStalledClient},
       {"server_limits_connections", limitsConnections}});
}
