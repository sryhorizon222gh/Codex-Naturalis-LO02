#include "core/rival.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>

namespace codex {

const char* explainDecision(RivalDecision decision)
{
    switch (decision) {
        case RivalDecision::Score: return "gold card requirements met, printed points only";
        case RivalDecision::FivePoint: return "five-point gold card kept as a resource";
        case RivalDecision::ObjectiveMatch: return "public objective match kept as a resource";
        case RivalDecision::Resource: return "resource card";
        case RivalDecision::Fallback: return "only gold card available, kept as a resource";
    }
    return "Unknown decision";
}

TyborAI::TyborAI(RivalDifficulty difficulty) : difficulty_(difficulty), score_(startingScore()) {}

void TyborAI::collect(const Card& card)
{
    resources_.add(toSymbol(card.kingdom().value()));
    drafted_.push_back(card.id());
}

void TyborAI::prepare(const CardCatalog& cards, DeckOrder& decks)
{
    resources_ = {};
    drafted_.clear();
    score_ = startingScore();
    const auto needed = difficulty_ == RivalDifficulty::Easy ? 2U : 4U;
    auto& deck = decks.resource;
    while (drafted_.size() < needed) {
        const auto found = std::find_if(deck.rbegin(), deck.rend(), [&](CardId id) {
            const auto& card = cards.at(id);
            return card.category() == CardCategory::Resource &&
                   !resources_.count(toSymbol(card.kingdom().value()));
        });
        if (found == deck.rend()) throw std::invalid_argument("Missing Tybor starting resource.");
        collect(cards.at(*found));
        deck.erase(std::next(found).base());
    }
}

std::vector<RivalMove> TyborAI::takeTurn(const CardCatalog& cards, Market& market,
                                         const ObjectiveCatalog& objectives,
                                         const std::vector<ObjectiveId>& publicIds)
{
    std::vector<RivalMove> moves;
    for (bool right : {false, true}) {
        const auto resource = right ? DrawSource::ResourceB : DrawSource::ResourceA;
        const auto gold = right ? DrawSource::GoldB : DrawSource::GoldA;
        auto decision = RivalDecision::Resource;
        int points = 0;
        if (const auto id = market.visible(gold)) {
            const auto& card = cards.at(*id);
            const auto* bonus = card.bonus(CardSide::Front);
            const int printed = bonus ? bonus->printedPoints() : 0;
            const auto* playable = cards.findPlayable(*id);
            if (resources_.contains(card.cost(CardSide::Front))) {
                decision = RivalDecision::Score;
                points = printed;
            } else if (printed == 5) {
                decision = RivalDecision::FivePoint;
            } else if (playable && std::any_of(publicIds.begin(), publicIds.end(), [&](auto goal) {
                return objectives.at(goal).matchesCardHint(*playable);
            })) {
                decision = RivalDecision::ObjectiveMatch;
            } else if (!market.visible(resource)) {
                decision = RivalDecision::Fallback;
            }
        }
        const auto source = decision == RivalDecision::Resource ? resource : gold;
        const auto id = market.draw(source);
        if (!id) continue;
        if (decision == RivalDecision::Score) score_ += points;
        else collect(cards.at(*id));
        moves.push_back({source, *id, decision, points});
    }
    return moves;
}

}  // namespace codex
