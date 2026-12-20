#include "console/console_internal.hpp"
#include "console/console_view.hpp"
#include "console/display.hpp"

#include <algorithm>
#include <charconv>
#include <limits>
#include <sstream>

namespace codex::console_detail {

AchievementProfile loadProfile(std::ostream& output, ProfileStore*& activeStore, ProfileStore& fallbackStore)
{
    const auto load = activeStore->load();
    achievements::AchievementProfile profile;
    if (!load.error.empty()) {
        output << "Warning: could not load achievements (" << load.error
               << "). Keeping existing file untouched and starting in memory.\n";
        activeStore = &fallbackStore;
    } else if (load.found) {
        const auto parsed = achievements::parseSnapshot(load.data);
        if (!parsed.error.empty()) {
            output << "Warning: could not parse achievements (" << parsed.error
                   << "). Keeping existing file untouched and starting in memory.\n";
            activeStore = &fallbackStore;
        } else profile.restore(parsed.snapshot);
    }
    return profile;
}

void AchievementSessionAdapter::onMatchStarted(const Game& game)
{
    notify_(tracker_.beginMatch(game));
}

void AchievementSessionAdapter::onSessionResynced(const Game& game, std::size_t committed,
                                                  bool loaded, bool branched)
{
    tracker_.resync(game, committed, loaded);
    if (branched) notify_(tracker_.observe(game, false));
}

void AchievementSessionAdapter::onActionsCommitted(const Game& game)
{
    notify_(tracker_.observe(game));
}

SetupSeats Console::players(int count, std::string_view rivalName)
{
    SetupSeats seats;
    auto& list = seats.players;
    auto taken = [&](const std::string& key) {
        return std::any_of(list.begin(), list.end(), [&](const auto& p) { return lower(p.name) == key; });
    };
    constexpr PawnColor colors[]{PawnColor::Red, PawnColor::Blue, PawnColor::Green, PawnColor::Yellow};
    out << "Use /cancel or /quit to return to the main menu.\n";
    if (count > 1) out << "Tip: for an AI seat, enter 'ai random|greedy|heuristic [name]'.\n";
    while (static_cast<int>(list.size()) < count) {
        auto name = read("Player " + std::to_string(list.size() + 1) + " name > ");
        auto key = lower(name);
        if (key == "/cancel" || key == "/quit") throw Navigation::Menu;
        std::optional<ai::AIType> type;
        if (count > 1 && key.substr(0, key.find_first_of(" \t")) == "ai") {
            std::istringstream input(name);
            std::string prefix, kind;
            input >> prefix >> kind;
            type = ai::aiTypeFrom(lower(kind));
            if (!type) {
                out << "Use: ai random|greedy|heuristic [name]\n";
                continue;
            }
            if (!std::getline(input >> std::ws, name)) {
                const auto base = ai::makeAI(*type)->name();
                name = base;
                for (int i = 2; taken(lower(name)); ++i) name = base + " " + std::to_string(i);
            }
            key = lower(name);
        }
        if (name.empty() || name.size() > 60 ||
            std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; })) {
            out << "Enter a name of 1 to 60 bytes without control characters.\n";
            continue;
        }
        if (count == 1 && key == lower(std::string(rivalName))) {
            out << rivalName << " is reserved for the solo rival.\n";
            continue;
        }
        if (taken(key)) {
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
                if (type) seats.aiSeats[list.size()] = ai::toString(*type);
                list.push_back({name, *it});
                break;
            }
            out << "Invalid or already taken color. Choose an available number or name.\n";
        }
    }
    return seats;
}

bool Console::askUndoConsent(const SetupSeats& seats)
{
    if (seats.players.size() - seats.aiSeats.size() <= 1) return true;
    for (std::size_t i = 0; i < seats.players.size(); ++i) {
        if (seats.aiSeats.count(i)) continue;
        const auto& p = seats.players[i];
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
                out << (i ? ", " : "") << rec.players[i].name << (rec.config.aiSeats.count(i) ? " [AI]" : "");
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
                << ". Restored (Round " << g.round() << ", " << phaseName(g.phase()) << ").\n";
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
        const bool finished = g.phase() == Phase::Finished;
        showScores(out, g, finished);
        if (finished) showResult(out, g);
        else showBoard(out, g, g.phase() == Phase::Rival ? 0 : g.actor());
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
    showRules(out, defaults_.rules, toString(defaults_.expansion));
    out << "Use: rules target <N> | rules final-draw on|off | rules expansion standard|chronicles\n";
}

void Console::showMatchRules(const MatchSession& match, bool loaded)
{
    const auto& game = match.game();
    showRules(out, match.config().rules, displayName(match.config().expansion));
    if (!loaded) out << "New here? Type howto for rules or help for commands.\n";
    if (const auto* rival = game.rival()) {
        out << rival->name() << " difficulty: " << rival->difficultyLabel();
        if (!loaded) {
            out << " | starting resources: " << rival->startingResourceCount()
                << " | starting score: +" << rival->startingScore() << '\n';
            out << "Tybor checks A (1/4), then B (2/5). He scores playable gold or collects resources.\n"
                   "He has no board or goal points and wins ties. Type howto for details.\n";
        } else
            out << " | drafted cards: " << rival->draftedCards().size()
                << " | score: " << rival->score() << '\n';
    } else out << "Undo/redo: " << (match.undoAllowed() ? "enabled" : "disabled") << '\n';
}

void Console::postGame(MatchSession& match)
{
    const auto& game = match.game();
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
        else if (line == "ach" || line == "achievements") showAchievements(out, tracker_);
        else out << "Press Enter or use save [name], replay, boards, ach, or q.\n";
    }
}

}  // namespace codex::console_detail
