#include "fixtures.hpp"
#include "achievements/tracker.hpp"
#include "console/profile_store.hpp"

#include <chrono>
#include <limits>

using namespace test;
using namespace codex::achievements;

namespace {
using Key = StatKey;

// Inject short public event traces into a mutable fixture only. Never play it afterwards.
void replay(Game& game, std::vector<GameEvent> events, GameResult result)
{
    events.emplace_back(GameFinished{EndReason::ScoreTarget, result.winners});
    const_cast<std::vector<GameEvent>&>(game.events()) = std::move(events);
    const_cast<std::optional<GameResult>&>(game.result()) = std::move(result);
}

GameResult scores(int first, int second)
{
    GameResult result;
    result.rows.resize(2);
    result.rows[0].immediateScore = first;
    result.rows[1].immediateScore = second;
    result.winners = {0};
    return result;
}

void checkUnlocked(const AchievementTracker& tracker, std::initializer_list<const char*> ids)
{
    for (auto id : ids)
        if (!tracker.profile().isUnlocked(id)) throw Failure(std::string("Missing ") + id);
}
}  // namespace

TEST(achievements, catalog_and_rules)
{
    auto catalog = StandardAchievementFactory{}.createCatalog();
    CHECK(catalog.size() == 37);
    std::set<std::string> ids;
    auto it = catalog.cbegin();
    CHECK((it++)->id() == "scribe_1");
    CHECK(it->id() == "scribe_2");
    for (const auto& a : catalog) {
        CHECK(ids.insert(a.id()).second);
        CHECK(catalog.find(a.id()) == &a);
        CHECK(a.isHidden() == (ids.size() > 21));
    }
    CHECK(std::next(catalog.begin(), 36)->id() == "pure_track");
    CHECK(!catalog.find("missing"));
    THROWS(std::invalid_argument, catalog.add(nullptr));
    THROWS(std::invalid_argument, catalog.add(std::make_unique<Achievement>(
        "scribe_1", "duplicate", "", AchievementCategory::Cumulative, false, std::make_unique<FlagRule>("x"))));
    THROWS(std::invalid_argument, Achievement("x", "X", "", AchievementCategory::Milestone, false, nullptr));
    CHECK(!AllOfRule({}).isSatisfied({}, {}));
    std::vector<std::unique_ptr<AchievementRule>> children;
    children.push_back(std::make_unique<FlagRule>("x"));
    children.push_back(std::make_unique<FlagRule>("y"));
    AnyOfRule any(std::move(children));
    MatchStats match;
    CHECK(any.progress({}, match)->current == 0);
    match.setFlag("y");
    CHECK(any.isSatisfied({}, match));
    match.reset();
    CHECK(!any.isSatisfied({}, match));
}

TEST(achievements, snapshots)
{
    CHECK(deserializeSnapshot("").stats.empty());
    const auto snapshot = deserializeSnapshot(
        "\r\n# ignored\r\nversion=1\r\ncards_played=42\r\nbogus=9\ncards_played=-1\n"
        "games_won=3x\nbroken\ncorners_covered=9999999999999999\nunlocked=b,,a,b,\r\n");
    CHECK(snapshot.stats.size() == 1 && snapshot.stats.at(Key::CardsPlayed) == 42);
    CHECK(snapshot.unlocked == std::set<std::string>{"a", "b"});
    const auto text = serializeSnapshot(snapshot);
    CHECK(text.find("version=1\ncards_played=42\n") == 0);
    CHECK(text.find("tybor_wins_hard=0\nunlocked=a,b\n") != text.npos);
    CHECK(serializeSnapshot(deserializeSnapshot(text)) == text);
    CHECK(deserializeSnapshot("unlocked=\n").unlocked.empty());
    AchievementProfile profile;
    profile.restore(snapshot);
    profile.addStat(Key::CardsPlayed, -1);
    CHECK(profile.stat(Key::CardsPlayed) == 42);
    profile.addStat(Key::CardsPlayed, std::numeric_limits<int>::max());
    CHECK(profile.stat(Key::CardsPlayed) == std::numeric_limits<int>::max());
}

