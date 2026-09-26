#include "../SimpleGame/TutorialWorld.h"
#include "../SimpleGame/FirstLevel.h"
#include <cassert>
#include <cmath>

using namespace tutorial;

void TestNeck()
{
    SceneGraph graph;
    Actor& player = graph.Create("player");
    NeckActionComponent action;
    action.ApplyPose(graph, player.Id());
    Vec3 rest = action.HeadPosition(graph);
    assert(std::abs(rest.y - 3.5f) < .001f);
    assert(action.Start(NeckAction::Attack, 0));
    assert(!action.Start(NeckAction::Gather, 1));
    int triggers = 0;
    for (int i = 0; i < 60; ++i)
    {
        bool peak = action.Update(1.f / 60);
        action.ApplyPose(graph, player.Id());
        if (peak)
        {
            ++triggers;
            assert(std::abs(action.Amount() - 1) < .001f);
            Vec3 head = action.HeadPosition(graph);
            assert(std::abs(head.z - 3.6f) < .001f);
            assert(NeckActionComponent::Overlaps(head, {0, 1, 3.6f}));
            assert(!NeckActionComponent::Overlaps(head, {4, 1, 3.6f}));
            auto matrix = graph.WorldMatrix(graph.Find("player/giraffe/head")->Id());
            assert(std::abs(matrix.m[5] - 1) < .001f);
            assert(std::abs(matrix.m[10] - 1) < .001f);
        }
    }
    assert(triggers == 1 && !action.Busy());
    assert(Distance(action.HeadPosition(graph), rest) < .001f);
    action.Start(NeckAction::Gather, 0);
    action.Reset();
    assert(!action.Update(1));
}

void TestClickAndSpeed()
{
    World world;
    world.StartFirstLevel(42);
    Input input;
    input.pointerValid = input.moveClicked = true;
    input.moveTarget = {2, 0, 0};
    float dt = 1.f / 60;
    world.Update(dt, input);
    assert(world.player.x > 0);
    assert(std::abs(world.yaw - 1.5707963f) < .001f);
    float dayDistance = Distance(world.player, {});
    world.player = {};
    world.time = 50000;
    world.giraffe.Cancel();
    input.moveClicked = true;
    world.Update(dt, input);
    assert(std::abs(Distance(world.player, {}) - dayDistance) < .001f);
    for (int i = 0; i < 100; ++i)
        world.Update(dt, input);
    assert(Distance(world.player, {2, 0, 0}) < .08f);
    Vec3 before = world.player;
    input.moveClicked = true;
    input.moveTarget = {4, 0, 0};
    world.Update(dt, input);
    input.Clear();
    before = world.player;
    world.Update(dt, input);
    assert(Distance(before, world.player) < .001f);
    Vec3 center = GiraffeController::GroundPoint(640, 400, 1280, 800, {3, 0, 4}, 23);
    assert(Distance(center, {3, 0, 4}) < .001f);
}

void TestHarvestPeak()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.errandActive = true;
    level.herbSites[0] = {0, 0, 3.6f};
    level.herbSites[1] = {30, 0, 30};
    level.herbSites[2] = {-30, 0, -30};
    Input input;
    input.Key('c', true);
    world.Update(1.f / 60, input);
    assert(!level.herbsCollected[0]);
    for (int i = 0; i < 16; ++i)
        world.Update(1.f / 60, input);
    assert(level.herbsCollected[0]);
    assert(!level.herbsCollected[1] && !level.herbsCollected[2]);
}

int main()
{
    TestNeck();
    TestClickAndSpeed();
    TestHarvestPeak();
}
