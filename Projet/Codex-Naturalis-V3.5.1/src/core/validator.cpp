#include "core/validator.hpp"

#include <algorithm>
#include <set>

namespace codex {
namespace {

void validateBoard(const Game& game, std::size_t seat, ValidationReport& report)
{
    const auto& player = game.playerAt(seat);
    const auto& catalog = game.catalog();
    const auto& board = player.board();
    auto error = [&](const char* message) { report.errors.push_back(player.name() + ": " + message); };
    if (!player.starterSide()) {
        if (!board.empty() || !player.hand().empty()) error("Cards before starter selection");
        return;
    }
    const auto* origin = board.find({});
    if (!origin || origin->cardId != player.starterCard() || origin->side != *player.starterSide())
        error("Starter mismatch at origin");

    // Every non-starter must touch a strictly earlier card. Following those
    // edges must reach the origin, even if several tiles form an isolated island.
    std::map<Coord, std::size_t> order{{{}, 0}};
    for (const auto& event : game.events()) {
        const auto* placed = std::get_if<CardPlaced>(&event);
        if (!placed || placed->seat != seat) continue;
        const auto* tile = board.find(placed->where);
        if (!tile || tile->cardId != placed->card || tile->side != placed->side ||
            !order.emplace(placed->where, order.size()).second) error("Placement history mismatch");
    }
    ResourceBag visible;
    for (const auto& [pos, tile] : board.tiles()) {
        constexpr int limit = Board::kBoardLimit;
        if (tile.coord != pos || pos.x < -limit || pos.x > limit || pos.y < -limit || pos.y > limit) {
            error("Invalid tile coordinates");
            continue;
        }
        const auto here = order.find(pos);
        if (here == order.end()) {
            error("Disconnected tile outside placement history");
            continue;
        }
        const auto& face = catalog.at(tile.cardId).face(tile.side);
        for (auto symbol : face.centerSymbols) visible.add(symbol);
        bool connected = false;
        for (std::size_t i = 0; i < kCornerOffsets.size(); ++i) {
            const auto offset = kCornerOffsets[i];
            const auto* neighbor = board.find({pos.x + offset.x, pos.y + offset.y});
            if (neighbor) {
                const auto other = order.find(neighbor->coord);
                if (other == order.end()) continue;
                connected |= other->second < here->second;
                if (tile.covered.test(i) != (other->second > here->second)) error("Wrong overlap direction");
            }
            const auto& corner = face.corners[i];
            if (tile.covered.test(i)) {
                if (!neighbor || corner.isHidden()) error("Invalid covered corner");
            } else if (!corner.isHidden() && corner.symbol) visible.add(*corner.symbol);
        }
        if (pos != Coord{} && !connected) error("Disconnected tile");
    }
    const auto counts = board.visibleCounts(catalog);
    if (counts != visible) error("Visible symbols mismatch");
    for (const auto& entry : counts)
        if (entry.second < 0) error("Negative symbol count");
}

void validateEvents(const Game& game, ValidationReport& report)
{
    const auto& events = game.events();
    const auto* start = events.empty() ? nullptr : std::get_if<GameStarted>(&events.front());
    if (!start || start->first != game.firstPlayer()) {
        report.errors.emplace_back("Missing or inconsistent game start");
        return;
    }
    const auto n = game.playerCount();
    std::vector<long long> points(n + (game.rival() ? 1U : 0U));
    std::size_t turns = 0, starters = 0, choices = 0;
    std::optional<EndReason> reason;
    bool revealed = false, awaitingDraw = false;
    for (const auto& event : events) {
        if (std::holds_alternative<GameStarted>(event) && &event != &events.front()) {
            report.errors.emplace_back("Duplicate game start");
        } else if (const auto* starter = std::get_if<StarterPlaced>(&event)) {
            const auto& player = game.playerAt(starters);
            if (starter->seat != starters || starter->card != player.starterCard() || starter->side != player.starterSide())
                report.errors.emplace_back("Starter event mismatch");
            ++starters;
        } else if (const auto* reveal = std::get_if<ObjectivesRevealed>(&event)) {
            if (revealed || starters != n || reveal->objectives != game.publicObjectives())
                report.errors.emplace_back("Objective reveal mismatch");
            revealed = true;
        } else if (const auto* choice = std::get_if<SecretObjectiveChosen>(&event)) {
            if (!revealed || choice->seat != choices) report.errors.emplace_back("Objective choice mismatch");
            ++choices;
        } else if (const auto* turn = std::get_if<TurnChanged>(&event)) {
            if (choices != n || turn->seat != (game.firstPlayer() + turns) % points.size() ||
                turn->round != static_cast<int>(turns / points.size() + 1))
                report.errors.emplace_back("Turn event mismatch");
            ++turns;
            awaitingDraw = false;
        } else if (const auto* earned = std::get_if<PointsEarned>(&event)) {
            points.at(earned->seat) += earned->points;
        } else if (std::holds_alternative<CardPlaced>(event) || std::holds_alternative<PlayerRested>(event)) {
            awaitingDraw = true;
        } else if (const auto* trigger = std::get_if<EndTriggered>(&event)) {
            if (reason) report.errors.emplace_back("Duplicate end trigger");
            reason = trigger->reason;
        } else if (const auto* finish = std::get_if<GameFinished>(&event)) {
            if (&event != &events.back() || !game.result() || finish->winners != game.result()->winners ||
                finish->reason != game.endReason()) report.errors.emplace_back("Final event mismatch");
        }
    }
    const bool setup = game.phase() == Phase::SetupStarter;
    const bool choosing = game.phase() == Phase::SetupObjective;
    const bool finished = game.phase() == Phase::Finished;
    if (starters != (setup ? game.actor() : n) || revealed == setup ||
        choices != (setup ? 0U : choosing ? game.actor() : n) || (turns == 0) != (setup || choosing))
        report.errors.emplace_back("Setup event count mismatch");
    // finish() advances the actor but does not open another turn.
    const auto expectedActor = finished ? game.firstPlayer() : (game.firstPlayer() + turns + points.size() - 1) % points.size();
    if (turns && (game.round() != static_cast<int>((turns - 1) / points.size() + 1) ||
        game.actor() != expectedActor ||
        (!finished && awaitingDraw != (game.phase() == Phase::Draw))))
        report.errors.emplace_back("Current turn mismatch");
    if (reason != game.endReason() || finished != std::holds_alternative<GameFinished>(events.back()))
        report.errors.emplace_back("End event mismatch");
    for (std::size_t i = 0; i < n; ++i)
        if (points[i] != game.playerAt(i).immediateScore()) report.errors.emplace_back("Unearned player score");
    if (game.rival() && points.back() != game.rival()->score()) report.errors.emplace_back("Rival score mismatch");
}

}  // namespace

void GameStateValidator::inspectState(const Game& game, ValidationReport& report)
{
    auto error = [&](const char* message) { report.errors.emplace_back(message); };
    const auto n = game.playerCount();
    const auto& catalog = game.catalog();
    const auto* rival = game.rival();
    if (!n || n > 4 || game.firstPlayer() >= n || game.round() < 1) {
        error("Invalid seats or round");
        return;
    }
    if ((rival != nullptr) != (n == 1)) error("Rival count mismatch");
    if (game.phase() == Phase::Rival) {
        if (!rival || game.actor() != n) error("Invalid rival actor");
    } else if (game.phase() != Phase::Finished && game.actor() >= n) error("Invalid player actor");

    const bool startersPending = game.phase() == Phase::SetupStarter;
    const bool choosing = game.phase() == Phase::SetupObjective;
    const bool finished = game.phase() == Phase::Finished;
    if (finished != game.result().has_value() ||
        (finished || game.stage() != RoundStage::Regular) != game.endReason().has_value())
        error("Inconsistent end phase");
    if ((startersPending || choosing) && (game.round() != 1 || game.stage() != RoundStage::Regular))
        error("Invalid setup round");
    if (game.phase() == Phase::Draw && (!game.drawAllowed() || !game.market().canDrawAny() ||
        game.activePlayer().hand().size() >= RuleConfig::kHandSize)) error("Invalid draw phase");

    validateEvents(game, report);
    std::set<CardId> seen, starters;
    std::set<ObjectiveId> objectives;
    auto recordCard = [&](CardId id) {
        if (!game.initialPlayable_.count(id) || !catalog.findPlayable(id)) error("Invalid playable card");
        if (!seen.insert(id).second) error("Duplicate playable card");
    };
    auto recordObjective = [&](ObjectiveId id) {
        game.objectives().at(id);
        if (!objectives.insert(id).second) error("Duplicate objective");
    };
    if (game.publicObjectives().size() != (startersPending ? 0U : RuleConfig::kPublicObjectives))
        error("Wrong public objective count");
    for (auto id : game.publicObjectives()) recordObjective(id);
    for (std::size_t i = 0; i < n; ++i) {
        const auto& p = game.playerAt(i);
        if (catalog.at(p.starterCard()).category() != CardCategory::Starter ||
            !starters.insert(p.starterCard()).second) error("Invalid or duplicate starter");
        if (startersPending && (!p.hand().empty() || p.board().size() != (i < game.actor() ? 1U : 0U)))
            error("Premature opening deal");
        if (p.hand().size() > RuleConfig::kHandSize) error("Oversized hand");
        if (p.immediateScore() < 0) error("Negative immediate score");
        if (p.starterSide().has_value() != (!startersPending || i < game.actor()) ||
            p.secretObjective().has_value() != (!startersPending && (!choosing || i < game.actor())))
            error("Selection inconsistent with setup phase");
        const auto& offers = p.offeredObjectives();
        if (offers.size() != (startersPending ? 0U : RuleConfig::kOfferedObjectives) ||
            (choosing && p.hand().size() != RuleConfig::kHandSize)) error("Invalid opening deal");
        for (auto id : offers) recordObjective(id);
        if (p.secretObjective() && std::find(offers.begin(), offers.end(), *p.secretObjective()) == offers.end())
            error("Secret objective was not offered");
        for (auto id : p.hand()) recordCard(id);
        for (const auto& tile : p.board())
            if (tile.coord != Coord{}) recordCard(tile.cardId);
        validateBoard(game, i, report);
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
    for (const auto& row : game.market_.rows_)
        for (auto id : row.deck) recordCard(id);
    // A custom rival may remove cards privately during prepare/takeTurn.
    if ((!rival || tybor) && seen != game.initialPlayable_) error("Playable card conservation failed");

    if (game.phase() != Phase::Finished) return;
    if (!game.endReason() || !game.result()) {
        error("Missing final reason or result");
        return;
    }
    const auto& result = *game.result();
    if (result.rows.size() != n + (rival ? 1U : 0U) || !n) {
        error("Invalid result size");
        return;
    }
    std::vector<std::pair<int, int>> ranks;
    for (std::size_t i = 0; i < n; ++i) {
        const auto& p = game.playerAt(i);
        const auto& row = result.rows[i];
        if (!p.secretObjective() || row.objectives.size() != game.publicObjectives().size() + 1) {
            error("Invalid final objectives");
            return;
        }
        int points = 0;
        for (std::size_t j = 0; j < row.objectives.size(); ++j) {
            const bool common = j < game.publicObjectives().size();
            const auto id = common ? game.publicObjectives()[j] : *p.secretObjective();
            const auto& objective = game.objectives().at(id);
            const auto matches = objective.countMatches(p.board(), catalog);
            const auto value = matches * objective.pointsPerMatch();
            const auto& entry = row.objectives[j];
            if (entry.id != id || entry.isPublic != common || entry.matches != matches || entry.points != value)
                error("Final objective mismatch");
            points += value;
        }
        if (row.isRival || row.name != p.name() || row.color != p.color() || row.immediateScore != p.immediateScore())
            error("Final player mismatch");
        ranks.emplace_back(p.immediateScore() + points, points);
    }
    std::vector<std::size_t> winners;
    bool tieBreak = false;
    if (rival) {
        const auto& row = result.rows.back();
        if (!row.isRival || row.immediateScore != rival->score() || !row.objectives.empty())
            error("Final rival mismatch");
        const int human = ranks.front().first;
        tieBreak = human == rival->score();
        const bool wins = tieBreak ? (tybor || rival->winsTie(human, rival->score())) : rival->score() > human;
        winners.push_back(wins ? 1U : 0U);
    } else {
        const auto best = *std::max_element(ranks.begin(), ranks.end());
        for (std::size_t i = 0; i < n; ++i) {
            if (ranks[i] == best) winners.push_back(i);
            else if (ranks[i].first == best.first) tieBreak = true;
        }
    }
    if (result.winners != winners || result.sharedVictory != (winners.size() > 1) ||
        result.decidedByTieBreaker != tieBreak) error("Invalid winner set");
}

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
