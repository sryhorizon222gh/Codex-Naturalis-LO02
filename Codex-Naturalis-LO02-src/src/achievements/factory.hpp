#pragma once

#include "achievements/achievement.hpp"

namespace codex::achievements {

class AchievementFactory {
public:
    virtual ~AchievementFactory() = default;
    virtual AchievementCatalog createCatalog() const = 0;
};

class StandardAchievementFactory final : public AchievementFactory {
public:
    AchievementCatalog createCatalog() const override;
};

}  // namespace codex::achievements
