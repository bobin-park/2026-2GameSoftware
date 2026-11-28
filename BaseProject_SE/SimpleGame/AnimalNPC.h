#pragma once
#include "HarvestableObject.h"
#include "InfiniteWorldManager.h"
#include "TimeWeatherManager.h"
#include <algorithm>

namespace tutorial
{
// Matches the four existing resident model variants. Eight-species art remains a later milestone.
enum class AnimalSpecies
{
    Rabbit,
    Bear,
    Fox,
    Owl,
    Giraffe,
    Meerkat
};

struct AnimalNPC
{
    AnimalSpecies species = AnimalSpecies::Rabbit;
    int house = -1;
    int affection = 0;
    bool hasHabitat = true;

    bool PreferredBiome(Biome& biome) const
    {
        switch (species)
        {
        case AnimalSpecies::Bear:
            biome = Biome::Forest;
            return true;
        case AnimalSpecies::Rabbit:
            biome = Biome::Grassland;
            return true;
        case AnimalSpecies::Meerkat:
            biome = Biome::Desert;
            return true;
        default:
            return false;
        }
    }

    bool Active(const TimeWeatherState& time) const
    {
        const bool night = time.hour >= 18 || time.hour < 6;
        return (species == AnimalSpecies::Fox || species == AnimalSpecies::Owl) == night;
    }

    int GiftValue(ResourceItem item, Season season) const
    {
        const bool warm = (species == AnimalSpecies::Bear || species == AnimalSpecies::Fox) &&
                          season == Season::Winter && item == ResourceItem::WinterCoat;
        const bool cool =
            species == AnimalSpecies::Owl && season == Season::Summer && item == ResourceItem::IceBag;
        return warm || cool ? 25 : item == ResourceItem::CoconutTreat ? 15 : 5;
    }

    const char* RewardName() const
    {
        switch (species)
        {
        case AnimalSpecies::Giraffe:
            return "고유 패시브 미설정";
        case AnimalSpecies::Bear:
            return "추위 저항 (체온 하강 20% 감소)";
        case AnimalSpecies::Owl:
            return "야간 시야 (관측 범위 20% 증가)";
        case AnimalSpecies::Fox:
            return "은밀한 발걸음 (사냥꾼 최초 인지 거리 20% 감소)";
        default:
            return "건강한 한 끼 (음식 회복 20% 증가)";
        }
    }

    // Caller validates reach and confirmation. Commit uses the exact selected slot.
    int Give(Inventory& inventory, StatComponent& stats, const TimeWeatherState& time)
    {
        if (house < 0 || affection >= 100 || !Active(time) || inventory.Selected() == ResourceItem::Count)
        {
            return 0;
        }
        const int gain = std::min(100 - affection, GiftValue(inventory.Selected(), time.season));
        if (!inventory.RemoveSelected())
        {
            return 0;
        }
        affection += gain;
        if (affection == 100)
        {
            stats.UnlockAnimalTrait(static_cast<unsigned>(species));
        }
        return gain;
    }
};
} // namespace tutorial
