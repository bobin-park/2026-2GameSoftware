#pragma once
#include "SceneTypes.h"
#include "StatComponent.h"
#include <array>
#include <cstdint>
#include <cstddef>

namespace tutorial
{
enum class ResourceItem
{
    Banana,
    Coconut,
    Seaweed,
    Snail,
    Stone,
    Wood,
    Count
};
enum class HitSource
{
    Body,
    Neck
};
enum class HarvestResult
{
    Miss,
    Damaged,
    Collected,
    InventoryFull
};

class Inventory
{
public:
    bool Add(ResourceItem item, int count);
    int Count(ResourceItem item) const;

private:
    std::array<int, static_cast<std::size_t>(ResourceItem::Count)> items{};
};

class HarvestableObject
{
public:
    HarvestableObject(ResourceItem item, Vec3 position);
    Vec3 position;
    ResourceItem Item() const;
    int Durability() const;
    bool Depleted() const;
    bool Aquatic() const;
    bool InNeckRange(Vec3 head) const;
    HarvestResult ApplyHit(HitSource source,
                           std::uint64_t strike,
                           Vec3 head,
                           int damage,
                           StatComponent& stats,
                           Inventory& inventory);
    static const char* Name(ResourceItem item);

private:
    ResourceItem item;
    int durability = 28;
    std::uint64_t lastStrike = 0;
};
} // namespace tutorial
