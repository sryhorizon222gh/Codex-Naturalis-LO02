#include "lan/lan.hpp"
#include "lan/protocol.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <deque>
#include <iostream>
#include <limits>
#include <list>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace canopy {
namespace {

using namespace lan;
using Clock = std::chrono::steady_clock;

constexpr std::size_t kMaxChatHistory = 40;
constexpr int kOfflineSkipGraceSec = 15;

std::string nowTimeStr()
{
    const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

std::string trim(std::string s)
{
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    const auto b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool validText(const std::string& s, std::size_t maxLen)
{
    return !s.empty() && s.size() <= maxLen &&
           std::none_of(s.begin(), s.end(), [](unsigned char c) { return c < 32 || c == 127; });
}

const std::string* strField(const Json& j, const char* k)
{
    auto it = j.find(k);
    return it == j.end() ? nullptr : it->get_ptr<const std::string*>();
}

std::optional<int> intField(const Json& j, const char* k, int lo, int hi)
{
    auto it = j.find(k);
    if (it == j.end() || !it->is_number_integer()) return std::nullopt;
    const auto v = it->get<Json::number_integer_t>();
    if (v < lo || v > hi) return std::nullopt;
    return static_cast<int>(v);
}

std::optional<Side> parseSide(const Json& j)
{
    if (const auto* s = strField(j, "side")) {
        if (*s == "front") return Side::Front;
        if (*s == "back") return Side::Back;
    }
    return std::nullopt;
}

std::optional<Source> parseSource(const Json& j)
{
    if (const auto* s = strField(j, "source")) {
        for (std::size_t i = 0; i < sourceKeys.size(); ++i) {
            if (*s == sourceKeys[i]) return drawSources[i];
        }
    }
    return std::nullopt;
}

struct Peer {
    Socket socket;
    LineReader reader;
    std::string name;
    int roomId = 0;
    Clock::time_point lastSeen = Clock::now();
    bool disconnected = false;

    explicit Peer(Socket s) : socket(std::move(s)) {}

    void send(const Json& msg)
    {
        if (!disconnected && !sendJson(socket, msg)) disconnected = true;
    }

    void fail(const char* code, const std::string& msg)
    {
        send({{"type", "error"}, {"code", code}, {"message", msg}});
    }
};

struct Seat {
    std::string name;
    int color = 0;
    Peer* peer = nullptr;
    Clock::time_point offlineSince{};
};

struct HubRoom {
    int id = 0;
    std::string title;
    std::size_t target = 2;
    RuleConfig rules = RuleConfig::foundation();
    std::vector<Seat> seats;
    std::optional<Game> game;
    int revision = 0;
    std::deque<Json> chat;
    Clock::time_point allOfflineSince{};
    bool allOffline = false;
    Clock::time_point offlineTurnSince{};
    std::optional<std::size_t> offlineTurnActor;

    int firstFreeColor() const
    {
        std::array<bool, 4> used{};
        for (const auto& s : seats) used[s.color % 4] = true;
        for (int c = 0; c < 4; ++c) if (!used[c]) return c;
        return 0;
    }

    bool anyOnline() const
    {
        return std::any_of(seats.begin(), seats.end(), [](const Seat& s) { return s.peer != nullptr; });
    }

    int findSeat(const Peer* p) const
    {
        for (std::size_t i = 0; i < seats.size(); ++i)
            if (seats[i].peer == p) return static_cast<int>(i);
        return -1;
    }

    int findSeatByName(const std::string& name) const
    {
        for (std::size_t i = 0; i < seats.size(); ++i)
            if (seats[i].name == name) return static_cast<int>(i);
        return -1;
    }

    void broadcast(const Json& msg)
    {
        for (auto& s : seats) if (s.peer) s.peer->send(msg);
    }

    void pushChat(const std::string& sender, int color, const std::string& text, bool system)
    {
        Json msg{
            {"type", "chat"},
            {"scope", "room"},
            {"roomId", id},
            {"sender", sender},
            {"color", color},
            {"text", text},
            {"time", nowTimeStr()},
            {"system", system}
        };
        chat.push_back(msg);
        if (chat.size() > kMaxChatHistory) chat.pop_front();
        broadcast(msg);
    }

    Json summary(const std::string& viewerName) const
    {
        Json plist = Json::array();
        bool canRejoin = false;
        for (const auto& s : seats) {
            const bool on = s.peer != nullptr;
            plist.push_back({{"name", s.name}, {"color", s.color}, {"online", on}});
            if (game && game->phase() != Phase::Finished && !on && s.name == viewerName) canRejoin = true;
        }
        return {
            {"id", id},
            {"title", title},
            {"deck", "base"},
            {"mode", "classic"},
            {"target", target},
            {"count", seats.size()},
            {"started", game.has_value()},
            {"finished", game.has_value() && game->phase() == Phase::Finished},
            {"canRejoin", canRejoin},
            {"players", std::move(plist)}
        };
    }

    void sendRoomSnapshot()
    {
        Json plist = Json::array();
        for (const auto& s : seats) {
            plist.push_back({{"name", s.name}, {"color", s.color}, {"online", s.peer != nullptr}});
        }
        for (std::size_t i = 0; i < seats.size(); ++i) {
            if (!seats[i].peer) continue;
            seats[i].peer->send({
                {"type", "room"},
                {"roomId", id},
                {"title", title},
                {"deck", "base"},
                {"mode", "classic"},
                {"scoreTarget", rules.scoreTarget()},
                {"target", target},
                {"seat", i},
                {"host", i == 0},
                {"players", plist}
            });
        }
    }

    Json buildPublicState() const
    {
        constexpr std::array<const char*, 5> phases{"setup", "place", "draw", "rival", "finished"};
        constexpr std::array<const char*, 3> stages{"regular", "closing", "final"};
        const auto scores = game->scores();
        Json players = Json::array();
        for (std::size_t i = 0; i < seats.size(); ++i) {
            players.push_back({
                {"name", seats[i].name},
                {"immediate", scores[i].immediate},
                {"handSize", scores[i].handSize},
                {"color", seats[i].color},
                {"online", seats[i].peer != nullptr}
            });
        }
        // Ordered public boards from event stream preserve exact diagonal overlap stacking.
        Json publicBoards = Json::array();
        for (std::size_t i = 0; i < seats.size(); ++i) publicBoards.push_back(Json::array());
        for (const auto& ev : game->events()) {
            if (const auto* e = std::get_if<CampPlaced>(&ev)) {
                publicBoards[e->seat].push_back({
                    {"x", 0}, {"y", 0}, {"cardId", e->card}, {"side", sideKey(e->side)},
                    {"covered", game->playerAt(e->seat).board.tiles().at({0, 0}).covered.to_ulong()}
                });
            } else if (const auto* e = std::get_if<CardPlaced>(&ev)) {
                publicBoards[e->seat].push_back({
                    {"x", e->where.x}, {"y", e->where.y}, {"cardId", e->card}, {"side", sideKey(e->side)},
                    {"covered", game->playerAt(e->seat).board.tiles().at(e->where).covered.to_ulong()}
                });
            }
        }
        Json market = Json::array();
        for (std::size_t i = 0; i < drawSources.size(); ++i) {
            const auto src = drawSources[i];
            Json slot{{"source", sourceKeys[i]}};
            if (src == Source::FieldDeck || src == Source::SurveyDeck) {
                const auto kind = src == Source::FieldDeck ? Kind::Field : Kind::Survey;
                slot["count"] = game->market().deckSize(kind);
                if (auto k = game->market().topKingdom(game->catalog(), kind)) {
                    slot["topKingdom"] = static_cast<int>(*k);
                }
            } else {
                const auto card = game->market().visible(src);
                slot["cardId"] = card ? Json(*card) : Json(nullptr);
            }
            market.push_back(std::move(slot));
        }
        Json state{
            {"type", "state"},
            {"roomId", id},
            {"title", title},
            {"revision", revision},
            {"base", true},
            {"deck", "base"},
            {"mode", "classic"},
            {"scoreTarget", rules.scoreTarget()},
            {"drawOnFinalRound", rules.drawOnFinalRound},
            {"round", game->round()},
            {"phase", phases.at(static_cast<std::size_t>(game->phase()))},
            {"stage", stages.at(static_cast<std::size_t>(game->stage()))},
            {"actor", game->phase() == Phase::Finished ? Json(nullptr) : Json(game->actor())},
            {"firstPlayer", game->firstPlayer()},
            {"players", std::move(players)},
            {"publicBoards", std::move(publicBoards)},
            {"publicGoals", game->publicGoals()},
            {"market", std::move(market)}
        };
        if (const auto& res = game->result()) {
            Json rows = Json::array();
            for (const auto& r : res->rows) {
                Json gs = Json::array();
                for (const auto& g : r.goals) {
                    gs.push_back({{"name", g.name}, {"groups", g.groups}, {"points", g.points}});
                }
                rows.push_back({{"name", r.name}, {"immediate", r.immediate},
                                {"goals", std::move(gs)}, {"total", r.total()}});
            }
            constexpr std::array<const char*, 3> reasons{
                "score target reached", "both decks emptied", "no legal moves for a full round"
            };
            state["result"] = {
                {"rows", std::move(rows)},
                {"winners", res->winners},
                {"endReason", reasons.at(static_cast<std::size_t>(*game->endReason()))}
            };
        }
        return state;
    }

    Json buildPrivateState(std::size_t seat) const
    {
        const auto& p = game->playerAt(seat);
        Json view{
            {"hand", p.hand},
            {"camp", p.camp},
            {"visible", p.board.visible(game->catalog())},
            {"canRest", game->actor() == seat && game->phase() == Phase::Place && game->canRest()}
        };
        if (p.privateGoal) view["privateGoal"] = *p.privateGoal;
        else view["offeredGoals"] = p.offeredGoals;
        return view;
    }

    void sendStateTo(std::size_t seat, bool bumpRevision = false)
    {
        if (!game) return;
        if (bumpRevision) ++revision;
        Json view = buildPublicState();
        if (seats[seat].peer) {
            view["seat"] = seat;
            view["you"] = buildPrivateState(seat);
            seats[seat].peer->send(view);
        }
    }

    void broadcastState()
    {
        if (!game) return;
        ++revision;
        Json view = buildPublicState();
        for (std::size_t i = 0; i < seats.size(); ++i) {
            if (!seats[i].peer) continue;
            view["seat"] = i;
            view["you"] = buildPrivateState(i);
            seats[i].peer->send(view);
        }
        if (game->phase() == Phase::Finished || seats[game->actor()].peer != nullptr) {
            offlineTurnActor.reset();
        } else if (offlineTurnActor != game->actor()) {
            offlineTurnActor = game->actor();
            offlineTurnSince = Clock::now();
        }
    }
};

class Hub {
public:
    explicit Hub(int heartbeatSec) : heartbeatSec_(std::max(5, heartbeatSec)) {}

    void serve(const Socket& listener, const std::atomic<bool>& running)
    {
        while (running.load()) {
            std::vector<NativeSocket> watched;
            watched.reserve(1 + peers_.size());
            watched.push_back(listener.get());
            for (const auto& p : peers_) watched.push_back(p.socket.get());
            std::vector<NativeSocket> ready;
            if (!selectReadable(watched, 100, ready)) {
                if (!running.load()) break;
                continue;
            }
            auto isReady = [&](NativeSocket s) {
                return std::find(ready.begin(), ready.end(), s) != ready.end();
            };
            const auto now = Clock::now();
            for (auto& p : peers_) {
                if (p.disconnected) continue;
                if (isReady(p.socket.get())) receive(p);
                if (!p.disconnected && now - p.lastSeen > std::chrono::seconds(heartbeatSec_)) {
                    p.fail("timeout", "Heartbeat timed out.");
                    p.disconnected = true;
                }
            }
            cleanupDisconnected();
            tickRooms(now);
            if (isReady(listener.get())) {
                try {
                    auto sock = acceptTcp(listener);
                    if (peers_.size() < 64) {
                        peers_.emplace_back(std::move(sock));
                    } else {
                        sendJson(sock, {{"type", "error"}, {"code", "server_busy"}, {"message", "Server full."}});
                    }
                } catch (...) {
                }
            }
        }
    }

private:
    HubRoom* findRoom(int id)
    {
        for (auto& r : rooms_) if (r.id == id) return &r;
        return nullptr;
    }

    Json roomsFor(const std::string& name) const
    {
        Json arr = Json::array();
        for (const auto& r : rooms_) arr.push_back(r.summary(name));
        return arr;
    }

    void broadcastLobbyRooms()
    {
        for (auto& p : peers_) {
            if (!p.disconnected && !p.name.empty() && p.roomId == 0) {
                p.send({{"type", "rooms"}, {"rooms", roomsFor(p.name)}});
            }
        }
    }

    void receive(Peer& p)
    {
        const auto status = p.reader.tryReceive(p.socket);
        if (status == RecvStatus::Closed) {
            p.disconnected = true;
            return;
        }
        p.lastSeen = Clock::now();
        try {
            while (!p.disconnected) {
                auto line = p.reader.take(maxRequestSize);
                if (!line) return;
                auto req = Json::parse(*line, nullptr, false);
                if (!req.is_object()) {
                    p.fail("invalid_request", "Expected a JSON object.");
                    continue;
                }
                handle(p, req);
            }
        } catch (const std::length_error&) {
            p.fail("invalid_request", "Request too large.");
            p.disconnected = true;
        }
    }

    void detachFromRoom(Peer& p, bool notifyLobby)
    {
        if (p.roomId == 0) return;
        HubRoom* r = findRoom(p.roomId);
        p.roomId = 0;
        if (!r) return;
        const int idx = r->findSeat(&p);
        if (idx < 0) return;
        if (!r->game) {
            const std::string leftName = r->seats[idx].name;
            r->seats.erase(r->seats.begin() + idx);
            if (r->seats.empty()) {
                rooms_.remove_if([id = r->id](const HubRoom& item) { return item.id == id; });
            } else {
                r->pushChat("系统", 4, leftName + " 离开了房间", true);
                r->sendRoomSnapshot();
            }
        } else {
            r->seats[idx].peer = nullptr;
            r->seats[idx].offlineSince = Clock::now();
            if (r->game->phase() != Phase::Finished) {
                r->pushChat("系统", 4, r->seats[idx].name + " 已掉线（支持同昵称重连）", true);
                r->broadcastState();
            }
            if (!r->anyOnline()) {
                r->allOffline = true;
                r->allOfflineSince = Clock::now();
            }
        }
        if (notifyLobby) broadcastLobbyRooms();
    }

    void cleanupDisconnected()
    {
        bool any = false;
        for (auto& p : peers_) {
            if (p.disconnected) {
                detachFromRoom(p, false);
                any = true;
            }
        }
        if (any) {
            peers_.remove_if([](const Peer& p) { return p.disconnected; });
            broadcastLobbyRooms();
        }
    }

    void tickRooms(Clock::time_point now)
    {
        bool listChanged = false;
        for (auto it = rooms_.begin(); it != rooms_.end(); ) {
            auto& r = *it;
            if (r.game && r.game->phase() != Phase::Finished && r.anyOnline()) {
                const auto actor = r.game->actor();
                if (r.seats[actor].peer == nullptr) {
                    if (r.offlineTurnActor != actor) {
                        r.offlineTurnActor = actor;
                        r.offlineTurnSince = now;
                    } else if (now - r.offlineTurnSince >= std::chrono::seconds(kOfflineSkipGraceSec)) {
                        const std::string skipped = r.seats[actor].name;
                        if (r.game->skipOfflineTurn(actor)) {
                            r.pushChat("系统", 4, skipped + " 掉线超时，已自动跳过本回合", true);
                            r.broadcastState();
                        }
                    }
                } else {
                    r.offlineTurnActor.reset();
                }
            }
            const bool emptyFinished = r.game && r.game->phase() == Phase::Finished && !r.anyOnline();
            const bool expiredOffline = r.allOffline && now - r.allOfflineSince > std::chrono::seconds(120);
            if (emptyFinished || expiredOffline) {
                it = rooms_.erase(it);
                listChanged = true;
            } else {
                ++it;
            }
        }
        if (listChanged) broadcastLobbyRooms();
    }

    void handle(Peer& p, const Json& req)
    {
        const auto* type = strField(req, "type");
        if (!type) { p.fail("invalid_request", "Missing type."); return; }
        if (*type == "ping") { p.send({{"type", "pong"}}); return; }

        if (p.name.empty()) {
            if (*type != "hello") { p.fail("unauthorized", "Send hello with nickname first."); return; }
            const auto* raw = strField(req, "name");
            std::string name = raw ? trim(*raw) : std::string{};
            if (!validText(name, 40)) { p.fail("invalid_name", "昵称需为 1–40 字节且不含控制字符。"); return; }
            const bool taken = std::any_of(peers_.begin(), peers_.end(), [&](const Peer& other) {
                return &other != &p && !other.disconnected && other.name == name;
            });
            if (taken) { p.fail("name_taken", "该昵称当前已在线，请换一个昵称。"); return; }
            p.name = std::move(name);
            p.send({{"type", "welcome"}, {"name", p.name}, {"rooms", roomsFor(p.name)}});
            for (const auto& c : lobbyChat_) p.send(c);
            return;
        }

        if (*type == "list_rooms") {
            p.send({{"type", "rooms"}, {"rooms", roomsFor(p.name)}});
            return;
        }
        if (*type == "chat") {
            const auto* raw = strField(req, "text");
            std::string text = raw ? trim(*raw) : std::string{};
            if (!validText(text, 300)) return;
            if (auto* r = findRoom(p.roomId)) {
                const int idx = r->findSeat(&p);
                r->pushChat(p.name, idx >= 0 ? r->seats[idx].color : 0, text, false);
            } else {
                Json msg{{"type", "chat"}, {"scope", "lobby"}, {"roomId", 0}, {"sender", p.name},
                         {"color", 0}, {"text", text}, {"time", nowTimeStr()}, {"system", false}};
                lobbyChat_.push_back(msg);
                if (lobbyChat_.size() > kMaxChatHistory) lobbyChat_.pop_front();
                for (auto& other : peers_) if (!other.disconnected && other.roomId == 0 && !other.name.empty()) other.send(msg);
            }
            return;
        }
        if (*type == "create_room") {
            if (p.roomId != 0) { p.fail("in_room", "请先离开当前房间。"); return; }
            const auto target = intField(req, "target", 2, 4);
            if (!target) { p.fail("invalid_request", "人数需在 2–4 之间。"); return; }
            std::string title = strField(req, "title") ? trim(*strField(req, "title")) : std::string{};
            if (!validText(title, 48)) title = p.name + " 的房间";

            HubRoom room;
            room.id = nextRoomId_++;
            room.title = std::move(title);
            room.target = static_cast<std::size_t>(*target);
            room.rules = RuleConfig::foundation();
            room.seats.push_back({p.name, 0, &p, {}});
            rooms_.push_back(std::move(room));
            p.roomId = rooms_.back().id;
            rooms_.back().pushChat("系统", 4, p.name + " 创建了房间", true);
            rooms_.back().sendRoomSnapshot();
            broadcastLobbyRooms();
            return;
        }
        if (*type == "join_room" || *type == "rejoin_room") {
            if (p.roomId != 0) { p.fail("in_room", "请先离开当前房间。"); return; }
            const auto rid = intField(req, "roomId", 1, std::numeric_limits<int>::max());
            HubRoom* r = rid ? findRoom(*rid) : nullptr;
            if (!r) { p.fail("not_found", "房间不存在。"); return; }
            if (r->game) {
                const int idx = r->findSeatByName(p.name);
                if (idx < 0 || r->seats[idx].peer != nullptr || r->game->phase() == Phase::Finished) {
                    p.fail("already_started", "房间已开局，且没有可重连的同昵称座位。");
                    return;
                }
                r->seats[idx].peer = &p;
                r->allOffline = false;
                if (r->offlineTurnActor == static_cast<std::size_t>(idx)) r->offlineTurnActor.reset();
                p.roomId = r->id;
                for (const auto& c : r->chat) p.send(c);
                r->pushChat("系统", 4, p.name + " 已重新连接", true);
                r->broadcastState();
                broadcastLobbyRooms();
                return;
            }
            if (r->seats.size() >= r->target) { p.fail("room_full", "房间已满。"); return; }
            if (r->findSeatByName(p.name) >= 0) { p.fail("name_taken", "房间内已有同名玩家。"); return; }
            r->seats.push_back({p.name, r->firstFreeColor(), &p, {}});
            p.roomId = r->id;
            for (const auto& c : r->chat) p.send(c);
            r->pushChat("系统", 4, p.name + " 加入了房间", true);
            r->sendRoomSnapshot();
            broadcastLobbyRooms();
            return;
        }
        if (*type == "leave_room") {
            detachFromRoom(p, true);
            p.send({{"type", "left_room"}, {"rooms", roomsFor(p.name)}});
            return;
        }

        HubRoom* r = findRoom(p.roomId);
        if (!r) { p.fail("not_in_room", "请先加入一个房间。"); return; }
        const int seatIdx = r->findSeat(&p);
        if (seatIdx < 0) { p.fail("unauthorized", "座位无效。"); return; }
        const auto seat = static_cast<std::size_t>(seatIdx);

        if (*type == "set_color") {
            if (r->game) { p.fail("already_started", "开局后不能更换棋子颜色。"); return; }
            const auto color = intField(req, "color", 0, 3);
            if (!color) { p.fail("invalid_request", "颜色需为 0–3。"); return; }
            for (std::size_t i = 0; i < r->seats.size(); ++i) {
                if (i != seat && r->seats[i].color == *color) {
                    p.fail("color_taken", "该颜色已被其他玩家选择。");
                    return;
                }
            }
            r->seats[seat].color = *color;
            r->sendRoomSnapshot();
            broadcastLobbyRooms();
            return;
        }
        if (*type == "start") {
            if (seat != 0) { p.fail("unauthorized", "只有房主可以开始对局。"); return; }
            if (r->game || r->seats.size() != r->target || !r->anyOnline()) {
                p.fail("not_ready", "请等待所有座位到齐后再开始。");
                return;
            }
            std::vector<std::string> names;
            for (const auto& s : r->seats) names.push_back(s.name);
            r->game.emplace(std::move(names), std::random_device{}(), r->rules);
            r->pushChat("系统", 4, "对局开始！", true);
            r->broadcastState();
            broadcastLobbyRooms();
            return;
        }
        if (!r->game) { p.fail("not_ready", "对局尚未开始。"); return; }

        if (*type == "skip_offline") {
            if (r->game->phase() == Phase::Finished) return;
            const auto actor = r->game->actor();
            if (r->seats[actor].peer != nullptr) {
                p.fail("invalid_move", "当前行动玩家在线，不能跳过。");
                return;
            }
            const std::string skipped = r->seats[actor].name;
            if (r->game->skipOfflineTurn(actor)) {
                r->pushChat("系统", 4, skipped + " 已掉线，回合已被跳过", true);
                r->broadcastState();
            }
            return;
        }

        if (r->game->phase() == Phase::Finished) { p.fail("finished", "对局已结束。"); return; }
        if (seat != r->game->actor()) { p.fail("unauthorized", "还没轮到你的回合。"); return; }
        if (intField(req, "revision", 1, std::numeric_limits<int>::max()) != r->revision) {
            p.fail("stale", "状态已更新，请重试。");
            return;
        }

        std::optional<ActionResult> res;
        if (*type == "setup") {
            const auto side = parseSide(req);
            const auto goal = intField(req, "goal", 1, 2);
            if (side && goal) res = r->game->setup(seat, *side, static_cast<std::size_t>(*goal - 1));
        } else if (*type == "legal" || *type == "place") {
            const auto card = intField(req, "cardId", 0, std::numeric_limits<CardId>::max());
            const auto side = parseSide(req);
            if (card && side && *type == "legal") {
                const auto& pl = r->game->playerAt(seat);
                if (r->game->phase() != Phase::Place ||
                    std::find(pl.hand.begin(), pl.hand.end(), *card) == pl.hand.end()) {
                    p.fail("invalid_move", "请查询手牌中的卡牌。");
                    return;
                }
                Json positions = Json::array(), previews = Json::array();
                for (const auto& [coord, pr] : pl.board.previews(r->game->catalog(), *card, *side)) {
                    positions.push_back({coord.x, coord.y});
                    previews.push_back({{"points", pr.points}, {"covers", pr.covered.size()}, {"after", pr.after}});
                }
                p.send({{"type", "legal"}, {"positions", std::move(positions)}, {"previews", std::move(previews)}});
                return;
            }
            if (card && side && *type == "place") {
                const auto x = intField(req, "x", -1000, 1000);
                const auto y = intField(req, "y", -1000, 1000);
                if (x && y) res = r->game->place(seat, *card, *side, {*x, *y});
            }
        } else if (*type == "draw") {
            if (auto src = parseSource(req)) res = r->game->draw(seat, *src);
        } else if (*type == "rest") {
            res = r->game->rest(seat);
        }

        if (!res) p.fail("invalid_request", "请求参数无效。");
        else if (!*res) p.fail("invalid_move", res->error);
        else r->broadcastState();
    }

    int heartbeatSec_;
    int nextRoomId_ = 1;
    std::list<Peer> peers_;
    std::list<HubRoom> rooms_;
    std::deque<Json> lobbyChat_;
};

}  // namespace

namespace lan {

struct HubServer::Impl {
    std::unique_ptr<NetInit> net;
    Socket listener;
};

HubServer::HubServer() : impl_(std::make_unique<Impl>()) {}

HubServer::~HubServer()
{
    stop();
}

int HubServer::start(int port, int heartbeatTimeoutSec, std::string* error)
{
    stop();
    try {
        impl_->net = std::make_unique<NetInit>();
        impl_->listener = listenTcp(port);
        const int bound = listeningPort(impl_->listener);
        port_.store(bound);
        running_.store(true);
        worker_ = std::thread([this, heartbeatTimeoutSec]() {
            Hub hub(heartbeatTimeoutSec);
            hub.serve(impl_->listener, running_);
            running_.store(false);
        });
        return bound;
    } catch (const std::exception& e) {
        if (error) *error = e.what();
        impl_->listener.close();
        impl_->net.reset();
        running_.store(false);
        port_.store(0);
        return 0;
    }
}

void HubServer::stop()
{
    running_.store(false);
    if (worker_.joinable()) worker_.join();
    if (impl_) {
        impl_->listener.close();
        impl_->net.reset();
    }
    port_.store(0);
}

}  // namespace lan

int runHubServer(int port, int heartbeatTimeoutSec)
{
    const lan::NetInit net;
    const auto listener = lan::listenTcp(port);
    const int bound = lan::listeningPort(listener);
    std::cout << "Hub listening on 0.0.0.0:" << bound << " (local IP hint: " << lan::localIpv4Hint() << ")\n"
              << std::flush;
    std::atomic<bool> running{true};
    Hub(heartbeatTimeoutSec).serve(listener, running);
    return 0;
}

}  // namespace canopy
