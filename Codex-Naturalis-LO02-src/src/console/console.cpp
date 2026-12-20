#include "console/console_internal.hpp"
#include "console/console_view.hpp"
#include "console/display.hpp"

#include <limits>
#include <set>
#include <stdexcept>
#include <sstream>

namespace codex::console_detail {

void Console::flush()
{
    if (!tracker_.isDirty()) return;
    const auto error = store_.save(achievements::serializeSnapshot(tracker_.profile().save()));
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
        showAchievements(out, tracker_);
    } else if (verb == "style") {
        std::string name;
        std::getline(command, name);
        if (display::setStyleByName(name))
            out << "Style: " << display::styleName(display::currentStyle()) << '\n';
        else out << "Use style color, style unicode or style ascii.\n";
    } else if (line == "howto") {
        out << kHowTo;
    } else if (line == "help" || line == "?") {
        out << kHelp;
    } else if (line == "menu" || line == "q" || line == "quit") {
        const bool menuRequested = line == "menu";
        const auto answer = lower(read(menuRequested ? "Return to main menu? [y/N] > " : "Quit game? [y/N] > "));
        if (answer == "y" || answer == "yes") throw menuRequested ? Navigation::Menu : Navigation::Quit;
    } else {
        return false;
    }
    return true;
}

void Console::wait(const std::string& prompt)
{
    for (;;) {
        const auto choice = lower(read(prompt));
        if (choice.empty()) return;
        if (choice == "q" || choice == "quit") common(choice);
        else out << "Press Enter or type q to quit.\n";
    }
}

void Console::setup(MatchSession& match)
{
    const auto& game = match.game();
    const bool starter = game.phase() == Phase::SetupStarter;
    showSetup(out, game);
    for (;;) {
        const auto line = lower(read(starter ? label(game.activePlayer()) + " - choose starter side [f/b] (hint/howto/help/menu/q) > "
                                             : "Choose secret objective [1/2] (hint/howto/help/menu/q) > "));
        if (common(line)) continue;
        const auto result = sessionCommand(line, &match);
        if (result == CommandResult::Stay) continue;
        if (result == CommandResult::Changed) return;
        if (line == "hint") {
            showHint(out, game);
            continue;
        }
        const auto side = sideFrom(line);
        const auto choice = numberFrom(line, 1, 2);
        if (starter ? !side : !choice) {
            out << (starter ? "Choose f for front or b for back.\n" : "Choose secret objective 1 or 2.\n");
            continue;
        }
        const auto action = starter ? match.chooseStarterSide(game.actor(), *side)
                                    : match.chooseSecretObjective(game.actor(), *choice - 1);
        if (action) return;
        out << action.error << '\n';
    }
}

namespace {

// Score is known at placement, although endTurn commits the stage after drawing.
// Inspect only events from the command just executed, never restored history.
void announceTrigger(std::ostream& out, const Game& game, std::size_t start, bool drawing = false)
{
    bool reached = game.phase() == Phase::Draw && game.stage() == RoundStage::Regular &&
                   game.activePlayer().immediateScore() >= game.rules().triggerScore;
    for (auto i = start; i < game.events().size(); ++i) {
        if (auto end = std::get_if<EndTriggered>(&game.events()[i])) {
            if (end->reason == EndReason::EmptyDecks) {
                out << "Both decks are empty. Finish this round, then play one final round.\n";
                return;
            }
            reached = !drawing && end->reason == EndReason::ScoreTarget;
        }
    }
    if (reached) out << "Score target reached (" << game.rules().triggerScore
                     << "). Finish this round, then play one final round.\n";
}

}  // namespace

bool Console::place(MatchSession& match)
{
    const auto& game = match.game();
    Preview cache;
    const int limit = Board::kBoardLimit;
    for (;;) {
        const auto line = lower(read("Place (l/p/rest/hint/progress/boards/show/undo/redo/save/howto/help/menu/q) > "));
        if (common(line)) continue;
        const auto result = sessionCommand(line, &match);
        if (result == CommandResult::Stay) continue;
        if (result == CommandResult::Changed) return false;
        if (showInfo(out, game, line, true)) continue;
        if (line == "rest") {
            const auto action = match.rest(game.actor());
            if (action) return true;
            out << action.error << '\n';
            continue;
        }

        std::istringstream command(line);
        std::vector<std::string> words;
        for (std::string word; command >> word;) words.push_back(word);
        if (!words.empty() && words.front() == "l") cache = {};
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
            return true;
        }
        out << action.error << '\n';
    }
}

bool Console::draw(MatchSession& match, bool restored)
{
    const auto& game = match.game();
    if (restored) showTurn(out, game, false);
    else {
        out << "Visible symbols";
        showSymbols(out, game.activePlayer().board().visibleCounts(game.catalog()));
    }
    for (;;) {
        showMarket(out, game);
        const auto line = lower(read("Draw [1-6] (hint/hand/progress/boards/show/undo/redo/save/howto/help/menu/q) > "));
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
        const auto start = game.events().size();
        const auto action = match.draw(game.actor(), kAllDrawSources[*source - 1]);
        if (!action) {
            out << action.error << '\n';
            continue;
        }
        out << "You drew ";
        display::showCard(out, game.catalog().at(*action.card));
        out << '\n';
        if (game.phase() != Phase::Finished) match.sync(observer_);
        announceTrigger(out, game, start, true);
        if (match.players().size() - match.config().aiSeats.size() > 1) wait("Press Enter to end turn > ");
        return true;
    }
}

