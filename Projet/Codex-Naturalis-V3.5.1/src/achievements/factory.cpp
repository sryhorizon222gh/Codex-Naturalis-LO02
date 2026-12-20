#include "achievements/factory.hpp"

namespace codex::achievements {
namespace {
std::unique_ptr<AchievementRule> all(std::initializer_list<StatKey> keys, int target)
{
    std::vector<std::unique_ptr<AchievementRule>> rules;
    for (auto key : keys) rules.push_back(std::make_unique<CounterRule>(key, target));
    return std::make_unique<AllOfRule>(std::move(rules));
}
}  // namespace

AchievementCatalog StandardAchievementFactory::createCatalog() const
{
    using Key = StatKey;
    using Category = AchievementCategory;
    AchievementCatalog catalog;
    auto cumulative = [&](const char* id, const char* name, const char* description,
                          std::unique_ptr<AchievementRule> rule) {
        catalog.add(std::make_unique<Achievement>(id, name, description, Category::Cumulative,
                                                  false, std::move(rule)));
    };
    cumulative("scribe_1", "Scribe I", "Play 10 cards",
               std::make_unique<CounterRule>(Key::CardsPlayed, 10));
    cumulative("scribe_2", "Scribe II", "Play 50 cards",
               std::make_unique<CounterRule>(Key::CardsPlayed, 50));
    cumulative("scribe_3", "Scribe III", "Play 150 cards",
               std::make_unique<CounterRule>(Key::CardsPlayed, 150));
    cumulative("gilded_hand_1", "Gilded Hand I", "Play 5 Gold cards face-up",
               std::make_unique<CounterRule>(Key::GoldFrontPlayed, 5));
    cumulative("gilded_hand_2", "Gilded Hand II", "Play 20 Gold cards face-up",
               std::make_unique<CounterRule>(Key::GoldFrontPlayed, 20));
    cumulative("gilded_hand_3", "Gilded Hand III", "Play 50 Gold cards face-up",
               std::make_unique<CounterRule>(Key::GoldFrontPlayed, 50));
    cumulative("overlayer_1", "Overlayer I", "Cover 15 card corners",
               std::make_unique<CounterRule>(Key::CornersCovered, 15));
    cumulative("overlayer_2", "Overlayer II", "Cover 60 card corners",
               std::make_unique<CounterRule>(Key::CornersCovered, 60));
    cumulative("overlayer_3", "Overlayer III", "Cover 200 card corners",
               std::make_unique<CounterRule>(Key::CornersCovered, 200));
    cumulative("objective_hunter_1", "Objective Hunter I", "Score 5 objective matches",
               std::make_unique<CounterRule>(Key::ObjectiveMatches, 5));
    cumulative("objective_hunter_2", "Objective Hunter II", "Score 20 objective matches",
               std::make_unique<CounterRule>(Key::ObjectiveMatches, 20));
    cumulative("objective_hunter_3", "Objective Hunter III", "Score 50 objective matches",
               std::make_unique<CounterRule>(Key::ObjectiveMatches, 50));
    cumulative("archivist_1", "Archivist I", "Win 1 game",
               std::make_unique<CounterRule>(Key::GamesWon, 1));
    cumulative("archivist_2", "Archivist II", "Win 5 games",
               std::make_unique<CounterRule>(Key::GamesWon, 5));
    cumulative("archivist_3", "Archivist III", "Win 10 games",
               std::make_unique<CounterRule>(Key::GamesWon, 10));
    cumulative("four_kingdoms", "Four Kingdoms", "Play 10 cards from each kingdom",
               all({Key::KingdomPlant, Key::KingdomAnimal, Key::KingdomFungi, Key::KingdomInsect}, 10));
    cumulative("monks_rival", "Monk's Rival", "Defeat Tybor on Easy, Standard and Hard",
               all({Key::TyborWinsEasy, Key::TyborWinsStandard, Key::TyborWinsHard}, 1));

    auto flag = [&](Category category, const char* id, const char* name, const char* description) {
        catalog.add(std::make_unique<Achievement>(id, name, description, category,
            category == Category::Situational, std::make_unique<FlagRule>(id)));
    };
    flag(Category::Milestone, "off_the_track", "Off the Track",
         "Finish a game with 30 or more points");
    flag(Category::Milestone, "full_codex", "Full Codex",
         "Match all three objectives in a single game");
    flag(Category::Milestone, "monoculture", "Monoculture",
         "Have 10 visible symbols of one kingdom at once");
    flag(Category::Milestone, "grand_scroll", "Grand Scroll",
         "Reach a board span of 8 or more horizontally or vertically");
    flag(Category::Situational, "four_corner_lock", "Four-Corner Lock",
         "Cover 4 corners in a single placement");
    flag(Category::Situational, "burn_the_bridge", "Burn the Bridge",
         "Play a Gold card face-up and drop below its own cost");
    flag(Category::Situational, "jackpot", "Jackpot",
         "Score 6 or more immediate points from a single placement");
    flag(Category::Situational, "heavy_heart", "Heavy Heart",
         "Cover an object symbol on your own board");
    flag(Category::Situational, "crowned_starter", "Crowned Starter",
         "Cover all 4 corners of your starter card");
    flag(Category::Situational, "empty_shelves", "Empty Shelves",
         "Trigger the endgame by emptying both decks");
    flag(Category::Situational, "no_way_out", "No Way Out",
         "Rest on a turn with no legal placement");
    flag(Category::Situational, "comeback", "Comeback",
         "Trail when the endgame triggers and still win");
    flag(Category::Situational, "by_a_hair", "By a Hair",
         "Win outright by exactly 1 point");
    flag(Category::Situational, "monks_privilege", "Monk's Privilege",
         "Tie with Tybor and lose on the tie-breaker");
    flag(Category::Situational, "tie_breaker", "Tie-Breaker",
         "Win a multiplayer game on objective points");
    flag(Category::Situational, "shared_glory", "Shared Glory",
         "Finish a multiplayer game in a shared victory");
    flag(Category::Situational, "blank_codex", "Blank Codex",
         "Win a game playing only face-down cards");
    flag(Category::Situational, "blind_faith", "Blind Faith",
         "Win a game drawing only from the face-down decks");
    flag(Category::Situational, "triple_harmony", "Triple Harmony",
         "Match the same objective 3 or more times in one game");
    flag(Category::Situational, "pure_track", "Pure Track",
         "Win a game with 0 objective points");
    return catalog;
}

}  // namespace codex::achievements
