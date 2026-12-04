#include "../SimpleGame/TutorialWorld.h"
#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/CameraView.h"
#include <cassert>
#include <cmath>

using namespace tutorial;

void TestRotatedCameraProjection()
{
    const auto dot = [](Vec3 a, Vec3 b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    };
    const Vec3 target{4.f, 2.f, -9.f};
    constexpr float zoom = 20.f;
    constexpr float aspect = 1280.f / 800.f;
    for (unsigned turn = 0; turn < 8; ++turn)
    {
        const auto view = CameraView::AtTurn(turn);
        const auto next = CameraView::AtTurn(turn + 1);
        assert(std::abs(dot(view.right, next.right) - .70710678f) < .0001f);
        const Vec3 ground = GiraffeController::GroundPoint(910, 230, 1280, 800, target, zoom, turn);
        const Vec3 delta = ground - target;
        assert(std::abs(dot(view.right, delta) / (zoom * aspect) - (2.f * 910.f / 1280.f - 1.f)) < .0001f);
        assert(std::abs(dot(view.up, delta) / zoom - (1.f - 2.f * 230.f / 800.f)) < .0001f);
        assert(ground.y == 0.f);
    }
}

void TestNeck()
{
    SceneGraph graph;
    Actor& player = graph.Create("player");
    NeckActionComponent action;
    action.ApplyPose(graph, player.Id());
    Vec3 rest = action.HeadPosition(graph);
    assert(std::abs(rest.y - 1.8f) < .001f);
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
            assert(std::abs(head.z - NeckActionComponent::PeakOffset().z) < .001f);
            assert(head.z > rest.z && std::abs(head.y - rest.y) < .001f);
            assert(NeckActionComponent::Overlaps(head, {0, 1, head.z}));
            assert(!NeckActionComponent::Overlaps(head, {4, 1, head.z}));
            auto matrix = graph.WorldMatrix(graph.Find("player/action/contact")->Id());
            for (int col = 0; col < 3; ++col)
            {
                int at = col * 4;
                float length = matrix.m[at] * matrix.m[at] + matrix.m[at + 1] * matrix.m[at + 1] +
                               matrix.m[at + 2] * matrix.m[at + 2];
                assert(std::abs(length - 1) < .001f);
            }
            assert(!action.Start(NeckAction::Attack, 1));
        }
    }
    assert(triggers == 1 && !action.Busy());
    assert(Distance(action.HeadPosition(graph), rest) < .001f);
    action.Start(NeckAction::Gather, 0);
    action.Reset();
    assert(!action.Update(1));
    for (float yaw : {0.f, 1.5707963f, 3.1415927f, -1.5707963f})
    {
        graph.SetWorldYaw(player.Id(), yaw);
        action.Start(NeckAction::Attack, yaw);
        assert(action.Update(.25f));
        action.ApplyPose(graph, player.Id());
        Vec3 head = action.HeadPosition(graph);
        assert(head.x * std::sin(yaw) + head.z * std::cos(yaw) > 2.f);
        action.Reset();
    }
}

void TestClickAndSpeed()
{
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    Input input;
    input.pointerValid = input.moveClicked = true;
    input.cursorWorld = input.moveTarget = {2, 0, 0};
    float dt = 1.f / 60;
    world.Update(dt, input);
    assert(world.player.x > 0);
    assert(world.yaw > 0 && world.yaw < 1.5707963f);
    float dayDistance = Distance(world.player, {});
    world.player = {};
    world.time = 50000;
    world.giraffe.Cancel();
    input.moveClicked = true;
    world.Update(dt, input);
    assert(std::abs(Distance(world.player, {}) - dayDistance) < .001f);
    // Motion during travel does not replace the captured click destination.
    input.cursorWorld = {0, 0, 4};
    for (int i = 0; i < 100; ++i)
        world.Update(dt, input);
    assert(Distance(world.player, {2, 0, 0}) < .08f);
    // Motion after arrival must not restart movement either.
    input.cursorWorld = {2, 0, 2};
    Vec3 tracked = world.player;
    world.Update(dt, input);
    assert(Distance(world.player, tracked) < .001f);
    Vec3 before = world.player;
    input.moveClicked = true;
    input.moveTarget = {4, 0, 0};
    input.cursorWorld = {0, 0, 4};
    world.Update(dt, input);
    assert(world.player.x > before.x);
    assert(std::abs(world.player.z - before.z) < .001f);
    input.Clear();
    before = world.player;
    world.Update(dt, input);
    assert(Distance(before, world.player) < .001f);
    Vec3 center = GiraffeController::GroundPoint(640, 400, 1280, 800, {3, 0, 4}, 23);
    assert(Distance(center, {3, 0, 4}) < .001f);
}

void TestTailGather()
{
    SceneGraph graph;
    Actor& player = graph.Create("player");
    NeckActionComponent action;
    const Vec3 target{2, 3, 1};
    assert(action.StartTailGather(.5f, "fruit", target));
    assert(!action.StartTailGather(.5f, "other", target));
    assert(action.TailGathering());
    assert(action.Update(.25f));
    action.ApplyPose(graph, player.Id());
    Vec3 contact = action.HeadPosition(graph);
    assert(Distance(contact, target) < .001f && std::abs(contact.y - target.y) < .001f);
    assert(graph.Find("player/tail"));
    assert(!action.Update(.1f));
    action.Reset();
    assert(!action.TailGathering());
}

void TestHarvestPeak()
{
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    auto& level = *world.firstLevel;
    level.errandActive = true;
    level.herbSites[0] = {0, 0, NeckActionComponent::PeakOffset().z};
    level.herbSites[1] = {30, 0, 30};
    level.herbSites[2] = {-30, 0, -30};
    Input input;
    input.pointerValid = input.moveClicked = true;
    input.cursorWorld = input.moveTarget = level.herbSites[0];
    world.Update(1.f / 60, input);
    assert(!level.herbsCollected[0]);
    for (int i = 0; i < 16; ++i)
        world.Update(1.f / 60, input);
    assert(level.herbsCollected[0]);
    assert(!level.herbsCollected[1] && !level.herbsCollected[2]);
}

void TestRejectedAttacks()
{
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    Input input;
    input.Key('j', true);
    world.Update(1.f / 60, input);
    assert(!world.neckAction.Busy());
    input.Key('c', true);
    input.Key(' ', true);
    world.Update(1.f / 60, input);
    assert(!world.neckAction.Busy());

    world.firstLevel->errandActive = true;
    world.firstLevel->herbSites[0] = {0, 0, 12};
    input.pointerValid = input.moveClicked = true;
    input.moveTarget = input.cursorWorld = {0, 0, 12};
    world.Update(1.f / 60, input);
    assert(!world.neckAction.Busy());
    assert(!world.firstLevel->herbsCollected[0]);
}

int main()
{
    TestRotatedCameraProjection();
    TestNeck();
    TestTailGather();
    TestClickAndSpeed();
    TestHarvestPeak();
    TestRejectedAttacks();
}
