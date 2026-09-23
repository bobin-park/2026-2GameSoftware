#include "stdafx.h"
#include "ActorUI.h"
#include "UIRenderQueue.h"
#include "Profiler.h"
#include <vector>

namespace tutorial
{
namespace
{
SceneGraph* uiGraph = nullptr;
SceneGraph* cachedGraph = nullptr;
unsigned int command = 0;
std::vector<ActorId> cachedActors;
SceneMatrix current = SceneMatrix::Identity();
} // namespace

ActorUIPass::ActorUIPass(SceneGraph& graph)
{
    if (cachedGraph != &graph)
    {
        cachedActors.clear();
        cachedGraph = &graph;
    }
    uiGraph = &graph;
    command = 0;
    current = SceneMatrix::Identity();
    ui::Begin();
}

ActorUIPass::~ActorUIPass()
{
    ui::Flush();
    for (size_t i = command; i < cachedActors.size(); ++i)
        uiGraph->Destroy(cachedActors[i], false);
    cachedActors.resize(command);
    Profiler::Set(PerfCounter::Actors, uiGraph->Size());
    uiGraph = nullptr;
}

ActorUIScope::ActorUIScope() : previous(current)
{
    if (!uiGraph)
        return;
    unsigned int index = command++;
    if (index >= cachedActors.size())
        cachedActors.push_back(0);
    Actor* actor = uiGraph->Find(cachedActors[index]);
    if (!actor)
    {
        std::string name = "ui/command/" + std::to_string(index);
        if (uiGraph->WasDestroyed(name))
        {
            visible = false;
            return;
        }
        actor = &uiGraph->Ensure(name, uiGraph->Find("ui")->Id());
        cachedActors[index] = actor->Id();
    }
    visible = uiGraph->IsVisible(actor->Id());
    if (visible)
        current = uiGraph->WorldMatrix(actor->Id());
}

ActorUIScope::~ActorUIScope()
{
    current = previous;
}

bool ActorUIScope::Visible() const
{
    return visible;
}

SceneMatrix ActorUIScope::Matrix()
{
    return current;
}
} // namespace tutorial
