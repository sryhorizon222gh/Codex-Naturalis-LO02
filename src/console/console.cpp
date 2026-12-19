#include "achievements/tracker.hpp"
#include "console/profile_store.hpp"
#include "console/console.hpp"
#include "console/display.hpp"
#include "core/game.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <istream>
#include <limits>
#include <ostream>
#include <sstream>

namespace codex {
namespace {

std::string lower(std::string text)
{
    for (auto& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::optional<int> numberFrom(std::string_view text, int low, int high)
{
    int value = 0;
    const auto end = text.data() + text.size();
    const auto [tail, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || tail != end || value < low || value > high) return {};
    return value;
}

std::optional<CardSide> sideFrom(const std::string& text)
{
    if (text == "f") return CardSide::Front;
    if (text == "b") return CardSide::Back;
    return {};
}

std::optional<RivalDifficulty> difficulty(const std::string& text)
{
    if (text == "easy") return RivalDifficulty::Easy;
    if (text == "standard") return RivalDifficulty::Standard;
    if (text == "hard") return RivalDifficulty::Hard;
    return {};
}

std::string label(const Player& player)
{
    return player.name() + " (" + toString(player.color()) + ")";
}

void showBoard(std::ostream& out, const Game& game, std::size_t seat,
               const std::vector<Coord>& spots = {})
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
        if (seat == game.firstPlayer()) out << " [FIRST]";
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
    out << '#' << objective.id() << ' ' << objective.name() << " | " << objective.pointsPerMatch()
        << " pts/match | " << objective.description() << '\n';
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

void showTurn(std::ostream& out, const Game& game)
{
    const auto& player = game.activePlayer();
    out << "\nRound " << game.round() << " | ";
    switch (game.stage()) {
    case RoundStage::Regular: out << "Regular"; break;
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
    showMarket(out, game);
    showHand(out, game);
    if (game.canRest()) out << "No legal placement. Enter rest to end your turn.\n";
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
                << obj.matches << " matches | " << obj.points << " pts\n";
        }
    }
    out << (result.sharedVictory ? "Tie" : "Winner");
    for (auto i : result.winners) out << " | " << result.rows[i].name;
    out << '\n';
    if (result.decidedByTieBreaker)
        out << (game.rival() ? "Tie-breaker: Tybor wins ties.\n" : "Tie-breaker: higher objective points.\n");
}

void rivalTurn(std::ostream& out, Game& game)
{
    auto i = game.events().size();
    game.playRival();
    bool moved = false;
    for (; i < game.events().size(); ++i) {
        if (auto event = std::get_if<RivalMoved>(&game.events()[i])) {
            const auto& move = event->move;
            out << "Tybor took " << game.catalog().at(move.cardId).name() << " from "
                << toString(move.source) << " | " << explainDecision(move.decision)
                << " | +" << move.points << " pts\n";
            moved = true;
        }
    }
    if (!moved) out << "Tybor rested (no visible cards).\n";
}

struct Preview {
    CardId id = 0;
    CardSide side = CardSide::Front;
    std::vector<Coord> spots;
};

Preview listSpots(std::ostream& out, const Game& game, CardId id, CardSide side)
{
    Preview cache{id, side, {}};
    const auto& board = game.activePlayer().board();
    const auto positions = board.previews(game.catalog(), id, side);
    if (positions.empty()) {
        const auto& cost = game.catalog().at(id).cost(side);
        const auto visible = board.visibleCounts(game.catalog());
        if (!visible.contains(cost)) {
            out << "Gold cost unmet. Missing";
            for (auto [symbol, count] : cost) {
                const int missing = count - visible.count(symbol);
                if (missing > 0) out << " | " << missing << ' ' << toString(symbol);
            }
            out << '\n';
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
            << preview.points << " pts, covers " << preview.covered.size() << '\n';
    }
    return cache;
}

using namespace achievements;

enum class Navigation { Menu, Quit };

class Console {
public:
    Console(std::istream& input, std::ostream& output, ProfileStore& store, AchievementProfile profile)
        : in(input), out(output), store_(store),
          tracker_(StandardAchievementFactory{}.createCatalog(), std::move(profile)) {}
    void flush();
    void menu(std::uint32_t& seed, RuleConfig rules);

private:
    std::string read(const std::string& prompt);
    bool common(const std::string& line);
    std::vector<PlayerConfig> players(int count);
    void play(Game& game);
    void place(Game& game);
    void draw(Game& game);
    void setup(Game& game);
    void wait(const std::string& prompt);

    void showAchievements();
    void announce(const std::vector<UnlockNotice>& notices);
    void sync(const Game& game) { announce(tracker_.observe(game)); }

    std::istream& in;
    std::ostream& out;
    ProfileStore& store_;
    AchievementTracker tracker_;
    bool saveWarned_ = false;
};

const char* separator()
{
    return display::currentStyle() == display::Style::Ascii ? " - " : " — ";
}

void Console::flush()
{
    if (!tracker_.isDirty()) return;
    const auto error = store_.save(serializeSnapshot(tracker_.profile().save()));
    if (error.empty()) tracker_.consumeDirty();
    else if (!saveWarned_) {
        out << "Warning: could not save achievements (" << error << ").\n";
        saveWarned_ = true;
    }
}

void Console::announce(const std::vector<UnlockNotice>& notices)
{
    const bool color = display::currentStyle() == display::Style::Color;
    for (const auto& item : notices) {
        if (color) out << "\033[1;33m";
        out << "[*] Achievement Unlocked: " << item.name << separator() << item.description;
        if (color) out << "\033[0m";
        out << '\n';
    }
    if (!notices.empty()) flush();
}

void Console::showAchievements()
{
    const auto& profile = tracker_.profile();
    const auto& catalog = tracker_.catalog();
    const auto count = std::count_if(catalog.begin(), catalog.end(),
        [&](const auto& item) { return profile.isUnlocked(item.id()); });
    out << "\nAchievements (" << count << "/" << catalog.size() << " unlocked)\n";
    using Category = AchievementCategory;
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

std::string Console::read(const std::string& prompt)
{
    out << prompt << std::flush;
    std::string line;
    if (!std::getline(in, line)) throw Navigation::Quit;
    const auto first = line.find_first_not_of(" \t\r\n\v\f");
    if (first == std::string::npos) return {};
    return line.substr(first, line.find_last_not_of(" \t\r\n\v\f") - first + 1);
}

bool Console::common(const std::string& line)
{
    std::istringstream command(line);
    std::string verb;
    command >> verb;
    if (line == "ach" || line == "achievements") {
        showAchievements();
    } else if (verb == "style") {
        std::string name;
        std::getline(command, name);
        if (display::setStyleByName(name))
            out << "Style: " << display::styleName(display::currentStyle()) << '\n';
        else out << "Use style color, style unicode or style ascii.\n";
    } else if (line == "help" || line == "?") {
        out << "1 vs Tybor (easy/standard/hard) or 2-4 local players. Choose a name and pawn color.\n"
               "Choose Starter front (f) or back (b), then secret objective 1 or 2.\n"
               "l ID f|b       List legal spots for a hand card by ID\n"
               "p #N or p N    Place at spot N from the last list\n"
               "p ID f|b X Y   Place directly (x right, y down)\n"
               "rest           End turn if no placement is legal\n"
               "Draw 1-6       Select a market source when prompted\n"
               "boards | show or redraw | style color|unicode|ascii | help or ? | menu | q or quit\n"
               "ach or achievements - Show achievements\n";
    } else if (line == "menu" || line == "q" || line == "quit") {
        const bool menuRequested = line == "menu";
        const auto answer = lower(read(menuRequested ? "Return to main menu? [y/N] > " : "Quit game? [y/N] > "));
        if (answer == "y" || answer == "yes") throw menuRequested ? Navigation::Menu : Navigation::Quit;
    } else {
        return false;
    }
    return true;
}

std::vector<PlayerConfig> Console::players(int count)
{
    std::vector<PlayerConfig> list;
    constexpr PawnColor colors[]{PawnColor::Red, PawnColor::Blue, PawnColor::Green, PawnColor::Yellow};
    out << "Use /cancel or /quit to return to the main menu.\n";
    while (static_cast<int>(list.size()) < count) {
        auto name = read("Player " + std::to_string(list.size() + 1) + " name > ");
        const auto key = lower(name);
        if (key == "/cancel" || key == "/quit") throw Navigation::Menu;
        if (name.empty() || name.size() > 60 ||
            std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; })) {
            out << "Enter a name of 1 to 60 bytes without control characters.\n";
            continue;
        }
        if (count == 1 && key == "tybor") {
            out << "Tybor is reserved for the solo rival.\n";
            continue;
        }
        if (std::any_of(list.begin(), list.end(), [&](const auto& p) { return lower(p.name) == key; })) {
            out << "Duplicate name. Choose another name.\n";
            continue;
        }
        std::vector<PawnColor> available;
        out << "Available colors";
        for (auto color : colors) {
            if (std::any_of(list.begin(), list.end(), [&](const auto& p) { return p.color == color; })) continue;
            available.push_back(color);
            out << " | " << static_cast<int>(color) + 1 << ' ' << toString(color);
        }
        out << '\n';
        for (;;) {
            const auto choice = lower(read("Pawn color (Enter for first available) > "));
            if (choice == "/cancel" || choice == "/quit") throw Navigation::Menu;
            auto it = std::find_if(available.begin(), available.end(), [&](PawnColor color) {
                return choice.empty() || choice == lower(toString(color)) ||
                       choice == std::to_string(static_cast<int>(color) + 1);
            });
            if (it != available.end()) {
                list.push_back({name, *it});
                break;
            }
            out << "Invalid or already taken color. Choose an available number or name.\n";
        }
    }
    return list;
}

void Console::wait(const std::string& prompt)
{
    for (;;) {
        const auto choice = lower(read(prompt));
        if (choice.empty()) return;
        if (choice == "q" || choice == "quit") throw Navigation::Quit;
        out << "Press Enter or type q to quit.\n";
    }
}

void Console::setup(Game& game)
{
    const auto& player = game.activePlayer();
    const bool starter = game.phase() == Phase::SetupStarter;
    if (starter) {
        showBoth(out, game.catalog().at(player.starterCard()));
    } else {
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
    for (;;) {
        const auto line = lower(read(starter ? label(player) + " - choose starter side [f/b] (help/menu/q) > "
                                             : "Choose secret objective [1/2] (help/menu/q) > "));
        if (common(line)) continue;
        ActionResult action;
        if (starter) {
            const auto side = sideFrom(line);
            if (!side) {
                out << "Choose f for front or b for back.\n";
                continue;
            }
            action = game.chooseStarterSide(game.actor(), *side);
        } else {
            const auto choice = numberFrom(line, 1, 2);
            if (!choice) {
                out << "Choose secret objective 1 or 2.\n";
                continue;
            }
            action = game.chooseSecretObjective(game.actor(), *choice - 1);
        }
        if (action) return;
        out << action.error << '\n';
    }
}

void Console::place(Game& game)
{
    showTurn(out, game);
    Preview cache;
    const int limit = Board::kBoardLimit;
    for (;;) {
        const auto line = lower(read("Place (l/p/rest/boards/show/help/menu/q) > "));
        if (common(line)) continue;
        if (line == "boards") {
            showScores(out, game, true);
            continue;
        }
        if (line == "show" || line == "redraw") {
            showTurn(out, game);
            continue;
        }
        if (line == "rest") {
            const auto action = game.rest(game.actor());
            if (action) return;
            out << action.error << '\n';
            continue;
        }

        std::istringstream command(line);
        std::vector<std::string> words;
        for (std::string word; command >> word;) words.push_back(word);
        CardId id;
        CardSide side;
        Coord where;
        if (words.size() == 2 && words[0] == "p") {
            if (cache.spots.empty()) {
                out << "No preview cached. Use l ID f|b first.\n";
                continue;
            }
            std::string_view index = words[1];
            if (index.front() == '#') index.remove_prefix(1);
            const auto n = numberFrom(index, 1, static_cast<int>(cache.spots.size()));
            if (!n) {
                out << "Preview index out of range.\n";
                continue;
            }
            id = cache.id;
            side = cache.side;
            where = cache.spots[*n - 1];
        } else if ((words.size() == 3 && words[0] == "l") || (words.size() == 5 && words[0] == "p")) {
            if (words[0] == "l") cache = {};
            const auto card = numberFrom(words[1], 1, std::numeric_limits<int>::max());
            const auto face = sideFrom(words[2]);
            if (!card || !game.activePlayer().hasCardInHand(*card) || !face) {
                out << "Use a card ID from your hand and side f or b.\n";
                continue;
            }
            id = *card;
            side = *face;
            if (words[0] == "l") {
                cache = listSpots(out, game, id, side);
                continue;
            }
            const auto x = numberFrom(words[3], -limit, limit);
            const auto y = numberFrom(words[4], -limit, limit);
            if (!x || !y) {
                out << "Invalid coordinates. Use integers from " << -limit << " to " << limit << ".\n";
                continue;
            }
            where = {*x, *y};
        } else {
            out << "Use l ID f|b, p ID f|b X Y or p #N. Type help for commands.\n";
            continue;
        }
        const auto action = game.place(game.actor(), id, side, where);
        if (action) {
            out << "Placed " << game.catalog().at(id).name() << " | +" << action.points << " pts\n";
            return;
        }
        auto message = action.error;
        const auto pos = message.find("closed");
        if (pos != std::string::npos) message.replace(pos, 6, "hidden");
        out << message << '\n';
    }
}

void Console::draw(Game& game)
{
    for (;;) {
        showMarket(out, game);
        const auto line = lower(read("Draw [1-6] (help/menu/q) > "));
        if (common(line)) continue;
        const auto source = numberFrom(line, 1, 6);
        if (!source) {
            out << "Choose a market source from 1 to 6.\n";
            continue;
        }
        const auto action = game.draw(game.actor(), kAllDrawSources[*source - 1]);
        if (!action) {
            out << action.error << '\n';
            continue;
        }
        out << "You drew ";
        display::showCard(out, game.catalog().at(*action.card));
        out << '\n';
        if (game.phase() != Phase::Finished) sync(game);
        if (!game.rival()) wait("Press Enter to end turn > ");
        return;
    }
}

void Console::play(Game& game)
{
    announce(tracker_.beginMatch(game));
    out << "First player: " << label(game.playerAt(game.firstPlayer())) << '\n';
    if (const auto* rival = game.rival()) {
        out << "Tybor difficulty: " << rival->difficultyLabel()
            << " | starting resources: " << rival->draftedCards().size()
            << " | starting score: +" << rival->startingScore() << '\n';
    }
    for (;;) {
        if (!game.rival() && (game.phase() == Phase::SetupObjective || game.phase() == Phase::Place)) {
            out << std::string(60, '\n');
            wait("Press Enter when " + game.activePlayer().name() + " is ready (or q to quit) > ");
        }
        switch (game.phase()) {
        case Phase::SetupStarter:
        case Phase::SetupObjective: setup(game); break;
        case Phase::Place: place(game); break;
        case Phase::Draw: draw(game); continue;
        case Phase::Rival: rivalTurn(out, game); break;
        case Phase::Finished:
            showResult(out, game);
            sync(game);
            if (!tracker_.matchUnlocks().empty()) {
                out << "New achievements this game: " << tracker_.matchUnlocks().size() << '\n';
                for (const auto& item : tracker_.matchUnlocks()) out << "- " << item.name << '\n';
            }
            flush();
            wait("Press Enter for main menu or q to quit > ");
            return;
        }
        if (game.phase() != Phase::Finished) sync(game);
    }
}

void Console::menu(std::uint32_t& seed, RuleConfig rules)
{
    out << "\nCodex Naturalis v3.1\n1 vs Tybor (easy/standard/hard) | 2-4 local players | style color|unicode|ascii | ach\n";
    const auto line = lower(read("Players [1-4] (help/q) > "));
    if (line == "q" || line == "quit") throw Navigation::Quit;
    if (line == "menu" || common(line)) return;
    auto count = numberFrom(line, 1, 4);
    auto level = difficulty(line);
    if (level || line == "tybor") count = 1;
    if (!count) {
        out << "Enter a player count from 1 to 4.\n";
        return;
    }
    if (*count == 1) {
        while (!level) {
            const auto choice = lower(read("Tybor difficulty [easy/standard/hard] (default: standard, /cancel) > "));
            if (choice == "/cancel" || choice == "/quit" || choice == "menu") throw Navigation::Menu;
            if (choice == "q" || choice == "quit") throw Navigation::Quit;
            level = difficulty(choice.empty() ? "standard" : choice);
            if (!level) out << "Invalid difficulty. Choose easy, standard, hard, or /cancel.\n";
        }
        rules.rivalDifficulty = *level;
    }
    auto configs = players(*count);
    Game game(std::move(configs), seed++, rules);
    play(game);
}

}  // namespace

int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed, RuleConfig rules)
{
    achievements::MemoryProfileStore store;
    return runConsole(input, output, seed, store, rules);
}

int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed,
               achievements::ProfileStore& store, RuleConfig rules)
{
    const auto load = store.load();
    achievements::AchievementProfile profile;
    if (!load.error.empty())
        output << "Warning: could not load achievements (" << load.error << "). Starting with an empty profile.\n";
    else if (load.found) profile.restore(achievements::deserializeSnapshot(load.data));
    Console console(input, output, store, std::move(profile));
    for (;;) {
        try {
            console.menu(seed, rules);
        } catch (Navigation destination) {
            console.flush();
            if (destination == Navigation::Quit) return 0;
        }
    }
}

}  // namespace codex
