#include "lan/lan.hpp"
#include "lan/protocol.hpp"
#include "console/display.hpp"

#include <atomic>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>

namespace canopy {
namespace lan {

struct HubClient::Impl {
    std::unique_ptr<NetInit> net;
    Socket socket;
    LineReader reader;
};

HubClient::HubClient() : impl_(std::make_unique<Impl>()) {}

HubClient::~HubClient()
{
    disconnect();
}

bool HubClient::connectTo(const std::string& host, int port, std::string& error)
{
    disconnect();
    try {
        impl_->net = std::make_unique<NetInit>();
        impl_->socket = connectTcp(host, port);
        setNonBlocking(impl_->socket, true);
        impl_->reader.clear();
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        disconnect();
        return false;
    }
}

void HubClient::disconnect()
{
    if (!impl_) return;
    impl_->socket.close();
    impl_->reader.clear();
    impl_->net.reset();
}

bool HubClient::isConnected() const noexcept
{
    return impl_ && impl_->socket.valid();
}

bool HubClient::sendRaw(const std::string& jsonLine)
{
    if (!isConnected()) return false;
    return sendLine(impl_->socket, jsonLine);
}

bool HubClient::sendPing()
{
    return sendRaw(R"({"type":"ping"})");
}

std::vector<std::string> HubClient::poll(bool& disconnected)
{
    disconnected = false;
    std::vector<std::string> out;
    if (!isConnected()) {
        disconnected = true;
        return out;
    }
    for (;;) {
        const auto st = impl_->reader.tryReceive(impl_->socket);
        if (st == RecvStatus::Closed) {
            disconnected = true;
            disconnect();
            return out;
        }
        if (st == RecvStatus::WouldBlock) break;
    }
    try {
        while (auto line = impl_->reader.take(maxResponseSize)) {
            out.push_back(std::move(*line));
        }
    } catch (const std::exception&) {
        disconnected = true;
        disconnect();
    }
    return out;
}

}  // namespace lan

namespace {
using namespace lan;

void printRooms(const Json& rooms)
{
    std::cout << "\n=== Rooms ===\n";
    if (rooms.empty()) {
        std::cout << "  (no rooms — type: create <2-4> [title])\n";
        return;
    }
    for (const auto& r : rooms) {
        std::cout << "  #" << r.at("id") << " [" << r.at("deck").get<std::string>() << "/"
                  << r.at("mode").get<std::string>() << "] " << r.at("title").get<std::string>()
                  << " (" << r.at("count") << "/" << r.at("target") << ") "
                  << (r.value("finished", false) ? "FINISHED" :
                      r.value("canRejoin", false) ? "RE-JOIN" :
                      r.value("started", false) ? "PLAYING" : "WAITING")
                  << '\n';
    }
}

void printHubState(const Json& s, const Catalog& cat)
{
    const std::size_t seat = s.at("seat").get<std::size_t>();
    const auto& players = s.at("players");
    std::cout << "\n=== Room #" << s.at("roomId") << " | Round " << s.at("round")
              << " | " << s.at("phase").get<std::string>() << " ===\nScores";
    for (std::size_t i = 0; i < players.size(); ++i) {
        std::cout << " | " << players[i].at("name").get<std::string>() << ' ' << players[i].at("immediate")
                  << (i == s.value("firstPlayer", std::size_t(0)) ? "*" : "")
                  << (players[i].value("online", true) ? "" : "(off)");
    }
    std::cout << '\n';
    if (!s.at("actor").is_null()) {
        const auto actor = s.at("actor").get<std::size_t>();
        std::cout << "Turn: " << players[actor].at("name").get<std::string>()
                  << (actor == seat ? " (YOU)\n" : "\n");
    }
    std::vector<display::PlacedTile> tiles;
    for (const auto& t : s.at("publicBoards").at(seat)) {
        tiles.push_back({{t.at("x").get<int>(), t.at("y").get<int>()},
                         t.at("cardId").get<CardId>(),
                         t.at("side") == "front" ? Side::Front : Side::Back});
    }
    if (!tiles.empty()) {
        display::showBoard2D(std::cout, cat, tiles);
        display::showLegend(std::cout);
    }
    const auto& you = s.at("you");
    if (you.contains("offeredGoals")) {
        const auto& camp = cat.at(you.at("camp").get<CardId>());
        std::cout << "Starter: " << camp.name << "\n  ";
        display::showFace(std::cout, camp, Side::Front);
        std::cout << "\n  ";
        display::showFace(std::cout, camp, Side::Back);
        std::cout << "\nGoals:\n";
        int gnum = 1;
        for (const auto& g : you.at("offeredGoals")) {
            std::cout << "  " << gnum++ << " ";
            display::showGoal(std::cout, g.get<std::size_t>());
        }
    } else {
        std::cout << "Your goal: ";
        display::showGoal(std::cout, you.at("privateGoal").get<std::size_t>());
    }
    std::cout << "Hand:\n";
    int hnum = 1;
    for (const auto& cid : you.at("hand")) {
        const auto& c = cat.at(cid.get<CardId>());
        std::cout << "  " << hnum++ << " " << c.name << " | ";
        display::showFace(std::cout, c, Side::Front);
        std::cout << "\n";
    }
    std::cout << "Market:\n";
    const auto& market = s.at("market");
    for (std::size_t i = 0; i < market.size(); ++i) {
        std::cout << "  " << i + 1 << " " << sourceName(drawSources[i]) << " | ";
        if (market[i].contains("count")) {
            std::cout << market[i].at("count") << " left";
            if (market[i].contains("topKingdom"))
                std::cout << " (back: " << baseName(static_cast<Symbol>(market[i].at("topKingdom").get<int>())) << ")";
        } else if (!market[i].at("cardId").is_null()) {
            const auto& c = cat.at(market[i].at("cardId").get<CardId>());
            std::cout << c.name << " | ";
            display::showFace(std::cout, c, Side::Front);
        } else std::cout << "empty";
        std::cout << '\n';
    }
    if (s.at("phase") == "finished" && s.contains("result")) {
        std::cout << "=== FINAL SCORES ===\n";
        for (const auto& r : s.at("result").at("rows"))
            std::cout << "  " << r.at("name").get<std::string>() << " : " << r.at("total") << " pts\n";
    }
    std::cout << std::flush;
}
}  // namespace

int runHubClient(const std::string& host, int port)
{
    HubClient client;
    std::string err;
    if (!client.connectTo(host, port, err)) {
        std::cerr << "Connect failed: " << err << '\n';
        return 1;
    }
    std::cout << "Connected to " << host << ":" << port << ". Nickname > " << std::flush;
    std::string nick;
    if (!std::getline(std::cin, nick) || nick.empty()) return 0;
    client.sendRaw(Json{{"type", "hello"}, {"name", nick}}.dump());

    const auto base = baseCatalog();
    std::mutex mu;
    Json lastState;
    std::atomic<bool> alive{true};

    std::thread reader([&]() {
        int ticks = 0;
        while (alive.load()) {
            bool disc = false;
            for (const auto& line : client.poll(disc)) {
                auto msg = Json::parse(line, nullptr, false);
                if (!msg.is_object()) continue;
                const std::string type = msg.value("type", "");
                std::lock_guard<std::mutex> lk(mu);
                if (type == "welcome" || type == "rooms" || type == "left_room") {
                    if (type == "welcome") std::cout << "Logged in as " << msg.at("name").get<std::string>() << ".\n";
                    if (type == "left_room") lastState = nullptr;
                    printRooms(msg.at("rooms"));
                } else if (type == "room") {
                    std::cout << "\nRoom #" << msg.at("roomId") << " (" << msg.at("players").size()
                              << "/" << msg.at("target") << ") " << msg.at("title").get<std::string>() << "\n";
                    for (const auto& pl : msg.at("players"))
                        std::cout << "  - " << pl.at("name").get<std::string>() << " [color " << pl.at("color") << "]\n";
                    std::cout << "Commands: color <0-3> | start | chat <msg> | leave\n" << std::flush;
                } else if (type == "state") {
                    lastState = msg;
                    printHubState(msg, base);
                } else if (type == "chat") {
                    std::cout << "[" << msg.value("time", "") << "] " << msg.value("sender", "")
                              << ": " << msg.value("text", "") << '\n' << std::flush;
                } else if (type == "error") {
                    std::cout << "Error: " << msg.value("message", "") << '\n' << std::flush;
                } else if (type == "legal") {
                    std::cout << "Legal: ";
                    for (const auto& pt : msg.at("positions")) std::cout << "(" << pt[0] << "," << pt[1] << ") ";
                    std::cout << '\n' << std::flush;
                }
            }
            if (disc) {
                std::cout << "\nDisconnected from hub.\n" << std::flush;
                alive.store(false);
                break;
            }
            if (++ticks % 200 == 0) client.sendPing();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    });

    std::string line;
    while (alive.load() && std::getline(std::cin, line)) {
        if (line == "q" || line == "quit") break;
        if (line.empty()) continue;
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;
        std::lock_guard<std::mutex> lk(mu);
        if (cmd == "rooms") client.sendRaw(Json{{"type", "list_rooms"}}.dump());
        else if (cmd == "create") {
            int n = 2; std::string title;
            iss >> n;
            std::getline(iss >> std::ws, title);
            client.sendRaw(Json{{"type", "create_room"}, {"target", n}, {"deck", "base"}, {"mode", "classic"}, {"title", title}}.dump());
        } else if (cmd == "join" || cmd == "rejoin") {
            int id = 0; if (iss >> id) client.sendRaw(Json{{"type", "join_room"}, {"roomId", id}}.dump());
        } else if (cmd == "leave") client.sendRaw(Json{{"type", "leave_room"}}.dump());
        else if (cmd == "color") { int c = 0; if (iss >> c) client.sendRaw(Json{{"type", "set_color"}, {"color", c}}.dump()); }
        else if (cmd == "start") client.sendRaw(Json{{"type", "start"}}.dump());
        else if (cmd == "skip") client.sendRaw(Json{{"type", "skip_offline"}}.dump());
        else if (cmd == "chat" || cmd == "c") {
            std::string msg; std::getline(iss >> std::ws, msg);
            if (!msg.empty()) client.sendRaw(Json{{"type", "chat"}, {"text", msg}}.dump());
        } else if (cmd == "style") {
            std::string st; if (iss >> st) display::setStyleByName(st);
        } else if (cmd == "boards" && lastState.is_object()) {
            for (std::size_t i = 0; i < lastState.at("publicBoards").size(); ++i) {
                std::cout << "\n--- " << lastState.at("players")[i].at("name").get<std::string>() << " ---\n";
                std::vector<display::PlacedTile> tiles;
                for (const auto& t : lastState.at("publicBoards")[i])
                    tiles.push_back({{t.at("x").get<int>(), t.at("y").get<int>()}, t.at("cardId").get<CardId>(),
                                     t.at("side") == "front" ? Side::Front : Side::Back});
                display::showBoard2D(std::cout, base, tiles);
            }
        } else if (lastState.is_object()) {
            const int rev = lastState.value("revision", 0);
            const std::string phase = lastState.value("phase", "");
            if (phase == "setup" && (cmd == "f" || cmd == "b")) {
                int g = 1; if (iss >> g) client.sendRaw(Json{{"type", "setup"}, {"revision", rev},
                    {"side", cmd == "f" ? "front" : "back"}, {"goal", g}}.dump());
            } else if (phase == "place" && cmd == "rest") {
                client.sendRaw(Json{{"type", "rest"}, {"revision", rev}}.dump());
            } else if (phase == "place" && (cmd == "l" || cmd == "p")) {
                std::size_t idx = 0; char f = 'f';
                const auto& hand = lastState.at("you").at("hand");
                if (iss >> idx >> f && idx >= 1 && idx <= hand.size()) {
                    Json req{{"type", cmd == "l" ? "legal" : "place"}, {"revision", rev},
                             {"cardId", hand[idx - 1]}, {"side", (f == 'b' || f == 'B') ? "back" : "front"}};
                    if (cmd == "p") { int x = 0, y = 0; if (iss >> x >> y) { req["x"] = x; req["y"] = y; client.sendRaw(req.dump()); } }
                    else client.sendRaw(req.dump());
                }
            } else if (phase == "draw") {
                try {
                    const int slot = std::stoi(cmd);
                    if (slot >= 1 && slot <= 6) client.sendRaw(Json{{"type", "draw"}, {"revision", rev},
                        {"source", sourceKeys[slot - 1]}}.dump());
                } catch (...) {}
            }
        }
    }
    alive.store(false);
    client.disconnect();
    if (reader.joinable()) reader.join();
    return 0;
}

}  // namespace canopy
