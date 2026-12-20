#include "fixtures.hpp"
#include "session/session.hpp"
#include "achievements/tracker.hpp"

using namespace test;
using namespace codex::session;
using namespace codex::achievements;

namespace {
void start(MatchSession& s)
{
    while (s.game().phase() == Phase::SetupStarter) CHECK(s.chooseStarterSide(s.game().actor(), back));
    while (s.game().phase() == Phase::SetupObjective) CHECK(s.chooseSecretObjective(s.game().actor(), 0));
}

void placeBack(MatchSession& s, std::size_t index = 0)
{
    const auto& g = s.game();
    auto id = g.activePlayer().hand().at(index);
    auto spots = g.activePlayer().board().legalPositions(g.catalog(), id, back);
    CHECK(s.place(g.actor(), id, back, spots.at(0)));
}

MatchSession load(const MatchSession& s)
{
    auto parsed = deserializeRecord(serializeRecord(s.toRecord()));
    CHECK(parsed.record);
    auto loaded = MatchSession::fromRecord(std::move(*parsed.record));
    CHECK(loaded.session);
    return std::move(*loaded.session);
}
}  // namespace

TEST(session, history)
{
    MatchSession s(players(1), 7);
    CHECK(s.chooseStarterSide(0, front));
    CHECK(s.undo() && s.cursor() == 0);
    auto revision = s.revision();
    CHECK(!s.execute(nullptr) && !s.rest(0));
    CHECK(s.cursor() == 0 && s.actionCount() == 1 && s.revision() == revision);
    CHECK(s.redo());
    start(s);
    CHECK(s.actionAt(1).describe(s.players()) == "P0 chose secret objective");
    placeBack(s);
    CHECK(s.draw(0, available(s.game())) && s.playRival());
    auto end = s.cursor();
    CHECK(s.undo() && s.cursor() == end - 2 && s.game().phase() == Phase::Draw);
    CHECK(s.redo() && s.cursor() == end && s.game().phase() == Phase::Place);
    auto copy = s.clone();
    CHECK(copy.undo() && copy.draw(0, available(copy.game())));
    CHECK(!copy.canRedo() && copy.actionCount() == end - 1 && s.cursor() == end);
    while (s.game().phase() != Phase::Finished) {
        CHECK(s.game().round() < 100);
        if (s.game().phase() == Phase::Draw) CHECK(s.draw(0, available(s.game())));
        else if (s.game().phase() == Phase::Rival) CHECK(s.playRival());
        else placeBack(s);
    }
    CHECK(!s.undo() && !s.redo() && !s.seek(s.cursor() + 1));
    auto replay = load(s);
    CHECK(replay.seek(0) && replay.seek(s.actionCount()));
    CHECK(replay.game().phase() == Phase::Finished);
}

TEST(session, consent)
{
    MatchConfig config;
    config.undoAllowed = false;
    THROWS(std::invalid_argument, MatchSession(players(1), 7, config));
    MatchSession s(players(2), 7, config);
    start(s);
    CHECK(!s.canUndo() && !s.undo() && s.seek(1));
    CHECK(!s.canRedo() && !s.redo());
    auto r = s.toRecord();
    r.players.resize(1);
    CHECK(!deserializeRecord(serializeRecord(r)).record);
    CHECK(!MatchSession::fromRecord(std::move(r)).session);
}

TEST(session, committed_branch)
{
    MatchSession s(players(2), 7);
    AchievementTracker tracker;
    start(s);
    s.markCommitted();
    placeBack(s);
    auto pending = load(s);
    CHECK(pending.hasUncommittedActions());
    tracker.resync(pending.game(), pending.committedEventCount());
    tracker.observe(pending.game());
    auto count = [&] { return tracker.profile().stat(StatKey::CardsPlayed); };
    CHECK(count() == 1);
    s.markCommitted();
    CHECK(load(s).committedEventCount() == s.game().events().size());
    auto sync = [&] {
        tracker.resync(s.game(), s.committedEventCount());
        CHECK(tracker.observe(s.game()).empty() && count() == 1);
    };
    CHECK(s.undo());
    sync();
    CHECK(s.redo());
    sync();
    CHECK(s.draw(s.game().actor(), available(s.game())));
    s.markCommitted();
    auto committed = s.cursor();
    CHECK(s.undo() && s.undo());
    auto rev = s.revision();
    placeBack(s, 1);
    CHECK(s.revision() == rev + 1 && !s.canRedo());
    s.markCommitted();
    s = load(s);
    CHECK(s.committedCursor() == committed && committed > s.actionCount());
    sync();
    CHECK(s.draw(s.game().actor(), available(s.game())));
    sync();
    placeBack(s);
    tracker.observe(s.game());
    tracker.observe(s.game());
    CHECK(count() == 2);
}

