#include "stdafx.h"
#include "NeckActionComponent.h"
#include "Profiler.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
bool NeckActionComponent::Start(NeckAction kind, float yaw, const std::string& targetName, float speed)
{
    if (active)
        return false;
    action = kind;
    ++strikeId;
    target = targetName;
    facing = yaw;
    playbackSpeed = speed;
    elapsed = 0;
    active = true;
    fired = false;
    tailGathering = false;
    usingRightTool = kind == NeckAction::Attack;
    return true;
}

bool NeckActionComponent::StartTailGather(float yaw,
                                          const std::string& targetName,
                                          Vec3 point,
                                          bool rightHandTool)
{
    if (!Start(NeckAction::Gather, yaw, targetName))
        return false;
    gatherPoint = point;
    tailGathering = true;
    usingRightTool = rightHandTool;
    return true;
}

bool NeckActionComponent::TailGathering() const
{
    return active && tailGathering;
}

bool NeckActionComponent::UsesRightTool() const
{
    return active && usingRightTool;
}

bool NeckActionComponent::Update(float dt)
{
    CpuScope scope(CpuMetric::NeckAction);
    if (!active)
        return false;
    // Stop exactly at peak for one update so collision and visible pose agree.
    elapsed += std::max(0.f, dt) * playbackSpeed;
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
    tailGathering = false;
    target.clear();
    usingRightTool = false;
}

bool NeckActionComponent::Busy() const
{
    return active;
}

float NeckActionComponent::Facing() const
{
    return facing;
}

float NeckActionComponent::Elapsed() const
{
    return elapsed;
}

Vec3 NeckActionComponent::GatherPoint() const
{
    return gatherPoint;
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
    if (!graph.Find(player) || graph.WasDestroyed("player/action"))
        return;
    Actor& neck = graph.Ensure("player/action", player);
    Transform pose;
    pose.position = {0, 1.1f, 0};
    neck.SetLocalTransform(pose);
    if (!graph.WasDestroyed("player/tail"))
    {
        Actor& tail = graph.Ensure("player/tail", player);
        Transform root;
        root.position = {0, .9f, -.2f};
        tail.SetLocalTransform(root);
    }
    if (graph.WasDestroyed("player/action/contact"))
        return;
    Actor& head = graph.Ensure("player/action/contact", neck.Id());
    pose = Transform{};
    pose.position = {0, .7f, .6f + 1.74f * Amount()};
    head.SetLocalTransform(pose);
    if (TailGathering())
    {
        Vec3 rest = graph.WorldPosition(head.Id());
        // All targeted gathering modes use the same world-space contact at the peak.
        graph.SetWorldPosition(head.Id(), rest + (gatherPoint - rest) * Amount());
    }
}

const std::string& NeckActionComponent::Target() const
{
    return target;
}

std::uint64_t NeckActionComponent::StrikeId() const
{
    return strikeId;
}

Vec3 NeckActionComponent::PeakOffset()
{
    return {0, 1.8f, 2.34f};
}

Vec3 NeckActionComponent::HeadPosition(const SceneGraph& graph) const
{
    const Actor* head = graph.Find("player/action/contact");
    return head ? graph.WorldPosition(head->Id()) : Vec3{};
}

bool NeckActionComponent::Overlaps(Vec3 head, Vec3 target)
{
    return std::abs(head.x - target.x) <= .85f && std::abs(head.z - target.z) <= .85f &&
           std::abs(head.y - target.y) <= 1.8f;
}
} // namespace tutorial
