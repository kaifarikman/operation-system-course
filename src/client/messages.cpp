#include "client/messages.hpp"

#include <sstream>

namespace bullscows {
namespace {

std::string_view describeRefusal(Refusal refusal) {
  switch (refusal) {
    case Refusal::None:
    case Refusal::UnknownRequest:
      return "сервер не распознал запрос";
    case Refusal::InvalidName:
      return "имя должно содержать от 1 до 16 печатных символов без пробелов";
    case Refusal::LoginTaken:
      return "этот логин уже занят";
    case Refusal::AlreadyLoggedIn:
      return "вход уже выполнен";
    case Refusal::NotLoggedIn:
      return "сначала введите логин";
    case Refusal::GameExists:
      return "игра с таким именем уже существует";
    case Refusal::GameNotFound:
      return "игра с таким именем не найдена";
    case Refusal::GameAlreadyStarted:
      return "игра уже началась";
    case Refusal::InvalidPlayerCount:
      return "число игроков должно быть от 2 до 8";
    case Refusal::AlreadyInGame:
      return "сначала выйдите из текущей игры командой leave";
    case Refusal::NotInGame:
      return "вы не участвуете в игре";
    case Refusal::GameNotStarted:
      return "игра ещё не началась, ожидаются игроки";
    case Refusal::NotYourTurn:
      return "сейчас ход другого игрока";
    case Refusal::InvalidWord:
      return "слово должно состоять из русских букв";
    case Refusal::WrongWordLength:
      return "длина слова не совпадает с длиной загаданного";
  }
  return "неизвестная ошибка";
}

}

std::string_view helpText() {
  return "Команды:\n"
         "  create <имя игры> <число игроков>  создать игру (от 2 до 8 игроков)\n"
         "  join <имя игры>                    присоединиться к игре\n"
         "  list                               показать список игр\n"
         "  <слово>                            сделать ход в своей игре\n"
         "  leave                              выйти из игры\n"
         "  help                               показать справку\n"
         "  quit                               завершить работу";
}

std::string describeEvent(const Event& event, std::string_view ownLogin) {
  const auto player = event.player.view();
  const auto game = event.game.view();
  const auto word = event.word.view();
  const bool isOwnEvent = player == ownLogin;
  std::ostringstream text;
  switch (event.type) {
    case EventType::LoginAccepted:
      text << "Добро пожаловать, " << player << "!\n" << helpText();
      break;
    case EventType::Refused:
      text << "Отказ: " << describeRefusal(event.refusal);
      break;
    case EventType::GameCreated:
      text << "Игра " << game << " создана. Игроков: " << event.players << " из "
           << event.capacity;
      break;
    case EventType::GameJoined:
      text << "Вы вошли в игру " << game << ". Игроков: " << event.players << " из "
           << event.capacity;
      break;
    case EventType::PlayerJoined:
      text << "К игре присоединился " << player << ". Игроков: " << event.players << " из "
           << event.capacity;
      break;
    case EventType::GameListed:
      text << "  " << game << ": игроков " << event.players << " из " << event.capacity << ", "
           << (event.started != 0 ? "идёт" : "ожидает игроков");
      break;
    case EventType::GameListCompleted:
      text << "Всего игр: " << event.gameCount;
      break;
    case EventType::GameStarted:
      text << "Игра " << game << " началась! Загадано слово, букв: " << event.wordLength;
      break;
    case EventType::TurnStarted:
      if (isOwnEvent) {
        text << "Ваш ход, введите слово";
      } else {
        text << "Ходит " << player;
      }
      break;
    case EventType::GuessMade:
      text << player << ": " << word << " — быков: " << event.bulls << ", коров: " << event.cows;
      break;
    case EventType::GameFinished:
      if (isOwnEvent) {
        text << "Вы победили!";
      } else {
        text << "Победил " << player << ".";
      }
      text << " Загаданное слово: " << word;
      break;
    case EventType::PlayerLeft:
      text << player << " вышел из игры, игра продолжается. Осталось игроков: " << event.players;
      break;
    case EventType::GameLeft:
      text << "Вы вышли из игры " << game;
      break;
  }
  return text.str();
}

}
