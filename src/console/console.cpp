#include "console/match_store.hpp"
#include "session/session.hpp"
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
#include <string_view>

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
    display::showPattern(out, objective.pattern());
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

void showTurn(std::ostream& out, const Game& game, bool includeMarket = true)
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
    if (includeMarket) showMarket(out, game);
    showHand(out, game);
    if (game.canRest()) out << "No legal placement. Enter rest to end your turn.\n";
}

bool showInfo(std::ostream& out, const Game& game, const std::string& line, bool includeMarket)
{
    if (line == "boards") showScores(out, game, true);
    else if (line == "show" || line == "redraw") showTurn(out, game, includeMarket);
    else if (line == "hand") showHand(out, game);
    else if (line == "goals") {
        showPublic(out, game);
        out << "Secret Objective\n";
        showObjective(out, game.objectives().at(*game.activePlayer().secretObjective()));
    } else return false;
    return true;
}

}  // namespace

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
    if (result.decidedByTieBreaker) {
        if (game.rival()) out << "Tie-breaker: " << result.rows[result.winners.front()].name << " wins ties.\n";
        else out << "Tie-breaker: higher objective points.\n";
    }
}

void rivalTurn(std::ostream& out, const Game& game, std::size_t i)
{
    const auto rname = game.rival()->name();
    bool moved = false;
    for (; i < game.events().size(); ++i) {
        if (auto d = std::get_if<CardDrawn>(&game.events()[i]); d && d->seat == 1 &&
            (d->source == DrawSource::ResourceDeck || d->source == DrawSource::GoldDeck)) {
            int pts = 0;
            if (i + 1 < game.events().size()) {
                auto points = std::get_if<PointsEarned>(&game.events()[i + 1]);
                if (points && points->seat == 1) pts = points->points;
            }
            out << rname << " drew a hidden card from " << toString(d->source) << " | +" << pts << " pts\n";
            moved = true;
        } else if (auto event = std::get_if<RivalMoved>(&game.events()[i])) {
            const auto& move = event->move;
            out << rname << " took " << game.catalog().at(move.cardId).name() << " from "
                << toString(move.source) << " | " << explainDecision(move.decision)
                << " | +" << move.points << " pts\n";
            moved = true;
        }
    }
    if (!moved) out << rname << " rested (no visible cards).\n";
}

namespace {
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

using session::MatchSession;
enum class CommandResult { Unknown, Stay, Changed };

class Console {
public:
    Console(std::istream& input, std::ostream& output, ProfileStore& store, AchievementProfile profile,
            session::MatchStore& matches, ConsoleConfig config)
        : in(input), out(output), store_(store),
          tracker_(StandardAchievementFactory{}.createCatalog(), std::move(profile)),
          defaults_(config), matchStore_(matches) {}
    void flush();
    void menu(std::uint32_t& seed);

private:
    std::string read(const std::string& prompt);
    bool common(const std::string& line);
    std::vector<PlayerConfig> players(int count, std::string_view rivalName = "Tybor");
    void play(MatchSession match, bool loaded);
    void place(MatchSession& match);
    bool draw(MatchSession& match);
    void setup(MatchSession& match);
    void wait(const std::string& prompt);

    void showAchievements();
    void announce(const std::vector<UnlockNotice>& notices);
    void sync(MatchSession& match, bool fresh = false, bool loaded = false);
    void showRules(const RuleConfig& rules, const char* expansion);
    void rulesCommand(const std::string& line);
    bool askUndoConsent(const std::vector<PlayerConfig>& configs);
    void showSaves();
    void save(const MatchSession& match, const std::string& name);
    std::optional<MatchSession> loadSession(std::string_view name);
    void replaySession(std::string_view title, MatchSession viewer);
    CommandResult sessionCommand(const std::string& line, MatchSession* match);

