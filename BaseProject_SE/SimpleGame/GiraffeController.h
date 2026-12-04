#pragma once
#include "SceneTypes.h"

namespace tutorial
{
class World;
struct Input;

// Legacy API name: shared point-and-click/WASD movement for the current monkey player.
class GiraffeController
{
public:
    static constexpr bool NoSleep = true;
    void Update(World& world, const Input& input, float dt);
    void Cancel();
    static Vec3 GroundPoint(int x, int y, int width, int height, Vec3 camera, float zoom, unsigned turn = 0);
    static bool ClearPath(const World& world, Vec3 from, Vec3 to);

private:
    Vec3 destination, waypoint;
    float routeTimer = 0;
    bool hasDestination = false;
    bool directRoute = true;
};
} // namespace tutorial
