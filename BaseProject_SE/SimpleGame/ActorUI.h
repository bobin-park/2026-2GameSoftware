#pragma once
#include "SceneGraph.h"

namespace tutorial
{
// Compatibility HUD adapter. Each panel/text command is a screen-space Actor.
class ActorUIPass
{
public:
    explicit ActorUIPass(SceneGraph& graph);
    ~ActorUIPass();
    ActorUIPass(const ActorUIPass&) = delete;
    ActorUIPass& operator=(const ActorUIPass&) = delete;
};

class ActorUIScope
{
public:
    ActorUIScope();
    ~ActorUIScope();
    bool Visible() const;
    static SceneMatrix Matrix();

private:
    bool visible = true;
    SceneMatrix previous;
};
} // namespace tutorial
