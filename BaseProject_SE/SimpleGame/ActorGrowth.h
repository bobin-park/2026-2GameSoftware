#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace tutorial
{
namespace WorldDevelopment
{
enum class LifeEvent
{
    WorkCompleted,
    ResourceCollected,
    PatrolCompleted,
    OpponentDefeated,
    ResidentEquipmentUnlocked
};

inline const char* LifeEventLabel(LifeEvent event)
{
    switch (event)
    {
    case LifeEvent::WorkCompleted:
        return "작업";
    case LifeEvent::ResourceCollected:
        return "채집";
    case LifeEvent::PatrolCompleted:
        return "순찰";
    case LifeEvent::OpponentDefeated:
        return "전투 승리";
    case LifeEvent::ResidentEquipmentUnlocked:
        return "주민 장비 해금";
    }
    return "";
}

struct ActorGrowth
{
    // Keep health and damage calculations within the range of int.
    static constexpr std::int64_t ExperienceStorageLimit =
        (std::numeric_limits<std::int64_t>::max)();
    std::int64_t experience = 0;

    // Completing n levels costs 30 + 40 + ... + (20 + 10*n).
    static std::int64_t Threshold(std::int64_t level)
    {
        const auto n = std::max<std::int64_t>(0, level - 1);
        if (n > INT32_MAX || n > ExperienceStorageLimit / (5 * n + 25))
            return ExperienceStorageLimit;
        return n * (5 * n + 25);
    }

    std::int64_t Level() const
    {
        auto n = static_cast<std::int64_t>(std::sqrt(double(experience) / 5. + 6.25) - 2.5);
        if (n > experience / (5 * n + 25)) --n;
        if (n + 1 <= experience / (5 * (n + 1) + 25)) ++n;
        return n + 1;
    }

    void ConvertFlatExperience()
    {
        const auto base = Threshold(experience / 30 + 1);
        experience = base + std::min(experience % 30, ExperienceStorageLimit - base);
    }
    int HealthBonus() const { return static_cast<int>(std::min<std::int64_t>(Level() - 1, INT32_MAX / 8) * 4); }
    int AttackBonus() const { return static_cast<int>(std::min<std::int64_t>((Level() - 1) / 2, INT32_MAX / 16)); }

    void CatchUp(std::int64_t baseline, int& health)
    {
        const int previous = HealthBonus();
        experience = std::max(experience, std::min(baseline, ExperienceStorageLimit));
        if (health > 0)
            health += HealthBonus() - previous;
    }

    void EnsureLevel(int level)
    {
        const auto required = Threshold(level);
        experience = std::max(experience, std::min(required, ExperienceStorageLimit));
    }

    void Earn(LifeEvent event, int& health, int bonus = 0)
    {
        const int previousBonus = HealthBonus();
        const int points = event == LifeEvent::ResourceCollected ? 6 :
                           event == LifeEvent::PatrolCompleted ? 4 : 8;
        const auto gain = std::int64_t(points) + bonus;
        experience += std::min(gain, ExperienceStorageLimit - experience);
        if (health > 0)
        {
            health += HealthBonus() - previousBonus;
        }
    }
};
} // namespace WorldDevelopment
} // namespace tutorial
