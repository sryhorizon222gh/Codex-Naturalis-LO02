#pragma once

#include <string>

namespace canopy {

namespace lan {
inline constexpr int defaultPort = 5555;
}

int runLanServer(int playerCount, int port);
int runLanClient(const std::string& host, int port);

}  // namespace canopy
