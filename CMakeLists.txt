cmake_minimum_required(VERSION 3.20)
project(CodexNaturalis VERSION 3.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(enable_project_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(codex_core STATIC
    src/core/board.cpp
    src/core/builder.cpp
    src/core/validator.cpp
    src/core/card.cpp
    src/core/factory.cpp
    src/core/game.cpp
    src/core/market.cpp
    src/core/objective.cpp
    src/core/player.cpp
    src/core/rival.cpp
    src/core/types.cpp
)
target_include_directories(codex_core PUBLIC src)
enable_project_warnings(codex_core)

add_library(codex_achievements STATIC
    src/achievements/profile.cpp
    src/achievements/achievement.cpp
    src/achievements/factory.cpp
    src/achievements/tracker.cpp
)
target_include_directories(codex_achievements PUBLIC src)
target_link_libraries(codex_achievements PUBLIC codex_core)
enable_project_warnings(codex_achievements)

add_library(codex_expansions STATIC src/expansions/expansion.cpp)
target_link_libraries(codex_expansions PUBLIC codex_core)
enable_project_warnings(codex_expansions)

add_library(codex_session STATIC src/session/session.cpp)
target_link_libraries(codex_session PUBLIC codex_expansions)
enable_project_warnings(codex_session)

add_library(codex_ai STATIC src/ai/player_view.cpp src/ai/move_analyzer.cpp src/ai/controller.cpp)
target_link_libraries(codex_ai PUBLIC codex_session)
enable_project_warnings(codex_ai)

add_library(codex_console STATIC src/console/match_store.cpp src/console/profile_store.cpp src/console/display.cpp
    src/console/console_view.cpp src/console/console_session.cpp src/console/console.cpp)
target_link_libraries(codex_console PUBLIC codex_achievements codex_session codex_ai)
enable_project_warnings(codex_console)

add_executable(codex_naturalis src/console/main.cpp)
target_link_libraries(codex_naturalis PRIVATE codex_console codex_ai)
enable_project_warnings(codex_naturalis)

include(CTest)
if(BUILD_TESTING)
    file(GLOB test_sources CONFIGURE_DEPENDS tests/*.cpp)
    add_executable(codex_tests ${test_sources})
    target_link_libraries(codex_tests PRIVATE codex_console codex_ai)
    enable_project_warnings(codex_tests)
    option(CODEX_EXTENDED_TESTS "Validate 1000 full matches" OFF)
    if(CODEX_EXTENDED_TESTS)
        target_compile_definitions(codex_tests PRIVATE CODEX_EXTENDED_TESTS)
    endif()
    foreach(group cards board objectives market game_flow tybor_ai console achievements expansions session saves builder_validator ai_controllers stress_fuzz)
        add_test(NAME ${group} COMMAND codex_tests ${group})
    endforeach()
endif()

add_executable(codex_bench EXCLUDE_FROM_ALL tools/benchmark.cpp)
target_link_libraries(codex_bench PRIVATE codex_ai)
enable_project_warnings(codex_bench)
