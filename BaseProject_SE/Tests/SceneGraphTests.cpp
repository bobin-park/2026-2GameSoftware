#include "../SimpleGame/SceneGraph.h"
#include "../SimpleGame/TutorialWorld.h"
#include "../SimpleGame/FirstLevel.h"
#include <cassert>
#include <cmath>

using namespace tutorial;

bool Near(Vec3 a, Vec3 b)
{
    return std::abs(a.x - b.x) < .001f && std::abs(a.y - b.y) < .001f && std::abs(a.z - b.z) < .001f;
}

void TestHierarchy()
{
    SceneGraph graph;
    Actor& root = graph.Create("root");
    Actor& child = graph.Create("child", root.Id());
    Transform transform;
    transform.position = {10, 2, 0};
    transform.yaw = 1.5707963268f;
    transform.scale = {2, 3, 4};
    root.SetLocalTransform(transform);
    transform = {};
    transform.position = {1, 1, 0};
    child.SetLocalTransform(transform);
    assert(Near(graph.WorldPosition(child.Id()), {10, 5, -2}));
    assert(!graph.Reparent(root.Id(), child.Id()));
    assert(!graph.Reparent(child.Id(), child.Id()));
    assert(!graph.Reparent(child.Id(), 9999));
    assert(graph.SetWorldPosition(child.Id(), {12, 8, -4}));
    assert(Near(graph.WorldPosition(child.Id()), {12, 8, -4}));
    root.SetVisible(false);
    assert(!graph.IsVisible(child.Id()) && graph.IsActive(child.Id()));
    root.SetActive(false);
    assert(!graph.IsActive(child.Id()));
    ActorId oldChild = child.Id();
    graph.Destroy(root.Id());
    assert(!graph.Find(oldChild) && graph.Size() == 0);
    graph.Clear();
    assert(graph.Create("new").Id() > oldChild);
}

void TestInverseAndCollision()
{
    SceneGraph graph;
    Actor& root = graph.Create("root");
    Actor& box = graph.Create("box", root.Id());
    Transform t;
    t.scale = {2, 1, 3};
    t.yaw = .7f;
    root.SetLocalTransform(t);
    t.scale = {1, 2, 1};
    t.yaw = -.4f;
    t.position = {4, 0, 1};
    box.SetLocalTransform(t);
    SceneMatrix matrix = graph.WorldMatrix(box.Id()), inverse;
    assert(matrix.Inverse(inverse));
    assert(Near(inverse.Point(matrix.Point({2, 3, 4})), {2, 3, 4}));
    graph.SetCollider(box.Id(), {1, 1, false});
    assert(graph.Blocks(graph.WorldPosition(box.Id())));
    assert(!graph.Blocks({100, 0, 100}));
    box.SetVisible(false);
    assert(graph.Blocks(graph.WorldPosition(box.Id())));
    root.SetActive(false);
    assert(!graph.Blocks(graph.WorldPosition(box.Id())));
    t.scale = {0, 1, 1};
    root.SetLocalTransform(t);
    assert(!graph.SetWorldPosition(box.Id(), {}));
}

void TestWorldBinding()
{
    World world;
    world.StartFirstLevel(42);
    world.SynchronizeScene(false);
    ActorId oldPlayer = world.scene.Find("player")->Id();
    assert(world.scene.SetWorldPosition(oldPlayer, {0, 0, 2}));
    Input input;
    world.Update(0, input);
    assert(Near(world.player, {0, 0, 2}));
    Actor* house = world.scene.Find("house/0");
    Vec3 oldPosition = world.scene.WorldPosition(house->Id());
    assert(!world.CanWalk(oldPosition));
    world.scene.SetWorldPosition(house->Id(), {4, 0, -16});
    assert(world.CanWalk(oldPosition));
    assert(!world.CanWalk({4, 0, -16}));
    world.scene.Destroy(house->Id());
    world.SynchronizeScene(false);
    assert(!world.scene.Find("house/0") && world.CanWalk({4, 0, -16}));
    world.StartFirstLevel(43);
    world.SynchronizeScene(false);
    assert(!world.scene.Find(oldPlayer));
    assert(world.scene.Find("house/0"));
}

