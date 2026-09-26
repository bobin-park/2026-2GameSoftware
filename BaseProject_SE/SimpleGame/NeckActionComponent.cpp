#include "stdafx.h"
#include "NeckActionComponent.h"
#include "Profiler.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
bool NeckActionComponent::Start(NeckAction kind, float yaw)
{
    if (active)
        return false;
    action = kind;
    facing = yaw;
    elapsed = 0;
    active = true;
    fired = false;
    return true;
}

bool NeckActionComponent::Update(float dt)
{
    CpuScope scope(CpuMetric::NeckAction);
    if (!active)
        return false;
    // Stop exactly at peak for one update so collision and visible pose agree.
    elapsed += std::max(0.f, dt);
    if (!fired && elapsed >= .25f)
    {
        elapsed = .25f;
        fired = true;
        Profiler::Add(PerfCounter::NeckTriggers);
        return true;
    }
    if (elapsed >= .6f)
        Reset();
    return false;
}

void NeckActionComponent::Reset()
{
    elapsed = 0;
    active = fired = false;
}

bool NeckActionComponent::Busy() const
{
    return active;
}

float NeckActionComponent::Facing() const
{
    return facing;
}

NeckAction NeckActionComponent::Action() const
{
    return action;
}

float NeckActionComponent::Amount() const
{
    if (!active)
        return 0;
    float t = elapsed <= .25f ? elapsed / .25f : 1 - (elapsed - .25f) / .35f;
    t = std::max(0.f, std::min(1.f, t));
    return t * t * (3 - 2 * t);
}

void NeckActionComponent::ApplyPose(SceneGraph& graph, ActorId player) const
{
    if (!graph.Find(player) || graph.WasDestroyed("player/giraffe/neck"))
        return;
    Actor& neck = graph.Ensure("player/giraffe/neck", player);
    float amount = Amount();
    Transform pose;
    pose.position = {0, 1.1f, 0};
    pose.scale = {1, 1 - .77f * amount, 1 + 8 * amount};
    neck.SetLocalTransform(pose);
    if (graph.WasDestroyed("player/giraffe/head"))
        return;
    Actor& head = graph.Ensure("player/giraffe/head", neck.Id());
    pose.position = {0, 2.4f, .4f};
    pose.scale = {1, 1 / pose.scale.y, 1 / pose.scale.z};
    head.SetLocalTransform(pose);
}

Vec3 NeckActionComponent::HeadPosition(const SceneGraph& graph) const
{
    const Actor* head = graph.Find("player/giraffe/head");
    return head ? graph.WorldPosition(head->Id()) : Vec3{};
}

bool NeckActionComponent::Overlaps(Vec3 head, Vec3 target)
{
    return std::abs(head.x - target.x) <= .85f && std::abs(head.z - target.z) <= .85f &&
           std::abs(head.y - target.y) <= 1.8f;
}
} // namespace tutorial