TEST(achievements, file_store)
{
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() /
        ("codex-ach-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(root));
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); }
    } cleanup{root};
    const auto file = root / "nested" / "profile.txt";
    FileProfileStore store(file);
    CHECK(!store.load().found && store.load().error.empty());
    CHECK(store.save("first").empty());
    CHECK(store.save("version=1\nunlocked=x\n").empty());
    const auto loaded = store.load();
    CHECK(loaded.found && loaded.error.empty() && loaded.data == "version=1\nunlocked=x\n");
    CHECK(!fs::exists(root / "nested" / "profile.txt.tmp"));
    CHECK(!FileProfileStore(file / "bad").save("x").empty());
}

TEST(achievements, cumulative_thresholds)
{
    AchievementTracker tracker;
    Game g(players(2), 7);
    auto& profile = tracker.profile();
    for (auto key : {Key::KingdomAnimal, Key::KingdomFungi, Key::KingdomPlant}) profile.addStat(key, 10);
    profile.addStat(Key::TyborWinsEasy);
    const auto kingdoms = tracker.catalog().find("four_kingdoms")->progress(profile, {});
    const auto rival = tracker.catalog().find("monks_rival")->progress(profile, {});
    CHECK(kingdoms->current == 3 && kingdoms->target == 4);
    CHECK(rival->current == 1 && rival->target == 3);
    CHECK(tracker.beginMatch(g).empty());
    profile.addStat(Key::KingdomInsect, 10);
    profile.addStat(Key::TyborWinsHard);
    profile.addStat(Key::TyborWinsStandard);
    profile.addStat(Key::CardsPlayed, 150);
    profile.addStat(Key::GoldFrontPlayed, 50);
    profile.addStat(Key::CornersCovered, 200);
    profile.addStat(Key::ObjectiveMatches, 50);
    profile.addStat(Key::GamesWon, 10);
    CHECK(tracker.observe(g).size() == 17);
    for (const auto& a : tracker.catalog())
        CHECK(profile.isUnlocked(a.id()) == (a.category() == AchievementCategory::Cumulative));
    CHECK(tracker.consumeDirty() && !tracker.consumeDirty());
    Game next(players(2), 8);
    CHECK(tracker.beginMatch(next).empty() && tracker.matchUnlocks().empty());
}

TEST(achievements, real_solo_replay)
{
    RuleConfig rules;
    rules.rivalDifficulty = RivalDifficulty::Hard;
    Game g(players(1), 7, rules);
    AchievementTracker tracker;
    tracker.beginMatch(g);
    setup(g);
    int count = 0;
    while (g.phase() != Phase::Finished) {
        if (g.phase() == Phase::Place) ++count;
        advance(g);
        tracker.observe(g);
        CHECK(tracker.observe(g).empty());
    }
    CHECK(tracker.profile().stat(Key::CardsPlayed) == count);
    CHECK(tracker.profile().stat(Key::GamesCompleted) == 1);
    CHECK(tracker.profile().stat(Key::GamesWon) == 0);
    CHECK(tracker.profile().stat(Key::GoldFrontPlayed) == 0);
    CHECK(tracker.consumeDirty());
    CHECK(tracker.observe(g).empty() && !tracker.isDirty());
}

