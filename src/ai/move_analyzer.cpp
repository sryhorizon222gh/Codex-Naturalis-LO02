#include "ai/move_analyzer.hpp"

#include <algorithm>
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

}  // namespace

std::vector<PlacementEvaluation> MoveAnalyzer::analyzeCard(
    const PlayerView& view, CardId card, CardSide side, const HeuristicWeights& w)
{
    const auto& catalog = view.catalog();
    const auto& board = view.selfBoard();
    const auto previews = board.previews(catalog, card, side);
    if (previews.empty()) return {};
    const auto ids = activeObjectives(view);
    auto points = [&](const Board& state) {
        int sum = 0;
        for (auto id : ids) sum += view.objectives().at(id).score(state, catalog);
        return sum;
    };
    auto affordable = [&](const ResourceBag& bag) {
        int count = 0;
        for (auto id : view.selfHand()) {
            const auto& other = catalog.at(id);
            if (id != card && other.category() == CardCategory::Gold && bag.contains(other.cost(CardSide::Front)))
                ++count;
        }
        return count;
    };
    const auto before = board.visibleCounts(catalog);
    const int base = points(board), symbols = totalSymbols(before), golds = affordable(before);
    const int corners = openCorners(catalog.at(card).face(side));
    const double immediate = w.immediatePoints * (late(view) ? 1.2 : 1.0);
    std::vector<PlacementEvaluation> result;
    result.reserve(previews.size());
    for (const auto& [pos, preview] : previews) {
        Board next = board;
        next.place(catalog, card, side, pos);
        PlacementEvaluation e{card, side, pos};
        e.immediatePoints = preview.points;
        e.objectiveDelta = points(next) - base;
        e.resourceDelta = totalSymbols(preview.visibleAfter) - symbols;
        e.coveredCorners = static_cast<int>(preview.covered.size());
        e.openCornerDelta = corners - 2 * e.coveredCorners;
        e.score = immediate * e.immediatePoints + w.objectiveDelta * e.objectiveDelta
                + w.resourceDelta * e.resourceDelta + w.openCornerDelta * e.openCornerDelta
                + w.goldPlayability * (affordable(preview.visibleAfter) - golds);
        result.push_back(e);
    }
    return result;
}

std::vector<PlacementEvaluation> MoveAnalyzer::analyzePlacements(const PlayerView& view, const HeuristicWeights& w)
{
    std::vector<PlacementEvaluation> moves;
    for (auto card : view.selfHand()) {
        for (auto side : {CardSide::Front, CardSide::Back}) {
            auto options = analyzeCard(view, card, side, w);
            moves.insert(moves.end(), options.begin(), options.end());
        }
    }
    std::sort(moves.begin(), moves.end(), [](const auto& a, const auto& b) {
        auto rank = [](const auto& e) {
            return std::make_tuple(-e.score, -e.immediatePoints, -e.objectiveDelta, e.card, e.side, e.where.x, e.where.y);
        };
        return rank(a) < rank(b);
    });
    return moves;
}

std::vector<DrawEvaluation> MoveAnalyzer::analyzeDraws(const PlayerView& view, const HeuristicWeights& w)
{
    const auto& catalog = view.catalog();
    const auto& market = view.market();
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
            if (auto kingdom = market.topKingdom(catalog, kind)) {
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
    auto value = [&](CardSide side) {
        const auto& face = view.catalog().at(view.selfStarterCard()).face(side);
        int sum = openCorners(face) + static_cast<int>(face.centerSymbols.size());
        for (const auto& corner : face.corners) sum += corner.visible && corner.symbol;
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
