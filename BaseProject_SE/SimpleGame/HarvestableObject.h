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
    StorageKit,
    CookingKit,
    WarmMeal,
    PicnicWrap,
    CoconutTreat,
    GardenKit,
    Torch,
    CampfireKit,
    RoastedBanana,
    RoastedCoconut,
    WinterFur,
    PlantFiber,
    Twig,
    Clay,
    Mushroom,
    Resin,
    Rope,
    FiberBag,
    ClayPot,
    DryingRackKit,
    RainCover,
    MushroomSoup,
    BananaSkewer,
    FieldNotebook,
    HoneyDrop,
    VenomSac,
    PillbugShell,
    HoneySkewer,
    VenomSpear,
    ShellVest,
    OwlCloak,
    NightLantern,
    NightFlower,
    WoodTile,
    MarbleTile,
    StoneTile,
    WoodFence,
    StoneFence,
    WovenFence,
    Bed,
    Tent,
    SleepingBag,
    Bucket,
    WaterBucket,
    NightFlowerTea,
    HoneyNightFlowerTea,
    ResinTorch,
    MosaicTile,
    FlowerPot,
    ShellInlayTile,
    TealGlazedTile,
    WoodenShelf,
    WoodenGate,
    Carrot,
    LowCabinet,
    WoodDiningTable,
    MarbleDiningTable,
    PearlDiningTable,
    WoodenChair,
    SingleSofa,
    DoubleSofa,
    RockingChair,
    TeaTable,
    BananaBoomerang,
    Staff,
    CoconutBomb,
    QueenWax,
    Antidote,
    WaxTorch,
    Count
};

inline bool IsCraftedWeapon(ResourceItem item)
{
    return item >= ResourceItem::BananaBoomerang && item <= ResourceItem::CoconutBomb;
}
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
    double freshUntil = 0;
    double freshSpan = 0;
};

class Inventory
{
    friend class SaveSystem;

public:
    bool Add(ResourceItem item, int count);
    int Count(ResourceItem item) const;
    bool Remove(ResourceItem item, int count);
    void GiveStarterMaterials();
#ifndef NDEBUG
    bool GiveDeveloperMaterials();
#endif
    static constexpr int Capacity = 24;
    // Containers/loot retain their physical 24 records; the player uses seven plus four equipment records.
    static constexpr int PlayerSlots = 7, BagSlots = 13, EquipmentSlots = 4, EquipmentFirst = 20;

    int OrdinaryCapacity() const
    {
        return playerLayout ? (Equipped(ResourceItem::FiberBag) ? BagSlots : PlayerSlots) : Capacity;
    }

    bool PlayerLayout() const
    {
        return playerLayout;
    }

    static int EquipmentCategory(ResourceItem item);

    static int EquipmentIndex(int category)
    {
        return EquipmentFirst + category;
    }

    bool SelectEquipment(int category);
    bool BagCanBeRemoved() const;
    Inventory UsePlayerLayout(bool legacy = false);
    bool ValidPlayerLayout() const;
    ResourceItem Tool() const;
    bool FillBucket();
    bool UseBucketWater();
    static constexpr int PageCount = 3;
    static int StackLimit(ResourceItem item);
    int CarryLimit(ResourceItem item) const;
    static bool BulkMaterial(ResourceItem item);
    bool AddDried(ResourceItem item);
    static int MaxDurability(ResourceItem item);
    static double ShelfLifeDays(ResourceItem item);
    static float Freshness(const ItemSlot& slot, double now);
    float Freshness(int index) const;
    void SetFreshnessContext(double now, double secondsPerDay, bool preservedStorage = false);
    const ItemSlot& At(int index) const;
    ResourceItem Slot(int page, int slot) const;
    int SelectedIndex() const;
    int WornIndex() const;
    bool RemoveSelected();
    bool RemoveOne(int index);
    bool RoastSelected();
    bool DamageSlot(int index, int amount);
    void WearTool(ResourceItem resource);
    void UpdateProtection(float seconds, float temperature, bool sunlight, bool raining = false);
    void UpdateTorch(float seconds);
    bool Select(int page, int slot);
    ResourceItem Selected() const;

