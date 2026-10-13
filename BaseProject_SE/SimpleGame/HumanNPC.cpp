#include "stdafx.h"
#include "HumanNPC.h"
#include <cmath>

namespace tutorial
{
namespace
{
void Wander(HumanNPC& npc)
{
    if (npc.decisionTimer > 0)
        return;
    npc.random = npc.random * 1664525u + 1013904223u;
    float angle = float(npc.random % 6283) * .001f;
    npc.goal = npc.home + Vec3{std::sin(angle) * 8, 0, std::cos(angle) * 8};
    npc.decisionTimer = 3 + float(npc.random % 3);
    npc.routeTimer = 0;
}
} // namespace

void HunterNPC::Think(HumanNPC& npc, Vec3 player, bool playerInDanger, bool visible, float vision)
{
    float distance = Distance(player, npc.position);
    if (npc.state == HumanState::Chase &&
        (!playerInDanger || distance > 24 || Distance(npc.position, npc.home) >= 24 || !visible))
    {
        npc.state = HumanState::Return;
        npc.routeTimer = 0;
    }
    if (npc.state == HumanState::Return)
    {
        npc.goal = npc.home;
        if (Distance(npc.position, npc.home) < .5f)
            npc.state = HumanState::Wander;
    }
    else if (playerInDanger && visible && distance <= vision)
    {
        if (npc.state != HumanState::Chase)
            npc.routeTimer = 0;
        npc.state = HumanState::Chase;
    }
    if (npc.state == HumanState::Chase)
        npc.goal = player;
    else if (npc.state == HumanState::Wander)
        Wander(npc);
    npc.speed = npc.state == HumanState::Chase ? 3.2f : 1.4f;
}

void CivilianNPC::Think(HumanNPC& npc, Vec3 player)
{
    if (npc.fear <= 0 && npc.socialCooldown > 0 && Distance(npc.position, player) < 3)
    {
        npc.goal = npc.waypoint = npc.position;
        return;
    }
    if (npc.fear > 0)
    {
        npc.state = HumanState::Flee;
        Vec3 away = npc.position - player;
        float length = Distance(away, {});
        npc.goal = npc.position + (length > .001f ? away * (6.f / length) : Vec3{6, 0, 0});
    }
    else if (npc.state == HumanState::Flee || npc.state == HumanState::Return)
    {
        npc.state = HumanState::Return;
        npc.goal = npc.home;
        if (Distance(npc.position, npc.home) < .5f)
            npc.state = HumanState::Wander;
    }
    else
        Wander(npc);
    npc.speed = npc.state == HumanState::Flee ? 4.f : 1.2f;
}
} // namespace tutorial
