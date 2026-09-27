#include "stdafx.h"
#include "StatComponent.h"
#include "Profiler.h"
#include <algorithm>
#include <cstdint>

namespace tutorial
{
int StatComponent::MaxHealth() const
{
    return 100 + (level - 1) * 12;
}

int StatComponent::Attack() const
{
    return 14 + (level - 1) * 4;
}

int StatComponent::RequiredExperience() const
{
    return level < 30 ? 60 + (level - 1) * 40 : 0;
}

bool StatComponent::AddExperience(int amount)
{
    CpuScope scope(CpuMetric::StatProgression);
    if (amount <= 0)
        return false;
    totalExperience =
        static_cast<int>(std::min<std::int64_t>(100000000, std::int64_t(totalExperience) + amount));
    if (level >= 30)
        return false;
    std::int64_t remaining = std::int64_t(experience) + amount;
    bool leveled = false;
    while (level < 30 && remaining >= RequiredExperience())
    {
        remaining -= RequiredExperience();
        ++level;
        health = MaxHealth();
        leveled = true;
        Profiler::Add(PerfCounter::LevelUps);
    }
    experience = level == 30 ? 0 : static_cast<int>(remaining);
    return leveled;
}
} // namespace tutorial