    void Deselect()
    {
        selected = -1;
    }

    bool Equipped(ResourceItem item) const;
    bool HasBurningTorch() const
    {
        return Equipped(ResourceItem::Torch) || Equipped(ResourceItem::ResinTorch) || Equipped(ResourceItem::WaxTorch);
    }

    bool HasTailLight() const
    {
        return HasBurningTorch() || Equipped(ResourceItem::NightLantern);
    }
    bool CanHarvest(ResourceItem resource) const;
    bool ProtectsFromCold(float temperature) const;
    bool ProtectsFromHeat(float temperature, bool sunlight) const;
    bool ProtectsFromRain() const;
    bool UseClimateHerb();
    float ClimateProtectionRemaining() const;
    bool TransferSlotTo(int index, Inventory& destination, int destinationCapacity = Capacity);
    bool Empty() const;
    Inventory TakeAll();
    bool ExtractSlot(int index, Inventory& contents);
    bool DisplaySelectedOne(Inventory& destination, int slot);

private:
    void ClearSlot(int index);
    std::array<ItemSlot, Capacity> items{};
    int selected = -1;
    int worn = -1;
    float protectionSeconds = 0;
    float climateProtectionSeconds = 0;
    float torchSeconds = 0;
    double freshnessNow = 0;
    double freshnessDay = 480;
    double freshnessScale = 1;
    bool playerLayout = false;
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
    FirstCoat,
    CookingErrandReward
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
    bool needsCookingStation = false;
    const char* unlockHint = "튜토리얼 진행 후 제작 가능";
    std::array<CraftIngredient, 3> extra{};
    ResourceItem requiredTool = ResourceItem::Count;

    std::array<CraftIngredient, 8> Ingredients() const
    {
        return {{{ResourceItem::Wood, wood},
                 {ResourceItem::Stone, stone},
                 {ResourceItem::Seaweed, seaweed},
                 {ResourceItem::Banana, banana},
                 {ResourceItem::Coconut, coconut},
                 extra[0],
                 extra[1],
                 extra[2]}};
    }
};

enum class CraftStatus
{
    Ready,
    Locked,
    MissingMaterials,
    InventoryFull,
    StationRequired,
    InvalidRecipe
};

struct CraftAvailability
{
    CraftStatus status = CraftStatus::InvalidRecipe;
    std::array<CraftIngredient, 9> missing{};
    int missingCount = 0;
    const char* unlockHint = "아직 배우지 않은 제작법입니다";

    bool Ready() const
    {
        return status == CraftStatus::Ready;
    }
};

class CraftingSystem
{
public:
    static const std::array<CraftRecipe, 35>& Recipes();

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
                                      bool unlocked = true,
                                      bool cookingStation = false,
                                      bool installedClayPot = false);
    static const char* StatusText(CraftStatus status);

    static const char* StatusText(const CraftAvailability& availability)
    {
        return availability.status == CraftStatus::Locked ? availability.unlockHint
                                                          : StatusText(availability.status);
    }

    static bool CanCraft(const Inventory& inventory,
                         const CraftRecipe& recipe,
                         bool cookingStation = false,
                         bool installedClayPot = false);
    static bool Craft(Inventory& inventory,
                      std::size_t recipeIndex,
                      bool cookingStation = false,
                      bool installedClayPot = false);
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
    case ResourceItem::Carrot:
        return {5, 12};
    case ResourceItem::MushroomSoup:
        return {25, 50};
    case ResourceItem::NightFlowerTea:
        return {18, 8};
    case ResourceItem::HoneyNightFlowerTea:
        return {28, 18};
    case ResourceItem::BananaSkewer:
        return {15, 40};
    case ResourceItem::HoneyDrop:
        return {0, 10};
    case ResourceItem::HoneySkewer:
        return {15, 55};
    case ResourceItem::Coconut:
        return {20, 24};
    case ResourceItem::RoastedBanana:
        return {22, 26};
    case ResourceItem::RoastedCoconut:
        return {22, 32};
    case ResourceItem::Snail:
        return {20, 14};
    case ResourceItem::TrailRation:
        return {12, 55};
    case ResourceItem::FruitMeal:
        return {30, 65};
    case ResourceItem::HerbalPoultice:
        return {40, 0};
    case ResourceItem::WarmMeal:
        return {35, 60};
    case ResourceItem::PicnicWrap:
        return {8, 35};
    case ResourceItem::CoconutTreat:
        return {5, 20};
    default:
        return {};
    }
}

