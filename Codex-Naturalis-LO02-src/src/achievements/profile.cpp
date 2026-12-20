#include "achievements/profile.hpp"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <limits>

namespace codex::achievements {
namespace {
constexpr const char* keys[] = {
    "cards_played",
    "gold_front_played",
    "corners_covered",
    "kingdom_plant",
    "kingdom_animal",
    "kingdom_fungi",
    "kingdom_insect",
    "objective_matches",
    "games_completed",
    "games_won",
    "tybor_wins_easy",
    "tybor_wins_standard",
    "tybor_wins_hard"
};
static_assert(std::size(keys) == static_cast<std::size_t>(StatKey::Count));

std::string_view take(std::string_view& text, char delimiter)
{
    const auto pos = text.find(delimiter);
    const auto token = text.substr(0, pos);
    text.remove_prefix(pos == text.npos ? text.size() : pos + 1);
    return token;
}
}  // namespace

const char* toKey(StatKey key)
{
    const auto i = static_cast<std::size_t>(key);
    return i < std::size(keys) ? keys[i] : "";
}

std::optional<StatKey> statKeyFrom(std::string_view name)
{
    for (std::size_t i = 0; i < std::size(keys); ++i)
        if (keys[i] == name) return static_cast<StatKey>(i);
    return std::nullopt;
}

int AchievementProfile::stat(StatKey key) const
{
    const auto it = data_.stats.find(key);
    return it == data_.stats.end() ? 0 : it->second;
}

void AchievementProfile::addStat(StatKey key, int delta)
{
    if (delta <= 0) return;
    auto& value = data_.stats[key];
    value += std::min(delta, std::numeric_limits<int>::max() - value);
}

void AchievementProfile::restore(const ProfileSnapshot& snapshot)
{
    data_ = snapshot;
    for (auto& entry : data_.stats) entry.second = std::max(0, entry.second);
}

std::string serializeSnapshot(const ProfileSnapshot& snapshot)
{
    std::string text = "version=" + std::to_string(snapshot.version) + "\n";
    for (std::size_t i = 0; i < std::size(keys); ++i) {
        const auto it = snapshot.stats.find(static_cast<StatKey>(i));
        const int value = it == snapshot.stats.end() ? 0 : std::max(0, it->second);
        text += keys[i];
        text += "=" + std::to_string(value) + "\n";
    }
    text += "unlocked=";
    for (const auto& id : snapshot.unlocked) {
        if (text.back() != '=') text += ',';
        text += id;
    }
    return text + "\n";
}

ProfileParseResult parseSnapshot(std::string_view text)
{
    ProfileSnapshot snapshot;
    bool versionSeen = false;
    while (!text.empty()) {
        auto line = take(text, '\n');
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.empty() || line.front() == '#') continue;
        if (line.find('=') == line.npos) return {{}, "missing '=' in profile"};
        const auto key = take(line, '=');
        if (line.find('=') != line.npos) return {{}, "multiple '=' in profile line"};
        if (key == "unlocked") {
            while (!line.empty()) {
                const auto id = take(line, ',');
                if (!id.empty()) snapshot.unlocked.emplace(id);
            }
            continue;
        }
        int value = 0;
        const auto end = line.data() + line.size();
        const auto parsed = std::from_chars(line.data(), end, value);
        const bool valid = parsed.ec == std::errc{} && parsed.ptr == end;
        if (key == "version") {
            if (versionSeen) return {{}, "duplicate profile version"};
            if (!valid || value != 1) return {{}, "unsupported profile version"};
            versionSeen = true;
        } else {
            const auto stat = statKeyFrom(key);
            if (!stat) return {{}, "unknown profile key"};
            if (!valid || value < 0) return {{}, "invalid profile stat"};
            snapshot.stats[*stat] = value;
        }
    }
    return {std::move(snapshot), {}};
}

ProfileSnapshot deserializeSnapshot(std::string_view text)
{
    ProfileSnapshot snapshot;
    while (!text.empty()) {
        auto line = take(text, '\n');
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        const auto key = take(line, '=');
        if (line.empty() || line.find('=') != line.npos) continue;
        if (key == "unlocked") {
            while (!line.empty()) {
                auto id = take(line, ',');
                if (!id.empty()) snapshot.unlocked.emplace(id);
            }
            continue;
        }
        int value = 0;
        const auto end = line.data() + line.size();
        const auto parsed = std::from_chars(line.data(), end, value);
        if (parsed.ec != std::errc{} || parsed.ptr != end || value < 0) continue;
        if (key == "version") snapshot.version = value;
        else if (auto stat = statKeyFrom(key)) snapshot.stats[*stat] = value;
    }
    return snapshot;
}

}  // namespace codex::achievements
