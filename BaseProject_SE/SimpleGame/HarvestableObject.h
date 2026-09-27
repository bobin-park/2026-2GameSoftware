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
    Pickaxe,
    Axe,
    WinterCoat,
    Umbrella,
    IceBag,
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
    InventoryFull,
    ToolRequired
};

class Inventory
{
public:
    bool Add(ResourceItem item, int count);
    int Count(ResourceItem item) const;
    bool Remove(ResourceItem item, int count);
    void GiveStarterMaterials();
    static ResourceItem Slot(int page, int slot);
    bool Select(int page, int slot);
    ResourceItem Selected() const;
    bool Equipped(ResourceItem item) const;
    bool CanHarvest(ResourceItem resource) const;
    bool ProtectsFromCold(float temperature) const;
    bool ProtectsFromHeat(float temperature, bool sunlight) const;
    bool ProtectsFromRain() const;

private:
    std::array<int, static_cast<std::size_t>(ResourceItem::Count)> items{};
    ResourceItem selected = ResourceItem::Count;
    ResourceItem worn = ResourceItem::Count;
};

struct CraftRecipe
{
    ResourceItem output;
    int wood;
    int stone;
    int seaweed;
    const char* description;
};

class CraftingSystem
{
public:
    static const std::array<CraftRecipe, 5>& Recipes();
    static bool CanCraft(const Inventory& inventory, const CraftRecipe& recipe);
    static bool Craft(Inventory& inventory, std::size_t recipeIndex);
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