std::string Console::playAiTurn(MatchSession& match)
{
    const auto& game = match.game();
    ai::PlayerView view(game, game.actor());
    auto cmd = aiControllers_.at(game.actor())->checkedAction(view);
    auto note = "[AI] " + cmd->describe(match.players());
    const bool placing = game.phase() == Phase::Place && !view.canRest();
    const auto action = match.execute(std::move(cmd));
    if (!action) throw std::logic_error(action.error);
    if (placing) note += " | +" + std::to_string(action.points) + " pts";
    return note;
}

void Console::play(MatchSession match, bool loaded)
{
    std::optional<std::size_t> lastHumanActor;
    bool starting = true;
    bool freshDraw = false;
    std::string responses;
    auto flushResponses = [&] {
        if (responses.empty()) return;
        out << "Since last turn\n" << responses;
        responses.clear();
    };
    bool announcedFirst = false;
    for (;;) {
        if (pendingLoad) {
            match = std::move(*pendingLoad);
            pendingLoad.reset();
            loaded = starting = true;
        }
        // A v2 record can stop inside a sequence of automatic commands.
        if (starting && loaded) match.resumeResponses();
        const auto& game = match.game();
        const auto& bots = match.config().aiSeats;
        const auto humanCount = match.players().size() - bots.size();
        const bool hasHumanSeat = humanCount > 0;
        if (starting) {
            aiControllers_.clear();
            std::set<std::size_t> automated;
            for (const auto& [seat, kind] : bots) {
                automated.insert(seat);
                aiControllers_[seat] = ai::makeAI(*ai::aiTypeFrom(kind),
                    match.seed() + static_cast<std::uint32_t>(seat + 1));
            }
            tracker_.setAutomatedSeats(std::move(automated));
            if (hasHumanSeat) match.sync(observer_, !loaded, loaded);
            announcedFirst = game.phase() != Phase::SetupStarter && game.phase() != Phase::SetupObjective;
            if (announcedFirst) out << "First player: " << label(game.playerAt(game.firstPlayer())) << '\n';
            showMatchRules(match, loaded);
            starting = false;
            lastHumanActor.reset();
        }
        if (!announcedFirst && game.phase() != Phase::SetupStarter && game.phase() != Phase::SetupObjective) {
            out << "First player: " << label(game.playerAt(game.firstPlayer())) << '\n';
            announcedFirst = true;
        }
        if (game.phase() != Phase::Finished && game.phase() != Phase::Rival && aiControllers_.count(game.actor())) {
            const auto start = game.events().size();
            const bool drawing = game.phase() == Phase::Draw;
            const bool summarize = humanCount == 1 && (drawing || game.phase() == Phase::Place);
            const auto note = playAiTurn(match);
            if (summarize) responses += note + '\n';
            else out << note << '\n';
            announceTrigger(out, game, start, drawing);
            if (hasHumanSeat && game.phase() != Phase::Finished) match.sync(observer_);
            continue;
        }
        const bool privateTurn = game.phase() == Phase::SetupObjective ||
                                 game.phase() == Phase::Place || game.phase() == Phase::Draw;
        if (privateTurn && humanCount > 1 && lastHumanActor != game.actor()) {
            out << std::string(60, '\n');
            wait("Press Enter when " + game.activePlayer().name() + " is ready (or q to quit) > ");
        }
        if (privateTurn) lastHumanActor = game.actor();
        else if (game.phase() == Phase::SetupStarter) lastHumanActor.reset();
        switch (game.phase()) {
        case Phase::SetupStarter:
        case Phase::SetupObjective: setup(match); break;
        case Phase::Place: {
            showTurn(out, game);
            flushResponses();
            const auto start = game.events().size();
            if (place(match)) {
                freshDraw = game.phase() == Phase::Draw;
                announceTrigger(out, game, start);
            }
            break;
        }
        case Phase::Draw: {
            const bool restored = !freshDraw;
            freshDraw = false;
            if (draw(match, restored)) continue;
            break;
        }
        case Phase::Rival: {
            const auto start = game.events().size();
            match.playRival();
            std::ostringstream notes;
            rivalTurn(notes, game, start);
            responses += notes.str();
            announceTrigger(out, game, start);
            break;
        }
        case Phase::Finished:
            flushResponses();
            showResult(out, game);
            if (hasHumanSeat) match.sync(observer_);
            if (hasHumanSeat && !tracker_.matchUnlocks().empty()) {
                out << "New achievements this game: " << tracker_.matchUnlocks().size() << '\n';
                for (const auto& item : tracker_.matchUnlocks()) out << "- " << item.name << '\n';
            }
            flush();
            return postGame(match);
        }
        if (hasHumanSeat && !pendingLoad && match.game().phase() != Phase::Finished) match.sync(observer_);
    }
}

void Console::menu(std::uint32_t& seed)
{
    out << "\nCodex Naturalis v3.5.1\n1 vs Tybor (easy/standard/hard) | 2-4 local/AI players | rules | load | saves | delete <name> | replay | style | ach\n";
    showRules(out, defaults_.rules, toString(defaults_.expansion));
    const auto line = lower(read("Players [1-4] (howto/help/q) > "));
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
    session::MatchConfig config{rules, defaults_.expansion, askUndoConsent(configs), std::move(configs.aiSeats)};
    play(MatchSession(std::move(configs.players), seed++, config), false);
}

}  // namespace codex::console_detail

namespace codex {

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
    achievements::MemoryProfileStore fallback;
    auto* active = &store;
    auto profile = console_detail::loadProfile(output, active, fallback);
    console_detail::Console console(input, output, *active, std::move(profile), matches, config);
    for (;;) {
        try {
            console.menu(seed);
        } catch (console_detail::Navigation destination) {
            console.flush();
            if (destination == console_detail::Navigation::Quit) return 0;
        }
    }
}

}  // namespace codex