TEST(achievements, placement_flags)
{
    Game g(players(2), 7);
    ResourceBag many;
    many.add(Symbol::Plant, 10);
    replay(g, {StarterPlaced{0, 81, back}, CardPlaced{0, 5, front, {1, 1}},
               CornerCovered{0, {}, 0}, CardPlaced{0, 41, front, {8, 0}},
               CornerCovered{0, {1, 1}, 1}, CornerCovered{0, {}, 1},
               CornerCovered{0, {}, 2}, CornerCovered{0, {}, 3},
               ResourceChanged{0, {}, many}, PointsEarned{0, 3}, PointsEarned{0, 3},
               PlayerRested{1}, EndTriggered{EndReason::EmptyDecks}}, scores(8, 6));
    AchievementTracker tracker;
    tracker.beginMatch(g);
    checkUnlocked(tracker, {"four_corner_lock", "heavy_heart", "crowned_starter", "jackpot",
        "burn_the_bridge", "monoculture", "grand_scroll", "no_way_out", "empty_shelves"});
    CHECK(tracker.profile().stat(Key::CornersCovered) == 5);
    CHECK(tracker.profile().stat(Key::GoldFrontPlayed) == 1);
    CHECK(tracker.profile().stat(Key::KingdomFungi) == 2);
    CHECK(!tracker.profile().isUnlocked("blank_codex"));
    CHECK(!tracker.profile().isUnlocked("blind_faith"));
    CHECK(!tracker.profile().isUnlocked("by_a_hair"));
}

TEST(achievements, finish_and_replay)
{
    Game g(players(2), 7);
    auto result = scores(30, 29);
    result.rows[1].objectives = {{1, "a", 3, 3}, {2, "b", 1, 1}, {3, "c", 1, 1}};
    result.rows[1].immediateScore -= 5;
    replay(g, {CardPlaced{0, 1, back, {1, 1}}, CardDrawn{0, DrawSource::ResourceDeck},
               PointsEarned{1, 20}, EndTriggered{EndReason::ScoreTarget}, PointsEarned{0, 30},
               GameFinished{EndReason::ScoreTarget, {0}}}, result);
    AchievementTracker tracker;
    const auto notices = tracker.beginMatch(g);
    checkUnlocked(tracker, {"off_the_track", "full_codex", "triple_harmony", "pure_track",
                            "by_a_hair", "comeback", "blank_codex", "blind_faith"});
    CHECK(tracker.profile().stat(Key::ObjectiveMatches) == 5);
    CHECK(tracker.profile().stat(Key::GamesWon) == 1);
    CHECK(tracker.observe(g).empty() && tracker.matchUnlocks().size() == notices.size());
    CHECK(tracker.beginMatch(g).empty());
    CHECK(tracker.profile().stat(Key::GamesCompleted) == 2);
}

TEST(achievements, tie_outcomes)
{
    for (int mode : {0, 1, 2}) {
        const bool solo = mode == 2;
        Game g(players(solo ? 1 : 2), 7);
        auto result = scores(10, 10);
        result.sharedVictory = mode == 0;
        result.decidedByTieBreaker = !result.sharedVictory;
        result.rows[1].isRival = solo;
        if (solo) result.winners = {1};
        else if (result.sharedVictory) result.winners = {0, 1};
        replay(g, {}, result);
        AchievementTracker tracker;
        tracker.beginMatch(g);
        CHECK(tracker.profile().stat(Key::GamesWon) == (solo ? 0 : 1));
        CHECK(!tracker.profile().isUnlocked("by_a_hair"));
        CHECK(tracker.profile().isUnlocked("shared_glory") == (mode == 0));
        CHECK(tracker.profile().isUnlocked("tie_breaker") == (mode == 1));
        CHECK(tracker.profile().isUnlocked("monks_privilege") == solo);
    }
}

TEST(achievements, tybor_difficulties)
{
    AchievementTracker tracker;
    for (auto difficulty : {RivalDifficulty::Easy, RivalDifficulty::Standard, RivalDifficulty::Hard}) {
        RuleConfig rules;
        rules.rivalDifficulty = difficulty;
        Game g(players(1), 7, rules);
        auto result = scores(6, 4);
        result.rows[1].isRival = true;
        auto events = g.events();
        events.emplace_back(EndTriggered{EndReason::ScoreTarget});
        replay(g, events, result);
        tracker.beginMatch(g);
    }
    checkUnlocked(tracker, {"monks_rival", "comeback"});
    CHECK(tracker.profile().stat(Key::GamesWon) == 3);
}

