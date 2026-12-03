#pragma once
#include "SeasonalResources.h"
#include <cstdint>
#include <string>

namespace tutorial
{
struct TreeHarvestRewards
{
    int wood = 2;
    bool twig = false;
    bool resin = false;

    int DropCount() const
    {
        return 1 + int(twig) + int(resin);
    }
};

inline unsigned TreeResinDropChance(const TimeWeatherState& time, bool seasonal)
{
    const unsigned season = seasonal ? ResourceSeasonPercent(ResourceItem::Resin, time.season) : 100;
    return std::min(100u, (time.isNight ? 65u : 35u) * season / 100);
}

inline TreeHarvestRewards RollTreeHarvestRewards(std::uint32_t seed, const std::string& resourceId, bool seasonal = false)
{
    std::uint64_t hash = 14695981039346656037ull;
    for (unsigned shift = 0; shift < 32; shift += 8)
    {
        hash = (hash ^ ((seed >> shift) & 255u)) * 1099511628211ull;
    }
    for (unsigned char byte : resourceId)
    {
        hash = (hash ^ byte) * 1099511628211ull;
    }
    const auto mix = [](std::uint64_t value)
    {
        value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ull;
        value = (value ^ (value >> 27)) * 0x94d049bb133111ebull;
        return value ^ (value >> 31);
    };
    TreeHarvestRewards result;
    result.wood = 2 + int(mix(hash + 0x9e3779b97f4a7c15ull) & 1);
    const auto& time = TimeWeatherManager::Instance().State();
    const auto season = time.season;
    const unsigned twigChance = seasonal ? ResourceSeasonPercent(ResourceItem::Twig, season) / 2 : 50;
    const unsigned resinChance = TreeResinDropChance(time, seasonal);
    result.twig = mix(hash + 0x3c6ef372fe94f82aull) % 100 < twigChance;
    result.resin = mix(hash + 0xdaa66d2c7ddf743full) % 100 < resinChance;
    return result;
}
} // namespace tutorial
