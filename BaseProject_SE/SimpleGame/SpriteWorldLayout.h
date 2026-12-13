#pragma once
#include "SceneGraph.h"
#include <algorithm>
#include <string>

namespace tutorial
{
// Direction vectors retain rotation AND scale. SceneMatrix::Normal is for
// unit shading normals and must never be used for sprite dimensions.
inline Vec3 SpriteAxis(const SceneMatrix& matrix, Vec3 axis)
{
    return {matrix.m[0] * axis.x + matrix.m[4] * axis.y + matrix.m[8] * axis.z,
            matrix.m[1] * axis.x + matrix.m[5] * axis.y + matrix.m[9] * axis.z,
            matrix.m[2] * axis.x + matrix.m[6] * axis.y + matrix.m[10] * axis.z};
}

// All visual parts of one actor share this key, independent of elevation.
inline float SpriteFootDepth(Vec3 feet, Vec3 towardCamera = {1.f, 0.f, 1.f})
{
    return feet.x * towardCamera.x + feet.z * towardCamera.z;
}

inline bool SpriteWalkDistance(float distance)
{
    return distance > .0001f && distance < 2.f;
}

inline bool SpriteShadowWithinRange(Vec3 position, Vec3 player, float viewZoom)
{
    const float dx = position.x - player.x;
    const float dz = position.z - player.z;
    const float maximumDistance = std::max(12.f, viewZoom * 1.25f);
    return dx * dx + dz * dz <= maximumDistance * maximumDistance;
}

inline bool SmallHarvestSprite(const std::string& name, float size)
{
    const bool resource = name.find("resource/") == 0 || name.find("/resource/") != std::string::npos;
    return size <= 2.5f && (resource || name.find("herb/") == 0);
}

inline bool ShouldCastSpriteShadow(const std::string& name,
                                   float size,
                                   Vec3 position,
                                   Vec3 player,
                                   float viewZoom,
                                   bool solarShadows)
{
    return solarShadows && !SmallHarvestSprite(name, size) &&
           SpriteShadowWithinRange(position, player, viewZoom);
}

} // namespace tutorial
