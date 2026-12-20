#pragma once

#include "achievements/tracker.hpp"
#include "core/game.hpp"

#include <cctype>
#include <charconv>
#include <iosfwd>

namespace codex::console_detail {

inline constexpr const char* kHowTo = R"(HOW TO PLAY
Choose a starter side, then pick one of two secret goals.
Each turn, play one card and draw one if prompted.

WINNING
Reach the target (default 20 immediate points) or empty both draw piles
to trigger the end. Finish this round, then play one more full round.
Add points from two public goals and one secret goal to your immediate
points. Highest total wins. Multiplayer ties go to the most goal points,
then to a shared win if still tied.

PLACEMENT
Cover at least one corner diagonally. Every old corner you touch must
be open. You can cover a dot (.) or a symbol, never an x.
Covered symbols stop counting. Center symbols stay.
Resource and gold backs need no resources. They give one permanent
kingdom symbol and four open corners for future moves.

GOLD
Check needs before placing. This does not spend resources.
Score once after placing. 2C gives 2 points per corner covered.
1Q, 1K or 1M gives 1 point per matching symbol visible then.

SOLO
Tybor takes up to one card from A (1/4), then B (2/5).
If he meets the gold requirements, he scores only the printed points.
Otherwise he keeps a 5-point gold or a public-goal match as a resource.
Failing that, he takes the resource card, or gold if alone in the column.
He has no board, earns no goal points and wins ties.

EXAMPLE (with card #8 in hand and a legal front placement)
l 8 f    Preview front positions
p #1     Play at the first listed position
3        Draw from the resource deck if available
progress Check goal progress on your next turn
)";

inline constexpr const char* kHelp =
    "howto          Learn the rules and see an example turn\n"
    "1 vs Tybor (easy/standard/hard) or 2-4 local players. Choose a name and pawn color.\n"
    "Choose Starter front (f) or back (b), then secret objective 1 or 2.\n"
    "l ID f|b       List legal spots, points and net symbol changes for a hand card by ID\n"
    "p #N or p N    Place at spot N from the last list\n"
    "p ID f|b X Y   Place directly (x right, y down)\n"
    "rest           End turn if no placement is legal\n"
    "hint           Suggest starter, objective, placement or draw\n"
    "Draw 1-6       Select a market source when prompted\n"
    "boards | hand | goals | show or redraw | style color|unicode|ascii | help or ? | menu | q or quit\n"
    "undo | redo    Always enabled vs Tybor. All 2-4 local players must agree before play.\n"
    "save [name] | load [name] | saves | delete <name> | replay [name] | rules (main menu)\n"
    "progress       Show live objective progress\n"
    "2-4p setup: ai random|greedy|heuristic [name]\n"
    "ach or achievements - Show achievements\n";

void showSetup(std::ostream& out, const Game& game);
struct Preview {
    CardId id = 0;
    CardSide side = CardSide::Front;
    std::vector<Coord> spots;
};

inline std::string lower(std::string text)
{
    for (auto& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

inline std::optional<int> numberFrom(std::string_view text, int low, int high)
{
    int value = 0;
    const auto end = text.data() + text.size();
    const auto [tail, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || tail != end || value < low || value > high) return {};
    return value;
}

inline std::optional<CardSide> sideFrom(const std::string& text)
{
    if (text == "f") return CardSide::Front;
    if (text == "b") return CardSide::Back;
    return {};
}

inline std::optional<RivalDifficulty> difficulty(const std::string& text)
{
    if (text == "easy") return RivalDifficulty::Easy;
    if (text == "standard") return RivalDifficulty::Standard;
    if (text == "hard") return RivalDifficulty::Hard;
    return {};
}

inline std::string label(const Player& player)
{
    return player.name() + " (" + toString(player.color()) + ")";
}

void showBoard(std::ostream& out, const Game& game, std::size_t seat,
               const std::vector<Coord>& spots = {});
void showSymbols(std::ostream& out, const ResourceBag& bag);
void showScores(std::ostream& out, const Game& game, bool boards);
void showObjective(std::ostream& out, const Objective& objective);
void showPublic(std::ostream& out, const Game& game);
void showBoth(std::ostream& out, const Card& card);
void showHand(std::ostream& out, const Game& game);
void showMarket(std::ostream& out, const Game& game);
void showTurn(std::ostream& out, const Game& game, bool includeMarket = true);
void showGoalsProgress(std::ostream& out, const Game& game);
void showHint(std::ostream& out, const Game& game);
bool showInfo(std::ostream& out, const Game& game, const std::string& line, bool includeMarket);
void showResult(std::ostream& out, const Game& game);
void rivalTurn(std::ostream& out, const Game& game, std::size_t i);
Preview listSpots(std::ostream& out, const Game& game, CardId id, CardSide side);
const char* separator();
inline const char* phaseName(Phase phase)
{
    switch (phase) {
    case Phase::SetupStarter: return "Setup starter";
    case Phase::SetupObjective: return "Setup objective";
    case Phase::Place: return "Place";
    case Phase::Draw: return "Draw";
    case Phase::Rival: return "Rival";
    case Phase::Finished: return "Finished";
    }
    return "Unknown";
}

void showRules(std::ostream& out, const RuleConfig& rules, const char* expansion);
void showAchievements(std::ostream& out, const achievements::AchievementTracker& tracker);

}  // namespace codex::console_detail
