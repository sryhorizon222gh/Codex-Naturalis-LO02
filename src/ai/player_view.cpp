#include "ai/player_view.hpp"

#include <stdexcept>

namespace codex::ai {

PlayerView::PlayerView(const Game& game, std::size_t seat)
    : game_(&game), seat_(seat)
{
    if (seat >= game.playerCount()) throw std::out_of_range("Invalid player seat");
}

}  // namespace codex::ai
