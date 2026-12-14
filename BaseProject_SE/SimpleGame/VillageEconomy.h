#pragma once
#include "HarvestableObject.h"
#include "WorldDevelopment.h"

namespace tutorial
{
enum class ResidentCargo
{
    Gathered,
    Ingredient,
    Prepared,
    ForgeMaterials,
    WorkshopWood
};

struct VillageEconomy
{
    static constexpr int SupplyLimit = 1000000;
    using Supplies = std::array<int, static_cast<size_t>(ResourceItem::Count)>;

    WorldDevelopment::VillageFunds funds;
    double lowPopulationSince = -1.;

    bool EmergencyRecruitDue(int living, double now, double daySeconds)
    {
        if (living > 2)
        {
            lowPopulationSince = -1.;
            return false;
        }
        if (lowPopulationSince < 0.)
        {
            lowPopulationSince = now;
        }
        return now - lowPopulationSince >= daySeconds;
    }
    Supplies stock = []
    {
        Supplies initial{};
        initial[static_cast<size_t>(ResourceItem::Wood)] = 10;
        initial[static_cast<size_t>(ResourceItem::Stone)] = 10;
        return initial;
    }();
    Supplies display{};
    bool madeAxe = false;
    bool madePickaxe = false;
    std::array<double, static_cast<size_t>(ResourceItem::Count)> displayAvailableAt{};

    bool CanTake(ResourceItem item, double now) const
    {
        const auto slot = static_cast<size_t>(item);
        return display[slot] > 0 && now >= displayAvailableAt[slot];
    }

    bool PutOnDisplay(ResourceItem item, double now)
    {
        const auto slot = static_cast<size_t>(item);
        if (display[slot] >= SupplyLimit)
        {
            return false;
        }
        madeAxe |= item == ResourceItem::Axe;
        madePickaxe |= item == ResourceItem::Pickaxe;
        if (display[slot]++ == 0)
        {
            displayAvailableAt[slot] = now + 4.;
        }
        return true;
    }
    ResourceItem drying = ResourceItem::Count;
    double dryingReadyAt = 0.;
    double gardenReadyAt = 0.;
    std::string gardenWorker;
    double gardenWorkerUntil = 0.;
    bool gardenBucketAway = false;

    bool ClaimGarden(const std::string& worker, double now)
    {
        if (gardenWorker != worker && now < gardenWorkerUntil)
        {
            return false;
        }
        if (now >= gardenWorkerUntil || gardenWorker != worker)
        {
            gardenBucketAway = false;
        }
        gardenWorker = worker;
        gardenWorkerUntil = now + 2.;
        return true;
    }

    bool StoreGardenHarvest(double now)
    {
        auto& carrots = stock[static_cast<size_t>(ResourceItem::Carrot)];
        constexpr int harvest = 3;
        if (now < gardenReadyAt || carrots > SupplyLimit - harvest)
        {
            return false;
        }
        carrots += harvest;
        gardenReadyAt = now + 60.;
        return true;
    }

    bool DepositIncome(int amount)
    {
        if (!funds.Deposit(amount))
        {
            return false;
        }
        const auto before = funds.fundedProjects;
        while (funds.FundNextProject())
        {
        }
        return funds.fundedProjects != before;
    }
};

struct VillageGardenDuty
{
    enum class Phase { Bucket, Pond, Water, Chest };
    static constexpr float WateringSeconds = 5.f;
    static constexpr float SearchRadius = 36.f;
    Phase phase = Phase::Bucket;
    Vec3 shore{};
    float watering = 0.f;
    float retry = 0.f;
    float stall = 0.f;
    bool active = false;

    void Reset(float pause = 0.f)
    {
        *this = {};
        retry = pause;
    }

    ResourceItem CarriedItem() const
    {
        if (!active || phase == Phase::Bucket)
        {
            return ResourceItem::Count;
        }
        return phase == Phase::Pond ? ResourceItem::Bucket :
               phase == Phase::Water ? ResourceItem::WaterBucket : ResourceItem::Carrot;
    }

    const char* Activity() const
    {
        if (!active)
        {
            return nullptr;
        }
        switch (phase)
        {
        case Phase::Bucket: return "물통을 가지러 이동 중";
        case Phase::Pond: return "연못에 물을 길으러 이동 중";
        case Phase::Water: return "텃밭으로 물 운반·물주기";
        case Phase::Chest: return "수확한 당근을 공동 상자로 운반 중";
        }
        return nullptr;
    }
};

struct ResidentExpedition
{
    enum class Phase { None, Scout, Return };
    Phase phase = Phase::None;
    Vec3 destination{};
    std::int64_t lastDay = -1;
    float remaining = 0.f;
};

struct VillageWorkMotion
{
    ResourceItem item = ResourceItem::Count;
    double started = 0.;
    static constexpr double Duration = 1.6;

    double duration = Duration;

    bool Ready(ResourceItem product, double now, int speed = 100)
    {
        duration = Duration * 100. / speed;
        if (item != product || now - started > duration + .4)
        {
            item = product;
            started = now;
        }
        if (now - started < duration)
        {
            return false;
        }
        item = ResourceItem::Count;
        return true;
    }

    float Weight(double now) const
    {
        return item != ResourceItem::Count && now - started < duration ? 1.f : 0.f;
    }
};

struct VillageForgeRecipe
{
    ResourceItem output;
    std::array<CraftIngredient, 3> materials;
};

// Village recipes use materials residents can gather without player help.
constexpr VillageForgeRecipe VillageForgeRecipes[] = {
    {ResourceItem::Axe, {{{ResourceItem::Wood, 3}, {ResourceItem::Stone, 2}, {ResourceItem::Count, 0}}}},
    {ResourceItem::Pickaxe, {{{ResourceItem::Wood, 2}, {ResourceItem::Stone, 3}, {ResourceItem::Count, 0}}}},
    {ResourceItem::Staff, {{{ResourceItem::Wood, 4}, {ResourceItem::Stone, 2}, {ResourceItem::PlantFiber, 2}}}},
    {ResourceItem::ShellVest, {{{ResourceItem::Clay, 3}, {ResourceItem::PlantFiber, 3}, {ResourceItem::Wood, 1}}}},
    {ResourceItem::Wood, {{{ResourceItem::Wood, 1}, {ResourceItem::Count, 0}, {ResourceItem::Count, 0}}}}
};

inline const VillageForgeRecipe* NextVillageForgeRecipe(const VillageEconomy& economy,
                                                        int carpentersWithoutAxe, int masonsWithoutPickaxe)
{
    const bool toolsNeeded = carpentersWithoutAxe > 0 || masonsWithoutPickaxe > 0;
    for (const auto& recipe : VillageForgeRecipes)
    {
        const auto output = recipe.output;
        const auto slot = static_cast<size_t>(output);
        if (output == ResourceItem::Axe ? economy.display[slot] >= carpentersWithoutAxe :
            output == ResourceItem::Pickaxe ? economy.display[slot] >= masonsWithoutPickaxe :
            economy.display[slot] > 0 || (toolsNeeded && output != ResourceItem::Wood))
        {
            continue;
        }
        if (std::all_of(recipe.materials.begin(), recipe.materials.end(), [&](const auto& input)
        {
            return input.count == 0 || economy.stock[static_cast<size_t>(input.item)] >= input.count;
        }))
        {
            return &recipe;
        }
    }
    return nullptr;
}

constexpr ResourceItem VillageMeals[] = {
    ResourceItem::RoastedBanana, ResourceItem::RoastedCoconut, ResourceItem::Banana,
    ResourceItem::Mushroom, ResourceItem::Seaweed
};
}
