#pragma once

#include "core/types.hpp"
#include <cstdint>
#include <iosfwd>

namespace codex {

int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed, RuleConfig rules = {});

}  // namespace codex
