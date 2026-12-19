cmake_minimum_required(VERSION 3.20)
project(CodexNaturalis VERSION 3.0.1 LANGUAGES CXX)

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

add_library(codex_console STATIC src/console/display.cpp src/console/console.cpp)
target_link_libraries(codex_console PUBLIC codex_core)
enable_project_warnings(codex_console)

add_executable(codex_naturalis src/console/main.cpp)
target_link_libraries(codex_naturalis PRIVATE codex_console)
enable_project_warnings(codex_naturalis)

include(CTest)
if(BUILD_TESTING)
    file(GLOB test_sources CONFIGURE_DEPENDS tests/*.cpp)
    add_executable(codex_tests ${test_sources})
    target_link_libraries(codex_tests PRIVATE codex_console)
    enable_project_warnings(codex_tests)
    foreach(group cards board objectives market game_flow tybor_ai console)
        add_test(NAME ${group} COMMAND codex_tests ${group})
    endforeach()
endif()
