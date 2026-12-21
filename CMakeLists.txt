cmake_minimum_required(VERSION 3.16)
project(BullsAndCows LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

find_package(Threads REQUIRED)

add_library(game STATIC
  src/game/dictionary.cpp
  src/game/game.cpp
  src/game/lobby.cpp
  src/game/utf8.cpp
  src/game/word.cpp)
target_include_directories(game PUBLIC src)

add_library(ipc STATIC
  src/ipc/client_channel.cpp
  src/ipc/file_descriptor.cpp
  src/ipc/mapped_region.cpp
  src/ipc/named_semaphore.cpp
  src/ipc/server_channel.cpp
  src/ipc/shared_memory.cpp
  src/ipc/system_error.cpp)
target_link_libraries(ipc PUBLIC game Threads::Threads)

add_library(support STATIC
  src/support/options.cpp
  src/support/termination.cpp)
target_include_directories(support PUBLIC src)

add_executable(bulls_cows_server
  src/server/heartbeat.cpp
  src/server/main.cpp
  src/server/server.cpp)
target_link_libraries(bulls_cows_server PRIVATE ipc support)
target_compile_definitions(bulls_cows_server PRIVATE
  DEFAULT_DICTIONARY_PATH="${PROJECT_SOURCE_DIR}/data/words.txt")

add_library(client STATIC
  src/client/client.cpp
  src/client/command.cpp
  src/client/line_reader.cpp
  src/client/messages.cpp)
target_link_libraries(client PUBLIC ipc support)

add_executable(bulls_cows_client src/client/main.cpp)
target_link_libraries(bulls_cows_client PRIVATE client)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
