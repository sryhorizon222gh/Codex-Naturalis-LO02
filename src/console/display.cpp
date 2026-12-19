#include "console/display.hpp"

#include <algorithm>
#include <cctype>
#include <limits>
#include <ostream>
#include <string>
#include <string_view>

namespace codex::display {
namespace {

constexpr const char* kReset = "\033[0m";
constexpr const char* kDim = "\033[90m";
constexpr const char* kBoldYellow = "\033[1;33m";
constexpr const char* kBrightWhite = "\033[1;37m";

const char* symbolColor(Symbol s)
{
    switch (s) {
    case Symbol::Plant: return "\033[1;32m";    // Plant: green
    case Symbol::Animal: return "\033[1;36m";    // Animal: cyan/blue
    case Symbol::Fungi: return "\033[1;31m";    // Fungi: red
    case Symbol::Insect: return "\033[1;35m";    // Insect: magenta/purple
    case Symbol::Quill: return "\033[1;33m";   // Quill: gold
    case Symbol::Inkwell: return "\033[1;34m";  // Inkwell: blue
    case Symbol::Manuscript: return "\033[1;37m";    // Manuscript: white
    }
    return "";
}

const char* cardBorderColor(const Card& card)
{
    if (card.category() == CardCategory::Starter) return kBoldYellow;
    switch (toSymbol(*card.kingdom())) {
    case Symbol::Plant: return "\033[32m";
    case Symbol::Animal: return "\033[36m";
    case Symbol::Fungi: return "\033[31m";
    case Symbol::Insect: return "\033[35m";
    default: return kBrightWhite;
    }
}

char symbolGlyph(Symbol s)
{
    switch (s) {
    case Symbol::Plant: return 'P';    // Plant
    case Symbol::Animal: return 'A';    // Animal
    case Symbol::Fungi: return 'F';    // Fungi
    case Symbol::Insect: return 'I';    // Insect
    case Symbol::Quill: return 'Q';   // Quill
    case Symbol::Inkwell: return 'K';  // Inkwell
    case Symbol::Manuscript: return 'M';    // Manuscript
    }
    return ' ';
}

struct Cell {
    std::string glyph = " ";
    const char* color = nullptr;
};

}  // namespace

void showPattern(std::ostream& output, const std::vector<std::pair<Coord, Kingdom>>& pattern,
                 Style style)
{
    if (pattern.empty()) return;
    const auto first = pattern.front().first;
    int minX = first.x, maxX = first.x, minY = first.y, maxY = first.y;
    for (const auto& entry : pattern) {
        minX = std::min(minX, entry.first.x);
        maxX = std::max(maxX, entry.first.x);
        minY = std::min(minY, entry.first.y);
        maxY = std::max(maxY, entry.first.y);
    }
    for (int y = minY; y <= maxY; ++y) {
        if (std::none_of(pattern.begin(), pattern.end(),
                         [y](const auto& entry) { return entry.first.y == y; })) continue;
        output << "    ";
        for (int x = minX; x <= maxX; ++x) {
            if (x != minX) output << ' ';
            const auto it = std::find_if(pattern.begin(), pattern.end(),
                [x, y](const auto& entry) { return entry.first == Coord{x, y}; });
            if (it == pattern.end()) output << '.';
            else {
                const auto symbol = toSymbol(it->second);
                if (style == Style::Color) output << symbolColor(symbol);
                output << symbolGlyph(symbol);
                if (style == Style::Color) output << kReset;
            }
        }
        output << '\n';
    }
}

Style& currentStyle()
{
    static Style style = Style::Ascii;
    return style;
}

bool setStyleByName(std::string_view value)
{
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front()))) value.remove_prefix(1);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) value.remove_suffix(1);
    std::string name(value);
    for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (name == "color" || name == "enhanced" || name == "ansi") {
        currentStyle() = Style::Color;
        return true;
    }
    if (name == "unicode" || name == "standard") {
        currentStyle() = Style::Unicode;
        return true;
    }
    if (name == "ascii" || name == "plain") {
        currentStyle() = Style::Ascii;
        return true;
    }
    return false;
}

const char* styleName(Style style)
{
    return style == Style::Color ? "color" : style == Style::Unicode ? "unicode" : "ascii";
}

