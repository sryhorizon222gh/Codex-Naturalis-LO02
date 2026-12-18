#include "lan/lan.hpp"
#include "lan/protocol.hpp"

#include "console/display.hpp"

#ifdef _WIN32
#include <windows.h>
#endif

#include <iostream>
#include <sstream>

namespace canopy {
namespace {

using namespace lan;

#ifdef _WIN32
class ConsoleEncoding {
public:
    ConsoleEncoding()
    {
        DWORD mode = 0;
        if (GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode)) {
            original_ = GetConsoleOutputCP();
            SetConsoleOutputCP(CP_UTF8);
        }
    }

    ~ConsoleEncoding()
    {
        if (original_) {
            SetConsoleOutputCP(original_);
        }
    }

private:
    UINT original_ = 0;
};

std::optional<std::string> readNickname()
{
    const HANDLE console = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (!GetConsoleMode(console, &mode) || (mode & ENABLE_LINE_INPUT) == 0) {
        std::string name;
        return std::getline(std::cin, name) ? std::optional{std::move(name)} : std::nullopt;
    }
    std::wstring wide;
    for (;;) {
        wchar_t chunk[128];
        DWORD count = 0;
        if (!ReadConsoleW(console, chunk, 128, &count, nullptr) || count == 0) {
            return std::nullopt;
        }
        if (wide.size() <= 60) {
            wide.append(chunk, count);
        }
        if (chunk[count - 1] == L'\n') {
            break;
        }
    }
    wide.erase(wide.find_last_not_of(L"\r\n") + 1);
    if (wide.empty() || wide.size() > 60) {
        return std::string{};
    }
    const int length = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(),
                                           static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string name(static_cast<std::size_t>(length), '\0');
    if (length != 0) {
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(),
                            static_cast<int>(wide.size()), name.data(), length, nullptr, nullptr);
    }
    return name;
}
#else
struct ConsoleEncoding {};
std::optional<std::string> readNickname()
{
    std::string name;
    if (!std::getline(std::cin, name)) return std::nullopt;
    while (!name.empty() && (name.back() == '\r' || name.back() == '\n')) name.pop_back();
    return name;
}
#endif

void showLobby(const Json& view)
{
    std::cout << "Deck: Base 102\n";
    std::cout << "Mode: classic | Target " << view.value("scoreTarget", 20) << "\n";
    std::cout << "Room " << view.at("players").size() << '/' << view.at("target") << '\n';
    for (const auto& player : view.at("players")) {
        std::cout << "  " << player.get<std::string>() << '\n';
    }
}

void showFinal(const Json& result)
{
    std::cout << "\nFinal scores | " << result.at("endReason").get<std::string>() << '\n';
    for (const auto& row : result.at("rows")) {
        std::cout << "  " << row.at("name").get<std::string>() << " | total " << row.at("total")
                  << " | immediate " << row.at("immediate") << '\n';
        for (const auto& goal : row.at("goals")) {
            std::cout << "    " << goal.at("name").get<std::string>() << " | " << goal.at("groups")
                      << " groups | " << goal.at("points") << " pts\n";
        }
    }
    const auto& winners = result.at("winners");
    std::cout << (winners.size() > 1 ? "Tie" : "Winner");
    for (const auto& seat : winners) {
        std::cout << " | " << result.at("rows").at(seat.get<std::size_t>()).at("name").get<std::string>();
    }
    std::cout << '\n';
}

