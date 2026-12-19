#include "core/validator.hpp"

#include <set>

namespace codex {
namespace {

void validateBoard(const Player& player, const CardCatalog& catalog, ValidationReport& report)
{
    const auto& board = player.board();
    auto error = [&](const char* message) { report.errors.push_back(player.name() + ": " + message); };
    if (!player.starterSide()) {
        if (!board.empty() || !player.hand().empty()) error("Cards before starter selection");
        return;
    }
    const auto* origin = board.find({});
    if (!origin || origin->cardId != player.starterCard() || origin->side != *player.starterSide())
        error("Starter mismatch at origin");

    ResourceBag visible;
    for (const auto& [pos, tile] : board.tiles()) {
        constexpr int limit = Board::kBoardLimit;
        if (tile.coord != pos || pos.x < -limit || pos.x > limit || pos.y < -limit || pos.y > limit) {
            error("Invalid tile coordinates");
            continue;
        }
        const auto& face = catalog.at(tile.cardId).face(tile.side);
        for (auto symbol : face.centerSymbols) visible.add(symbol);
        bool connected = false;
        for (std::size_t i = 0; i < kCornerOffsets.size(); ++i) {
            const auto offset = kCornerOffsets[i];
            const auto* neighbor = board.find({pos.x + offset.x, pos.y + offset.y});
            connected |= neighbor != nullptr;
            const auto& corner = face.corners[i];
            if (tile.covered.test(i)) {
                if (!neighbor || corner.isHidden()) error("Invalid covered corner");
            } else if (!corner.isHidden() && corner.symbol) visible.add(*corner.symbol);
        }
        if (pos != Coord{} && !connected) error("Isolated tile");
    }
    const auto counts = board.visibleCounts(catalog);
    if (counts != visible) error("Visible symbols mismatch");
    for (const auto& entry : counts)
        if (entry.second < 0) error("Negative symbol count");
}

void inspectState(const Game& game, ValidationReport& report)
{
    auto error = [&](const char* message) { report.errors.emplace_back(message); };
    const auto n = game.playerCount();
    const auto& catalog = game.catalog();
    const auto* rival = game.rival();
    if (!n || n > 4 || game.firstPlayer() >= n || game.round() < 1) error("Invalid seats or round");
    if ((rival != nullptr) != (n == 1)) error("Rival count mismatch");
    if (game.phase() == Phase::Rival) {
        if (!rival || game.actor() != n) error("Invalid rival actor");
    } else if (game.phase() != Phase::Finished && game.actor() >= n) error("Invalid player actor");

    std::set<CardId> seen, starters;
    std::set<ObjectiveId> objectives;
    auto recordCard = [&](CardId id) {
        if (!catalog.findPlayable(id)) error("Invalid playable card");
        if (!seen.insert(id).second) error("Duplicate playable card");
    };
    auto recordObjective = [&](ObjectiveId id) {
        game.objectives().at(id);
        if (!objectives.insert(id).second) error("Duplicate objective");
    };
    if (game.phase() != Phase::SetupStarter && game.publicObjectives().size() != RuleConfig::kPublicObjectives)
        error("Wrong public objective count");
    for (auto id : game.publicObjectives()) recordObjective(id);
    for (std::size_t i = 0; i < n; ++i) {
        const auto& p = game.playerAt(i);
        if (catalog.at(p.starterCard()).category() != CardCategory::Starter ||
            !starters.insert(p.starterCard()).second) error("Invalid or duplicate starter");
        if (p.hand().size() > RuleConfig::kHandSize) error("Oversized hand");
        if (p.immediateScore() < 0) error("Negative immediate score");
        if (p.secretObjective()) recordObjective(*p.secretObjective());
        for (auto id : p.hand()) recordCard(id);
        for (const auto& tile : p.board())
            if (tile.coord != Coord{}) recordCard(tile.cardId);
        validateBoard(p, catalog, report);
    }
    for (auto source : kAllDrawSources)
        if (auto id = game.market().visible(source)) recordCard(*id);
    if (rival)
        for (auto id : rival->draftedCards()) recordCard(id);
    const auto* tybor = dynamic_cast<const TyborAI*>(rival);
    if (tybor) {
        for (const auto& event : game.events())
            if (auto move = std::get_if<RivalMoved>(&event); move && move->move.decision == RivalDecision::Score)
                recordCard(move->move.cardId);
    }
    auto accounted = seen.size();
    std::size_t total = 0;
    for (auto kind : {CardCategory::Gold, CardCategory::Resource}) {
        accounted += game.market().deckSize(kind);
        total += catalog.ids(kind).size();
    }
    if (accounted > total || ((!rival || tybor) && accounted != total)) error("Playable card conservation failed");

    if (game.phase() != Phase::Finished) return;
    if (!game.endReason() || !game.result()) {
        error("Missing final reason or result");
        return;
    }
    const auto& result = *game.result();
    if (result.rows.size() != game.scores().size() || result.winners.empty()) error("Invalid results or winners");
    for (auto index : result.winners)
        if (index >= result.rows.size()) error("Invalid winner index");
    for (std::size_t i = 0; i < n && i < result.rows.size(); ++i) {
        const auto& p = game.playerAt(i);
        if (!p.secretObjective()) {
            error("Missing final secret objective");
            continue;
        }
        auto score = [&](ObjectiveId id) { return game.objectives().at(id).score(p.board(), catalog); };
        int points = score(*p.secretObjective());
        for (auto id : game.publicObjectives()) points += score(id);
        if (result.rows[i].immediateScore != p.immediateScore() || result.rows[i].objectivePoints() != points)
            error("Final score mismatch");
    }
}

}  // namespace

ValidationReport GameStateValidator::validate(const Game& game)
{
    ValidationReport report;
    try {
        inspectState(game, report);
    } catch (const std::exception& e) {
        report.errors.push_back(std::string("Invalid game data: ") + e.what());
    } catch (...) {
        report.errors.emplace_back("Unexpected error checking game state");
    }
    return report;
}

}  // namespace codex