inline ConsumableEffect ItemNutrition(ResourceItem item, float freshness)
{
    auto effect = ItemNutrition(item);
    if (Inventory::ShelfLifeDays(item) == 0)
    {
        return effect;
    }
    const int percent = freshness <= 0 ? 50 : freshness <= .25f ? 75 : 100;
    effect.health =
        effect.health > 0 ? (effect.health * percent / 100 > 0 ? effect.health * percent / 100 : 1) : 0;
    effect.fullness =
        effect.fullness > 0 ? (effect.fullness * percent / 100 > 0 ? effect.fullness * percent / 100 : 1) : 0;
    return effect;
}

struct LifeForage
{
    static constexpr float GatherSeconds = .95f;
    int target = -1;
    int blockedTarget = -1;
    float blockedTime = 0.f;
    Vec3 approach;
    float wait = 0.f;
    float progress = 0.f;
    float collected = 0.f;
    ResourceItem item = ResourceItem::Count;
    bool leveled = false;

    void Cancel()
    {
        target = -1;
        progress = 0.f;
    }

    void SkipBlockedTarget()
    {
        blockedTarget = target;
        blockedTime = 8.f;
        wait = 0.f;
        Cancel();
    }

    void Finish(ResourceItem gatheredItem, bool levelUp)
    {
        Cancel();
        item = gatheredItem;
        leveled = levelUp;
        collected = 1.7f;
        wait = .7f;
    }
};

class HarvestableObject
{
    friend class SaveSystem;

public:
    HarvestableObject(ResourceItem item, Vec3 position);
    Vec3 position;
    ResourceItem Item() const;
    int Durability() const;
    bool Depleted() const;
    bool Nocturnal() const;
    bool AvailableToHarvest() const;
    bool AvailableForLifeForage(bool resident = false) const;
    bool TakeLifeForage(double elapsed, bool resident = false);
    bool RefreshNocturnal();

    void RetireLegacyDropNode()
    {
        if (item == ResourceItem::Twig || item == ResourceItem::Resin)
        {
            durability = 0;
        }
    }

    void SetFruitCount(unsigned count);
    unsigned FruitCount() const;
    double FruitReadyAt() const
    {
        return KeepsTree() ? fruitReadyAt : 0;
    }
    void ScheduleFruitRegrowth(double now, unsigned variation);
    bool RefreshFruit(double now);
    void ClearFruit();
    bool FruitAvailable(unsigned index) const;
    Vec3 FruitPosition(unsigned index) const;
    int RewardCount() const;

    bool KeepsTree() const
    {
        return Item() == ResourceItem::Banana || Item() == ResourceItem::Coconut;
    }

    bool Aquatic() const;
    bool ReplacesScenery() const
    {
        return KeepsTree() || Item() == ResourceItem::Wood || Item() == ResourceItem::Stone;
    }
    void ScheduleGrassRegrowth(double now);
    bool RefreshGrass(double now);
    bool BlocksMovement() const
    {
        return KeepsTree() || (!Depleted() && (Item() == ResourceItem::Wood || Item() == ResourceItem::Stone));
    }
    bool InNeckRange(Vec3 head) const;
    HarvestResult ApplyHit(HitSource source,
                           std::uint64_t strike,
                           Vec3 head,
                           int damage,
                           StatComponent& stats,
                           Inventory& inventory,
                           int woodReward = 2,
                           bool dropWood = false);
    static const char* Name(ResourceItem item);

private:
    ResourceItem item;
    int durability = 28;
    std::uint64_t lastStrike = 0;
    unsigned fruitCount = 1;
    unsigned fruitMask = 1;
    // Fruit uses an elapsed-time deadline. Nocturnal resources store -(night start day + 1).
    double fruitReadyAt = 0;
    int collectedReward = 2;
};
} // namespace tutorial
