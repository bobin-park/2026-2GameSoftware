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

// Per-instance gameplay component; character sheets are shared by SpriteWorldRenderer.
struct HumanNPC
{
    std::string id;
    HumanRole role = HumanRole::Civilian;
    HumanState state = HumanState::Wander;
    Vec3 home, position, goal, waypoint;
    int health = 40;
    int amity = 0;
    bool rewarded = false;
    float fear = 0, socialCooldown = 0, attackCooldown = 0;
    float decisionTimer = 0, routeTimer = 0, yaw = 0, animationPhase = 0;
    float speed = 1.2f;
    std::uint32_t random = 1;
    std::uint64_t lastStrike = 0;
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
