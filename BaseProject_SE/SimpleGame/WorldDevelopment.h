#pragma once

#include <array>

#include "HomeBase.h"
#include "ActorGrowth.h"
#include <algorithm>
#include <cstdint>
#include <string>

namespace tutorial
{
namespace WorldDevelopment
{
constexpr int GoldLimit = 1000000;
constexpr int MinimumVillageTiles = 40;
constexpr int LegacyMinimumVillageTiles = 96;
constexpr float MayorScale = 1.2f;
constexpr int MayorAttackBonus = 32;
constexpr int ResidentAxeLevel = 3;
constexpr int ResidentPickaxeLevel = 5;
constexpr int ResidentWeaponLevel = 7;
constexpr int VillagePlazaFireStage = 1;
constexpr int VillagePavingStage = 3;
constexpr int VillageClayPotStage = 4;
constexpr int VillageExpansionStage = 7;
constexpr int VillageFenceStage = 9;
constexpr int VillageGardenStage = 10;
constexpr int VillageStonePavingStage = 12;
constexpr int VillageStoneFenceStage = 14;
constexpr int VillageShellPavingStage = 18;
// Largest horizontal roof overhang at the village house render scale, plus fence clearance.
constexpr float VillageHouseBoundaryMargin = 2.8f;

enum class VillageHouseStyle
{
    Thatch,
    Timber,
    Tiled,
    Brick
};

constexpr VillageHouseStyle HouseStyleForLevel(std::int64_t level)
{
    if (level >= 100)
    {
        return VillageHouseStyle::Brick;
    }
    if (level >= 80)
    {
        return VillageHouseStyle::Tiled;
    }
    if (level >= 40)
    {
        return VillageHouseStyle::Timber;
    }
    return VillageHouseStyle::Thatch;
}

constexpr VillageHouseStyle StandaloneHouseStyleForLevel(std::int64_t level)
{
    if (level >= 100)
    {
        return VillageHouseStyle::Brick;
    }
    if (level >= 70)
    {
        return VillageHouseStyle::Tiled;
    }
    if (level >= 30)
    {
        return VillageHouseStyle::Timber;
    }
    return VillageHouseStyle::Thatch;
}

inline ResourceItem VillagePavingMaterial(std::int64_t stage)
{
    return stage >= VillageShellPavingStage ? ResourceItem::ShellInlayTile :
           stage >= VillageStonePavingStage ? ResourceItem::StoneTile : ResourceItem::WoodTile;
}

inline ResourceItem VillageFenceMaterial(std::int64_t stage)
{
    return stage >= VillageStoneFenceStage ? ResourceItem::StoneFence : ResourceItem::WoodFence;
}
// Keep a small walking shift in every village while the other residents rest.
constexpr int VillageDutyResidents = 2;
constexpr float VillageRefugeRadius = 3.5f;

struct VillageDefense
{
    std::string attacker;
    double attackUntil = 0.;
    bool retreating = false;
    double retreatUntil = 0.;
    float recovery = 0.f;

    bool Withdrawing(double now) const
    {
        return retreating && now < retreatUntil;
    }

    bool Allows(const std::string& source, double now) const
    {
        return now >= attackUntil || source == attacker;
    }

    void Claim(const std::string& source, double now)
    {
        attacker = source;
        attackUntil = now + 2.5;
    }

    void UpdateRetreat(int health, int maximum, double now = 0.)
    {
        if (health <= 0 || std::int64_t(health) * 100 >= std::int64_t(maximum) * 70)
        {
            retreating = false;
            recovery = 0.f;
        }
        else if (!retreating && std::int64_t(health) * 100 <= std::int64_t(maximum) * 35)
        {
            retreating = true;
            retreatUntil = now + 5.;
        }
    }

