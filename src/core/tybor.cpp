#include "core/tybor.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>

namespace canopy {
namespace {

void collect(Rival& rival, const Card& card)
{
    ++rival.habitatVisits.at(static_cast<std::size_t>(card.habitat));
    rival.drafted.push_back(card.id);
}

// Atlas uses mixed habitat goals. A listed habitat or object qualifies;
// spatial goals use the anchor habitat of the pattern.
bool matches(const Card& card, const Goal& goal)
{
    if (!goal.patterns.empty()) {
        return goal.patterns.front().front().second == card.habitat;
    }
    if (count(goal.required, card.habitat)) return true;
    const auto& front = card.face(Side::Front);
    auto wanted = [&](Symbol s) { return s >= Symbol::Track && count(goal.required, s); };
    return wanted(front.center) || std::any_of(front.ports.begin(), front.ports.end(), wanted);
}

}  // namespace

DeckOrder prepareTybor(const Catalog& catalog, DeckOrder decks, Rival& rival, Opponent level)
{
    const auto needed = level == Opponent::Easy ? 2U : 4U;
    rival.points = level == Opponent::Hard ? 4 : 0;
    // Reserve distinct habitats from the shuffled supply before exposing the market.
    while (rival.drafted.size() < needed) {
        const auto found = std::find_if(decks.field.rbegin(), decks.field.rend(), [&](CardId id) {
            const auto& card = catalog.at(id);
            return card.kind == Kind::Field &&
                   !rival.habitatVisits.at(static_cast<std::size_t>(card.habitat));
        });
        if (found == decks.field.rend()) throw std::invalid_argument("Missing Tybor starting resource.");
        collect(rival, catalog.at(*found));
        decks.field.erase(std::next(found).base());
    }
    return decks;
}

std::optional<TyborMove> takeColumn(const Catalog& catalog, Market& market, Rival& rival,
                                    const PublicGoals& objectives, bool right)
{
    const auto field = right ? Source::FieldB : Source::FieldA;
    const auto survey = right ? Source::SurveyB : Source::SurveyA;
    Source source = field;
    Decision reason = Decision::Field;
    int points = 0;
    if (const auto id = market.visible(survey)) {
        const auto& card = catalog.at(*id);
        const auto& face = card.face(Side::Front);
        const auto resources = [&](Symbol h) {
            return rival.habitatVisits.at(static_cast<std::size_t>(h));
        };
        bool affordable=true;
        for(std::size_t i=0;i<face.cost.size();++i)
            affordable &= rival.habitatVisits[i]>=face.cost[i];
        if (affordable && resources(card.habitat) >= face.nativeNeeded &&
            resources(nextHabitat(card.habitat)) >= face.nextNeeded) {
            reason = Decision::Score;
            points = face.points;
        } else if (face.points == 5) {
            reason = Decision::Five;
        } else if (std::any_of(objectives.begin(), objectives.end(), [&](auto goal) {
            return matches(card, (face.base ? baseGoals() : goals(true, true)).at(goal));
        })) {
            reason = Decision::Objective;
        } else if (!market.visible(field)) {
            reason = Decision::Fallback;
        }
        if (reason != Decision::Field) source = survey;
    }
    const auto id = market.draw(source);
    if (!id) return std::nullopt;
    if (reason == Decision::Score) rival.points += points;
    else collect(rival, catalog.at(*id));
    return TyborMove{source, *id, reason, points};
}

const char* explain(Decision decision)
{
    switch (decision) {
        case Decision::Score: return "requirements met, printed points only";
        case Decision::Five: return "five-point card as resource";
        case Decision::Objective: return "public goal match as resource";
        case Decision::Field: return "field resource";
        case Decision::Fallback: return "only survey available, kept as resource";
    }
    return "";
}

}  // namespace canopy