void showState(const Json& view, const Catalog& catalog)
{
    const auto& players = view.at("players");
    const auto& player = view.at("you");
    const auto actor = view.at("actor").get<std::size_t>();
    std::cout << "\nRound " << view.at("round") << " | " << view.at("phase").get<std::string>()
              << " | " << players.at(actor).at("name").get<std::string>() << " to act\n";
    if (view.at("stage") == "final") {
        std::cout << (view.value("drawOnFinalRound", false)
                          ? "Final round. Draw if available.\n"
                          : "Final round. Players do not draw this round.\n");
    } else if (view.at("stage") == "closing") {
        std::cout << "Finish this round, then play one final round.\n";
    }
    std::cout << "Scores";
    for (const auto& summary : players) {
        std::cout << " | " << summary.at("name").get<std::string>() << ' ' << summary.at("immediate")
                  << " (" << summary.at("handSize") << " cards)";
    }
    std::cout << "\nPublic goals\n";
    for (const auto& goal : view.at("publicGoals")) {
        std::cout << "  ";
        display::showGoal(std::cout, goal.get<std::size_t>());
    }
    if (player.contains("offeredGoals")) {
        const auto& camp = catalog.at(player.at("camp").get<CardId>());
        std::cout << "Camp " << camp.name << " at (0,0)\n  ";
        display::showFace(std::cout, camp, Side::Front);
        std::cout << "\n  ";
        display::showFace(std::cout, camp, Side::Back);
        std::cout << "\nChoose a private goal\n";
        std::size_t number = 1;
        for (const auto& goal : player.at("offeredGoals")) {
            std::cout << "  " << number++ << "  ";
            display::showGoal(std::cout, goal.get<std::size_t>());
        }
    } else {
        std::cout << "Your goal\n  ";
        display::showGoal(std::cout, player.at("privateGoal").get<std::size_t>());
        std::cout << "Map (x right, y down)\n";
        for (const auto& tile : player.at("board")) {
            const auto& card = catalog.at(tile.at("cardId").get<CardId>());
            std::cout << "  (" << tile.at("x") << ',' << tile.at("y") << ") " << card.name << " | ";
            display::showFace(std::cout, card, tile.at("side") == "front" ? Side::Front : Side::Back,
                              std::bitset<4>(tile.at("covered").get<unsigned long>()));
            std::cout << '\n';
        }
        std::cout << "Visible";
        const auto counts = player.at("visible").get<Counts>();
        for (std::size_t i = 0; i < counts.size(); ++i) {
            if (counts[i]) {
                std::cout << " | " << baseName(static_cast<Symbol>(i)) << ' ' << counts[i];
            }
        }
        std::cout << '\n';
    }
    std::cout << "Hand\n";
    std::size_t number = 1;
    for (const auto& id : player.at("hand")) {
        const auto& card = catalog.at(id.get<CardId>());
        std::cout << "  " << number++ << "  " << card.name << " | ";
        display::showFace(std::cout, card, Side::Front);
        std::cout << "\n     ";
        display::showFace(std::cout, card, Side::Back);
        std::cout << '\n';
    }
    if (view.at("stage") != "final" || view.value("drawOnFinalRound", false)) {
        std::cout << "Market\n";
        const auto& market = view.at("market");
        for (std::size_t i = 0; i < market.size(); ++i) {
            const auto& slot = market.at(i);
            std::cout << "  " << i + 1 << "  " << sourceName(drawSources.at(i)) << " | ";
            if (slot.contains("count")) {
                std::cout << slot.at("count") << " left";
            } else if (const auto& id = slot.at("cardId"); !id.is_null()) {
                const auto& card = catalog.at(id.get<CardId>());
                std::cout << card.name << " | ";
                display::showFace(std::cout, card, Side::Front);
            } else {
                std::cout << "empty";
            }
            std::cout << '\n';
        }
    }
    if (player.at("canRest") == true) {
        std::cout << "No legal placement. Enter rest to continue.\n";
    }
}

const char* parseSide(char face)
{
    switch (face) {
        case 'f': case 'F': return "front";
        case 'b': case 'B': return "back";
        default: return nullptr;
    }
}

bool atEnd(std::istringstream& input)
{
    return (input >> std::ws).eof();
}

std::optional<Json> commandFor(const Json& view, const std::string& line)
{
    std::istringstream input(line);
    if (view.at("type") == "lobby") {
        std::string verb;
        if (input >> verb && verb == "start" && atEnd(input)) {
            return Json{{"type", "start"}};
        }
    } else if (view.at("phase") == "setup") {
        char face = '\0';
        int goal = 0;
        if (input >> face >> goal && atEnd(input) && parseSide(face) && goal >= 1 && goal <= 2) {
            return Json{{"type", "setup"}, {"side", parseSide(face)}, {"goal", goal}};
        }
    } else if (view.at("phase") == "draw") {
        std::size_t source = 0;
        if (input >> source && atEnd(input) && source >= 1 && source <= sourceKeys.size()) {
            return Json{{"type", "draw"}, {"source", sourceKeys[source - 1]}};
        }
    } else if (view.at("phase") == "place") {
        std::string verb;
        std::size_t number = 0;
        char face = '\0';
        const auto& hand = view.at("you").at("hand");
        input >> verb;
        if (verb == "rest" && atEnd(input)) {
            return Json{{"type", "rest"}};
        }
        if ((verb == "l" || verb == "p") && input >> number >> face &&
            parseSide(face) && number >= 1 && number <= hand.size()) {
            Json request{{"type", verb == "l" ? "legal" : "place"},
                         {"side", parseSide(face)}, {"cardId", hand.at(number - 1)}};
            if (verb == "p") {
                Coord where{};
                if (!(input >> where.x >> where.y)) {
                    return std::nullopt;
                }
                request["x"] = where.x;
                request["y"] = where.y;
            }
            if (atEnd(input)) {
                return request;
            }
        }
    }
    return std::nullopt;
}

