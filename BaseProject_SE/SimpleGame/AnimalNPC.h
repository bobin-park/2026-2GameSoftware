#pragma once
#include "HarvestableObject.h"
#include "InfiniteWorldManager.h"
#include "TimeWeatherManager.h"
#include <algorithm>
#include <vector>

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

enum class ResidentSchedule
{
    Uninitialized,
    Outdoors,
    Returning,
    Indoors
};

struct AnimalNPC
{
    AnimalSpecies species = AnimalSpecies::Rabbit;
    int house = -1;
    int affection = 0;
    int rewardStage = 0;
    int lastConversationDay = -1;
    bool hasHabitat = true;
    bool visitingBase = false;
    Vec3 wanderGoal{};
    std::uint32_t wanderSeed = 1;
    bool hasWanderGoal = false;
    bool walking = false;
    float wanderWait = 0.f;
    float heading = 0.f;
    float walkPhase = 0.f;
    ResidentSchedule schedule = ResidentSchedule::Uninitialized;
    std::vector<Vec3> returnRoute;
    int returnHouse = -1;
    Vec3 activityOrigin{};

    int RewardConversation(unsigned day, StatComponent& stats)
    {
        if (lastConversationDay == static_cast<int>(day) || affection >= 100)
        {
            return 0;
        }
        lastConversationDay = static_cast<int>(day);
        const int gain = std::min(5, 100 - affection);
        affection += gain;
        if (affection == 100 && species != AnimalSpecies::Owl)
        {
            stats.UnlockAnimalTrait(static_cast<unsigned>(species));
        }
        return gain;
    }

    bool PreferredBiome(Biome& biome) const
    {
        switch (species)
        {
        case AnimalSpecies::Owl:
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
        if (species == AnimalSpecies::Rabbit)
        {
            return time.hour >= 12 || time.hour < 6;
        }
        return (species == AnimalSpecies::Fox || species == AnimalSpecies::Owl) == night;
    }

    bool IsCold(const TimeWeatherState& time) const
    {
        return time.temperatureCelsius <= 8.f &&
               (species == AnimalSpecies::Owl || species == AnimalSpecies::Bear || species == AnimalSpecies::Rabbit ||
                species == AnimalSpecies::Meerkat);
    }

    bool IsColdWeatherGift(ResourceItem item, const TimeWeatherState& time) const
    {
        return item == ResourceItem::WinterCoat && IsCold(time);
    }

    int GiftValue(ResourceItem item, const TimeWeatherState& time) const
    {
        if (IsColdWeatherGift(item, time))
        {
            return species == AnimalSpecies::Owl ? 15 : 25;
        }
        if (species == AnimalSpecies::Owl)
        {
            return item == ResourceItem::Resin ? 8 : item == ResourceItem::MushroomSoup ? 10 : -5;
        }
        const bool liked = (species == AnimalSpecies::Bear && item == ResourceItem::HoneyDrop) ||
                           (species == AnimalSpecies::Rabbit && item == ResourceItem::PlantFiber) ||
                           (species == AnimalSpecies::Meerkat && item == ResourceItem::Coconut);
        const bool sunProtection = time.temperatureCelsius >= 30.f && !time.isNight &&
                                   (item == ResourceItem::Umbrella || item == ResourceItem::IceBag);
        const bool rainProtection = time.raining &&
                                    (item == ResourceItem::Umbrella || item == ResourceItem::RainCover);
        return sunProtection || rainProtection ? 25 : liked ? 15 : -5;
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

    bool Give(Inventory& inventory, int slot, StatComponent& stats, const TimeWeatherState& time,
              bool tutorialGift, int& gain, bool& disliked)
    {
        const auto item = inventory.At(slot).item;
        const int value = tutorialGift ? 5 : GiftValue(item, time);
        disliked = value < 0;
        if (!Active(time) || (affection == 100 && !disliked) || !inventory.RemoveOne(slot))
        {
            return false;
        }

        const int previous = affection;
        affection = std::max(0, std::min(100, affection + value));
        gain = affection - previous;
        if (affection == 100 && species != AnimalSpecies::Owl)
        {
            stats.UnlockAnimalTrait(static_cast<unsigned>(species));
        }
        return true;
    }
};
} // namespace tutorial
