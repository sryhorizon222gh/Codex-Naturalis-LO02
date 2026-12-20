#pragma once

#include "core/game.hpp"

namespace codex {

struct ValidationReport {
    std::vector<std::string> errors;
    explicit operator bool() const { return errors.empty(); }
};

class GameStateValidator {
public:
    static ValidationReport validate(const Game& game);

private:
    static void inspectState(const Game&, ValidationReport&);
};

}  // namespace codex
