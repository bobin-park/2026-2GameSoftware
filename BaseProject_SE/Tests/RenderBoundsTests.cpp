#include "../SimpleGame/RenderBounds.h"
#include <cassert>
#include <cmath>

using namespace tutorial;

int main()
{
    SceneMatrix clip = SceneMatrix::Identity();
    RenderBounds bounds;
    assert(!bounds.Visible(clip.m, 0));
    bounds.Include({-.5f, -.5f, -.5f});
    bounds.Include({.5f, .5f, .5f});
    assert(bounds.Visible(clip.m, 0));

    Transform transform;
    for (Vec3 offset :
         {Vec3{4, 0, 0}, Vec3{-4, 0, 0}, Vec3{0, 4, 0}, Vec3{0, -4, 0}, Vec3{0, 0, 4}, Vec3{0, 0, -4}})
    {
        transform.position = offset;
        auto outside = bounds.Transformed(SceneMatrix::FromTransform(transform));
        assert(!outside.Visible(clip.m, 0));
        assert(outside.Visible(clip.m, 3));
    }

    transform.position = {.8f, 0, 0};
    transform.scale = {2, 1, 3};
    transform.yaw = .7f;
    assert(bounds.Transformed(SceneMatrix::FromTransform(transform)).Visible(clip.m, 0));

    Transform authored;
    authored.position = {3, 0, 4};
    authored.yaw = .7f;
    SceneMatrix source = SceneMatrix::FromTransform(authored), inverse;
    assert(source.Inverse(inverse));
    Transform parent;
    parent.position = {10, 2, -3};
    parent.scale = {2, 3, 4};
    SceneMatrix world = SceneMatrix::FromTransform(parent) * source;
    SceneMatrix instance = world * inverse * source;
    Vec3 expected = world.Point({.2f, .8f, .3f});
    Vec3 actual = instance.Point({.2f, .8f, .3f});
    assert(std::abs(expected.x - actual.x) < .001f);
    assert(std::abs(expected.y - actual.y) < .001f);
    assert(std::abs(expected.z - actual.z) < .001f);
}