    void Recover(int& health, int maximum, float seconds)
    {
        recovery += seconds;
        if (recovery >= 2.f)
        {
            recovery -= 2.f;
            health = std::min(maximum, health + std::max(1, maximum / 10));
            UpdateRetreat(health, maximum);
        }
    }
};

inline Vec3 VillageDutyWaypoint(Vec3 home, double elapsed, size_t resident)
{
    const double leg = std::fmod(elapsed + static_cast<double>(resident % 8) * .75, 8.);
    return home + Vec3{leg < 4. ? -1.55f : 1.55f, 0.f, 1.35f};
}

constexpr int ResidentProfessionLevel = 7;
constexpr int ResidentHerbalistSlot = 5;

enum class ResidentProfession
{
    None,
    Carpenter,
    Mason,
    Cook,
    WanderingHunter,
    PatrolGuard,
    Blacksmith,
    Herbalist,
    Mayor
};

inline ResidentProfession ProfessionForResident(std::int64_t level, int villageHouse)
{
    if (level < ResidentProfessionLevel)
    {
        return ResidentProfession::None;
    }
    if (villageHouse < 0)
    {
        return ResidentProfession::WanderingHunter;
    }
    if (villageHouse == 3)
    {
        return ResidentProfession::PatrolGuard;
    }
    if (villageHouse % 3 == 1)
    {
        return ResidentProfession::Blacksmith;
    }
    if (villageHouse == ResidentHerbalistSlot)
    {
        return ResidentProfession::Herbalist;
    }
    constexpr ResidentProfession jobs[] = {
        ResidentProfession::Carpenter, ResidentProfession::Mason, ResidentProfession::Cook
    };
    return jobs[villageHouse % 3];
}

inline ResidentProfession BalancedVillageProfession(std::int64_t level, size_t rank)
{
    constexpr ResidentProfession core[] = {
        ResidentProfession::PatrolGuard, ResidentProfession::Carpenter, ResidentProfession::Mason,
        ResidentProfession::Cook, ResidentProfession::Herbalist, ResidentProfession::Blacksmith
    };
    constexpr ResidentProfession extra[] = {
        ResidentProfession::Mason, ResidentProfession::Carpenter,
        ResidentProfession::Herbalist, ResidentProfession::PatrolGuard
    };
    if (level < ResidentProfessionLevel)
    {
        return ResidentProfession::None;
    }
    return rank < 6 ? core[rank] : extra[(rank - 6) % 4];
}

using VillageJobs = std::array<int, static_cast<size_t>(ResidentProfession::Mayor) + 1>;

inline int VillageRecruitRank(std::int64_t level, const VillageJobs& occupied)
{
    for (int rank = 0; rank < 6; ++rank)
    {
        const auto job = BalancedVillageProfession(level, rank);
        if (job != ResidentProfession::None && !occupied[static_cast<size_t>(job)])
        {
            return rank;
        }
    }
    int best = 6;
    for (int rank = 7; rank < 10; ++rank)
    {
        const auto job = BalancedVillageProfession(level, rank);
        const auto current = BalancedVillageProfession(level, best);
        if (job != ResidentProfession::None &&
            occupied[static_cast<size_t>(job)] < occupied[static_cast<size_t>(current)])
        {
            best = rank;
        }
    }
    return best;
}

inline int HunterRecruitmentPrice(std::int64_t level)
{
    return 35 + 5 * static_cast<int>(std::min<std::int64_t>(level, (GoldLimit - 35) / 5));
}

inline bool ExploresForVillage(ResidentProfession profession)
{
    return profession != ResidentProfession::Mayor && profession != ResidentProfession::Cook &&
           profession != ResidentProfession::Blacksmith;
}

inline const char* ProfessionName(ResidentProfession profession)
{
    switch (profession)
    {
    case ResidentProfession::Carpenter: return "목수";
    case ResidentProfession::Mason: return "석공";
    case ResidentProfession::Cook: return "요리사";
    case ResidentProfession::WanderingHunter: return "떠돌이 사냥꾼";
    case ResidentProfession::PatrolGuard: return "순찰대원";
    case ResidentProfession::Blacksmith: return "대장장이";
    case ResidentProfession::Herbalist: return "약초꾼";
    case ResidentProfession::Mayor: return "이장";
    default: return "직업 수련 중";
    }
}

struct ResidentProfessionStats
{
    int health = 100;
    int attackSpeed = 100;
    int moveSpeed = 100;
    int defense = 100;
    int monsterDamage = 100;
    int gathering = 100;
    int production = 100;
};

inline ResidentProfessionStats ProfessionStats(ResidentProfession profession)
{
    switch (profession)
    {
    case ResidentProfession::Mayor:           return {130, 100, 95};
    case ResidentProfession::Carpenter:       return {110, 100, 100, 100, 100, 125};
    case ResidentProfession::Mason:           return {120, 95, 95, 100, 100, 125};
    case ResidentProfession::Cook:            return {100, 90, 100, 100, 100, 100, 125};
    case ResidentProfession::Blacksmith:      return {115, 100, 95, 115, 100, 100, 120};
    case ResidentProfession::Herbalist:       return {95, 95, 110, 100, 100, 125};
    case ResidentProfession::PatrolGuard:     return {120, 110, 105, 110};
    case ResidentProfession::WanderingHunter: return {105, 115, 115, 100, 110};
    default:                                  return {};
    }
}

inline int ScaleResidentStat(int value, int percent)
{
    return static_cast<int>((static_cast<std::int64_t>(value) * percent + 50) / 100);
}

inline int ScaleResidentDefense(int defense, ResidentProfession profession)
{
    return (defense * ProfessionStats(profession).defense + 99) / 100;
}

inline int AdjustResidentHealth(int health, int previousMax, int maximum)
{
    return health > 0 ? std::max(1, health + (maximum - previousMax)) : health;
}

inline float ResidentGatherSpeed(ResidentProfession profession, ResourceItem item)
{
    const bool specialized = (profession == ResidentProfession::Carpenter && item == ResourceItem::Wood) ||
                             (profession == ResidentProfession::Mason && item == ResourceItem::Stone) ||
                             (profession == ResidentProfession::Herbalist &&
                              (item == ResourceItem::PlantFiber || item == ResourceItem::Mushroom ||
                               item == ResourceItem::NightFlower || item == ResourceItem::ClimateHerb));
    return specialized ? ProfessionStats(profession).gathering / 100.f : 1.f;
}

inline bool ProfessionPrefers(ResidentProfession profession, ResourceItem item)
{
    switch (profession)
    {
    case ResidentProfession::Carpenter:
        return item == ResourceItem::Wood || item == ResourceItem::PlantFiber;
    case ResidentProfession::Mason:
        return item == ResourceItem::Stone || item == ResourceItem::Clay;
    case ResidentProfession::Blacksmith:
        return item == ResourceItem::Stone || item == ResourceItem::Wood;
    case ResidentProfession::Cook:
        return item == ResourceItem::Mushroom || item == ResourceItem::Carrot ||
               item == ResourceItem::Banana || item == ResourceItem::Coconut;
    case ResidentProfession::Herbalist:
        return item == ResourceItem::PlantFiber || item == ResourceItem::Mushroom ||
               item == ResourceItem::NightFlower || item == ResourceItem::ClimateHerb;
    default:
        return false;
    }
}

inline bool ResidentCanGather(ResourceItem item, std::int64_t level, bool hasAxe, bool hasPickaxe)
{
    switch (item)
    {
    case ResourceItem::Wood:
        return hasAxe && level >= ResidentAxeLevel;
    case ResourceItem::Stone:
        return hasPickaxe && level >= ResidentPickaxeLevel;
    default:
        return true;
    }
}

inline int ResidentWeaponBonus(std::int64_t level)
{
    return level >= ResidentWeaponLevel ? 6 : 0;
}

inline int ResidentArmorBonus(bool equipped)
{
    return equipped ? 3 : 0;
}

inline const char* ResidentEquipmentUpgrade(std::int64_t previousLevel, std::int64_t level)
{
    if (previousLevel < ResidentWeaponLevel && level >= ResidentWeaponLevel)
    {
        return "목제 전투봉 제작";
    }
    if (previousLevel < ResidentPickaxeLevel && level >= ResidentPickaxeLevel)
    {
        return "곡괭이 사용 레벨 도달";
    }
    if (previousLevel < ResidentAxeLevel && level >= ResidentAxeLevel)
    {
        return "도끼 사용 레벨 도달";
    }
    return nullptr;
}

struct VillageFunds
{
    static constexpr int ExperiencePerLevel = 12;
    static constexpr int LevelsPerProject = 5;
    static constexpr int FirstUpgradeCycle = 10;
    int savedGold = 0;
    std::int64_t fundedProjects = 0;
    std::int64_t experience = 0;

