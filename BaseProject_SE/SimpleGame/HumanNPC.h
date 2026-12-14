#pragma once
#include "SceneTypes.h"
#include "ActorGrowth.h"
#include "HarvestableObject.h"
#include "ResidentFacilityRest.h"
#include "VillageEconomy.h"
#include <algorithm>
#include <cstdint>
#include <string>

namespace tutorial
{
enum class HumanRole
{
    Hunter,
    Civilian
};
enum class HumanState
{
    Wander,
    Chase,
    Return,
    Flee
};

enum class MonsterSpecies
{
    Bee,
    Scorpion,
    Pillbug
};

inline const char* MonsterName(MonsterSpecies species)
{
    switch (species)
    {
    case MonsterSpecies::Scorpion:
        return "전갈";
    case MonsterSpecies::Pillbug:
        return "콩벌레";
    default:
        return "벌";
    }
}

constexpr float ResidentStrikeReach = 2.15f;
constexpr float ResidentStrikeCooldown = 2.3f;
constexpr float ResidentStrikeDuration = .46f;

inline float ResidentStrikeInterval(std::int64_t level,
                                    WorldDevelopment::ResidentProfession profession = WorldDevelopment::ResidentProfession::None)
{
    const auto growth = std::min<std::int64_t>(std::max<std::int64_t>(level - 1, 0), 20);
    return ResidentStrikeCooldown / ((1.f + .05f * static_cast<float>(growth)) *
                                     (WorldDevelopment::ProfessionStats(profession).attackSpeed / 100.f));
}

inline float MonsterCombatGrowth(std::int64_t level)
{
    return static_cast<float>(std::min<std::int64_t>(std::max<std::int64_t>(level, 1) - 1, 20));
}

inline float MonsterPursuitScale(float growth) { return 1.f + .015f * growth; }
inline float MonsterMovementScale(float growth) { return 1.f + .015f * growth; }
inline float MonsterActionScale(float growth) { return 1.f + .02f * growth; }

inline float MonsterAttackRate(MonsterSpecies species, float growth)
{
    constexpr float rangedAttackRate = .70f;
    const bool ranged = species == MonsterSpecies::Bee || species == MonsterSpecies::Scorpion;
    return MonsterActionScale(growth) * (ranged ? rangedAttackRate : 1.f);
}

constexpr int MaxMonsterHealth = 44;

constexpr int MonsterHealth(MonsterSpecies species)
{
    return species == MonsterSpecies::Bee ? 26
           : species == MonsterSpecies::Pillbug ? 36
                                                : MaxMonsterHealth;
}

constexpr int MonsterAttackDamage(MonsterSpecies species)
{
    return species == MonsterSpecies::Bee ? 6
           : species == MonsterSpecies::Pillbug ? 8
                                                : 10;
}

constexpr int NightMonsterDamagePercent = 125;

constexpr int MonsterDamageForTime(int damage, bool isNight)
{
    return isNight ? static_cast<int>((std::int64_t(damage) * NightMonsterDamagePercent + 50) / 100) : damage;
}

struct MonsterVenom
{
    float remaining = 0;
    float untilTick = 1;

    void Apply()
    {
        if (remaining <= 0)
        {
            untilTick = 1;
        }
        remaining = 3;
    }

    int Tick(float seconds)
    {
        const float elapsed = std::min(remaining, seconds);
        remaining -= elapsed;
        untilTick -= elapsed;
        int damage = 0;
        while (untilTick <= 0)
        {
            damage += 2;
            untilTick += 1;
        }
        return damage;
    }
};

struct PillbugAttack
{
    enum class Phase { Ready, Curling, Rolling, Uncurling };
    static constexpr float ChargeRange = 7.5f;
    static constexpr float CurlSeconds = .5f;
    static constexpr float RollSeconds = .62f;
    static constexpr float RollSpeed = 14.f;
    static constexpr float UncurlSeconds = .4f;
    static constexpr float Radius = .72f;
    Phase phase = Phase::Ready;
    float remaining = 0;
    float rollDistance = 0;
    float restAngle = 0;
    bool landedHit = false;

    float CurlAmount() const
    {
        switch (phase)
        {
        case Phase::Curling: return 1 - remaining / CurlSeconds;
        case Phase::Rolling: return 1;
        case Phase::Uncurling: return remaining / UncurlSeconds;
        default: return 0;
        }
    }
};

// Legacy save component name; monster species is derived from the home chunk on generation.
struct HumanNPC
{
    enum class BossMove { Ready, Sting, Ranged, Summon };
    bool seasonalBoss = false;
    bool debugBoss = false;
    bool bossMinion = false;
    BossMove bossMove = BossMove::Ready;
    float bossTimer = 0.f;
    float bossRecovery = 0.f;
    unsigned bossAttackIndex = 0;
    unsigned pendingMinions = 0;
    Vec3 bossAim;
    Vec3 poisonPool;
    float poisonPoolTime = 0.f;
    float poisonFlight = 0.f;
    static constexpr float PoisonFlightSeconds = .42f;
    float shotTime = 0.f;
    float dashRemaining = 0.f;
    Vec3 shotOrigin;
    bool shotHit = false;

