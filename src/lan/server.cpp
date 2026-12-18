#include "lan/lan.hpp"
#include "lan/protocol.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <limits>
#include <list>
#include <random>
#include <utility>

namespace canopy {
namespace {

using namespace lan;
using Clock = std::chrono::steady_clock;

struct Peer {
    Socket socket;
    LineReader input;
    Clock::time_point acceptedAt = Clock::now();
    std::string name;
    bool disconnected = false;

    explicit Peer(Socket connection) : socket(std::move(connection)) {}

    void send(const Json& message)
    {
        if (!disconnected && !sendJson(socket, message)) {
            disconnected = true;
        }
    }

    void fail(const char* code, const std::string& message)
    {
        send({{"type", "error"}, {"code", code}, {"message", message}});
    }
};

const std::string* stringField(const Json& request, const char* field)
{
    const auto it = request.find(field);
    return it == request.end() ? nullptr : it->get_ptr<const std::string*>();
}

std::optional<int> intField(const Json& request, const char* field, int min, int max)
{
    const auto it = request.find(field);
    if (it == request.end() || !it->is_number_integer()) {
        return std::nullopt;
    }
    if (it->is_number_unsigned()) {
        const auto value = it->get<Json::number_unsigned_t>();
        if (value > static_cast<Json::number_unsigned_t>(max)) {
            return std::nullopt;
        }
    }
    const auto value = it->get<Json::number_integer_t>();
    if (value < min || value > max) {
        return std::nullopt;
    }
    return static_cast<int>(value);
}

std::optional<Side> readSide(const Json& request)
{
    if (const auto* value = stringField(request, "side")) {
        if (*value == "front") {
            return Side::Front;
        }
        if (*value == "back") {
            return Side::Back;
        }
    }
    return std::nullopt;
}

std::optional<Source> readSource(const Json& request)
{
    if (const auto* value = stringField(request, "source")) {
        for (std::size_t i = 0; i < sourceKeys.size(); ++i) {
            if (*value == sourceKeys[i]) {
                return drawSources[i];
            }
        }
    }
    return std::nullopt;
}

bool validNickname(const std::string& name)
{
    return !name.empty() && name.size() <= 60 && name.find_first_not_of(' ') != std::string::npos &&
           std::none_of(name.begin(), name.end(), [](unsigned char ch) {
               return ch < 32 || ch == 127;
           });
}

Json publicState(const Game& game, int revision)
{
    constexpr std::array<const char*, 5> phases{"setup", "place", "draw", "rival", "finished"};
    constexpr std::array<const char*, 3> stages{"regular", "closing", "final"};
    Json players = Json::array();
    for (const auto& player : game.scores()) {
        players.push_back({{"name", player.name}, {"immediate", player.immediate},
                           {"handSize", player.handSize}});
    }
    Json market = Json::array();
    for (std::size_t i = 0; i < drawSources.size(); ++i) {
        const auto source = drawSources[i];
        Json slot{{"source", sourceKeys[i]}};
        if (source == Source::FieldDeck || source == Source::SurveyDeck) {
            const auto kind = source == Source::FieldDeck ? Kind::Field : Kind::Survey;
            slot["count"] = game.market().deckSize(kind);
        } else {
            const auto card = game.market().visible(source);
            slot["cardId"] = card ? Json(*card) : Json(nullptr);
        }
        market.push_back(std::move(slot));
    }
    Json state{{"type", "state"}, {"revision", revision}, {"round", game.round()},
               {"scoreTarget", game.rules().scoreTarget()}, {"deck", "base"}, {"mode", "classic"},
               {"drawOnFinalRound", game.rules().drawOnFinalRound},
               {"actor", game.phase() == Phase::Finished ? Json(nullptr) : Json(game.actor())},
               {"phase", phases.at(static_cast<std::size_t>(game.phase()))},
               {"stage", stages.at(static_cast<std::size_t>(game.stage()))},
               {"players", std::move(players)}, {"publicGoals", game.publicGoals()},
               {"market", std::move(market)}};
    if (const auto& result = game.result()) {
        Json rows = Json::array();
        for (const auto& row : result->rows) {
            Json goals = Json::array();
            for (const auto& goal : row.goals) {
                goals.push_back({{"name", goal.name}, {"groups", goal.groups}, {"points", goal.points}});
            }
            rows.push_back({{"name", row.name}, {"immediate", row.immediate},
                            {"goals", std::move(goals)}, {"total", row.total()}});
        }
        constexpr std::array<const char*, 3> reasons{
            "score target reached", "both decks emptied", "no legal moves for a full round"
        };
        state["result"] = {{"rows", std::move(rows)}, {"winners", result->winners},
                           {"endReason", reasons.at(static_cast<std::size_t>(*game.endReason()))}};
    }
    return state;
}

Json privateState(const Game& game, std::size_t seat)
{
    const auto& player = game.playerAt(seat);
    Json board = Json::array();
    for (const auto& [coord, tile] : player.board.tiles()) {
        board.push_back({{"x", coord.x}, {"y", coord.y}, {"cardId", tile.card},
                         {"side", sideKey(tile.side)}, {"covered", tile.covered.to_ulong()}});
    }
    Json view{{"hand", player.hand}, {"camp", player.camp}, {"board", std::move(board)},
              {"visible", player.board.visible(game.catalog())},
              {"canRest", game.actor() == seat && game.phase() == Phase::Place && game.canRest()}};
    if (player.privateGoal) {
        view["privateGoal"] = *player.privateGoal;
    } else {
        view["offeredGoals"] = player.offeredGoals;
    }
    return view;
}

class Room {
public:
    Room(int target, RuleConfig rules) : target_(static_cast<std::size_t>(target)), rules_(rules) {}

