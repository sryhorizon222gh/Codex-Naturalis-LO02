#pragma once

#include <stdexcept>

#define CHECK(condition) do { \
    if (!(condition)) { \
        throw std::runtime_error(__FILE__ ":" CANOPY_LINE(__LINE__) ": " #condition); \
    } \
} while (false)

#define CANOPY_LINE_VALUE(line) #line
#define CANOPY_LINE(line) CANOPY_LINE_VALUE(line)

void boardTests();
void scoringTests();
void marketTests();
void multiplayerTests();
void soloTests();
void revisionTests();
void tyborTests();
void consoleTests();
