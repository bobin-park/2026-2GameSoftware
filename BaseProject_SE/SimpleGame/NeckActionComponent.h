#pragma once
#include "SceneGraph.h"

namespace tutorial
{
enum class NeckAction
{
    Gather,
    Attack
};

class NeckActionComponent
{
public:
    bool Start(NeckAction action, float yaw);
    bool Update(float dt);
    void Reset();
    bool Busy() const;
    float Amount() const;
    float Facing() const;
    NeckAction Action() const;
    void ApplyPose(SceneGraph& graph, ActorId player) const;
    Vec3 HeadPosition(const SceneGraph& graph) const;
    static bool Overlaps(Vec3 head, Vec3 target);

private:
    float elapsed = 0;
    float facing = 0;
    bool active = false, fired = false;
    NeckAction action = NeckAction::Gather;
};
} // namespace tutorial