TEST(session, records)
{
    MatchConfig config;
    config.expansion = expansions::ExpansionId::Chronicles;
    MatchSession s({{"  林 A=|%  ", PawnColor::Red}}, 7, config);
    CHECK(s.players()[0].name == "林 A=|%");
    start(s);
    auto r = s.toRecord();
    r.players[0].name += "\r\n";
    auto text = serializeRecord(r);
    CHECK(text.find("player=Red|林 A=|%25%0D%0A\n") != text.npos);
    auto parsed = deserializeRecord("\r\n" + text);
    CHECK(parsed.record && serializeRecord(*parsed.record) == text);
    auto bad = [&](std::string key, std::string value) {
        auto input = text;
        input.replace(input.find(key), key.size(), value);
        CHECK(!deserializeRecord(input).record);
    };
    CHECK(text.find("version=2\ncatalog_version=2\ncatalog_fingerprint=") == 0);
    auto legacy = deserializeRecord("version=1\n");
    CHECK(!legacy.record && legacy.error.find("legacy") != text.npos);
    bad("version=2", "version=3");
    bad("catalog_version=2", "catalog_version=1");
    bad("catalog_version=2\n", "");
    bad(r.catalogFingerprint, "xyz");
    bad(r.catalogFingerprint, "ABCDEF0123456789");
    bad("catalog_fingerprint=" + r.catalogFingerprint + "\n", "");
    auto changed = text;
    changed.replace(changed.find(r.catalogFingerprint), 16, "0000000000000000");
    auto mismatch = deserializeRecord(changed);
    CHECK(mismatch.record);
    auto rejected = MatchSession::fromRecord(std::move(*mismatch.record));
    CHECK(!rejected.session && rejected.error.find("fingerprint") != text.npos);
    auto mixed = s.toRecord();
    mixed.catalogFingerprint = catalogFingerprintHex(StandardCardFactory{}.createCatalog(),
                                                   StandardObjectiveFactory{}.createCatalog());
    CHECK(!MatchSession::fromRecord(std::move(mixed)).session);
    r.catalogFingerprint.clear();
    THROWS(std::invalid_argument, serializeRecord(r));
    bad("seed=7\n", "");
    bad("seed=7", "seed=4294967296");
    bad("chronicles", "other");
    bad("%25", "%ZZ");
    bad("cursor=2", "cursor=3");
    bad("starter 0 b", "starter 0 B");
    for (auto line : {"version=1", "unknown=x", "oops", "action=rival x", "action=draw 0 gold",
                      "action=rest -1", "action=objective 0 2", "action=place 0 1 f 0 1x"})
        CHECK(!deserializeRecord(text + line).record);
    r = s.toRecord();
    r.actions.push_back(std::make_unique<RivalTurnCommand>());
    CHECK(!MatchSession::fromRecord(std::move(r)).session);
    r = s.toRecord();
    r.actions.push_back(nullptr);
    CHECK(!MatchSession::fromRecord(std::move(r)).session);
}

