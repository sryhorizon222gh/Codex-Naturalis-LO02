#pragma once

#include "expansions/expansion.hpp"
#include <cstdint>
#include <iosfwd>

namespace codex {

namespace achievements { class ProfileStore; }

namespace session { class MatchStore; }

struct ConsoleConfig {
    RuleConfig rules{};
    expansions::ExpansionId expansion = expansions::ExpansionId::Standard;
};

int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed,
               achievements::ProfileStore& profileStore, session::MatchStore& matchStore,
               ConsoleConfig config = {});
int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed,
               achievements::ProfileStore& store, RuleConfig rules = {});
int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed, RuleConfig rules = {});

}  // namespace codex
