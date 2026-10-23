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
    TrailRation,
    FruitMeal,
    HerbalPoultice,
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
    friend class SaveSystem;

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

enum class RecipeCategory
{
    Tools,
    Clothing,
    Food,
    Survival
};

enum class RecipeUnlock
{
    AfterTutorial,
    FirstPickaxe,
    FirstAxe,
    FirstCoat
};

struct CraftIngredient
{
    ResourceItem item;
    int count;
};

struct CraftRecipe
{
    ResourceItem output;
    int wood;
    int stone;
    int seaweed;
    const char* description;
    int banana = 0;
    int coconut = 0;
    const char* id = "";
    RecipeCategory category = RecipeCategory::Survival;
    RecipeUnlock unlock = RecipeUnlock::AfterTutorial;

    std::array<CraftIngredient, 5> Ingredients() const
    {
        return {{{ResourceItem::Wood, wood},
                 {ResourceItem::Stone, stone},
                 {ResourceItem::Seaweed, seaweed},
                 {ResourceItem::Banana, banana},
                 {ResourceItem::Coconut, coconut}}};
    }
};

enum class CraftStatus
{
    Ready,
    Locked,
    MissingMaterials,
    InventoryFull,
    InvalidRecipe
};

struct CraftAvailability
{
    CraftStatus status = CraftStatus::InvalidRecipe;
    std::array<CraftIngredient, 5> missing{};
    int missingCount = 0;

    bool Ready() const
    {
        return status == CraftStatus::Ready;
    }
};

class CraftingSystem
{
public:
    static const std::array<CraftRecipe, 8>& Recipes();

    static int Category(ResourceItem item)
    {
        for (const auto& recipe : Recipes())
        {
            if (recipe.output == item)
            {
                return static_cast<int>(recipe.category);
            }
        }
        return static_cast<int>(RecipeCategory::Survival);
    }

    static CraftAvailability Evaluate(const Inventory& inventory,
                                      const CraftRecipe& recipe,
                                      bool unlocked = true);
    static const char* StatusText(CraftStatus status);
    static bool CanCraft(const Inventory& inventory, const CraftRecipe& recipe);
    static bool Craft(Inventory& inventory, std::size_t recipeIndex);
};

struct ConsumableEffect
{
    int health = 0;
    int fullness = 0;
};

inline ConsumableEffect ItemNutrition(ResourceItem item)
{
    switch (item)
    {
    case ResourceItem::Banana:
        return {20, 18};
    case ResourceItem::Coconut:
        return {20, 24};
    case ResourceItem::Snail:
        return {20, 14};
    case ResourceItem::TrailRation:
        return {12, 55};
    case ResourceItem::FruitMeal:
        return {30, 65};
    case ResourceItem::HerbalPoultice:
        return {40, 0};
    default:
        return {};
    }
}

class HarvestableObject
{
    friend class SaveSystem;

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
