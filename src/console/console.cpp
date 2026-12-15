#include "console/console.hpp"
#include "console/display.hpp"

#include "core/game.hpp"

#include <algorithm>
#include <istream>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <utility>

namespace canopy {

namespace {

using display::showFace;
using display::showGoal;

std::optional<std::string> read(std::istream& input, std::ostream& output, const char* prompt)
{
    output << prompt << std::flush;
    std::string line;
    if (!std::getline(input, line)) {
        return std::nullopt;
    }

    const auto first = line.find_first_not_of(" \t\r");
    if (first == std::string::npos) {
        return std::string{};
    }
    const auto last = line.find_last_not_of(" \t\r");
    line = line.substr(first, last - first + 1);
    if (line == "q" || line == "Q") {
        return std::nullopt;
    }
    return line;
}

std::optional<Side> sideFrom(char letter)
{
    if (letter == 'f' || letter == 'F') {
        return Side::Front;
    }
    if (letter == 'b' || letter == 'B') {
        return Side::Back;
    }
    return std::nullopt;
}

bool atEnd(std::istringstream& command)
{
    command >> std::ws;
    return command.eof();
}

std::optional<int> numberFrom(const std::string& line, int low, int high)
{
    std::istringstream command(line);
    int value = 0;
    if (command >> value && value >= low && value <= high && atEnd(command)) {
        return value;
    }
    return std::nullopt;
}

void showPublicGoals(std::ostream& output, const Game& game)
{
    output << "Public goals\n";
    for (const auto goal : game.publicGoals()) {
        output << "  ";
        showGoal(output, goal, game.rival().has_value(),game.rules().base);
    }
}

void showHand(std::ostream& output, const Game& game, const char* heading)
{
    output << heading << '\n';
    const auto& hand = game.activePlayer().hand;
    for (std::size_t i = 0; i < hand.size(); ++i) {
        const auto& card = game.catalog().at(hand[i]);
        output << "  " << i + 1 << "  " << card.name << " | ";
        showFace(output, card, Side::Front);
        output << "\n     ";
        showFace(output, card, Side::Back);
        output << '\n';
    }
}

void showMarket(std::ostream& output, const Game& game)
{
    output << "Market\n";
    for (std::size_t i = 0; i < drawSources.size(); ++i) {
        const auto source = drawSources[i];
        output << "  " << i + 1 << "  " << sourceName(source) << " | ";
        if (source == Source::FieldDeck || source == Source::SurveyDeck) {
            const auto kind = source == Source::FieldDeck ? Kind::Field : Kind::Survey;
            output << game.market().deckSize(kind) << " left";
            if(game.rules().base)
                if(auto k=game.market().topKingdom(game.catalog(),kind)) output<<" | back: "<<baseName(*k);
        } else if (const auto visible = game.market().visible(source)) {
            const auto& card = game.catalog().at(*visible);
            output << card.name << " | ";
            showFace(output, card, Side::Front);
        } else {
            output << "empty";
        }
        output << '\n';
    }
}

bool handoff(std::istream& input, std::ostream& output, const Player& next)
{
    output << std::string(60, '\n') << "Pass the keyboard to " << next.name << ".\n";
    while (const auto line = read(input, output, "Enter when ready or q to quit > ")) {
        if (line->empty()) {
            return true;
        }
    }
    return false;
}

bool setupTurn(std::istream& input, std::ostream& output, Game& game)
{
    const auto& player = game.activePlayer();
    const auto& camp = game.catalog().at(player.camp);
    output << "\nSetup for " << player.name << " | " << camp.name << " at (0,0)\n  ";
    showFace(output, camp, Side::Front);
    output << "\n  ";
    showFace(output, camp, Side::Back);
    output << '\n';
    std::optional<Side> locked;
    if(game.rules().base) {
        while(!locked) {
            auto choice=read(input,output,"Lock starter before revealing goals [f/b] > ");
            if(!choice) return false;
            if(choice->size()==1) locked=sideFrom(choice->front());
        }
    }
    showPublicGoals(output, game);
    showHand(output, game, "Opening hand");
    output << "Choose a private goal\n";
    for (std::size_t i = 0; i < player.offeredGoals.size(); ++i) {
        output << "  " << i + 1 << "  ";
        showGoal(output, player.offeredGoals[i], game.rival().has_value(),game.rules().base);
    }

    if(locked) {
        while(auto choice=read(input,output,"Secret goal [1/2] > ")) {
            if(auto n=numberFrom(*choice,1,2)) return bool(game.setup(game.actor(),*locked,*n-1));
        }
        return false;
    }
    while (const auto line = read(input, output, "Camp face and goal [f 1, b 2, ...] > ")) {
        std::istringstream command(*line);
        char face = '\0';
        int goal = 0;
        if (command >> face >> goal && atEnd(command) && sideFrom(face) && goal >= 1 && goal <= 2) {
            return static_cast<bool>(game.setup(game.actor(), *sideFrom(face), goal - 1));
        }
        output << "Use f or b followed by 1 or 2.\n";
    }
    return false;
}

void showTurn(std::ostream& output, const Game& game)
{
    const auto& player = game.activePlayer();
    output << "\nRound " << game.round() << " | Target " << game.rules().scoreTarget(game.rival().has_value())
           << " | " << player.name << "\n";
    if (game.stage() == RoundStage::Final) {
        output << (game.drawAllowed() ? "Final round. Draw if available.\n"
                                      : "Final round. Human players do not draw this round.\n");
    } else if (game.stage() == RoundStage::Closing) {
        output << "Finish this round, then play one final round.\n";
    }
    output << "Scores";
    for (const auto& summary : game.scores()) {
        output << " | " << summary.name << ' ' << summary.immediate;
    }
    output << '\n';
    showPublicGoals(output, game);
    output << "Your goal\n  ";
    showGoal(output, *player.privateGoal, game.rival().has_value(),game.rules().base);

    output << "Map (x right, y down)\n";
    for (const auto& [position, tile] : player.board.tiles()) {
        const auto& card = game.catalog().at(tile.card);
        output << "  (" << position.x << ',' << position.y << ") " << card.name << " | ";
        showFace(output, card, tile.side, tile.covered);
        output << '\n';
    }
    const auto visible = player.board.visible(game.catalog());
    output << "Visible";
    for (std::size_t i = 0; i < visible.size(); ++i) {
        if (visible[i] != 0) {
            output << " | " << (game.rules().base?baseName:symbolName)(static_cast<Symbol>(i)) << ' ' << visible[i];
        }
    }
    output << '\n';
    if (game.isTybor()) {
        output << "Tybor resources";
        for (std::size_t i = 0; i < game.rival()->habitatVisits.size(); ++i) {
            output << " | " << (game.rules().base?baseName:symbolName)(static_cast<Symbol>(i)) << ' ' << game.rival()->habitatVisits[i];
        }
        output << '\n';
    }
    showHand(output, game, "Hand");
    if (game.drawAllowed()) {
        showMarket(output, game);
    }
}

bool placementTurn(std::istream& input, std::ostream& output, Game& game)
{
    showTurn(output, game);
    if (game.canRest()) {
        output << "No legal placement. Enter rest to finish the placement step.\n";
    }

    while (const auto line = read(input, output, "l CARD f|b | p CARD f|b X Y | q > ")) {
        if (*line == "rest") {
            const auto action = game.rest(game.actor());
            if (action) {
                return true;
            }
            output << action.error << '\n';
            continue;
        }

        std::istringstream command(*line);
        std::string verb;
        int handNumber = 0;
        char face = '\0';
        Coord where{};
        const auto& hand = game.activePlayer().hand;
        if (!(command >> verb >> handNumber >> face) || !sideFrom(face) ||
            handNumber < 1 || static_cast<std::size_t>(handNumber) > hand.size() ||
            (verb != "l" && verb != "p") ||
            (verb == "p" && !(command >> where.x >> where.y)) || !atEnd(command)) {
            output << "Use l CARD f|b or p CARD f|b X Y with a listed hand number.\n";
            continue;
        }

        const auto card = hand[static_cast<std::size_t>(handNumber) - 1];
        const auto side = *sideFrom(face);
        if (verb == "l") {
            const auto positions = game.activePlayer().board.previews(game.catalog(), card, side);
            output << "Legal coordinates";
            if (positions.empty()) {
                output << " | none";
            }
            for (const auto& [point, preview] : positions) {
                output << " | (" << point.x << ',' << point.y << ") +"
                       << preview.points << " pts, covers " << preview.covered.size();
            }
            output << '\n';
            continue;
        }

        const auto action = game.place(game.actor(), card, side, where);
        if (action) {
            output << "Placed " << game.catalog().at(card).name << " | +" << action.points << " pts\n";
            return true;
        }
        output << action.error << '\n';
    }
    return false;
}

bool drawTurn(std::istream& input, std::ostream& output, Game& game)
{
    while (const auto line = read(input, output, "Draw a market source [1-6] or q > ")) {
        if (const auto selected = numberFrom(*line, 1, static_cast<int>(drawSources.size()))) {
            const auto action = game.draw(game.actor(), drawSources[*selected - 1]);
            if (action) {
                output << "You drew " << game.catalog().at(*action.card).name << ".\n";
                return true;
            }
            output << action.error << '\n';
        } else {
            output << "Enter a listed source number.\n";
        }
    }
    return false;
}

void showResult(std::ostream& output, const Game& game)
{
    output << "\nFinal scores";
    switch (*game.endReason()) {
        case EndReason::Stalemate: output << " | no legal moves for a full round"; break;
        case EndReason::RoundLimit: output << " | round limit reached"; break;
        case EndReason::ScoreTarget: output << " | score target reached"; break;
        case EndReason::EmptyDecks: output << " | both decks emptied"; break;
    }
    output << '\n';
    const auto& result = *game.result();
    for (const auto& row : result.rows) {
        output << "  " << row.name << " | total " << row.total()
               << " | immediate " << row.immediate << '\n';
        for (const auto& goal : row.goals) {
            output << "    " << goal.name << " | " << goal.groups << " groups | "
                   << goal.points << " pts\n";
        }
    }

    output << (result.winners.size() > 1 ? "Tie" : "Winner");
    for (const auto winner : result.winners) {
        output << " | " << result.rows[winner].name;
    }
    output << '\n';
}

bool play(std::istream& input, std::ostream& output, Game& game)
{
    while (game.phase() != Phase::Finished) {
        if ((game.phase() == Phase::Setup || game.phase() == Phase::Place) &&
            !game.rival() && !handoff(input, output, game.activePlayer())) {
            return false;
        }
        switch (game.phase()) {
            case Phase::Setup:
                if (!setupTurn(input, output, game)) {
                    return false;
                }
                break;
            case Phase::Place:
                if (!placementTurn(input, output, game)) {
                    return false;
                }
                break;
            case Phase::Draw:
                if (!drawTurn(input, output, game)) {
                    return false;
                }
                break;
            case Phase::Rival: {
                const auto cursor = game.events().size();
                const auto action = game.playRival();
                if (game.isTybor()) {
                    bool moved = false;
                    for (auto i = cursor; i < game.events().size(); ++i) {
                        if (auto move = std::get_if<TyborMove>(&game.events()[i])) {
                            moved = true;
                            output << "Tybor took " << game.catalog().at(move->card).name
                                   << " from " << sourceName(move->source) << " | "
                                   << explain(move->decision) << " | +" << move->points << " pts\n";
                        }
                    }
                    if (!moved) output << "Tybor rested. No visible cards.\n";
                } else if (action.card) {
                    output << "Ranger took " << game.catalog().at(*action.card).name << " from "
                           << sourceName(*action.source) << " | +" << action.points << " pts\n";
                } else {
                    output << "Ranger rested. The market is empty.\n";
                }
                break;
            }
            case Phase::Finished:
                break;
        }
    }

    showResult(output, game);
    while (const auto line = read(input, output, "Enter for the main menu or q to quit > ")) {
        if (line->empty()) {
            return true;
        }
    }
    return false;
}

std::optional<std::vector<std::string>> readNames(std::istream& input, std::ostream& output, int count)
{
    std::vector<std::string> names;
    while (names.size() < static_cast<std::size_t>(count)) {
        output << "Player " << names.size() + 1;
        auto name = read(input, output, " name > ");
        if (!name) {
            return std::nullopt;
        }
        const bool controls = std::any_of(name->begin(), name->end(), [](unsigned char ch) {
            return ch < 32 || ch == 127;
        });
        if (name->empty() || name->size() > 60 || controls) {
            output << "Enter a name of 1 to 60 bytes without control characters.\n";
            continue;
        }
        names.push_back(std::move(*name));
    }
    return names;
}

}  // namespace

int runConsole(std::istream& input, std::ostream& output, std::uint32_t seed, RuleConfig rules)
{
    output << "Codex Naturalis V1.2-beta.2\n1 vs Ranger | 2-4 local players\n";
    for (;;) {
        output << "Type base for 1-4 players (solo: standard Tybor). Type original or atlas for expansions.\n";
        if(rules.base) output<<"Base 102 | normal rounds | 20 points\n";
        else {
        output << (rules.regularRounds ? "Quick (8 rounds + final)" : "Classic (no round cap)")
               << " | Type classic or quick to switch.\n";
        output << "Deck: " << (rules.atlas ? "Atlas 102" : "Original 86")
               << " | Type atlas or original to switch.\n"
               << "Solo vs Tybor (Classic, Atlas): easy / tybor (standard) / hard\n";
        }
        const auto line = read(input, output, "Players [1-4] or q > ");
        if (!line) break;
        if (*line=="base") {rules=RuleConfig::foundation();continue;}
        if (*line == "quick" || *line == "classic") {
            const bool atlas = rules.atlas;
            rules = *line == "quick" ? RuleConfig::quick() : RuleConfig::classic();
            rules.atlas = atlas;
            continue;
        }
        if (*line == "atlas" || *line == "original") {
            rules.base=false;
            rules.atlas = *line == "atlas";
            continue;
        }
        auto selected = rules;
        if (*line == "tybor" || *line == "standard" || *line == "easy" || *line == "hard") {
            selected = RuleConfig::tybor(*line == "easy" ? Opponent::Easy :
                                         *line == "hard" ? Opponent::Hard : Opponent::Standard);
            output << "Tybor | Classic | Atlas 102 | " << *line << " | Beat Tybor to win.\n";
        }
        const auto playerCount = selected.opponent == Opponent::Ranger ?
                                 numberFrom(*line, 1, 4) : std::optional<int>{1};
        if (!playerCount) {
            output << "Enter a player count from 1 to 4.\n";
            continue;
        }
        const auto names = readNames(input, output, *playerCount);
        if (!names) {
            break;
        }
        if(selected.base && *playerCount==1) selected.opponent=Opponent::Standard;
        Game game(*names, seed++, selected);
        if (!play(input, output, game)) {
            break;
        }
    }

    output << "Goodbye.\n";
    return 0;
}

}  // namespace canopy
