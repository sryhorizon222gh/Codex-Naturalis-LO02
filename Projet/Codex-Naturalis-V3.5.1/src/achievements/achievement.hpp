#pragma once

#include "achievements/profile.hpp"
#include <iterator>
#include <memory>
#include <vector>

namespace codex::achievements {

enum class AchievementCategory { Cumulative, Milestone, Situational };
struct Progress {
    int current = 0;
    int target = 1;
};

class AchievementRule {
public:
    virtual ~AchievementRule() = default;
    virtual bool isSatisfied(const AchievementProfile&, const MatchStats&) const = 0;
    virtual std::optional<Progress> progress(const AchievementProfile&, const MatchStats&) const
    {
        return std::nullopt;
    }
};

class CounterRule final : public AchievementRule {
public:
    CounterRule(StatKey key, int target)
        : key_(key), target_(target) {}
    bool isSatisfied(const AchievementProfile&, const MatchStats&) const override;
    std::optional<Progress> progress(const AchievementProfile&, const MatchStats&) const override;

private:
    StatKey key_;
    int target_;
};

class FlagRule final : public AchievementRule {
public:
    explicit FlagRule(std::string flag)
        : flag_(std::move(flag)) {}
    bool isSatisfied(const AchievementProfile&, const MatchStats&) const override;

private:
    std::string flag_;
};

class AllOfRule final : public AchievementRule {
public:
    explicit AllOfRule(std::vector<std::unique_ptr<AchievementRule>> children)
        : children_(std::move(children)) {}
    bool isSatisfied(const AchievementProfile&, const MatchStats&) const override;
    std::optional<Progress> progress(const AchievementProfile&, const MatchStats&) const override;

private:
    std::vector<std::unique_ptr<AchievementRule>> children_;
};

class AnyOfRule final : public AchievementRule {
public:
    explicit AnyOfRule(std::vector<std::unique_ptr<AchievementRule>> children)
        : children_(std::move(children)) {}
    bool isSatisfied(const AchievementProfile&, const MatchStats&) const override;
    std::optional<Progress> progress(const AchievementProfile&, const MatchStats&) const override;

private:
    std::vector<std::unique_ptr<AchievementRule>> children_;
};

class Achievement {
public:
    Achievement(std::string id, std::string name, std::string description,
                AchievementCategory category, bool hidden, std::unique_ptr<AchievementRule> rule);
    virtual ~Achievement() = default;
    Achievement(const Achievement&) = delete;
    Achievement& operator=(const Achievement&) = delete;

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& description() const { return description_; }
    AchievementCategory category() const { return category_; }
    bool isHidden() const { return hidden_; }
    bool evaluate(AchievementProfile&, const MatchStats&) const;
    std::optional<Progress> progress(const AchievementProfile&, const MatchStats&) const;

protected:
    virtual bool checkRule(const AchievementProfile&, const MatchStats&) const;

private:
    std::string id_, name_, description_;
    AchievementCategory category_;
    bool hidden_;
    std::unique_ptr<AchievementRule> rule_;
};

class AchievementCatalog {
    using Entries = std::vector<std::unique_ptr<Achievement>>;
    Entries entries_;
    std::set<std::string> ids_;

public:
    AchievementCatalog() = default;
    AchievementCatalog(AchievementCatalog&&) = default;
    AchievementCatalog& operator=(AchievementCatalog&&) = default;

    class ConstIterator {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = Achievement;
        using difference_type = std::ptrdiff_t;
        using pointer = const Achievement*;
        using reference = const Achievement&;

        ConstIterator() = default;
        explicit ConstIterator(Entries::const_iterator it) : it_(it) {}
        reference operator*() const { return **it_; }
        pointer operator->() const { return it_->get(); }
        ConstIterator& operator++() { ++it_; return *this; }
        ConstIterator operator++(int) { auto old = *this; ++it_; return old; }
        bool operator==(const ConstIterator& other) const { return it_ == other.it_; }
        bool operator!=(const ConstIterator& other) const { return !(*this == other); }

    private:
        Entries::const_iterator it_{};
    };

    ConstIterator begin() const { return ConstIterator(entries_.begin()); }
    ConstIterator end() const { return ConstIterator(entries_.end()); }
    ConstIterator cbegin() const { return begin(); }
    ConstIterator cend() const { return end(); }
    std::size_t size() const { return entries_.size(); }
    void add(std::unique_ptr<Achievement>);
    const Achievement* find(std::string_view id) const;
};

}  // namespace codex::achievements
