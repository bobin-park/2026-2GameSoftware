#pragma once
#include "SceneTypes.h"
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
    return isNight ? (damage * NightMonsterDamagePercent + 50) / 100 : damage;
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
    std::string id;
    HumanRole role = HumanRole::Civilian;
    HumanState state = HumanState::Wander;
    MonsterSpecies species = MonsterSpecies::Bee;
    bool moving = false;
    Vec3 home, position, goal, waypoint;
    int health = 40;
    int amity = 0;
    bool rewarded = false;
    float fear = 0, socialCooldown = 0, attackCooldown = 0;
    float decisionTimer = 0, routeTimer = 0, yaw = 0, animationPhase = 0;
    float speed = 1.2f;
    std::uint32_t random = 1;
    std::uint64_t lastStrike = 0;
    PillbugAttack pillbug;
    MonsterVenom venom;

    float HitHeight() const
    {
        return species == MonsterSpecies::Bee ? 1.3f : .65f;
    }
};

class HunterNPC
{
public:
    static void Think(HumanNPC& npc, Vec3 player, bool playerInDanger, bool visible, float vision = 12);
};

class CivilianNPC
{
public:
    static void Think(HumanNPC& npc, Vec3 player);
};
} // namespace tutorial