TEST(session, observer_and_ai_seats)
{
    struct Observer final : SessionObserver {
        std::vector<std::string> calls;
        void onMatchStarted(const Game&) override { calls.push_back("start"); }
        void onActionsCommitted(const Game&) override { calls.push_back("commit"); }
        void onSessionResynced(const Game& g, std::size_t events, bool loaded, bool branch) override
        {
            CHECK(!(loaded && branch));
            CHECK(events <= g.events().size());
            calls.push_back((loaded ? "load " : branch ? "branch " : "sync ") + std::to_string(events));
        }
    } observer;
    MatchConfig config;
    config.aiSeats[1] = "heuristic";
    MatchSession s(players(2), 7, config);
    s.sync(observer, true);
    start(s);
    s.sync(observer);
    const auto before = std::to_string(s.game().events().size());
    placeBack(s);
    s.sync(observer);
    s.sync(observer);
    const auto after = std::to_string(s.game().events().size());
    CHECK(s.undo());
    s.sync(observer);
    CHECK(s.redo());
    s.sync(observer);
    CHECK(s.undo());
    s.sync(observer);
    placeBack(s, 1);
    s.sync(observer);
    CHECK(!s.hasPendingBranch() && !s.hasUncommittedActions());
    const auto text = serializeRecord(s.toRecord());
    CHECK(text.find("ai_seat=1|heuristic\naction=") != std::string::npos);
    auto restored = load(s);
    CHECK(restored.config().aiSeats == config.aiSeats);
    restored.sync(observer, false, true);
    const std::vector<std::string> expected{"start", "commit", "commit", "sync " + before,
        "sync " + after, "sync " + before, "branch " + before,
        "load " + std::to_string(s.game().events().size())};
    CHECK(observer.calls == expected);

    const auto plain = serializeRecord(MatchSession(players(2), 7).toRecord());
    CHECK(plain.find("ai_seat=") == std::string::npos);
    for (auto line : {"2|random", "1|unknown", "1", "|greedy", "0|random|greedy", "0|greedy\nai_seat=0|random"})
        CHECK(!deserializeRecord(plain + "ai_seat=" + line + "\n").record);
    const auto solo = serializeRecord(MatchSession(players(1), 7).toRecord());
    CHECK(!deserializeRecord(solo + "ai_seat=0|random\n").record);
    config.aiSeats = {{0, "random"}};
    THROWS(std::invalid_argument, MatchSession(players(1), 7, config));
    config.aiSeats = {{2, "random"}};
    THROWS(std::invalid_argument, MatchSession(players(2), 7, config));
    auto bad = s.toRecord();
    bad.config.aiSeats[1] = "unknown";
    CHECK(!MatchSession::fromRecord(std::move(bad)).session);
}

TEST(session, consecutive_ai_history)
{
    MatchConfig config;
    config.aiSeats = {{0, "random"}, {2, "greedy"}, {3, "random"}};
    MatchSession s(players(4), 1, config);
    CHECK(s.chooseStarterSide(0, back));
    CHECK(!s.canUndo());
    start(s);
    while (s.game().actor() != 1) {
        placeBack(s);
        CHECK(s.draw(s.game().actor(), available(s.game())));
    }
    s.markCommitted();
    const auto snapshot = serializeRecord(s.toRecord());
    const auto events = s.game().events().size();
    for (int i = 0; i < 3; ++i) {
        CHECK(s.undo() && s.game().phase() == Phase::SetupObjective && s.game().actor() == 1);
        CHECK(!s.chooseSecretObjective(1, 99) && s.canRedo());
        s = load(s);
        CHECK(s.redo() && s.game().events().size() == events);
        CHECK(serializeRecord(s.toRecord()) == snapshot);
    }
    CHECK(s.seek(6));
    auto partial = load(s);
    CHECK(partial.resumeResponses() && serializeRecord(partial.toRecord()) == snapshot);
    CHECK(s.undo() && s.cursor() == 5);
    CHECK(s.chooseSecretObjective(1, 1) && !s.canRedo() && s.actionCount() == 6);
}

TEST(session, exact_intermediate_redo)
{
    MatchConfig config;
    config.aiSeats = {{1, "random"}, {2, "random"}};
    MatchSession s(players(3), 1, config);
    start(s);
    CHECK(s.seek(2));
    const auto expected = serializeRecord(s.toRecord());
    const auto events = s.game().events().size();
    CHECK(s.undo() && s.cursor() == 1);
    CHECK(!s.chooseStarterSide(0, front));
    CHECK(s.redo() && s.cursor() == 2);
    CHECK(s.game().events().size() == events && serializeRecord(s.toRecord()) == expected);
    CHECK(s.undo() && s.undo() && s.redo() && s.cursor() == 1);
    auto copy = s.clone();
    CHECK(copy.redo() && copy.cursor() == 2);
    CHECK(s.chooseStarterSide(1, front) && !s.canRedo());
}