void TestScreenSpaceAndHeading()
{
    SceneGraph graph;
    Actor& ui = graph.Create("ui", 0, SceneSpace::Screen);
    Actor& label = graph.Create("label", ui.Id());
    Actor& player = graph.Create("player");
    Transform transform;
    transform.yaw = 1.5707963268f;
    ui.SetLocalTransform(transform);
    transform = {};
    transform.position = {1, 0, 0};
    label.SetLocalTransform(transform);
    assert(Near(graph.WorldPosition(label.Id()), {0, 1, 0}));
    assert(!graph.Reparent(player.Id(), ui.Id()));
    assert(graph.SetWorldYaw(player.Id(), .7f));
    assert(std::abs(graph.WorldYaw(player.Id()) - .7f) < .001f);
}

void TestTransformInvalidation()
{
    SceneGraph graph;
    Actor& root = graph.Create("root");
    Actor& parent = graph.Create("parent", root.Id());
    Actor& child = graph.Create("child", parent.Id());
    Actor& unrelated = graph.Create("unrelated", root.Id());
    graph.SetWorldPosition(child.Id(), {1, 0, 0});
    graph.SetWorldPosition(unrelated.Id(), {9, 0, 0});
    assert(Near(graph.WorldPosition(child.Id()), {1, 0, 0}));

    Transform move;
    move.position = {2, 0, 0};
    parent.SetLocalTransform(move);
    assert(Near(graph.WorldPosition(child.Id()), {3, 0, 0}));
    assert(Near(graph.WorldPosition(unrelated.Id()), {9, 0, 0}));
    assert(graph.Reparent(child.Id(), unrelated.Id()));
    assert(Near(graph.WorldPosition(child.Id()), {10, 0, 0}));

    move.position = {4, 0, 0};
    root.SetLocalTransform(move);
    assert(Near(graph.WorldPosition(child.Id()), {14, 0, 0}));
    assert(Near(graph.WorldPosition(parent.Id()), {6, 0, 0}));
}

void TestCollisionCacheInvalidation()
{
    SceneGraph graph;
    Actor& root = graph.Create("root");
    Actor& box = graph.Create("box", root.Id());
    graph.SetCollider(box.Id(), {1, 1, false});
    assert(graph.Blocks({}));
    assert(graph.Blocks({}));

    Transform transform;
    transform.position = {10, 0, 0};
    root.SetLocalTransform(transform);
    assert(!graph.Blocks({}));
    assert(graph.Blocks({10, 0, 0}));
    root.SetActive(false);
    assert(!graph.Blocks({10, 0, 0}));
    root.SetActive(true);
    assert(graph.Blocks({10, 0, 0}));

    graph.SetCollider(box.Id(), {3, 1, true});
    assert(graph.Blocks({12, 0, 0}, 0));
    assert(!graph.Blocks({12.9f, 0, .9f}, 0));
    Actor& newRoot = graph.Create("new root");
    assert(graph.Reparent(box.Id(), newRoot.Id()));
    assert(graph.Blocks({}));
    assert(!graph.Blocks({10, 0, 0}));
    newRoot.SetActive(false);
    assert(!graph.Blocks({}));
    newRoot.SetActive(true);
    assert(graph.Blocks({}));
    assert(graph.Reparent(box.Id(), 0));
    newRoot.SetActive(false);
    assert(graph.Blocks({}));

    transform = {};
    transform.scale = {0, 1, 1};
    box.SetLocalTransform(transform);
    assert(!graph.Blocks({}));
    box.SetLocalTransform(Transform{});
    assert(graph.Blocks({}));
    graph.Destroy(box.Id());
    assert(!graph.Blocks({}));
    graph.Clear();
    assert(!graph.Blocks({}));
}

int main()
{
    TestCollisionCacheInvalidation();
    TestTransformInvalidation();
    TestHierarchy();
    TestInverseAndCollision();
    TestWorldBinding();
    TestScreenSpaceAndHeading();
}
