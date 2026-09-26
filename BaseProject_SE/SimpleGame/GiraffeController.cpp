#include "stdafx.h"
#include "GiraffeController.h"
#include "TutorialWorld.h"
#include "FirstLevel.h"
#include "Profiler.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
Vec3 GiraffeController::GroundPoint(int x, int y, int width, int height, Vec3 camera, float zoom)
{
    // Inverse of the fixed quarter-view orthographic camera, intersected with Y=0.
    float horizontal = (2.f * x / std::max(1, width) - 1) * zoom * width / std::max(1, height);
    float vertical = (1 - 2.f * y / std::max(1, height)) * zoom;
    float difference = horizontal * 1.41421356f;
    float sum = -vertical * 2.44948974f - 2 * camera.y;
    return {camera.x + (sum + difference) * .5f, 0, camera.z + (sum - difference) * .5f};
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
        destination = input.moveTarget;
        waypoint = world.player;
        routeTimer = 0;
        hasDestination = world.CanWalk(destination);
        Vec3 facing = destination - world.player;
        if (Distance(facing, {}) > .001f)
            world.yaw = std::atan2(facing.x, facing.z);
    }
    float right = float(input.down['d']) - float(input.down['a']);
    float forward = float(input.down['w']) - float(input.down['s']);
    Vec3 direction{(right - forward) * .70710678f, 0, (-right - forward) * .70710678f};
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
            if (world.firstLevel && !ClearPath(world, world.player, destination))
                waypoint = world.firstLevel->NextStep(world.player, destination);
            routeTimer = .25f;
        }
        direction = waypoint - world.player;
    }
    float distance = Distance(direction, {});
    if (distance < .001f)
        return;
    // No fatigue or time-of-day multiplier. Shift is an explicit user speed choice.
    float speed = input.sprintHeld ? world.movement.runSpeed : world.movement.walkSpeed;
    Vec3 step = direction * (std::min(distance, speed * std::max(0.f, dt)) / distance);
    Vec3 before = world.player, next = before;
    world.yaw = std::atan2(direction.x, direction.z);
    next.x += step.x;
    if (ClearPath(world, world.player, next))
        world.player = next;
    next = world.player;
    next.z += step.z;
    if (ClearPath(world, world.player, next))
        world.player = next;
    float traveled = Distance(before, world.player);
    world.moving = traveled > .0001f;
    world.running = world.moving && input.sprintHeld;
    world.movementPhase += traveled * 3.16f;
    if (!world.moving)
        Cancel();
}
} // namespace tutorial