    std::istream& in;
    std::ostream& out;
    ProfileStore& store_;
    AchievementTracker tracker_;
    ConsoleConfig defaults_;
    session::MatchStore& matchStore_;
    std::size_t lastRevision_ = 0;
    std::optional<MatchSession> pendingLoad;
    std::vector<std::string> soloNotes_;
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
               "boards | hand | goals | show or redraw | style color|unicode|ascii | help or ? | menu | q or quit\n"
               "undo | redo    Always enabled vs Tybor. All 2-4 local players must agree before play.\n"
               "save [name] | load [name] | saves | delete <name> | replay [name] | rules (main menu)\n"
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

std::vector<PlayerConfig> Console::players(int count, std::string_view rivalName)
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
        if (count == 1 && key == lower(std::string(rivalName))) {
            out << rivalName << " is reserved for the solo rival.\n";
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
        if (choice == "q" || choice == "quit") {
            common(choice);
            continue;
        }
        out << "Press Enter or type q to quit.\n";
    }
}

const char* phaseName(Phase phase)
{
    switch (phase) {
    case Phase::SetupStarter: return "SetupStarter";
    case Phase::SetupObjective: return "SetupObjective";
    case Phase::Place: return "Place";
    case Phase::Draw: return "Draw";
    case Phase::Rival: return "Rival";
    case Phase::Finished: return "Finished";
    }
    return "Unknown";
}

void Console::sync(MatchSession& match, bool fresh, bool loaded)
{
    if (fresh) {
        announce(tracker_.beginMatch(match.game()));
        lastRevision_ = match.revision();
        return;
    }
    if (loaded || lastRevision_ != match.revision()) {
        const bool branch = !loaded && match.hasPendingBranch();
        tracker_.resync(match.game(), branch ? match.branchEventStart() : match.committedEventCount(), loaded);
        lastRevision_ = match.revision();
        if (branch) {
            announce(tracker_.observe(match.game(), false));
            match.clearPendingBranch();
        }
    }
    if (match.hasUncommittedActions()) {
        announce(tracker_.observe(match.game()));
        match.markCommitted();
    }
}

bool Console::askUndoConsent(const std::vector<PlayerConfig>& configs)
{
    for (const auto& p : configs) {
        for (;;) {
            const auto answer = lower(read("Allow undo/redo? " + p.name + " (" + toString(p.color) +
                                           ") agrees [y/N] (/cancel) > "));
            if (answer == "/cancel" || answer == "/quit" || answer == "menu") throw Navigation::Menu;
            if (answer == "q" || answer == "quit") throw Navigation::Quit;
            if (answer == "yes" || answer == "y") break;
            if (answer.empty() || answer == "n" || answer == "no") {
                out << "Undo/redo disabled (declined by " << p.name << ").\n";
                return false;
            }
            out << "Enter y or n, or /cancel.\n";
        }
    }
    out << "Undo/redo enabled (all players agreed).\n";
    return true;
}

void Console::showSaves()
{
    const auto list = matchStore_.list();
    if (!list.error.empty()) out << "Could not list saves (" << list.error << ").\n";
    else if (list.names.empty()) out << "No saved matches.\n";
    else out << "Saved matches\n";
    for (const auto& name : list.names) {
        const auto data = matchStore_.load(name);
        const auto parsed = session::deserializeRecord(data.data);
        out << "  " << name << " | ";
        if (!data.found || !data.error.empty() || !parsed.record) out << "invalid save\n";
        else {
            const auto& rec = *parsed.record;
            for (std::size_t i = 0; i < rec.players.size(); ++i)
                out << (i ? ", " : "") << rec.players[i].name;
            out << " | " << toString(rec.config.expansion);
            if (rec.players.size() == 1)
                out << " (" << lower(toString(rec.config.rules.rivalDifficulty)) << ")";
            out << " | " << rec.players.size() << "p | step "
                << rec.cursor << "/" << rec.actions.size() << '\n';
        }
    }
}

std::optional<MatchSession> Console::loadSession(std::string_view name)
{
    if (!session::isValidSaveName(name)) {
        out << "Invalid save name. Use 1-40 letters, digits, '-' or '_'.\n";
        return {};
    }
    const auto data = matchStore_.load(name);
    std::string error = data.error;
    if (error.empty()) {
        if (!data.found) {
            out << "Save '" << name << "' not found.\n";
            return {};
        }
        auto parsed = session::deserializeRecord(data.data);
        if (parsed.record) {
            auto loaded = MatchSession::fromRecord(std::move(*parsed.record));
            if (loaded.session) return std::move(loaded.session);
            error = loaded.error;
        } else error = parsed.error;
    }
    out << "Could not load match '" << name << "' (" << error << ").\n";
    return {};
}

void Console::save(const MatchSession& match, const std::string& name)
{
    flush();
    const auto error = matchStore_.save(name, session::serializeRecord(match.toRecord()));
    if (error.empty()) out << "Saved match '" << name << "'.\n";
    else out << "Could not save match '" << name << "' (" << error << ").\n";
}

CommandResult Console::sessionCommand(const std::string& line, MatchSession* match)
{
    std::istringstream input(line);
    std::string verb, name, extra;
    input >> verb >> name;
    if (verb == "delete") {
        if (name.empty() || input >> extra) out << "Use: delete <name>\n";
        else if (!session::isValidSaveName(name))
            out << "Invalid save name. Use 1-40 letters, digits, '-' or '_'.\n";
        else {
            const auto answer = lower(read("Delete save '" + name + "'? [y/N] > "));
            if (answer == "y" || answer == "yes") {
                const auto error = matchStore_.remove(name);
                if (error.empty()) out << "Deleted save '" << name << "'.\n";
                else out << "Could not delete save '" << name << "' (" << error << ").\n";
            }
        }
        return CommandResult::Stay;
    }
    const bool history = verb == "undo" || verb == "redo";
    const bool named = verb == "load" || verb == "replay" || (match && verb == "save");
    if (!named && verb != "saves" && !(match && history)) return CommandResult::Unknown;
    if ((!named && !name.empty()) || input >> extra) {
        out << "Use: " << verb << (named ? " [name]" : "") << '\n';
    } else if (history) {
        if (!match->undoAllowed())
            out << "Undo/redo is disabled for this match (not agreed before start).\n";
        else if (verb == "undo" ? match->undo() : match->redo()) {
            const auto& g = match->game();
            out << (verb == "undo" ? "Undid last action" : "Redid action")
                << " (Round " << g.round() << ", " << phaseName(g.phase()) << ").\n";
            soloNotes_.clear();
            return CommandResult::Changed;
        } else out << "Nothing to " << verb << ".\n";
    } else if (verb == "saves") showSaves();
    else if (verb == "replay" && match && name.empty()) replaySession("current match", match->clone());
    else {
        if (name.empty()) name = "quicksave";
        if (verb == "save") save(*match, name);
        else if (auto loaded = loadSession(name)) {
            if (verb == "replay") replaySession(name, std::move(*loaded));
            else if (loaded->game().phase() == Phase::Finished) {
                if (!match) showResult(out, loaded->game());
                out << "Match '" << name << "' is already finished. Use replay " << name << " to inspect it.\n";
            } else if (!match) play(std::move(*loaded), true);
            else {
                const auto answer = lower(read("Discard current match and load '" + name + "'? [y/N] > "));
                if (answer == "y" || answer == "yes") {
                    flush();
                    pendingLoad = std::move(loaded);
                    soloNotes_.clear();
                    return CommandResult::Changed;
                }
            }
        }
    }
    return CommandResult::Stay;
}

void Console::replaySession(std::string_view title, MatchSession viewer)
{
    auto renderFrame = [&] {
        const auto& g = viewer.game();
        out << "\nReplay: " << title << " | Step " << viewer.cursor() << "/" << viewer.actionCount()
            << " | " << displayName(viewer.config().expansion) << " | Round " << g.round()
            << " | " << phaseName(g.phase()) << '\n';
        if (viewer.cursor()) out << "Action #" << viewer.cursor() << ": "
            << viewer.actionAt(viewer.cursor() - 1).describe(viewer.players()) << '\n';
        showScores(out, g, false);
        showBoard(out, g, g.phase() == Phase::Finished || g.phase() == Phase::Rival ? 0 : g.actor());
        if (g.phase() == Phase::Finished) showResult(out, g);
    };
    viewer.seek(0);
    renderFrame();
    for (;;) {
        const auto line = lower(read("Replay [n/p/g N/start/end/boards/log/help/q] > "));
        std::istringstream input(line);
        std::string verb, arg, extra;
        input >> verb >> arg;
        auto step = viewer.cursor();
        if (line == "q" || line == "quit" || line == "exit") return;
        if (line.empty() || line == "n" || line == "next") {
            if (step == viewer.actionCount()) {
                out << "Already at the last step.\n";
                continue;
            }
            ++step;
        } else if (line == "p" || line == "prev" || line == "b") {
            if (!step) {
                out << "Already at step 0.\n";
                continue;
            }
            --step;
        } else if (line == "start") step = 0;
        else if (line == "end") step = viewer.actionCount();
        else if (verb == "g" || verb == "goto") {
            const auto end = arg.data() + arg.size();
            const auto [tail, ec] = std::from_chars(arg.data(), end, step);
            if (ec != std::errc{} || tail != end || step > viewer.actionCount() || input >> extra) {
                out << "Enter a step from 0 to " << viewer.actionCount() << ".\n";
                continue;
            }
        } else if (verb == "style") {
            if (input >> extra || !display::setStyleByName(arg)) {
                out << "Use style color, style unicode or style ascii.\n";
                continue;
            }
            out << "Style: " << display::styleName(display::currentStyle()) << '\n';
            renderFrame();
            continue;
        } else {
            if (line == "boards") showScores(out, viewer.game(), true);
            else if (line == "log") {
                if (!viewer.actionCount()) out << "No actions recorded.\n";
                for (std::size_t i = 1; i <= viewer.actionCount(); ++i)
                    out << (i == step ? "> " : "  ") << i << ". "
                        << viewer.actionAt(i - 1).describe(viewer.players()) << '\n';
            } else if (line == "help" || line == "?")
                out << "Enter/n next | p previous | g N | start | end | boards | log | style color|unicode|ascii | q exit replay\n";
            else out << "Unknown replay command. Type help for commands.\n";
            continue;
        }
        viewer.seek(step);
        renderFrame();
    }
}

void Console::rulesCommand(const std::string& line)
{
    std::istringstream input(line);
    std::string key, arg, extra;
    input >> key;
    if (key == "rules") input >> key;
    if (input >> arg && !(input >> extra)) {
        if (key == "target") {
            if (auto score = numberFrom(arg, 1, std::numeric_limits<int>::max())) {
                defaults_.rules.triggerScore = *score;
                out << "Target score: " << *score << '\n';
                return;
            }
        } else if (key == "final-draw" && (arg == "on" || arg == "off")) {
            defaults_.rules.drawOnFinalRound = arg == "on";
            out << "Final round draw: " << arg << '\n';
            return;
        } else if (key == "expansion") {
            if (auto id = expansions::expansionFrom(arg)) {
                defaults_.expansion = *id;
                out << "Expansion: " << displayName(*id) << " (" << toString(*id) << ")\n";
                return;
            }
        }
    }
    showRules(defaults_.rules, toString(defaults_.expansion));
    out << "Use: rules target <N> | rules final-draw on|off | rules expansion standard|chronicles\n";
}

void Console::showRules(const RuleConfig& rules, const char* expansion)
{
    out << "Rules: target " << rules.triggerScore << " | final draw "
        << (rules.drawOnFinalRound ? "on" : "off") << " | expansion " << expansion << '\n';
}

void Console::setup(MatchSession& match)
{
    const auto& game = match.game();
    const auto& player = game.activePlayer();
    const bool starter = game.phase() == Phase::SetupStarter;
    if (starter) {
        showMarket(out, game);
        const auto& card = game.catalog().at(player.starterCard());
        display::showCard(out, card);
        out << " (center symbols)\n    ";
        display::showCardFace(out, card, CardSide::Back);
        out << " (4 kingdom corners)\n";
    } else {
        out << "Starter | ";
        display::showCardFace(out, game.catalog().at(player.starterCard()), *player.starterSide());
        out << '\n';
        showMarket(out, game);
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
        const auto result = sessionCommand(line, &match);
        if (result == CommandResult::Stay) continue;
        if (result == CommandResult::Changed) return;
        ActionResult action;
        if (starter) {
            const auto side = sideFrom(line);
            if (!side) {
                out << "Choose f for front or b for back.\n";
                continue;
            }
            action = match.chooseStarterSide(game.actor(), *side);
        } else {
            const auto choice = numberFrom(line, 1, 2);
            if (!choice) {
                out << "Choose secret objective 1 or 2.\n";
                continue;
            }
            action = match.chooseSecretObjective(game.actor(), *choice - 1);
        }
        if (action) return;
        out << action.error << '\n';
    }
}

void Console::place(MatchSession& match)
{
    const auto& game = match.game();
    showTurn(out, game);
    if (!soloNotes_.empty()) {
        out << "Since last turn\n";
        for (const auto& line : soloNotes_) out << "  " << line << '\n';
        soloNotes_.clear();
    }
    Preview cache;
    const int limit = Board::kBoardLimit;
    for (;;) {
        const auto line = lower(read("Place (l/p/rest/boards/show/help/menu/q) > "));
        if (common(line)) continue;
        const auto result = sessionCommand(line, &match);
        if (result == CommandResult::Stay) continue;
        if (result == CommandResult::Changed) return;
        if (showInfo(out, game, line, true)) continue;
        if (line == "rest") {
            const auto action = match.rest(game.actor());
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
        const auto action = match.place(game.actor(), id, side, where);
        if (action) {
            out << "Placed " << game.catalog().at(id).name() << " | +" << action.points << " pts\n";
            return;
        }
        out << action.error << '\n';
    }
}

bool Console::draw(MatchSession& match)
{
    const auto& game = match.game();
    out << "Visible symbols";
    showSymbols(out, game.activePlayer().board().visibleCounts(game.catalog()));
    for (;;) {
        showMarket(out, game);
        const auto line = lower(read("Draw [1-6] (boards/show/help/menu/q) > "));
        if (common(line)) continue;
        const auto result = sessionCommand(line, &match);
        if (result == CommandResult::Stay) continue;
        if (result == CommandResult::Changed) return false;
        if (showInfo(out, game, line, false)) continue;
        const auto source = numberFrom(line, 1, 6);
        if (!source) {
            out << "Choose a market source from 1 to 6.\n";
            continue;
        }
        const auto action = match.draw(game.actor(), kAllDrawSources[*source - 1]);
        if (!action) {
            out << action.error << '\n';
            continue;
        }
        out << "You drew ";
        display::showCard(out, game.catalog().at(*action.card));
        out << '\n';
        if (game.phase() != Phase::Finished) sync(match);
        if (game.rival())
            soloNotes_.push_back("Drew #" + std::to_string(*action.card) + " " + game.catalog().at(*action.card).name());
        else wait("Press Enter to end turn > ");
        return true;
    }
}

void Console::play(MatchSession match, bool loaded)
try {
    std::optional<std::size_t> lastHumanActor;
    bool starting = true;
    bool announcedFirst = false;
    for (;;) {
        if (pendingLoad) {
            match = std::move(*pendingLoad);
            pendingLoad.reset();
            loaded = starting = true;
        }
        const auto& game = match.game();
        if (starting) {
            soloNotes_.clear();
            sync(match, !loaded, loaded);
            announcedFirst = game.phase() != Phase::SetupStarter && game.phase() != Phase::SetupObjective;
            if (announcedFirst) out << "First player: " << label(game.playerAt(game.firstPlayer())) << '\n';
            showRules(match.config().rules, displayName(match.config().expansion));
            if (const auto* rival = game.rival()) {
                out << rival->name() << " difficulty: " << rival->difficultyLabel();
                if (!loaded)
                    out << " | starting resources: " << rival->startingResourceCount()
                        << " | starting score: +" << rival->startingScore() << '\n';
                else
                    out << " | drafted cards: " << rival->draftedCards().size()
                        << " | score: " << rival->score() << '\n';
            } else out << "Undo/redo: " << (match.undoAllowed() ? "enabled" : "disabled") << '\n';
            starting = false;
            lastHumanActor.reset();
        }
        if (!announcedFirst && game.phase() != Phase::SetupStarter && game.phase() != Phase::SetupObjective) {
            out << "First player: " << label(game.playerAt(game.firstPlayer())) << '\n';
            announcedFirst = true;
        }
        if (!game.rival() && (game.phase() == Phase::SetupObjective || game.phase() == Phase::Place ||
            (game.phase() == Phase::Draw && lastHumanActor && *lastHumanActor != game.actor()))) {
            out << std::string(60, '\n');
            wait("Press Enter when " + game.activePlayer().name() + " is ready (or q to quit) > ");
        }
        if (game.phase() != Phase::Rival && game.phase() != Phase::Finished)
            lastHumanActor = game.actor();
        switch (game.phase()) {
        case Phase::SetupStarter:
        case Phase::SetupObjective: setup(match); break;
        case Phase::Place: place(match); break;
        case Phase::Draw: if (draw(match)) continue; break;
        case Phase::Rival: {
            const auto start = game.events().size();
            match.playRival();
            std::ostringstream note;
            rivalTurn(note, game, start);
            out << note.str();
            std::istringstream lines(note.str());
            for (std::string line; std::getline(lines, line); )
                if (!line.empty()) soloNotes_.push_back(line);
            break;
        }
        case Phase::Finished:
            soloNotes_.clear();
            showResult(out, game);
            sync(match);
            if (!tracker_.matchUnlocks().empty()) {
                out << "New achievements this game: " << tracker_.matchUnlocks().size() << '\n';
                for (const auto& item : tracker_.matchUnlocks()) out << "- " << item.name << '\n';
            }
            flush();
            for (;;) {
                const auto line = lower(read("Press Enter for main menu, save [name], replay, boards, ach, or q to quit > "));
                if (line.empty()) return;
                if (line == "q" || line == "quit") throw Navigation::Quit;
                std::istringstream input(line);
                std::string verb, name, extra;
                input >> verb >> name;
                if (verb == "save" && !(input >> extra)) save(match, name.empty() ? "quicksave" : name);
                else if (line == "replay") replaySession("current match", match.clone());
                else if (line == "boards") showScores(out, game, true);
                else if (line == "ach" || line == "achievements") showAchievements();
                else out << "Press Enter or use save [name], replay, boards, ach, or q.\n";
            }
        }
        if (!pendingLoad && match.game().phase() != Phase::Finished) sync(match);
    }
}
catch (Navigation) {
    soloNotes_.clear();
    throw;
}

void Console::menu(std::uint32_t& seed)
{
    out << "\nCodex Naturalis v3.2.1\n1 vs Tybor (easy/standard/hard) | 2-4 local players | rules | load | saves | delete <name> | replay | style | ach\n";
    showRules(defaults_.rules, toString(defaults_.expansion));
    const auto line = lower(read("Players [1-4] (help/q) > "));
    if (line == "q" || line == "quit") throw Navigation::Quit;
    if (line == "menu" || common(line)) return;
    if (sessionCommand(line, nullptr) != CommandResult::Unknown) return;
    const auto verb = line.substr(0, line.find_first_of(" \t"));
    if (verb == "rules" || verb == "target" || verb == "final-draw" || verb == "expansion")
        return rulesCommand(line);
    auto rules = defaults_.rules;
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
    session::MatchConfig config{rules, defaults_.expansion, true};
    if (configs.size() > 1) config.undoAllowed = askUndoConsent(configs);
    play(MatchSession(std::move(configs), seed++, config), false);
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
    session::MemoryMatchStore matches;
    return runConsole(input, output, seed, store, matches, {rules, expansions::ExpansionId::Standard});
}

int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed,
               achievements::ProfileStore& store, session::MatchStore& matches, ConsoleConfig config)
{
    achievements::MemoryProfileStore fallbackStore;
    achievements::ProfileStore* activeStore = &store;
    const auto load = store.load();
    achievements::AchievementProfile profile;
    if (!load.error.empty())
        output << "Warning: could not load achievements (" << load.error << "). Starting with an empty profile.\n";
    else if (load.found) {
        const auto parsed = achievements::parseSnapshot(load.data);
        if (!parsed.error.empty()) {
            output << "Warning: could not parse achievements (" << parsed.error
                   << "). Keeping existing file untouched and starting in memory.\n";
            activeStore = &fallbackStore;
        } else profile.restore(parsed.snapshot);
    }
    Console console(input, output, *activeStore, std::move(profile), matches, config);
    for (;;) {
        try {
            console.menu(seed);
        } catch (Navigation destination) {
            console.flush();
            if (destination == Navigation::Quit) return 0;
        }
    }
}

}  // namespace codex
