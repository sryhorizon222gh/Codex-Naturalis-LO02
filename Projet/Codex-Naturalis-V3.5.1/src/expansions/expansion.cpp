#include "expansions/expansion.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace codex::expansions {

const char* toString(ExpansionId id)
{
    return id == ExpansionId::Standard ? "standard" : "chronicles";
}

const char* displayName(ExpansionId id)
{
    return id == ExpansionId::Standard ? "Standard" : "Forest Chronicles";
}

namespace {
std::string trim(std::string_view text)
{
    constexpr auto space = " \t\r\n\v\f";
    const auto start = text.find_first_not_of(space);
    if (start == text.npos) return {};
    return std::string(text.substr(start, text.find_last_not_of(space) - start + 1));
}

std::string normalizedId(std::string_view text)
{
    auto key = trim(text);
    for (char& c : key)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    return key;
}
}  // namespace

ExpansionRegistry ExpansionRegistry::createDefault()
{
    ExpansionRegistry registry;
    registry.registerExpansion({"standard", "Standard", [](auto base) { return base; },
                                [](auto base) { return base; }});
    registry.registerExpansion({"chronicles", "Forest Chronicles",
        [](auto base) { return std::make_unique<ChroniclesCardFactory>(std::move(base)); },
        [](auto base) { return std::make_unique<ChroniclesObjectiveFactory>(std::move(base)); }});
    return registry;
}

void ExpansionRegistry::registerExpansion(ExpansionDescriptor descriptor)
{
    descriptor.id = normalizedId(descriptor.id);
    descriptor.name = trim(descriptor.name);
    if (descriptor.id.empty() || descriptor.name.empty())
        throw std::invalid_argument("Missing expansion id or name.");
    if (!entries_.try_emplace(descriptor.id, std::move(descriptor)).second)
        throw std::invalid_argument("Duplicate expansion id.");
}

bool ExpansionRegistry::contains(std::string_view id) const
{
    return entries_.count(normalizedId(id)) != 0;
}

const ExpansionDescriptor& ExpansionRegistry::at(std::string_view id) const
{
    auto it = entries_.find(normalizedId(id));
    if (it == entries_.end()) throw std::invalid_argument("Unknown expansion id.");
    return it->second;
}

std::vector<std::string> ExpansionRegistry::ids() const
{
    std::vector<std::string> result;
    for (const auto& entry : entries_) result.push_back(entry.first);
    return result;
}

std::optional<ExpansionId> expansionFrom(std::string_view text)
{
    const auto key = normalizedId(text);
    for (auto id : {ExpansionId::Standard, ExpansionId::Chronicles})
        if (key == toString(id)) return id;
    return {};
}

SymbolSetBonus::SymbolSetBonus(int pointsPerSet, std::string label, std::vector<Symbol> symbols)
    : pointsPerSet_(pointsPerSet), label_(std::move(label))
{
    if (pointsPerSet < 0 || label_.empty() || symbols.empty())
        throw std::invalid_argument("Invalid symbol set bonus.");
    for (auto symbol : symbols) {
        if (!isKingdom(symbol) && !isObject(symbol)) throw std::invalid_argument("Invalid symbol.");
        ++required_[symbol];
    }
}

int SymbolSetBonus::evaluate(const PlacementContext& ctx) const
{
    if (!ctx.visibleAfter) return 0;
    int sets = std::numeric_limits<int>::max();
    for (const auto& [symbol, required] : required_)
        sets = std::min(sets, ctx.visibleAfter->count(symbol) / required);
    return pointsPerSet_ * sets;
}

DiamondObjective::DiamondObjective(ObjectiveId id, Kingdom kingdom, int points)
    : PatternObjective(id, std::string(codex::toString(kingdom)) + " diamond",
                       "Four cards in a diamond (W, N, E, S)", points,
                       {{{0, 0}, kingdom}, {{1, -1}, kingdom}, {{2, 0}, kingdom}, {{1, 1}, kingdom}}),
      kingdom_(kingdom) {}

CardFactoryDecorator::CardFactoryDecorator(std::unique_ptr<CardFactory> inner)
    : inner_(std::move(inner))
{
    if (!inner_) throw std::invalid_argument("Missing card factory.");
}

std::unique_ptr<CardFactory> makeCardFactory(ExpansionId id)
{
    return ExpansionRegistry::createDefault().buildCardFactory({toString(id)});
}

