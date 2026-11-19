#pragma once
#include "SceneTypes.h"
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
    Scorpion
};

// Legacy save component name; monster species is derived from the home chunk on generation.
struct HumanNPC
{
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

    float HitHeight() const
    {
        return species == MonsterSpecies::Scorpion ? .65f : 1.3f;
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
