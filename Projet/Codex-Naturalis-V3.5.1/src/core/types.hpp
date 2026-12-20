#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace codex {

inline std::size_t nextIndex(std::mt19937& rng, std::size_t bound)
{
    if (bound <= 1) return 0;
    const auto limit = static_cast<std::uint32_t>(bound);
    const auto threshold = (0U - limit) % limit;
    auto value = rng();
    while (value < threshold) value = rng();
    return value % limit;
}

template<class T>
void portableShuffle(std::vector<T>& items, std::mt19937& rng)
{
    for (std::size_t i = items.size(); i > 1; --i)
        std::swap(items[i - 1], items[nextIndex(rng, i)]);
}

using CardId = int;
using ObjectiveId = int;

struct Coord {
    int x = 0;
    int y = 0;
};

bool operator==(Coord a, Coord b);
bool operator!=(Coord a, Coord b);
bool operator<(Coord a, Coord b);

inline constexpr std::array<Coord, 4> kCornerOffsets{{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}};

enum class CardSide { Front, Back };
enum class Symbol { Plant, Animal, Fungi, Insect, Quill, Inkwell, Manuscript };
enum class Kingdom { Plant, Animal, Fungi, Insect };
enum class Object { Quill, Inkwell, Manuscript };
enum class PawnColor { Red, Blue, Green, Yellow };
enum class RivalDifficulty { Easy, Standard, Hard };

char symbolGlyph(Symbol);
Symbol toSymbol(Kingdom);
Symbol toSymbol(Object);
bool isKingdom(Symbol);
bool isObject(Symbol);
const char* toString(Symbol);
const char* toString(Kingdom);
const char* toString(Object);
const char* toString(PawnColor);
const char* toString(RivalDifficulty);

struct Corner {
    bool visible = true;
    std::optional<Symbol> symbol;
    bool isHidden() const { return !visible; }
    bool isEmpty() const { return visible && !symbol; }
};

class ResourceBag {
public:
    void add(Symbol, int amount = 1);
    bool remove(Symbol, int amount = 1);
    int count(Symbol) const;
    bool contains(const ResourceBag& required) const;
    bool empty() const { return size_ == 0; }
    bool operator==(const ResourceBag& other) const { return size_ == other.size_ && counts_ == other.counts_; }
    bool operator!=(const ResourceBag& other) const { return !(*this == other); }
    auto begin() const { return counts_.begin(); }
    auto end() const { return counts_.begin() + size_; }

private:
    // Sorted nonzero prefix preserves the sparse iteration order. Unused
    // slots stay value-initialized so equality is independent of history.
    static constexpr std::size_t capacity = static_cast<std::size_t>(Symbol::Manuscript) + 1;
    std::array<std::pair<Symbol, int>, capacity> counts_{};
    std::size_t size_ = 0;
};

struct ActionResult {
    std::string error;
    std::optional<CardId> card;
    int points = 0;
    std::optional<int> sourceIndex;

    explicit operator bool() const { return error.empty(); }
    static ActionResult ok(std::optional<CardId> card = {}, int points = 0,
                           std::optional<int> sourceIndex = {});
    static ActionResult fail(std::string error);
};

struct RuleConfig {
    int triggerScore = 20;
    bool drawOnFinalRound = true;
    RivalDifficulty rivalDifficulty = RivalDifficulty::Standard;
    static constexpr int kOpeningResources = 2;
    static constexpr int kOpeningGolds = 1;
    static constexpr int kHandSize = 3;
    static constexpr int kPublicObjectives = 2;
    static constexpr int kOfferedObjectives = 2;
};

}  // namespace codex
