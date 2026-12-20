#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

namespace codex::achievements {

enum class StatKey {
    CardsPlayed,
    GoldFrontPlayed,
    CornersCovered,
    KingdomPlant,
    KingdomAnimal,
    KingdomFungi,
    KingdomInsect,
    ObjectiveMatches,
    GamesCompleted,
    GamesWon,
    TyborWinsEasy,
    TyborWinsStandard,
    TyborWinsHard,
    Count
};

const char* toKey(StatKey);
std::optional<StatKey> statKeyFrom(std::string_view);

struct ProfileSnapshot {
    int version = 1;
    std::map<StatKey, int> stats;
    std::set<std::string> unlocked;
};

struct ProfileParseResult {
    ProfileSnapshot snapshot;
    std::string error;
};

ProfileParseResult parseSnapshot(std::string_view text);
std::string serializeSnapshot(const ProfileSnapshot&);
ProfileSnapshot deserializeSnapshot(std::string_view);

class AchievementProfile {
public:
    int stat(StatKey) const;
    void addStat(StatKey, int delta = 1);
    bool isUnlocked(std::string_view id) const { return data_.unlocked.count(std::string(id)) != 0; }
    bool unlock(std::string id) { return data_.unlocked.insert(std::move(id)).second; }
    std::size_t unlockedCount() const { return data_.unlocked.size(); }
    const std::set<std::string>& unlocked() const { return data_.unlocked; }
    ProfileSnapshot save() const { return data_; }
    void restore(const ProfileSnapshot&);

private:
    ProfileSnapshot data_;
};

struct MatchStats {
    void setFlag(std::string flag) { flags_.insert(std::move(flag)); }
    bool hasFlag(std::string_view flag) const { return flags_.count(std::string(flag)) != 0; }
    void reset() { flags_.clear(); }

private:
    std::set<std::string> flags_;
};

}  // namespace codex::achievements
