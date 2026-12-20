#include "console/console_view.hpp"
#include "ai/move_analyzer.hpp"
#include "console/display.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace codex::console_detail {

void showBoard(std::ostream& out, const Game& game, std::size_t seat,
               const std::vector<Coord>& spots)
{
    std::vector<display::PlacedTile> tiles;
    for (const auto& event : game.events()) {
        if (auto p = std::get_if<StarterPlaced>(&event); p && p->seat == seat)
            tiles.push_back({{}, p->card, p->side});
        if (auto p = std::get_if<CardPlaced>(&event); p && p->seat == seat)
            tiles.push_back({p->where, p->card, p->side});
    }
    out << "Board (x right, y down)\n";
    display::showBoard2D(out, game.catalog(), tiles, spots);
    display::showLegend(out);
}

void showSymbols(std::ostream& out, const ResourceBag& bag)
{
    if (bag.empty()) out << " none";
    for (auto [symbol, count] : bag) out << " | " << toString(symbol) << ' ' << count;
    out << '\n';
}

void showScores(std::ostream& out, const Game& game, bool boards)
{
    out << "Scores\n";
    std::size_t seat = 0;
    for (const auto& row : game.scores()) {
        out << "  " << row.name;
        if (row.color) out << " (" << toString(*row.color) << ')';
        if (game.phase() != Phase::SetupStarter && game.phase() != Phase::SetupObjective &&
            seat == game.firstPlayer()) out << " [FIRST]";
        out << " | " << row.immediateScore << " pts";
        if (row.isRival) {
            const auto& rival = *game.rival();
            out << " | " << rival.difficultyLabel() << " | drafted " << rival.draftedCards().size()
                << " | resources";
            showSymbols(out, rival.resources());
        } else {
            out << '\n';
            if (boards) {
                out << "Visible symbols";
                showSymbols(out, game.playerAt(seat).board().visibleCounts(game.catalog()));
                showBoard(out, game, seat);
            }
        }
        ++seat;
    }
}

void showObjective(std::ostream& out, const Objective& objective)
{
    if (dynamic_cast<const SymbolCountObjective*>(&objective)) {
        out << '#' << objective.id() << " Earn " << objective.pointsPerMatch()
            << " points for every group of " << objective.name() << " symbols you can see.\n";
        return;
    }
    if (dynamic_cast<const ObjectSetObjective*>(&objective)) {
        out << '#' << objective.id() << ' ' << objective.name() << " | Earn " << objective.pointsPerMatch()
            << " points for every set you can see (" << objective.description() << ").\n";
        return;
    }
    out << '#' << objective.id() << ' ' << objective.name() << " | " << objective.pointsPerMatch()
        << " pts/match | " << objective.description() << '\n';
    if (!objective.pattern().empty()) {
        display::showPattern(out, objective.pattern());
        out << "    Both sides count by color. Use each card once per goal.\n";
    }
}

void showPublic(std::ostream& out, const Game& game)
{
    out << "Public Objectives\n";
    for (auto id : game.publicObjectives()) showObjective(out, game.objectives().at(id));
}

void showBoth(std::ostream& out, const Card& card)
{
    display::showCard(out, card);
    out << "\n    ";
    display::showCardFace(out, card, CardSide::Back);
    out << '\n';
}

void showHand(std::ostream& out, const Game& game)
{
    out << "Hand\n";
    for (auto id : game.activePlayer().hand()) showBoth(out, game.catalog().at(id));
}

void showMarket(std::ostream& out, const Game& game)
{
    out << "Market\n";
    const auto& market = game.market();
    int index = 0;
    for (auto source : kAllDrawSources) {
        out << ++index << "  " << toString(source) << " | ";
        if (source == DrawSource::ResourceDeck || source == DrawSource::GoldDeck) {
            const auto kind = source == DrawSource::ResourceDeck ? CardCategory::Resource : CardCategory::Gold;
            out << market.deckSize(kind) << " left";
            if (auto k = market.topKingdom(game.catalog(), kind)) out << " | back: " << toString(*k);
        } else if (auto id = market.visible(source)) {
            display::showCard(out, game.catalog().at(*id));
        } else {
            out << "empty";
        }
        out << '\n';
    }
}