    static constexpr float BeeWindupStart = 1.64f;
    static constexpr float BeeImpact = 1.2f;
    static constexpr float BeeRecoveryEnd = .78f;
    static constexpr float BeeDeathSeconds = 1.05f;
    static constexpr float ScorpionWindupStart = 1.52f;
    static constexpr float ScorpionImpact = 1.2f;
    static constexpr float ScorpionRecoveryEnd = .88f;
    static constexpr float HitStunSeconds = .32f;
    float hitFlash = 0.f;
    float beeDeathRemaining = 0;
    struct AttackProjectile
    {
        Vec3 position{};
        Vec3 direction{};
        float remainingRange = 0.f;
        int resident = -1;
        std::string actorId;
    };
    static constexpr unsigned StabsBeforeShot = 5;
    unsigned stabsSinceShot = 0;
    AttackProjectile attackProjectile;
    int attackResident = -1;
    std::string attackMonster;
    std::string retaliateAgainst;
    float retaliationCooldown = 0.f;
    double respawnAt = -1.;
    unsigned spawnGeneration = 0;
    WorldDevelopment::ActorGrowth growth;
    std::int64_t lastForageDay = -1; // Saved day of the last completed forage or patrol.
    bool spawnPending = false;
    std::string id;
    HumanRole role = HumanRole::Civilian;
    WorldDevelopment::VillageDefense villageDefense;
    int villageSlot = -1;
    int recruitedRank = -1;
    ResidentFacilityRest facilityRest;
    VillageGardenDuty gardenDuty;
    ResidentExpedition expedition;
    HumanState state = HumanState::Wander;
    MonsterSpecies species = MonsterSpecies::Bee;
    bool moving = false;
    Vec3 home, position, goal, waypoint;
    int health = 40;
    int amity = 0;
    bool rewarded = false;
    float fear = 0, socialCooldown = 0, attackCooldown = 0;
    float decisionTimer = 0, routeTimer = 0, yaw = 0, animationPhase = 0;
    float moveStall = 0.f;
    LifeForage forage;
    int forageChunkX = 0;
    int forageChunkZ = 0;
    int blockedForageChunkX = 0;
    int blockedForageChunkZ = 0;
    bool patrolGoal = false;
    Vec3 villageWorkStation{};
    Vec3 villageWorkApproach{};
    bool hasVillageWorkApproach = false;
    float villageWorkStall = 0.f;
    float villageWorkRetry = 0.f;
    float rivalryStall = 0.f;
    float rivalryRetry = 0.f;
    float speed = 1.2f;
    std::uint32_t random = 1;
    std::uint64_t lastStrike = 0;
    PillbugAttack pillbug;
    MonsterVenom venom;

    WorldDevelopment::ResidentProfession Profession() const;
    void CatchUpResidentGrowth(std::int64_t baseline);

    float CombatGrowth() const
    {
        return role == HumanRole::Hunter && !seasonalBoss && !bossMinion ? MonsterCombatGrowth(growth.Level()) : 0.f;
    }

    int MaxHealth() const
    {
        if (seasonalBoss)
        {
            return species == MonsterSpecies::Bee ? 180 : 240;
        }
        if (role == HumanRole::Civilian)
        {
            return WorldDevelopment::ScaleResidentStat(40 + growth.HealthBonus(),
                WorldDevelopment::ProfessionStats(Profession()).health);
        }
        return bossMinion ? MonsterHealth(species) / 2 : MonsterHealth(species) + growth.HealthBonus();
    }

    bool Enraged() const { return seasonalBoss && health * 2 <= MaxHealth(); }
    const char* DisplayName() const
    {
        return seasonalBoss ? (species == MonsterSpecies::Bee ? "여왕 말벌" : "대왕 전갈") : MonsterName(species);
    }

    float HitHeight() const
    {
        return species == MonsterSpecies::Bee ? 1.3f : seasonalBoss ? 1.f : .65f;
    }
};

class HunterNPC
{
public:
    static constexpr float AwarenessRange = 22.f;
    static constexpr float ChaseRange = 36.f;
    static constexpr float HomeRange = 38.f;
    static void Think(HumanNPC& npc, Vec3 player, bool playerInDanger, bool visible, float vision = AwarenessRange);
};

class CivilianNPC
{
public:
    static void Think(HumanNPC& npc, Vec3 player);
};
} // namespace tutorial
