#include "stdafx.h"
#include "GiraffeController.h"
#include "TutorialWorld.h"
#include "FirstLevel.h"
#include "Profiler.h"
#include "CameraView.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
Vec3 GiraffeController::GroundPoint(int x, int y, int width, int height, Vec3 camera, float zoom, unsigned turn)
{
    const auto view = CameraView::AtTurn(turn);
    float horizontal = (2.f * x / std::max(1, width) - 1) * zoom * width / std::max(1, height);
    float vertical = (1 - 2.f * y / std::max(1, height)) * zoom;
    const Vec3 point = camera + view.right * horizontal + view.up * vertical;
    auto ground = point + view.forward * (-point.y / view.forward.y);
    ground.y = 0.f;
    return ground;
}

bool GiraffeController::ClearPath(const World& world, Vec3 from, Vec3 to)
{
    if (world.firstLevel)
        return world.firstLevel->ClearSegment(from, to);
    int steps = std::max(1, int(std::ceil(Distance(from, to) / .15f)));
    for (int i = 1; i <= steps; ++i)
        if (!world.CanWalk(from + (to - from) * (float(i) / steps)))
            return false;
    return true;
}

void GiraffeController::Cancel()
{
    hasDestination = false;
    routeTimer = 0;
}

void GiraffeController::Update(World& world, const Input& input, float dt)
{
    CpuScope scope(CpuMetric::GiraffeMovement);
    world.moving = world.running = false;
    if (input.pointerCancelled)
        Cancel();
    if (world.neckAction.Busy())
    {
        Cancel();
        world.yaw = world.neckAction.Facing();
        return;
    }
    if (input.moveClicked && input.pointerValid)
    {
        // Capture the click position once; later pointer motion must not retarget movement.
        destination = input.moveTarget;
        waypoint = world.player;
        routeTimer = 0;
        hasDestination = true;
    }
    float right = float(input.down['d']) - float(input.down['a']);
    float forward = float(input.down['w']) - float(input.down['s']);
    const auto view = CameraView::AtTurn(world.cameraTurn);
    const Vec3 ahead{view.forward.x / .81649658f, 0.f, view.forward.z / .81649658f};
    Vec3 direction = view.right * right + ahead * forward;
    bool keyboard = Distance(direction, {}) > .001f;
    if (keyboard)
        Cancel();
    else if (hasDestination)
    {
        if (Distance(world.player, destination) < .08f)
        {
            Cancel();
            return;
        }
        routeTimer -= std::max(0.f, dt);
        if (routeTimer <= 0 || Distance(world.player, waypoint) < .08f)
        {
            waypoint = destination;
            directRoute = !world.firstLevel || ClearPath(world, world.player, destination);
            if (!directRoute)
                waypoint = world.firstLevel->NextStep(world.player, destination);
            routeTimer = .25f;
        }
        direction = (directRoute ? destination : waypoint) - world.player;
    }
    float distance = Distance(direction, {});
    if (distance < .001f)
        return;
    const bool sprinting = input.sprintHeld && (!world.firstLevel || world.firstLevel->stats.survival.CanSprint());
    float speed = sprinting ? world.movement.runSpeed : world.movement.walkSpeed;
    Vec3 step = direction * (std::min(distance, speed * std::max(0.f, dt)) / distance);
    Vec3 before = world.player, next = before;
    Vec3 look = keyboard ? direction : destination - world.player;
    float targetYaw = std::atan2(look.x, look.z);
    float angle = std::atan2(std::sin(targetYaw - world.yaw), std::cos(targetYaw - world.yaw));
    world.yaw += angle * (1 - std::exp(-14.f * std::max(0.f, dt)));
    next.x += step.x;
    if (ClearPath(world, world.player, next))
        world.player = next;
    next = world.player;
    next.z += step.z;
    if (ClearPath(world, world.player, next))
        world.player = next;
    float traveled = Distance(before, world.player);
    world.moving = traveled > .0001f;
    world.running = world.moving && sprinting;
    // Each half cycle alternates the landing foot.
    constexpr float halfCycle = 3.14159265f;
    const float previousPhase = world.movementPhase;
    constexpr float walkCycleDistance = 2.5f;
    constexpr float runCycleDistance = 2.7f;
    const float cycleDistance = world.running ? runCycleDistance : walkCycleDistance;
    world.movementPhase += traveled * (2.f * halfCycle / cycleDistance);
    if (world.moving &&
        std::floor(previousPhase / halfCycle + .5f) != std::floor(world.movementPhase / halfCycle + .5f))
    {
        world.playerFootstepPending = true;
    }
    world.movementPhase = std::fmod(world.movementPhase, 2.f * halfCycle);
}
} // namespace tutorial