void showTurn(std::ostream& out, const Game& game, bool includeMarket)
{
    const auto& player = game.activePlayer();
    out << "\nRound " << game.round() << " | ";
    switch (game.stage()) {
    case RoundStage::Regular:
        if (game.phase() == Phase::Draw && player.immediateScore() >= game.rules().triggerScore)
            out << "Target met | Finish drawing, then complete this round and one final round.";
        else out << "Regular";
        break;
    case RoundStage::Closing: out << "Closing | Finish this round, then play one final round."; break;
    case RoundStage::Final: out << "Final round!"; break;
    }
    out << " | " << label(player) << (game.actor() == game.firstPlayer() ? " [FIRST]" : "") << '\n';
    showScores(out, game, false);
    showPublic(out, game);
    out << "Secret Objective\n";
    showObjective(out, game.objectives().at(*player.secretObjective()));
    out << "Visible symbols";
    showSymbols(out, player.board().visibleCounts(game.catalog()));
    showBoard(out, game, game.actor());
    if (includeMarket) showMarket(out, game);
    showHand(out, game);
    if (game.canRest()) out << "No legal placement. Enter rest to end your turn.\n";
}

void showSetup(std::ostream& out, const Game& game)
{
    const auto& player = game.activePlayer();
    if (game.phase() == Phase::SetupStarter) {
        showMarket(out, game);
        const auto& card = game.catalog().at(player.starterCard());
        display::showCard(out, card);
        out << " (center symbols)\n    ";
        display::showCardFace(out, card, CardSide::Back);
        out << " (4 kingdom corners)\n";
    } else {
        out << "Starter | ";
        display::showCardFace(out, game.catalog().at(player.starterCard()), *player.starterSide());
        out << '\n';
        showMarket(out, game);
        showPublic(out, game);
        out << "Opening ";
        showHand(out, game);
        out << "Secret Objectives\n";
        int index = 0;
        for (auto id : player.offeredObjectives()) {
            out << ++index << "  ";
            showObjective(out, game.objectives().at(id));
        }
    }
}

void showGoalsProgress(std::ostream& out, const Game& game)
{
    const auto& player = game.activePlayer();
    const auto& board = player.board();
    int total = 0;
    auto progress = [&](ObjectiveId id) {
        const auto& objective = game.objectives().at(id);
        showObjective(out, objective);
        const int matches = objective.countMatches(board, game.catalog());
        const int points = matches * objective.pointsPerMatch();
        total += points;
        out << "    Progress: " << matches
            << " match(es) | +" << points << " pts\n";
    };
    out << "Public Objectives\n";
    for (auto id : game.publicObjectives()) progress(id);
    out << "Secret Objective\n";
    progress(*player.secretObjective());
    const int immediate = player.immediateScore();
    out << "Projected total: " << immediate + total << " pts (immediate " << immediate
        << " + objectives " << total << ")\n";
}