    std::int64_t Level() const { return 1 + experience / ExperiencePerLevel; }

    int NextProjectCost() const
    {
        constexpr int costs[] = {48, 60, 60, 400, 450, 500, 550, 0, 650, 700};
        return fundedProjects < FirstUpgradeCycle ? costs[fundedProjects] : 700;
    }

    int FinishStyle(int category) const
    {
        const auto upgrades = std::max<std::int64_t>(0, fundedProjects - FirstUpgradeCycle);
        return static_cast<int>(((upgrades + 3 - category) / 4) % 3);
    }

    void GrantDebugLevels()
    {
        constexpr auto limit = (std::numeric_limits<std::int64_t>::max)();
        experience += std::min<std::int64_t>(limit - experience, ExperiencePerLevel * LevelsPerProject);
        fundedProjects = Level() / LevelsPerProject;
    }

    bool Deposit(int amount)
    {
        if (amount <= 0 || amount > GoldLimit - savedGold)
        {
            return false;
        }
        savedGold += amount;
        constexpr auto limit = (std::numeric_limits<std::int64_t>::max)();
        experience += std::min<std::int64_t>(limit - experience, amount);
        return true;
    }

    bool FundNextProject()
    {
        if (fundedProjects >= Level() / LevelsPerProject)
        {
            return false;
        }
        const int cost = NextProjectCost();
        if (savedGold < cost)
        {
            return false;
        }
        savedGold -= cost;
        ++fundedProjects;
        return true;
    }
};

struct SpawnSchedule
{
    std::uint64_t readyDay = 0;

