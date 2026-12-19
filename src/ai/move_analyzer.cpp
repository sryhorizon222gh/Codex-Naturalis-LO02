#include "ai/move_analyzer.hpp"

#include <algorithm>
#include <limits>
#include <tuple>

namespace codex::ai {
namespace {

auto activeObjectives(const PlayerView& view)
{
    auto ids = view.publicObjectives();
    if (auto secret = view.selfSecretObjective()) ids.push_back(*secret);
    return ids;
}

int totalSymbols(const ResourceBag& bag)
{
    int total = 0;
    for (auto entry : bag) total += entry.second;
    return total;
}

int openCorners(const Face& face)
{
    return std::count_if(face.corners.begin(), face.corners.end(),
                         [](const Corner& corner) { return !corner.isHidden(); });
}

bool late(const PlayerView& view)
{
    return view.stage() != RoundStage::Regular || view.selfImmediateScore() >= view.rules().triggerScore - 4;
}

// A blank face lets objectives evaluate just the public kingdom hint.
bool matchesKingdom(const Objective& objective, Kingdom kingdom)
{
    return objective.matchesCardHint(ResourceCard(0, "Kingdom", kingdom, {}, {}));
}

// Use only public scores to discount investments near the trigger.
double horizon(const PlayerView& view, const HeuristicWeights& w)
{
    if (view.stage() == RoundStage::Final) return 0;
    if (view.stage() == RoundStage::Closing) return w.lateDevelopment;
    constexpr int highValuePlay = 5;
    for (const auto& player : view.scores())
        if (player.immediateScore + highValuePlay >= view.rules().triggerScore) return w.lateDevelopment;
    return 1;
}

struct Analysis {
    const PlayerView& view;
    const HeuristicWeights& weights;
    PlacementBatch batch;
    std::vector<const Objective*> goals;
    double development;
    int base;

    Analysis(const PlayerView& v, const HeuristicWeights& w)
        : view(v), weights(w), batch(v.selfBoard(), v.catalog()), development(horizon(v, w))
    {
        for (auto id : activeObjectives(view)) goals.push_back(&view.objectives().at(id));
        base = points(view.selfBoard(), batch.visible());
    }

    int points(const Board& board, const ResourceBag& visible) const
    {
        int sum = 0;
        for (auto goal : goals)
            sum += goal->countProjected(board, view.catalog(), visible) * goal->pointsPerMatch();
        return sum;
    }