void showHint(std::ostream& out, const Game& game)
{
    ai::PlayerView view(game, game.actor());
    std::ostringstream hints;
    hints << std::fixed << std::setprecision(1);
    if (game.phase() == Phase::SetupStarter) {
        const auto side = ai::MoveAnalyzer::recommendStarterSide(view);
        const auto& face = game.catalog().at(view.selfStarterCard()).face(side);
        hints << "Starter Hint: " << (side == CardSide::Front ? "Front (f)" : "Back (b)")
              << " | permanent symbols " << face.centerSymbols.size() << " | open corners "
              << std::count_if(face.corners.begin(), face.corners.end(),
                               [](const auto& c) { return !c.isHidden(); }) << '\n';
    } else if (game.phase() == Phase::SetupObjective) {
        const auto index = ai::MoveAnalyzer::recommendSecretObjective(view);
        hints << "Objective Hint: " << index + 1 << " | ";
        showObjective(hints, view.objectives().at(view.selfOfferedObjectives().at(index)));
    } else if (game.phase() == Phase::Place) {
        if (view.canRest()) {
            out << "Hint: no legal placement available. Enter rest.\n";
            return;
        }
        const auto moves = ai::MoveAnalyzer::topPlacements(view, 3);
        const auto n = std::min<std::size_t>(3, moves.size());
        hints << "Placement Hints (top " << n << ")\n";
        for (std::size_t i = 0; i < n; ++i) {
            const auto& m = moves[i];
            hints << "  [" << i + 1 << "] p " << m.card << (m.side == CardSide::Front ? " f " : " b ")
                  << m.where.x << ' ' << m.where.y << " | +" << m.immediatePoints << " pts, obj "
                  << std::showpos << m.objectiveDelta << ", res " << m.resourceDelta
                  << std::noshowpos << (game.stage() == RoundStage::Final ? ", final gain " : ", rating ") << m.score << '\n';
        }
    } else if (game.phase() == Phase::Draw) {
        const auto moves = ai::MoveAnalyzer::analyzeDraws(view);
        const auto n = std::min<std::size_t>(3, moves.size());
        hints << "Draw Hints (top " << n << ")\n";
        for (std::size_t i = 0; i < n; ++i) {
            const auto& m = moves[i];
            const auto pos = std::find(kAllDrawSources.begin(), kAllDrawSources.end(), m.source);
            hints << "  [" << i + 1 << "] " << (pos - kAllDrawSources.begin() + 1)
                  << ' ' << toString(m.source);
            if (m.tybor) {
                hints << " | Tybor final " << m.tybor->low;
                if (m.tybor->high != m.tybor->low) hints << " to " << m.tybor->high;
                if (m.tybor->guaranteedWin) hints << " | guaranteed win";
            } else if (game.stage() == RoundStage::Final) hints << " | no further placement";
            else hints << " | rating " << m.score;
            hints << '\n';
        }
    }
    if (game.stage() != RoundStage::Final) {
        if (game.phase() == Phase::Place)
            hints << "Rating ranks suggestions. Only +N pts are earned immediately.\n";
        else if (game.phase() == Phase::Draw)
            hints << "Rating ranks suggestions. Drawing does not score immediate points.\n";
    }
    out << hints.str();
}

bool showInfo(std::ostream& out, const Game& game, const std::string& line, bool includeMarket)
{
    if (line == "boards") showScores(out, game, true);
    else if (line == "show" || line == "redraw") showTurn(out, game, includeMarket);
    else if (line == "hand") showHand(out, game);
    else if (line == "goals" || line == "progress") showGoalsProgress(out, game);
    else if (line == "hint") showHint(out, game);
    else return false;
    return true;
}

void showResult(std::ostream& out, const Game& game)
{
    out << "\nFinal scores | ";
    switch (*game.endReason()) {
    case EndReason::ScoreTarget: out << "Score target reached\n"; break;
    case EndReason::EmptyDecks: out << "Both decks empty\n"; break;
    case EndReason::Stalemate: out << "Stalemate\n"; break;
    }
    const auto& result = *game.result();
    for (const auto& row : result.rows) {
        out << row.name;
        if (row.color) out << " (" << toString(*row.color) << ')';
        out << " | total " << row.total() << " | immediate " << row.immediateScore
            << " | objective points " << row.objectivePoints() << '\n';
        for (const auto& obj : row.objectives) {
            out << (obj.isPublic ? "  [Public] " : "  [Secret] ") << obj.name << " | "
                << obj.matches << (obj.matches == 1 ? " match | " : " matches | ") << obj.points << " pts\n";
        }
    }
    out << (result.sharedVictory ? "Tie" : "Winner");
    for (auto i : result.winners) out << " | " << result.rows[i].name;
    out << '\n';
    if (result.decidedByTieBreaker) {
        if (game.rival()) out << "Tie-breaker: " << result.rows[result.winners.front()].name << " wins ties.\n";
        else out << "Tie-breaker: higher objective points.\n";
    }
}

void rivalTurn(std::ostream& out, const Game& game, std::size_t i)
{
    const auto rname = game.rival()->name();
    bool moved = false;
    for (; i < game.events().size(); ++i) {
        if (auto d = std::get_if<CardDrawn>(&game.events()[i]); d && d->seat == 1 &&
            (d->source == DrawSource::ResourceDeck || d->source == DrawSource::GoldDeck)) {
            int pts = 0;
            if (i + 1 < game.events().size()) {
                auto points = std::get_if<PointsEarned>(&game.events()[i + 1]);
                if (points && points->seat == 1) pts = points->points;
            }
            out << rname << " drew a hidden card from " << toString(d->source) << " | +" << pts << " pts\n";
            moved = true;
        } else if (auto event = std::get_if<RivalMoved>(&game.events()[i])) {
            const auto& move = event->move;
            out << rname << " took " << game.catalog().at(move.cardId).name() << " from "
                << toString(move.source) << " | " << explainDecision(move.decision)
                << " | +" << move.points << " pts\n";
            moved = true;
        }
    }
    if (!moved) out << rname << " rested (no visible cards).\n";
}