    void StartCooldown(std::uint64_t today, bool resident)
    {
        readyDay = today + (resident ? 2 : 1);
    }

    bool Ready(std::uint64_t today) const
    {
        return today >= readyDay;
    }
};

inline int SalePrice(ResourceItem item)
{
    switch (item)
    {
    case ResourceItem::Twig:
    case ResourceItem::PlantFiber:
        return 1;
    case ResourceItem::Wood:
    case ResourceItem::Stone:
    case ResourceItem::Clay:
    case ResourceItem::Seaweed:
    case ResourceItem::Carrot:
    case ResourceItem::Mushroom:
    case ResourceItem::Banana:
        return 2;
    case ResourceItem::Coconut:
    case ResourceItem::Snail:
    case ResourceItem::NightFlower:
    case ResourceItem::Resin:
        return 4;
    case ResourceItem::HoneyDrop:
    case ResourceItem::VenomSac:
    case ResourceItem::PillbugShell:
    case ResourceItem::QueenWax:
    case ResourceItem::Antidote:
        return 6;
    case ResourceItem::ClimateHerb:
        return 4;
    default:
        break;
    }
    for (const auto& recipe : CraftingSystem::Recipes())
    {
        if (recipe.output == item)
        {
            return recipe.category == RecipeCategory::Food ? 10 : 8;
        }
    }
    return 0;
}

inline bool SellOne(Inventory& bag, int slot, int& gold, ResourceItem premium = ResourceItem::Count)
{
    const auto item = bag.At(slot).item;
    const int price = SalePrice(item) * (item == premium ? 2 : 1);
    if (price == 0 || gold < 0 || gold > GoldLimit - price || !bag.RemoveOne(slot))
    {
        return false;
    }
    gold += price;
    return true;
}

inline bool BuyDecor(Inventory& bag, ResourceItem item, int price, int& gold)
{
    if (!IsBaseDecor(item) || price <= 0 || gold < price || !bag.Add(item, 1))
    {
        return false;
    }
    gold -= price;
    return true;
}
} // namespace WorldDevelopment
} // namespace tutorial
