#pragma once

#include "core/types.hpp"
#include <cstdint>
#include <iosfwd>

namespace codex {

namespace achievements { class ProfileStore; }

int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed,
               achievements::ProfileStore& store, RuleConfig rules = {});
int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed, RuleConfig rules = {});

}  // namespace codex
