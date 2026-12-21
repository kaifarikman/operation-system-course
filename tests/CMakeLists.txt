function(register_tests target)
  foreach(test_name IN LISTS ARGN)
    add_test(NAME ${test_name} COMMAND ${target} ${test_name})
    set_tests_properties(${test_name} PROPERTIES TIMEOUT 120)
  endforeach()
endfunction()

add_executable(word_test word_test.cpp)
target_link_libraries(word_test PRIVATE game)
target_compile_definitions(word_test PRIVATE
  DEFAULT_DICTIONARY_PATH="${PROJECT_SOURCE_DIR}/data/words.txt")
register_tests(word_test
  word_counts_bulls_and_cows
  word_counts_repeated_letters_once
  word_normalizes_letters
  word_rejects_invalid_input
  name_validates_characters
  utf8_decodes_strictly
  dictionary_rejects_invalid_files)

add_executable(lobby_test lobby_test.cpp)
target_link_libraries(lobby_test PRIVATE game)
register_tests(lobby_test
  lobby_validates_login
  lobby_validates_game_creation
  lobby_starts_when_game_is_full
  lobby_alternates_turns_until_victory
  lobby_continues_after_current_player_leaves
  lobby_keeps_turn_when_another_player_leaves
  lobby_removes_abandoned_game
  lobby_reopens_place_in_waiting_game
  lobby_refuses_unknown_request)

add_executable(command_test command_test.cpp)
target_link_libraries(command_test PRIVATE client)
register_tests(command_test
  command_parses_requests
  command_rejects_malformed_input)

add_executable(ring_buffer_test ring_buffer_test.cpp)
target_link_libraries(ring_buffer_test PRIVATE ipc)
register_tests(ring_buffer_test
  ring_buffer_respects_capacity
  ring_buffer_transfers_between_threads)

add_executable(end_to_end_test child_process.cpp end_to_end_test.cpp)
target_include_directories(end_to_end_test PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_definitions(end_to_end_test PRIVATE
  CLIENT_PATH="$<TARGET_FILE:bulls_cows_client>"
  SERVER_PATH="$<TARGET_FILE:bulls_cows_server>")
add_dependencies(end_to_end_test bulls_cows_client bulls_cows_server)
register_tests(end_to_end_test
  client_reports_missing_server
  server_rejects_second_instance
  server_preserves_foreign_file
  players_complete_game
  game_continues_after_player_is_killed
  client_repeats_login_prompt
  server_recovers_after_crash
  server_cleans_up_on_termination
  server_evicts_stalled_client
  server_limits_connections)

add_executable(channel_benchmark channel_benchmark.cpp)
target_link_libraries(channel_benchmark PRIVATE ipc)