TEST(achievements, resync_prefix)
{
    Game g(players(1), 7, {20, true, RivalDifficulty::Hard});
    auto events = g.events();
    events.emplace_back(StarterPlaced{0, 81, back});
    events.emplace_back(CardPlaced{0, 1, front, {1, 1}});
    for (std::size_t i = 0; i < 3; ++i) events.emplace_back(CornerCovered{0, {}, i});
    events.emplace_back(PlayerRested{0});
    auto prefix = events.size();
    events.emplace_back(CornerCovered{0, {}, 3});
    events.emplace_back(EndTriggered{EndReason::ScoreTarget});
    auto result = scores(6, 4);
    result.rows[1].isRival = true;
    replay(g, events, result);
    AchievementTracker tracker;
    tracker.resync(g, prefix);
    CHECK(!tracker.isDirty() && tracker.profile().unlocked().empty());
    tracker.observe(g);
    checkUnlocked(tracker, {"comeback", "crowned_starter"});
    CHECK(!tracker.profile().isUnlocked("blank_codex"));
    CHECK(!tracker.profile().isUnlocked("no_way_out"));
    CHECK(tracker.profile().stat(Key::CardsPlayed) == 0);
    auto snapshot = serializeSnapshot(tracker.profile().save());
    auto count = tracker.matchUnlocks().size();
    tracker.resync(g, prefix);
    CHECK(tracker.isDirty() && tracker.matchUnlocks().size() == count);
    tracker.consumeDirty();
    tracker.resync(g, g.events().size() + 1, true);
    CHECK(!tracker.isDirty() && tracker.matchUnlocks().empty());
    CHECK(serializeSnapshot(tracker.profile().save()) == snapshot);
}

TEST(achievements, mixed_seats)
{
    for (int mode : {0, 1, 2, 3}) {
        Game g(players(2), 1);
        auto result = scores(10, 10);
        result.rows[0].objectives = {{1, "AI", 3, 3}};
        result.rows[1].objectives = {{2, "Human", 1, 1}};
        result.sharedVictory = mode == 2;
        result.decidedByTieBreaker = !result.sharedVictory;
        if (mode == 1) result.winners = {1};
        if (mode == 2) result.winners = {0, 1};
        replay(g, {CardPlaced{0, 1, back, {1, 1}}, CornerCovered{0, {}, 0},
                   TurnChanged{0, 1}, EndTriggered{EndReason::EmptyDecks},
                   CardPlaced{1, 2, back, {1, 1}}, CornerCovered{1, {}, 0}}, result);
        AchievementTracker tracker;
        tracker.setAutomatedSeats({0});
        if (mode == 3) tracker.setAutomatedSeats({0, 1});
        tracker.beginMatch(g);
        tracker.resync(g, g.events().size(), true);
        tracker.observe(g);
        const auto& p = tracker.profile();
        for (auto key : {Key::CardsPlayed, Key::CornersCovered, Key::GamesCompleted, Key::ObjectiveMatches})
            CHECK(p.stat(key) == (mode == 3 ? 0 : 1));
        CHECK(p.stat(Key::GamesWon) == (mode == 1 || mode == 2));
        CHECK(p.isUnlocked("shared_glory") == (mode == 2));
        CHECK(p.isUnlocked("tie_breaker") == (mode == 1));
        CHECK(!p.isUnlocked("empty_shelves") && !p.isUnlocked("triple_harmony"));
    }
}

TEST(achievements, automated_seats_are_match_local)
{
    AchievementTracker tracker;
    Game solo(players(1), 1);
    setup(solo);
    finish(solo);
    tracker.setAutomatedSeats({1});
    tracker.beginMatch(solo);
    CHECK(tracker.profile().stat(Key::GamesCompleted) == 1);
    Game local(players(2), 1);
    setup(local);
    playCard(local);
    tracker.setAutomatedSeats({local.actor()});
    tracker.beginMatch(local);
    const auto before = tracker.profile().stat(Key::CardsPlayed);
    tracker.resync(local, 0);
    tracker.observe(local);
    CHECK(tracker.profile().stat(Key::CardsPlayed) == before);
    tracker.beginMatch(local);
    CHECK(tracker.profile().stat(Key::CardsPlayed) == before + 1);
}