std::unique_ptr<CardFactory> ExpansionRegistry::buildCardFactory(const std::vector<std::string>& expansionIds) const
{
    std::unique_ptr<CardFactory> base = std::make_unique<StandardCardFactory>();
    for (const auto& id : expansionIds) {
        const auto& decorate = at(id).decorateCards;
        if (decorate) base = decorate(std::move(base));
    }
    return base;
}

ObjectiveFactoryDecorator::ObjectiveFactoryDecorator(std::unique_ptr<ObjectiveFactory> inner)
    : inner_(std::move(inner))
{
    if (!inner_) throw std::invalid_argument("Missing objective factory.");
}

std::unique_ptr<ObjectiveFactory> makeObjectiveFactory(ExpansionId id)
{
    return ExpansionRegistry::createDefault().buildObjectiveFactory({toString(id)});
}

std::unique_ptr<ObjectiveFactory> ExpansionRegistry::buildObjectiveFactory(const std::vector<std::string>& expansionIds) const
{
    std::unique_ptr<ObjectiveFactory> base = std::make_unique<StandardObjectiveFactory>();
    for (const auto& id : expansionIds) {
        const auto& decorate = at(id).decorateObjectives;
        if (decorate) base = decorate(std::move(base));
    }
    return base;
}

CardCatalog ChroniclesCardFactory::createCatalog() const
{
    auto cards = inner().createCatalog();
    using S = Symbol;
    using K = Kingdom;
    const Corner empty{}, hidden{false, {}};
    auto resource = [&](int id, K kingdom, S other, Corner se, Corner sw) {
        const auto symbol = toSymbol(kingdom);
        Face front{{Corner{true, symbol}, Corner{true, other}, se, sw}, {}};
        auto name = std::string("Chronicles ") + codex::toString(kingdom) + " Resource " + std::to_string(id);
        cards.add(std::make_unique<ResourceCard>(id, name, kingdom, front, Face{{}, {symbol}}));
    };
    resource(201, K::Plant, S::Fungi, empty, hidden);
    resource(202, K::Animal, S::Insect, empty, hidden);
    resource(203, K::Fungi, S::Plant, hidden, empty);
    resource(204, K::Insect, S::Animal, hidden, empty);

    auto gold = [&](int id, K kingdom, std::array<Corner, 4> corners, std::vector<S> cost,
                    int points, const char* label, std::vector<S> symbols) {
        ResourceBag bag;
        for (auto s : cost) bag.add(s);
        auto name = std::string("Chronicles ") + codex::toString(kingdom) + " Gold " + std::to_string(id);
        cards.add(std::make_unique<GoldCard>(id, name, kingdom, Face{corners, {}},
            Face{{}, {toSymbol(kingdom)}}, bag, std::make_unique<SymbolSetBonus>(points, label, symbols)));
    };
    gold(205, K::Plant, {empty, hidden, empty, hidden}, {S::Plant, S::Plant, S::Fungi},
         1, "Plant + Fungi set", {S::Plant, S::Fungi});
    gold(206, K::Animal, {hidden, empty, hidden, empty}, {S::Animal, S::Animal, S::Insect},
         1, "Animal + Insect set", {S::Animal, S::Insect});
    const std::vector<S> kingdoms{S::Plant, S::Animal, S::Fungi, S::Insect};
    gold(207, K::Fungi, {empty, empty, hidden, hidden}, kingdoms, 2, "full kingdom set", kingdoms);
    gold(208, K::Insect, {hidden, hidden, empty, empty}, {S::Insect, S::Insect, S::Animal},
         3, "full object set", {S::Quill, S::Inkwell, S::Manuscript});
    return cards;
}

ObjectiveCatalog ChroniclesObjectiveFactory::createCatalog() const
{
    auto objectives = inner().createCatalog();
    int id = 301;
    for (auto kingdom : {Kingdom::Plant, Kingdom::Animal, Kingdom::Fungi, Kingdom::Insect})
        objectives.add(std::make_unique<DiamondObjective>(id++, kingdom));
    return objectives;
}

Game createGame(ExpansionId expansion, std::vector<PlayerConfig> players, std::uint32_t seed,
                RuleConfig rules, std::optional<DeckOrder> decks)
{
    auto rival = players.size() == 1 ? std::make_unique<TyborAI>(rules.rivalDifficulty) : nullptr;
    return Game(makeCardFactory(expansion)->createCatalog(), makeObjectiveFactory(expansion)->createCatalog(),
                std::move(players), std::move(decks), std::move(rival), seed, rules);
}

}  // namespace codex::expansions