    void append(std::vector<PlacementEvaluation>& moves, CardId card, CardSide side) const
    {
        const auto& catalog = view.catalog();
        const auto& before = batch.visible();
        const int symbols = totalSymbols(before);
        const auto& w = weights;
        batch.simulate(card, side, [&](Coord pos, const PlacementPreview& preview, const Board& next, int connections) {
            PlacementEvaluation e{card, side, pos};
            e.immediatePoints = preview.points;
            e.objectiveDelta = points(next, preview.visibleAfter) - base;
            e.resourceDelta = totalSymbols(preview.visibleAfter) - symbols;
            e.coveredCorners = static_cast<int>(preview.covered.size());
            e.openCornerDelta = connections;
            if (view.stage() == RoundStage::Final) {
                e.score = e.immediatePoints + e.objectiveDelta;
            } else {
                // A center earns only the durability premium above its visible value.
                const auto centers = catalog.at(card).face(side).centerSymbols.size();
                int unlocked = 0;
                for (auto id : view.selfHand()) {
                    const auto& other = catalog.at(id);
                    if (id == card || other.category() != CardCategory::Gold) continue;
                    const auto& cost = other.cost(CardSide::Front);
                    unlocked += preview.visibleAfter.contains(cost) - before.contains(cost);
                }
                e.score = w.immediatePoints * e.immediatePoints + w.objectiveDelta * e.objectiveDelta
                        + development * (w.resourceDelta * e.resourceDelta + w.permanentResource * centers
                        + w.openCornerDelta * e.openCornerDelta + w.goldPlayability * unlocked);
            }
            moves.push_back(e);
        });
    }
};

std::vector<DrawEvaluation> finalDraws(const PlayerView& view, const MarketView& market)
{
    Market::Display slots{};
    std::vector<DrawEvaluation> moves;
    for (auto source : kAllDrawSources) {
        slots[static_cast<std::size_t>(source)] = market.visible(source);
        if (market.canDraw(source)) moves.push_back({source, 0});
    }
    // All players already hold their last playable cards. Only Tybor scores
    // directly from the market after our last placement.
    if (view.playerCount() != 1) return moves;
    const auto unchanged = view.tyborFinalScore(slots);
    if (!unchanged) return moves;
    int total = view.selfImmediateScore();
    for (auto id : activeObjectives(view))
        total += view.objectives().at(id).score(view.selfBoard(), view.catalog());

    for (auto& move : moves) {
        int low = *unchanged, high = *unchanged;
        if (auto id = market.visible(move.source)) {
            auto display = slots;
            auto& replacement = display[static_cast<std::size_t>(move.source)];
            const auto kind = view.catalog().at(*id).category();
            if (market.deckSize(kind) == 0) {
                replacement.reset();
                low = high = view.tyborFinalScore(display).value();
            } else {
                // Bound the unknown refill by a superset of possible faces.
                // Never inspect a deck or assume a probability distribution.
                const auto back = market.topKingdom(kind);
                low = std::numeric_limits<int>::max();
                high = std::numeric_limits<int>::min();
                for (auto candidate : view.catalog().ids(kind)) {
                    if (back && view.catalog().at(candidate).kingdom() != back) continue;
                    if (std::find(slots.begin(), slots.end(), candidate) != slots.end()) continue;
                    replacement = candidate;
                    const int points = view.tyborFinalScore(display).value();
                    low = std::min(low, points);
                    high = std::max(high, points);
                }
            }
        }
        // Tybor wins ties. Rank a guaranteed win above a chance above a loss.
        move.tybor = RivalForecast{low, high, high < total};
        move.score = high < total ? 2 : (low < total ? 1 : 0);
    }
    auto rank = [&](const DrawEvaluation& move) {
        const auto& f = *move.tybor;
        const bool disturb = f.guaranteedWin && market.visible(move.source).has_value();
        return std::make_tuple(-move.score, disturb, f.high, f.low, move.source);
    };
    std::sort(moves.begin(), moves.end(), [&](const auto& a, const auto& b) { return rank(a) < rank(b); });
    return moves;
}

}  // namespace

std::vector<PlacementEvaluation> MoveAnalyzer::analyzeCard(
    const PlayerView& view, CardId card, CardSide side, const HeuristicWeights& w)
{
    std::vector<PlacementEvaluation> moves;
    Analysis(view, w).append(moves, card, side);
    return moves;
}

std::vector<PlacementEvaluation> MoveAnalyzer::analyzePlacements(const PlayerView& view, const HeuristicWeights& w)
{
    return topPlacements(view, std::numeric_limits<std::size_t>::max(), w);
}

std::vector<PlacementEvaluation> MoveAnalyzer::topPlacements(
    const PlayerView& view, std::size_t limit, const HeuristicWeights& w)
{
    if (!limit) return {};
    const Analysis analysis(view, w);
    std::vector<PlacementEvaluation> moves;
    for (auto card : view.selfHand())
        for (auto side : {CardSide::Front, CardSide::Back}) analysis.append(moves, card, side);

    const bool final = view.stage() == RoundStage::Final;
    const bool objectiveTie = final && view.playerCount() > 1;
    auto rank = [&](const auto& e) {
        const int immediate = final ? 0 : e.immediatePoints;
        const int objective = !final || objectiveTie ? e.objectiveDelta : 0;
        return std::make_tuple(-e.score, -immediate, -objective, e.card, e.side, e.where.x, e.where.y);
    };
    auto better = [&](const auto& a, const auto& b) { return rank(a) < rank(b); };
    if (limit >= moves.size()) std::sort(moves.begin(), moves.end(), better);
    else {
        if (limit == 1) std::iter_swap(moves.begin(), std::min_element(moves.begin(), moves.end(), better));
        else std::partial_sort(moves.begin(), moves.begin() + limit, moves.end(), better);
        moves.resize(limit);
    }
    return moves;
}

std::vector<DrawEvaluation> MoveAnalyzer::analyzeDraws(const PlayerView& view, const HeuristicWeights& w)
{
    const auto& catalog = view.catalog();
    const auto& market = view.market();
    if (view.stage() == RoundStage::Final) return finalDraws(view, market);
    const auto ids = activeObjectives(view);
    const auto bag = view.selfBoard().visibleCounts(catalog);
    auto demand = [&](Symbol symbol) {
        int needs = 0;
        for (auto id : view.selfHand())
            if (catalog.at(id).cost(CardSide::Front).count(symbol) > bag.count(symbol)) ++needs;
        return needs * w.resourceDelta;
    };
    std::vector<DrawEvaluation> draws;
    for (auto source : kAllDrawSources) {
        if (!market.canDraw(source)) continue;
        double score = 0;
        if (auto id = market.visible(source)) {
            const auto& card = *catalog.findPlayable(*id);
            for (auto obj : ids)
                if (view.objectives().at(obj).matchesCardHint(card)) score += w.objectiveDelta * 0.4;
            double front = 0;
            for (const auto& corner : card.face(CardSide::Front).corners)
                if (corner.symbol && corner.visible) front += demand(*corner.symbol);
            score += std::max(front, demand(toSymbol(*card.kingdom())));
            const auto* bonus = card.bonus(CardSide::Front);
            const int printed = bonus ? bonus->printedPoints() : 0;
            if (card.category() == CardCategory::Gold) {
                const auto& cost = card.cost(CardSide::Front);
                int missing = 0;
                for (auto [symbol, count] : cost) missing += std::max(0, count - bag.count(symbol));
                if (!missing) score += w.goldPlayability + w.immediatePoints * printed;
                else score += printed * 0.5 - missing * w.goldPlayability * (late(view) ? 3 : 1);
            } else score += w.immediatePoints * printed;
        } else {
            auto kind = source == DrawSource::GoldDeck ? CardCategory::Gold : CardCategory::Resource;
            if (auto kingdom = market.topKingdom(kind)) {
                score += demand(toSymbol(*kingdom));
                for (auto obj : ids)
                    if (matchesKingdom(view.objectives().at(obj), *kingdom)) score += w.objectiveDelta * 0.3;
            }
        }
        draws.push_back({source, score});
    }
    std::sort(draws.begin(), draws.end(), [](auto a, auto b) {
        return a.score == b.score ? a.source < b.source : a.score > b.score;
    });
    return draws;
}

CardSide MoveAnalyzer::recommendStarterSide(const PlayerView& view)
{
    const auto market = view.market();
    auto scarcity = [&](Symbol symbol) {
        int supply = 0, demand = 0;
        for (auto source : kAllDrawSources) {
            auto id = market.visible(source);
            if (!id) continue;
            const auto& card = view.catalog().at(*id);
            if (card.category() == CardCategory::Gold) demand += card.cost(CardSide::Front).count(symbol);
            else if (card.kingdom() && toSymbol(*card.kingdom()) == symbol) ++supply;
        }
        return 1.0 + double(demand) / (1 + supply);
    };
    // Opening model: after using half the ports, only half their symbols
    // survive in expectation. An empty port retains development value.
    constexpr double retention = 0.5, portValue = 0.25;
    auto value = [&](CardSide side) {
        const auto& face = view.catalog().at(view.selfStarterCard()).face(side);
        double sum = portValue * openCorners(face);
        for (auto symbol : face.centerSymbols) sum += scarcity(symbol);
        for (const auto& corner : face.corners)
            if (corner.visible && corner.symbol) sum += retention * scarcity(*corner.symbol);
        return sum;
    };
    return value(CardSide::Front) > value(CardSide::Back) ? CardSide::Front : CardSide::Back;
}

std::size_t MoveAnalyzer::recommendSecretObjective(const PlayerView& view)
{
    const auto bag = view.selfBoard().visibleCounts(view.catalog());
    int best = -1;
    std::size_t choice = 0;
    for (std::size_t i = 0; i < view.selfOfferedObjectives().size(); ++i) {
        const auto& objective = view.objectives().at(view.selfOfferedObjectives()[i]);
        int score = objective.score(view.selfBoard(), view.catalog());
        for (auto id : view.selfHand()) score += objective.matchesCardHint(*view.catalog().findPlayable(id));
        for (auto [symbol, count] : bag)
            if (isKingdom(symbol) && matchesKingdom(objective, static_cast<Kingdom>(symbol))) score += count;
        if (score > best) {
            best = score;
            choice = i;
        }
    }
    return choice;
}

}  // namespace codex::ai
