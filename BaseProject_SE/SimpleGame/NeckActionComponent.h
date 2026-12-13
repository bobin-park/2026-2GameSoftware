#pragma once
#include "SceneGraph.h"

namespace tutorial
{
enum class NeckAction
{
    Gather,
    Attack
};

// Legacy API name retained for callers/profiling: monkey tail gather / hand-tool attack.
class NeckActionComponent
{
public:
    bool Start(NeckAction action, float yaw, const std::string& target = "", float speed = 1.f);
    bool StartTailGather(float yaw, const std::string& target, Vec3 point, bool rightHandTool = false);
    bool UsesRightTool() const;
    bool TailGathering() const;
    const std::string& Target() const;
    std::uint64_t StrikeId() const;
    static Vec3 PeakOffset();
    bool Update(float dt);
    void Reset();
    bool Busy() const;
    float Amount() const;
    float Elapsed() const;
    Vec3 GatherPoint() const;
    float Facing() const;
    NeckAction Action() const;
    void ApplyPose(SceneGraph& graph, ActorId player) const;
    Vec3 HeadPosition(const SceneGraph& graph) const;
    static bool Overlaps(Vec3 head, Vec3 target);

private:
    float elapsed = 0;
    float facing = 0;
    float playbackSpeed = 1.f;
    bool active = false, fired = false;
    bool tailGathering = false;
    bool usingRightTool = false;
    Vec3 gatherPoint;
    NeckAction action = NeckAction::Gather;
    std::string target;
    std::uint64_t strikeId = 0;
};
} // namespace tutorial
