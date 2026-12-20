#include "ai/player_view.hpp"

#include <algorithm>
#include <stdexcept>

namespace codex::ai {

MarketView::MarketView(const Market& market, const CardCatalog& catalog)
    : sizes_{market.deckSize(CardCategory::Resource), market.deckSize(CardCategory::Gold)},
      tops_{market.topKingdom(catalog, CardCategory::Resource), market.topKingdom(catalog, CardCategory::Gold)}
{
    for (auto source : kAllDrawSources) slots_[static_cast<std::size_t>(source)] = market.visible(source);
}

std::optional<CardId> MarketView::visible(DrawSource source) const
{
    const auto index = static_cast<std::size_t>(source);
    return index < slots_.size() ? slots_[index] : std::nullopt;
}

bool MarketView::canDraw(DrawSource source) const
{
    if (source == DrawSource::ResourceDeck) return sizes_[0] != 0;
    if (source == DrawSource::GoldDeck) return sizes_[1] != 0;
    return visible(source).has_value();
}

bool MarketView::canDrawAny() const
{
    return !decksEmpty() || std::any_of(slots_.begin(), slots_.end(), [](auto id) { return id.has_value(); });
}

std::size_t MarketView::deckSize(CardCategory kind) const
{
    if (kind == CardCategory::Resource) return sizes_[0];
    return kind == CardCategory::Gold ? sizes_[1] : 0;
}

std::optional<Kingdom> MarketView::topKingdom(CardCategory kind) const
{
    if (kind == CardCategory::Resource) return tops_[0];
    return kind == CardCategory::Gold ? tops_[1] : std::nullopt;
}

PlayerView::PlayerView(const Game& game, std::size_t seat)
    : game_(&game), seat_(seat)
{
    if (seat >= game.playerCount()) throw std::out_of_range("Invalid player seat");
}

std::optional<int> PlayerView::tyborFinalScore(const Market::Display& slots) const
{
    const auto* tybor = dynamic_cast<const TyborAI*>(game_->rival());
    if (!tybor) return {};
    // Tybor visits each column once. Refills during his turn cannot affect
    // his second pick, so an empty-deck display is sufficient even with gaps.
    auto display = Market::displayOnly(slots);
    auto copy = *tybor;
    copy.takeTurn(catalog(), display, objectives(), publicObjectives());
    return copy.score();
}

std::size_t PlayerView::decisionIndex() const
{
    std::size_t index = 0;
    for (const auto& event : game_->events()) {
        if (const auto* starter = std::get_if<StarterPlaced>(&event)) index += starter->seat == seat_;
        else if (const auto* choice = std::get_if<SecretObjectiveChosen>(&event)) index += choice->seat == seat_;
        else if (const auto* placement = std::get_if<CardPlaced>(&event)) index += placement->seat == seat_;
        else if (const auto* draw = std::get_if<CardDrawn>(&event)) index += draw->seat == seat_;
    }
    return index;
}

}  // namespace codex::ai
