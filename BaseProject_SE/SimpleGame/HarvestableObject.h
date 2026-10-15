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
    ClimateHerb,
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

struct ItemSlot
{
    ResourceItem item = ResourceItem::Count;
    int count = 0;
    int durability = 0;
};

class Inventory
{
public:
    bool Add(ResourceItem item, int count);
    int Count(ResourceItem item) const;
    bool Remove(ResourceItem item, int count);
    void GiveStarterMaterials();
    static constexpr int Capacity = 24;
    static constexpr int PageCount = 3;
    static int StackLimit(ResourceItem item);
    static int MaxDurability(ResourceItem item);
    const ItemSlot& At(int index) const;
    ResourceItem Slot(int page, int slot) const;
    int SelectedIndex() const;
    int WornIndex() const;
    bool RemoveSelected();
    bool DamageSlot(int index, int amount);
    void WearTool(ResourceItem resource);
    void UpdateProtection(float seconds, float temperature, bool sunlight);
    bool Select(int page, int slot);
    ResourceItem Selected() const;
    bool Equipped(ResourceItem item) const;
    bool CanHarvest(ResourceItem resource) const;
    bool ProtectsFromCold(float temperature) const;
    bool ProtectsFromHeat(float temperature, bool sunlight) const;
    bool ProtectsFromRain() const;
    bool UseClimateHerb();
    float ClimateProtectionRemaining() const;

private:
    void ClearSlot(int index);
    std::array<ItemSlot, Capacity> items{};
    int selected = -1;
    int worn = -1;
    float protectionSeconds = 0;
    float climateProtectionSeconds = 0;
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
    void SetFruitCount(unsigned count);
    unsigned FruitCount() const;
    bool FruitAvailable(unsigned index) const;
    Vec3 FruitPosition(unsigned index) const;
    int RewardCount() const;

    bool KeepsTree() const
    {
        return Item() == ResourceItem::Banana || Item() == ResourceItem::Coconut;
    }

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
    unsigned fruitCount = 1;
    unsigned fruitMask = 1;
};
} // namespace tutorial
