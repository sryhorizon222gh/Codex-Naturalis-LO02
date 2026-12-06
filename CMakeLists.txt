cmake_minimum_required(VERSION 3.20)
project(CanopyTransects VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(enable_project_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(canopy_rules src/core/cards.cpp src/core/board.cpp src/core/scoring.cpp
                         src/core/market.cpp src/core/game.cpp)
target_include_directories(canopy_rules PUBLIC src)
enable_project_warnings(canopy_rules)

add_library(canopy_console src/console/console.cpp)
target_link_libraries(canopy_console PUBLIC canopy_rules)
enable_project_warnings(canopy_console)

add_executable(canopy_transects src/console/main.cpp)
target_link_libraries(canopy_transects PRIVATE canopy_console)
enable_project_warnings(canopy_transects)

include(CTest)
if(BUILD_TESTING)
    add_executable(canopy_tests tests/rules.cpp tests/flow.cpp tests/console.cpp tests/main.cpp)
    target_link_libraries(canopy_tests PRIVATE canopy_console)
    enable_project_warnings(canopy_tests)
    foreach(group board scoring market multiplayer solo console)
        add_test(NAME ${group} COMMAND canopy_tests ${group})
    endforeach()
endif()