const char* promptFor(const Json& view)
{
    if (view.at("type") == "lobby") {
        if (view.at("host") == true && view.at("players").size() == view.at("target")) {
            return "All seats filled. Enter start or q > ";
        }
    } else if (view.at("actor") == view.at("seat")) {
        if (view.at("phase") == "setup") {
            return "Camp face and goal [f 1, b 2, ...] or q > ";
        }
        if (view.at("phase") == "place") {
            return "l CARD f|b | p CARD f|b X Y | rest | q > ";
        }
        if (view.at("phase") == "draw") {
            return "Draw a market source [1-6] or q > ";
        }
    }
    return nullptr;
}

bool sendCommand(const Socket& socket, const Json& view)
{
    const auto* prompt = promptFor(view);
    if (!prompt) {
        std::cout << "Waiting for another player. Press Ctrl+C to leave while waiting.\n" << std::flush;
        return true;
    }
    for (;;) {
        std::cout << prompt << std::flush;
        std::string line;
        if (!std::getline(std::cin, line) || line == "q" || line == "Q") {
            return false;
        }
        if (auto request = commandFor(view, line)) {
            if (view.at("type") == "state") {
                (*request)["revision"] = view.at("revision");
            }
            if (!sendJson(socket, *request)) {
                throw std::runtime_error("The server connection was lost.");
            }
            return true;
        }
        std::cout << "Use one of the listed commands.\n";
    }
}

bool sendJoin(const Socket& socket)
{
    std::cout << "Nickname > " << std::flush;
    if (const auto name = readNickname()) {
        if (!sendJson(socket, {{"type", "join"}, {"name", *name}})) {
            throw std::runtime_error("The server connection was lost.");
        }
        return true;
    }
    return false;
}

}  // namespace

int runLanClient(const std::string& host, int port)
{
    const ConsoleEncoding encoding;
    const Winsock network;
    const auto socket = connectTcp(host, port);
    if (!sendJoin(socket)) {
        return 0;
    }
    const auto catalog = baseCatalog();
    LineReader input;
    Json view;
    while (const auto line = input.read(socket, maxResponseSize)) {
        auto message = Json::parse(*line);
        const auto& type = message.at("type");
        if (type == "lobby") {
            showLobby(message);
            view = std::move(message);
        } else if (type == "state") {
            if (message.at("phase") == "finished") {
                showFinal(message.at("result"));
                return 0;
            }
            showState(message, catalog);
            view = std::move(message);
        } else if (type == "aborted") {
            std::cout << message.at("player").get<std::string>() << " disconnected. The game ended.\n";
            return 0;
        } else if (type == "error") {
            std::cout << message.at("message").get<std::string>() << '\n';
            if (view.is_null()) {
                if (message.at("code") != "invalid_name" && message.at("code") != "name_taken") {
                    return 1;
                }
                if (!sendJoin(socket)) {
                    return 0;
                }
                continue;
            }
        } else if (type == "legal") {
            std::cout << "Legal coordinates";
            const auto& positions = message.at("positions");
            if (positions.empty()) {
                std::cout << " | none";
            }
            for (std::size_t i = 0; i < positions.size(); ++i) {
                const auto& position = positions.at(i);
                std::cout << " | (" << position.at(0) << ',' << position.at(1) << ')';
                if (message.contains("previews")) {
                    const auto& preview = message.at("previews").at(i);
                    std::cout << " +" << preview.at("points") << " pts, covers " << preview.at("covers");
                }
            }
            std::cout << '\n';
        } else {
            throw std::runtime_error("The server sent an unknown message.");
        }
        if (!sendCommand(socket, view)) {
            return 0;
        }
    }
    throw std::runtime_error("The server closed the connection.");
}

}  // namespace canopy
