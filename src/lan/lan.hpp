#pragma once

#include "core/rules.hpp"
#include <string>

namespace canopy {

namespace lan {
inline constexpr int defaultPort = 5555;
}

int runLanServer(int playerCount, int port, RuleConfig rules);
int runLanClient(const std::string& host, int port);

}  // namespace canopy
