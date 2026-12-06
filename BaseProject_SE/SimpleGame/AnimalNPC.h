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

enum class ResidentShelter
{
    None,
    Shade,
    Precipitation
};

struct ResidentAppearance
{
    float size = 1.f;
    Color coat{};
    unsigned number = 0;

    static ResidentAppearance Variant(AnimalSpecies species, unsigned index)
    {
        const unsigned variant = index % 4;
        constexpr float sizes[] = {.91f, 1.04f, .97f, 1.09f};
        const Color rabbit[] = {{1.f, 1.f, 1.f}, {.69f, .73f, .78f}, {1.03f, .98f, .85f}, {.87f, .89f, .92f}};
        const Color bear[] = {{1.f, 1.f, 1.f}, {.76f, .74f, .75f}, {1.16f, 1.08f, 1.03f}, {.91f, 1.01f, 1.10f}};
        const Color meerkat[] = {{1.f, 1.f, 1.f}, {.80f, .81f, .83f}, {1.14f, 1.08f, .94f}, {.96f, 1.02f, 1.13f}};
        const Color owl[] = {{1.f, 1.f, 1.f}, {.80f, .83f, .89f}, {1.11f, 1.14f, 1.08f}, {1.10f, .96f, .87f}};
        switch (species)
        {
        case AnimalSpecies::Rabbit: return {sizes[variant], rabbit[variant], variant + 1};
        case AnimalSpecies::Bear: return {sizes[variant], bear[variant], variant + 1};
        case AnimalSpecies::Meerkat: return {sizes[variant], meerkat[variant], variant + 1};
        case AnimalSpecies::Owl: return {sizes[variant], owl[variant], variant + 1};
        default: return {};
        }
    }
};

struct AnimalNPC
{
    static constexpr int RewardThresholds[] = {25, 50, 100};
    AnimalSpecies species = AnimalSpecies::Rabbit;
    int house = -1;
    int affection = 0;
    int rewardStage = 0;
    int lastConversationDay = -1;
    bool hasHabitat = true;
    bool visitingBase = false;
    ResidentAppearance appearance;
    Vec3 wanderGoal{};
    std::uint32_t wanderSeed = 1;
    bool hasWanderGoal = false;
    bool walking = false;
    bool running = false;
    float wanderWait = 0.f;
    float heading = 0.f;
    float walkPhase = 0.f;
    ResidentSchedule schedule = ResidentSchedule::Uninitialized;
    std::vector<Vec3> returnRoute;
    int returnHouse = -1;
    Vec3 activityOrigin{};
    ResidentShelter shelter = ResidentShelter::None;
    std::vector<Vec3> shelterRoute;
    Vec3 shelterGoal{};
    bool atShelter = false;
    float shelterRetry = 0.f;
    float stormReturnRetry = 0.f;
    std::uint64_t furnitureVisit = 0;
    float furniturePause = 0.f;
    float furnitureCooldown = 0.f;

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

    bool IsHot(const TimeWeatherState& time) const
    {
        return time.season == Season::Summer && time.temperatureCelsius >= 30.f &&
               (species == AnimalSpecies::Owl || species == AnimalSpecies::Bear ||
                species == AnimalSpecies::Rabbit || species == AnimalSpecies::Meerkat);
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
