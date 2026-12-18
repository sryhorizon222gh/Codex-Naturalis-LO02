#include "console/display.hpp"

#include "core/scoring.hpp"

#include <algorithm>
#include <limits>
#include <ostream>
#include <string>

namespace canopy::display {
namespace {

constexpr const char* kReset = "\033[0m";
constexpr const char* kDim = "\033[90m";
constexpr const char* kBoldYellow = "\033[1;33m";
constexpr const char* kBrightWhite = "\033[1;37m";

const char* symbolColor(Symbol s)
{
    switch (s) {
    case Symbol::Fern: return "\033[1;32m";    // Plant: green
    case Symbol::Rain: return "\033[1;36m";    // Animal: cyan/blue
    case Symbol::Clay: return "\033[1;31m";    // Fungi: red
    case Symbol::Wind: return "\033[1;35m";    // Insect: magenta/purple
    case Symbol::Track: return "\033[1;33m";   // Quill: gold
    case Symbol::Sketch: return "\033[1;34m";  // Inkwell: blue
    case Symbol::Call: return "\033[1;37m";    // Manuscript: white
    case Symbol::Blank: return "\033[37m";
    case Symbol::Closed: return kDim;
    }
    return "";
}

const char* cardBorderColor(const Card& card)
{
    if (card.kind == Kind::Base) return kBoldYellow;
    switch (card.habitat) {
    case Symbol::Fern: return "\033[32m";
    case Symbol::Rain: return "\033[36m";
    case Symbol::Clay: return "\033[31m";
    case Symbol::Wind: return "\033[35m";
    default: return kBrightWhite;
    }
}

char symbolGlyph(Symbol s)
{
    switch (s) {
    case Symbol::Fern: return 'P';    // Plant
    case Symbol::Rain: return 'A';    // Animal
    case Symbol::Clay: return 'F';    // Fungi
    case Symbol::Wind: return 'I';    // Insect
    case Symbol::Track: return 'Q';   // Quill
    case Symbol::Sketch: return 'K';  // Inkwell
    case Symbol::Call: return 'M';    // Manuscript
    case Symbol::Blank: return '.';
    case Symbol::Closed: return 'x';
    }
    return ' ';
}

struct Cell {
    std::string glyph = " ";
    const char* color = nullptr;
};

}  // namespace

Style& currentStyle()
{
    static Style style = Style::Ascii;
    return style;
}

bool setStyleByName(const std::string& name)
{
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

void showFace(std::ostream& output, const Card& card, Side side, std::bitset<4> covered)
{
    const auto& face = card.face(side);
    output << (side == Side::Front ? "f" : "b")
           << " [NW/NE/SE/SW ";
    for (std::size_t i = 0; i < face.ports.size(); ++i) {
        if (i != 0) output << '/';
        output << (covered.test(i) ? "covered" : baseName(face.ports[i]));
    }
    output << "; center " << baseName(face.center);
    for (auto s : face.extra) if (s != Symbol::Blank) output << "/" << baseName(s);
    output << ']';
    if (face.bonus == Bonus::Corners) output << " 2 per covered corner";
    else if (face.bonus == Bonus::Evidence) output << " 1 per visible " << baseName(face.evidence);
    else output << " +" << face.points;
    for (int i = 0; i < 4; ++i) if (face.cost[i]) output << " | needs " << face.cost[i] << " " << baseName(Symbol(i));
}

void showGoal(std::ostream& output, std::size_t id)
{
    const auto& goal = baseGoals().at(id);
    output << goal.name << " | " << goal.points << " pts/group | " << goal.description << '\n';
}

void showBoard2D(std::ostream& output, const Catalog& catalog,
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
        const char* topH = (card.kind == Kind::Survey && t.side == Side::Front) ? hzGold : hz;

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
            const Symbol s = f.ports[i];
            at(gx + cx[i], gy + cy[i]) = {std::string(1, symbolGlyph(s)), col ? symbolColor(s) : nullptr};
        }

        // Top badge: points or back marker
        std::string badge;
        if (card.kind == Kind::Base) badge = (t.side == Side::Front ? "SF" : "SB");
        else if (t.side == Side::Back) badge = "B";
        else if (f.bonus == Bonus::Corners) badge = "2c";
        else if (f.bonus == Bonus::Evidence) badge = std::string("1") + symbolGlyph(f.evidence);
        else if (f.points > 0) badge = "+" + std::to_string(f.points);
        if (!badge.empty()) {
            const int sx = gx + (kW - static_cast<int>(badge.size())) / 2;
            for (std::size_t k = 0; k < badge.size(); ++k) {
                at(sx + static_cast<int>(k), gy + 1) = {std::string(1, badge[k]), col ? kBoldYellow : nullptr};
            }
        }

        // Center permanent resources (up to 3 for starter cards)
        std::vector<Symbol> csyms;
        for (auto s : f.centers()) if (s != Symbol::Blank) csyms.push_back(s);
        if (!csyms.empty()) {
            const int sx = gx + (kW - static_cast<int>(csyms.size())) / 2;
            for (std::size_t k = 0; k < csyms.size(); ++k) {
                at(sx + static_cast<int>(k), gy + 2) = {
                    std::string(1, symbolGlyph(csyms[k])),
                    col ? symbolColor(csyms[k]) : nullptr
                };
            }
        }

        // Bottom line: compact coordinate tag (x,y) when it fits inside 5 chars
        std::string coord = std::to_string(t.where.x) + "," + std::to_string(t.where.y);
        if (coord.size() <= 5) {
            const int sx = gx + (kW - static_cast<int>(coord.size())) / 2;
            for (std::size_t k = 0; k < coord.size(); ++k) {
                at(sx + static_cast<int>(k), gy + 3) = {std::string(1, coord[k]), col ? kDim : nullptr};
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
    output << "  Legend: P=Plant A=Animal F=Fungi I=Insect | Q=Quill K=Inkwell M=Manuscript | .=open x=closed | ==Gold\n";
    (void)style;
}

}  // namespace canopy::display
