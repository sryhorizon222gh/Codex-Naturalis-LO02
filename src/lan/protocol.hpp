#pragma once

#include "core/game.hpp"
#include "lan/tcp.hpp"

#include <nlohmann/json.hpp>

namespace canopy::lan {

using Json = nlohmann::json;

inline constexpr std::size_t maxRequestSize = 4096;
inline constexpr std::size_t maxResponseSize = 128 * 1024;

inline constexpr std::array<const char*, 6> sourceKeys{
    "FieldA", "FieldB", "FieldDeck", "SurveyA", "SurveyB", "SurveyDeck"
};

inline bool sendJson(const Socket& socket, const Json& value)
{
    return sendLine(socket, value.dump());
}

inline const char* sideKey(Side side)
{
    return side == Side::Front ? "front" : "back";
}

}  // namespace canopy::lan