void showCardFace(std::ostream& output, const Card& card, CardSide side, std::bitset<4> covered)
{
    const auto& face = card.face(side);
    output << (side == CardSide::Front ? "Front" : "Back") << " [NW/NE/SE/SW ";
    for (std::size_t i = 0; i < face.corners.size(); ++i) {
        const auto& corner = face.corners[i];
        if (i) output << '/';
        output << (covered.test(i) ? "covered" : corner.isHidden() ? "hidden" :
                   corner.symbol ? toString(*corner.symbol) : "empty");
    }
    output << " | center";
    if (face.centerSymbols.empty()) output << " none";
    for (auto symbol : face.centerSymbols) output << ' ' << toString(symbol);
    output << ']';
    if (const auto* bonus = card.bonus(side)) output << " | " << bonus->describe();
    for (auto [symbol, count] : card.cost(side)) output << " | needs " << count << ' ' << toString(symbol);
}

void showCard(std::ostream& output, const Card& card)
{
    output << '#' << card.id() << ' ' << card.name() << " | ";
    showCardFace(output, card, CardSide::Front);
}

void showBoard2D(std::ostream& output, const CardCatalog& catalog,
                 const std::vector<PlacedTile>& orderedTiles,
                 const std::vector<Coord>& legalSpots,
                 Style style)
{
    if (orderedTiles.empty() && legalSpots.empty()) {
        output << "  (empty board)\n";
        return;
    }

    // 9x5 block per card, diagonal stride (6, 3) so overlapping corners align 3x2 identically.
    constexpr int kW = 9;
    constexpr int kH = 5;
    constexpr int kStepX = 6;
    constexpr int kStepY = 3;

    int minX = std::numeric_limits<int>::max();
    int maxX = std::numeric_limits<int>::lowest();
    int minY = std::numeric_limits<int>::max();
    int maxY = std::numeric_limits<int>::lowest();
    auto include = [&](Coord c) {
        minX = std::min(minX, c.x * kStepX);
        maxX = std::max(maxX, c.x * kStepX + kW);
        minY = std::min(minY, c.y * kStepY);
        maxY = std::max(maxY, c.y * kStepY + kH);
    };
    for (const auto& t : orderedTiles) include(t.where);
    for (const auto& c : legalSpots) include(c);

    const int width = maxX - minX;
    const int height = maxY - minY;
    std::vector<Cell> canvas(static_cast<std::size_t>(width * height));
    auto at = [&](int x, int y) -> Cell& {
        return canvas[static_cast<std::size_t>((y - minY) * width + (x - minX))];
    };

    const bool uni = style != Style::Ascii;
    const bool col = style == Style::Color;
    const char* tl = uni ? "┌" : "+";
    const char* tr = uni ? "┐" : "+";
    const char* bl = uni ? "└" : "+";
    const char* br = uni ? "┘" : "+";
    const char* hz = uni ? "─" : "-";
    const char* hzGold = uni ? "═" : "=";
    const char* vt = uni ? "│" : "|";

    // Draw legal spots first in the background with dashed outline & index label.
    for (std::size_t i = 0; i < legalSpots.size(); ++i) {
        const int gx = legalSpots[i].x * kStepX;
        const int gy = legalSpots[i].y * kStepY;
        const char* lc = col ? kBoldYellow : nullptr;
        for (int dx = 0; dx < kW; ++dx) {
            for (int dy = 0; dy < kH; ++dy) {
                Cell& cell = at(gx + dx, gy + dy);
                if (cell.glyph != " ") continue;
                if ((dx == 0 || dx == kW - 1) && (dy == 0 || dy == kH - 1)) cell = {"+", lc};
                else if ((dy == 0 || dy == kH - 1) && dx % 2 == 0) cell = {uni ? "·" : ".", lc};
                else if ((dx == 0 || dx == kW - 1) && dy == 2) cell = {":", lc};
            }
        }
        std::string tag = "[" + std::to_string(i + 1) + "]";
        const int start = gx + (kW - static_cast<int>(tag.size())) / 2;
        for (std::size_t k = 0; k < tag.size(); ++k) {
            at(start + static_cast<int>(k), gy + 2) = {std::string(1, tag[k]), lc};
        }
    }

    // Draw placed cards in chronological placement order so upper cards cover lower corners.
    for (const auto& t : orderedTiles) {
        const Card& card = catalog.at(t.card);
        const Face& f = card.face(t.side);
        const int gx = t.where.x * kStepX;
        const int gy = t.where.y * kStepY;
        const char* bc = col ? cardBorderColor(card) : nullptr;
        const char* topH = (card.category() == CardCategory::Gold && t.side == CardSide::Front) ? hzGold : hz;

        for (int dy = 0; dy < kH; ++dy) {
            for (int dx = 0; dx < kW; ++dx) {
                at(gx + dx, gy + dy) = {" ", nullptr};
            }
        }
        at(gx, gy) = {tl, bc};
        at(gx + kW - 1, gy) = {tr, bc};
        at(gx, gy + kH - 1) = {bl, bc};
        at(gx + kW - 1, gy + kH - 1) = {br, bc};
        for (int dx = 1; dx < kW - 1; ++dx) {
            at(gx + dx, gy) = {topH, bc};
            at(gx + dx, gy + kH - 1) = {topH, bc};
        }
        for (int dy = 1; dy < kH - 1; ++dy) {
            at(gx, gy + dy) = {vt, bc};
            at(gx + kW - 1, gy + dy) = {vt, bc};
        }

        // Corners: NW, NE, SE, SW
        constexpr int cx[]{1, 7, 7, 1};
        constexpr int cy[]{1, 1, 3, 3};
        for (int i = 0; i < 4; ++i) {
            const auto& corner = f.corners[i];
            const auto s = corner.symbol;
            const char glyph = s ? symbolGlyph(*s) : corner.isHidden() ? 'x' : '.';
            at(gx + cx[i], gy + cy[i]) = {std::string(1, glyph), col && s ? symbolColor(*s) : nullptr};
        }

        // Top badge: points or back marker
        std::string badge;
        if (card.category() == CardCategory::Starter) badge = (t.side == CardSide::Front ? "SF" : "SB");
        else if (t.side == CardSide::Back) badge = "B";
        else if (const auto* bonus = card.bonus(t.side)) badge = std::to_string(bonus->printedPoints());
        if (!badge.empty() && badge.size() <= 3) {
            const int sx = gx + (kW - static_cast<int>(badge.size())) / 2;
            for (std::size_t k = 0; k < badge.size(); ++k) {
                at(sx + static_cast<int>(k), gy + 1) = {std::string(1, badge[k]), col ? kBoldYellow : nullptr};
            }
        }

        // Only the middle row is clear of overlaps across all seven interior columns.
        const auto coord = std::to_string(t.where.x) + "," + std::to_string(t.where.y);
        const bool wide = coord.size() > 3 && coord.size() <= 7 && f.centerSymbols.size() <= 3;
        const int symbolRow = gy + (wide ? 3 : 2);
        const int coordRow = gy + (wide ? 2 : 3);
        const auto& csyms = f.centerSymbols;
        if (csyms.empty() && t.side == CardSide::Front && card.kingdom()) {
            const auto symbol = toSymbol(*card.kingdom());
            const int sx = gx + (kW - 3) / 2;
            const auto color = col ? symbolColor(symbol) : nullptr;
            at(sx, symbolRow) = {"[", color};
            at(sx + 1, symbolRow) = {std::string(1, symbolGlyph(symbol)), color};
            at(sx + 2, symbolRow) = {"]", color};
        } else if (csyms.size() <= 7) {
            const int sx = gx + (kW - static_cast<int>(csyms.size())) / 2;
            for (std::size_t k = 0; k < csyms.size(); ++k) {
                at(sx + static_cast<int>(k), symbolRow) = {
                    std::string(1, symbolGlyph(csyms[k])),
                    col ? symbolColor(csyms[k]) : nullptr
                };
            }
        }

        if (coord.size() <= 3 || wide) {
            const int sx = gx + (kW - static_cast<int>(coord.size())) / 2;
            for (std::size_t k = 0; k < coord.size(); ++k) {
                at(sx + static_cast<int>(k), coordRow) = {std::string(1, coord[k]), col ? kDim : nullptr};
            }
        }
    }

    for (int y = 0; y < height; ++y) {
        output << "  ";
        int lastNonSpace = -1;
        for (int x = width - 1; x >= 0; --x) {
            if (canvas[static_cast<std::size_t>(y * width + x)].glyph != " ") {
                lastNonSpace = x;
                break;
            }
        }
        const char* activeColor = nullptr;
        for (int x = 0; x <= lastNonSpace; ++x) {
            const Cell& c = canvas[static_cast<std::size_t>(y * width + x)];
            if (col && c.color != activeColor) {
                output << (c.color ? c.color : kReset);
                activeColor = c.color;
            }
            output << c.glyph;
        }
        if (col && activeColor) output << kReset;
        output << '\n';
    }
}

void showLegend(std::ostream& output, Style style)
{
    output << "  Legend: " << (style == Style::Color
        ? "P=Plant(grn) A=Animal(cyn) F=Fungi(red) I=Insect(mag)"
        : "P=Plant A=Animal F=Fungi I=Insect")
           << " | Q=Quill K=Inkwell M=Manuscript"
           << " | .=empty x=hidden | " << (style == Style::Ascii ? "==Gold" : "═Gold") << " | [X]=front kingdom" << '\n';
}

}  // namespace codex::display
