#pragma once
#include "SceneGraph.h"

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

// Fixed camera is on +X/+Z. All visual parts of one actor share this key,
// independent of animation, crop, elevation, or clothing offsets.
inline float SpriteFootDepth(Vec3 feet)
{
    return feet.x + feet.z;
}

inline bool SpriteWalkDistance(float distance)
{
    return distance > .0001f && distance < 2.f;
}

} // namespace tutorial