Preview listSpots(std::ostream& out, const Game& game, CardId id, CardSide side)
{
    Preview cache{id, side, {}};
    const auto& board = game.activePlayer().board();
    const PlacementBatch batch(board, game.catalog());
    const auto& visible = batch.visible();
    const auto positions = batch.previews(id, side);
    if (positions.empty()) {
        const auto& cost = game.catalog().at(id).cost(side);
        if (!visible.contains(cost)) {
            out << "Gold requirements not met. Missing";
            for (auto [symbol, count] : cost) {
                const int missing = count - visible.count(symbol);
                if (missing > 0) out << " | " << missing << ' ' << toString(symbol);
            }
            out << "\nTry l " << id << " b to preview the back.\n";
        } else {
            out << "No open diagonal corner within the map limit.\n";
        }
        return cache;
    }
    for (const auto& entry : positions) cache.spots.push_back(entry.first);
    showBoard(out, game, game.actor(), cache.spots);
    std::size_t index = 0;
    for (const auto& [point, preview] : positions) {
        out << '[' << ++index << "] (" << point.x << ", " << point.y << ") +"
            << preview.points << " pts, covers " << preview.covered.size() << " |";
        if (preview.visibleAfter == visible) out << " symbols unchanged";
        for (auto [symbol, count] : visible) {
            const int lost = count - preview.visibleAfter.count(symbol);
            if (lost > 0) out << " -" << lost << ' ' << toString(symbol);
        }
        for (auto [symbol, count] : preview.visibleAfter) {
            const int gained = count - visible.count(symbol);
            if (gained > 0) out << " +" << gained << ' ' << toString(symbol);
        }
        out << '\n';
    }
    return cache;
}

const char* separator()
{
    return display::currentStyle() == display::Style::Ascii ? " - " : " — ";
}

void showRules(std::ostream& out, const RuleConfig& rules, const char* expansion)
{
    out << "Rules: target " << rules.triggerScore << " | final draw "
        << (rules.drawOnFinalRound ? "on" : "off") << " | expansion " << expansion << '\n';
}

void showAchievements(std::ostream& out, const achievements::AchievementTracker& tracker)
{
    const auto& profile = tracker.profile();
    const auto& catalog = tracker.catalog();
    const auto count = std::count_if(catalog.begin(), catalog.end(),
        [&](const auto& item) { return profile.isUnlocked(item.id()); });
    out << "\nAchievements (" << count << "/" << catalog.size() << " unlocked)\n";
    using Category = achievements::AchievementCategory;
    for (auto group : {Category::Cumulative, Category::Milestone, Category::Situational}) {
        if (group == Category::Cumulative) out << "[Cumulative]\n";
        else if (group == Category::Milestone) out << "[Milestones]\n";
        else out << "[Hidden / Situational]\n";
        for (const auto& item : catalog) {
            if (item.category() != group) continue;
            const bool unlocked = profile.isUnlocked(item.id());
            if (!unlocked && item.isHidden()) {
                out << "[ ] ???" << separator() << "Hidden achievement\n";
                continue;
            }
            out << (unlocked ? "[x] " : "[ ] ") << item.name() << separator() << item.description();
            if (auto progress = item.progress(profile, {}))
                out << " (" << progress->current << "/" << progress->target << ")";
            out << '\n';
        }
    }
}

}  // namespace codex::console_detail

// Preserve the original rendering entry points for existing callers.
namespace codex {
void showResult(std::ostream& out, const Game& game)
{
    console_detail::showResult(out, game);
}

void rivalTurn(std::ostream& out, const Game& game, std::size_t i)
{
    console_detail::rivalTurn(out, game, i);
}
}  // namespace codex