    void serve(const Socket& listener);

private:
    bool finished() const { return game_ && game_->phase() == Phase::Finished; }
    void sendLobby();
    void sendState();
    bool removeDisconnected();
    void receive(Peer& peer);
    void handle(Peer& peer, const Json& request);
    void join(Peer& peer, const Json& request);
    void start(Peer& peer);
    void action(Peer& peer, std::size_t seat, const std::string& type, const Json& request);

    std::size_t target_;
    RuleConfig rules_;
    std::list<Peer> peers_;
    std::vector<Peer*> seats_;
    std::optional<Game> game_;
    int revision_ = 0;
};

void Room::sendLobby()
{
    std::vector<std::string> names;
    for (const auto* peer : seats_) {
        names.push_back(peer->name);
    }
    for (std::size_t seat = 0; seat < seats_.size(); ++seat) {
        seats_[seat]->send({{"type", "lobby"}, {"seat", seat}, {"host", seat == 0},
                           {"scoreTarget", rules_.scoreTarget()}, {"deck", "base"}, {"mode", "classic"}, {"target", target_}, {"players", names}});
    }
}

void Room::sendState()
{
    Json view = publicState(*game_, ++revision_);
    for (std::size_t seat = 0; seat < seats_.size(); ++seat) {
        view["seat"] = seat;
        view["you"] = privateState(*game_, seat);
        seats_[seat]->send(view);
    }
}

bool Room::removeDisconnected()
{
    const auto lostSeat = std::find_if(seats_.begin(), seats_.end(), [](const Peer* peer) {
        return peer->disconnected;
    });
    if (game_ && lostSeat != seats_.end()) {
        for (auto* peer : seats_) {
            peer->send({{"type", "aborted"}, {"player", (*lostSeat)->name}});
        }
        return false;
    }
    const bool lobbyChanged = lostSeat != seats_.end();
    seats_.erase(std::remove_if(seats_.begin(), seats_.end(), [](const Peer* peer) {
        return peer->disconnected;
    }), seats_.end());
    peers_.remove_if([](const Peer& peer) { return peer.disconnected; });
    if (lobbyChanged) {
        sendLobby();
    }
    return true;
}

void Room::serve(const Socket& listener)
{
    while (!finished()) {
        std::vector<NativeSocket> watched;
        watched.reserve(1 + peers_.size());
        watched.push_back(listener.get());
        for (const auto& peer : peers_) {
            watched.push_back(peer.socket.get());
        }
        std::vector<NativeSocket> ready;
        if (!selectReadable(watched, 1000, ready)) {
            throw std::runtime_error("Could not wait for TCP events.");
        }
        auto isReady = [&](NativeSocket s) {
            return std::find(ready.begin(), ready.end(), s) != ready.end();
        };
        for (auto& peer : peers_) {
            if (peer.disconnected || finished()) {
                continue;
            }
            if (isReady(peer.socket.get())) {
                receive(peer);
            }
            if (peer.name.empty() && Clock::now() - peer.acceptedAt >= std::chrono::seconds(60)) {
                peer.fail("join_timeout", "Join the room again after entering your nickname.");
                peer.disconnected = true;
            }
        }
        if (finished() || !removeDisconnected()) {
            return;
        }
        if (isReady(listener.get())) {
            auto socket = acceptTcp(listener);
            if (peers_.size() < 12) {
                peers_.emplace_back(std::move(socket));
            } else {
                sendJson(socket, {{"type", "error"}, {"code", "room_busy"},
                                  {"message", "The server has too many open connections."}});
            }
        }
    }
}

void Room::receive(Peer& peer)
{
    if (!peer.input.receive(peer.socket)) {
        peer.disconnected = true;
        return;
    }
    try {
        while (!peer.disconnected && !finished()) {
            const auto line = peer.input.take(maxRequestSize);
            if (!line) {
                return;
            }
            const auto request = Json::parse(*line, nullptr, false);
            handle(peer, request);
        }
    } catch (const std::length_error&) {
        peer.fail("invalid_request", "The request is too large.");
        peer.disconnected = true;
    }
}

void Room::handle(Peer& peer, const Json& request)
{
    const auto* type = stringField(request, "type");
    if (!type) {
        peer.fail("invalid_request", "Send a JSON object with an action type.");
        return;
    }
    if (peer.name.empty()) {
        if (*type == "join") {
            join(peer, request);
        } else {
            peer.fail("unauthorized", "Join the room before sending an action.");
        }
        return;
    }
    if (*type == "start") {
        start(peer);
        return;
    }
    if (!game_) {
        peer.fail("not_ready", "The game has not started.");
        return;
    }
    const auto seat = static_cast<std::size_t>(
        std::distance(seats_.begin(), std::find(seats_.begin(), seats_.end(), &peer)));
    if (seat != game_->actor()) {
        peer.fail("unauthorized", "Wait for your turn.");
        return;
    }
    if (intField(request, "revision", 1, std::numeric_limits<int>::max()) != revision_) {
        peer.fail("stale", "This action does not match the current game state.");
        return;
    }
    action(peer, seat, *type, request);
}

void Room::join(Peer& peer, const Json& request)
{
    if (game_ || seats_.size() >= target_) {
        peer.fail("room_full", game_ ? "The game has already started." : "The room is full.");
        peer.disconnected = true;
        return;
    }
    const auto* name = stringField(request, "name");
    if (!name || !validNickname(*name)) {
        peer.fail("invalid_name", "Use a nickname of 1 to 60 bytes without control characters.");
        return;
    }
    if (std::any_of(seats_.begin(), seats_.end(), [&](const Peer* other) {
            return other->name == *name;
        })) {
        peer.fail("name_taken", "That nickname is in use.");
        return;
    }
    peer.name = *name;
    seats_.push_back(&peer);
    sendLobby();
}

void Room::start(Peer& peer)
{
    if (&peer != seats_.front()) {
        peer.fail("unauthorized", "Only the host can start the game.");
        return;
    }
    if (game_ || seats_.size() != target_ ||
        std::any_of(seats_.begin(), seats_.end(), [](const Peer* seat) { return seat->disconnected; })) {
        peer.fail("not_ready", "Start when every seat is filled and the room is still waiting.");
        return;
    }
    std::vector<std::string> names;
    for (const auto* player : seats_) {
        names.push_back(player->name);
    }
    game_.emplace(std::move(names), std::random_device{}(), rules_);
    sendState();
}

void Room::action(Peer& peer, std::size_t seat, const std::string& type, const Json& request)
{
    std::optional<ActionResult> result;
    if (type == "setup") {
        const auto side = readSide(request);
        const auto goal = intField(request, "goal", 1, 2);
        if (side && goal) {
            result = game_->setup(seat, *side, static_cast<std::size_t>(*goal - 1));
        }
    } else if (type == "place" || type == "legal") {
        const auto card = intField(request, "cardId", 0, std::numeric_limits<CardId>::max());
        const auto side = readSide(request);
        if (card && side && type == "place") {
            // Reachable boards are much smaller. Leave ample room for neighbor arithmetic.
            constexpr int coordLimit = 1000;
            const auto x = intField(request, "x", -coordLimit, coordLimit);
            const auto y = intField(request, "y", -coordLimit, coordLimit);
            if (x && y) {
                result = game_->place(seat, *card, *side, {*x, *y});
            }
        } else if (card && side && type == "legal") {
            const auto& player = game_->playerAt(seat);
            if (game_->phase() != Phase::Place ||
                std::find(player.hand.begin(), player.hand.end(), *card) == player.hand.end()) {
                peer.fail("invalid_move", "Check a card from your hand during the placement step.");
                return;
            }
            Json positions = Json::array();
            Json previews = Json::array();
            for (const auto& [coord, p] : player.board.previews(game_->catalog(), *card, *side)) {
                positions.push_back({coord.x, coord.y});
                previews.push_back({{"points", p.points}, {"covers", p.covered.size()}, {"after", p.after}});
            }
            peer.send({{"type", "legal"}, {"positions", std::move(positions)},
                       {"previews", std::move(previews)}});
            return;
        }
    } else if (type == "draw") {
        if (const auto source = readSource(request)) {
            result = game_->draw(seat, *source);
        }
    } else if (type == "rest") {
        result = game_->rest(seat);
    }

    if (!result) {
        peer.fail("invalid_request", "Check the action type and its parameters.");
    } else if (!*result) {
        peer.fail("invalid_move", result->error);
    } else {
        sendState();
    }
}

}  // namespace

int runLanServer(int playerCount, int port, RuleConfig rules)
{
    const lan::Winsock network;
    const auto listener = lan::listenTcp(port);
    std::cout << "Listening on 0.0.0.0:" << lan::listeningPort(listener) << " for "
              << playerCount << " players.\n" << std::flush;
    Room(playerCount, rules).serve(listener);
    return 0;
}

}  // namespace canopy
