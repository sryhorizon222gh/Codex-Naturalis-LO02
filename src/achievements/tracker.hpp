#pragma once

#include "achievements/factory.hpp"
#include "core/game.hpp"

#include <set>

namespace codex::achievements {

struct UnlockNotice {
    std::string id, name, description;
    AchievementCategory category;
    bool hidden;
};

class AchievementTracker {
public:
    explicit AchievementTracker(AchievementCatalog catalog = StandardAchievementFactory{}.createCatalog(),
                                AchievementProfile profile = {});
    // Consumed by the next beginMatch or resync. Same-match navigation keeps the binding.
    void setAutomatedSeats(std::set<std::size_t> seats) { nextAutomated_ = std::move(seats); }
    std::vector<UnlockNotice> beginMatch(const Game&);
    std::vector<UnlockNotice> observe(const Game&, bool allowCumulative = true);
    void resync(const Game& game, std::size_t committedEvents, bool clearMatchUnlocks = false);
    bool isDirty() const;
    bool consumeDirty();
    const AchievementProfile& profile() const { return profile_; }
    AchievementProfile& profile() { return profile_; }
    const AchievementCatalog& catalog() const { return catalog_; }
    const std::vector<UnlockNotice>& matchUnlocks() const { return matchUnlocks_; }

private:
    struct Seat {
        int placedCards = 0, drawnCards = 0, starterCovered = 0;
        bool placedAllBack = true, drewOnlyDecks = true;
        std::map<Coord, std::pair<CardId, CardSide>> boardFaces;
        int minX = 0, maxX = 0, minY = 0, maxY = 0;
    };
    struct PendingPlacement {
        CardPlaced placement;
        int coveredCount = 0, points = 0;
        std::optional<ResourceBag> after;
    };
    void process(const Game&, const GameEvent&);
    void place(const CardCatalog&, const CardPlaced&);
    void cover(const CardCatalog&, const CornerCovered&);
    void flushPending(const CardCatalog&);
    void finish(const Game&, const GameResult&);

    AchievementCatalog catalog_;
    AchievementProfile profile_;
    AchievementProfile* finishProfile_ = nullptr;
    ProfileSnapshot saved_;
    MatchStats match_;
    std::vector<UnlockNotice> matchUnlocks_;
    std::size_t cursor_ = 0;
    bool human(std::size_t seat) const { return seat < seats_.size() && !automated_.count(seat); }
    void bindSeats(const Game&);
    std::optional<std::set<std::size_t>> nextAutomated_;
    std::set<std::size_t> automated_;
    std::size_t activeSeat_ = 0;
    std::vector<Seat> seats_;
    std::vector<int> runningScore_, scoreAtTrigger_;
    int maxScoreAtTrigger_ = 0;
    bool finished_ = false;
    std::optional<PendingPlacement> pending_;
};

}  // namespace codex::achievements
