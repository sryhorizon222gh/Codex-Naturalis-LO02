#include "achievements/achievement.hpp"
#include <algorithm>
#include <stdexcept>

namespace codex::achievements {

bool CounterRule::isSatisfied(const AchievementProfile& profile, const MatchStats&) const
{
    return profile.stat(key_) >= target_;
}

std::optional<Progress> CounterRule::progress(const AchievementProfile& profile, const MatchStats&) const
{
    return Progress{profile.stat(key_), target_};
}

bool FlagRule::isSatisfied(const AchievementProfile&, const MatchStats& match) const
{
    return match.hasFlag(flag_);
}

bool AllOfRule::isSatisfied(const AchievementProfile& profile, const MatchStats& match) const
{
    return !children_.empty() && std::all_of(children_.begin(), children_.end(),
        [&](const auto& child) { return child->isSatisfied(profile, match); });
}

std::optional<Progress> AllOfRule::progress(const AchievementProfile& profile, const MatchStats& match) const
{
    int count = 0;
    for (const auto& child : children_)
        if (child->isSatisfied(profile, match)) ++count;
    return Progress{count, static_cast<int>(children_.size())};
}

bool AnyOfRule::isSatisfied(const AchievementProfile& profile, const MatchStats& match) const
{
    return std::any_of(children_.begin(), children_.end(),
        [&](const auto& child) { return child->isSatisfied(profile, match); });
}

std::optional<Progress> AnyOfRule::progress(const AchievementProfile& profile, const MatchStats& match) const
{
    return Progress{isSatisfied(profile, match) ? 1 : 0, 1};
}

Achievement::Achievement(std::string id, std::string name, std::string description,
                         AchievementCategory category, bool hidden, std::unique_ptr<AchievementRule> rule)
    : id_(std::move(id)), name_(std::move(name)), description_(std::move(description)),
      category_(category), hidden_(hidden), rule_(std::move(rule))
{
    if (id_.empty() || name_.empty() || !rule_) throw std::invalid_argument("Invalid achievement");
}

bool Achievement::evaluate(AchievementProfile& profile, const MatchStats& match) const
{
    if (profile.isUnlocked(id_) || !checkRule(profile, match)) return false;
    return profile.unlock(id_);
}

bool Achievement::checkRule(const AchievementProfile& profile, const MatchStats& match) const
{
    return rule_->isSatisfied(profile, match);
}

std::optional<Progress> Achievement::progress(const AchievementProfile& profile, const MatchStats& match) const
{
    return rule_->progress(profile, match);
}

void AchievementCatalog::add(std::unique_ptr<Achievement> entry)
{
    if (!entry || !ids_.insert(entry->id()).second)
        throw std::invalid_argument("Missing or duplicate achievement");
    entries_.push_back(std::move(entry));
}

const Achievement* AchievementCatalog::find(std::string_view id) const
{
    for (const auto& entry : *this)
        if (entry.id() == id) return &entry;
    return nullptr;
}

}  // namespace codex::achievements
