#pragma once

#include "core/rules.hpp"
#include <cstdint>
#include <iosfwd>

namespace canopy {

int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed, RuleConfig rules = {});

}  // namespace canopy
