#pragma once
#include "SceneTypes.h"
#include "SpriteWalkSheet.h"

namespace tutorial
{
inline Vec3 TailCurve(Vec3 root, Vec3 first, Vec3 second, Vec3 tip, float t)
{
    t = std::max(0.f, std::min(1.f, t));
    const float u = 1 - t;
    return root * (u * u * u) + first * (3 * u * u * t) + second * (3 * u * t * t) + tip * (t * t * t);
}

inline Vec3 TailCapNormal(Vec3 tangent, Vec3 right, Vec3 up, float facingSide)
{
    const float horizontal = tangent.x * right.x + tangent.y * right.y + tangent.z * right.z;
    const float vertical = tangent.x * up.x + tangent.y * up.y + tangent.z * up.z;
    // Reflect the hook with the character instead of rotating it upside down.
    // Preserve the existing left-facing orientation.
    return (up * horizontal - right * vertical) * (facingSide >= 0 ? -1.f : 1.f);
}

inline Vec3 IdleTailRoot(Vec3 bodyPosition,
                         Vec3 bodyRight,
                         Vec3 bodyUp,
                         float facingSide,
                         bool backView = false)
{
    // Idle is narrower than the walking pose; attach visually to its lower back.
    return bodyPosition + bodyUp * (backView ? .27f : .24f) -
           bodyRight * (facingSide * (backView ? .015f : .08f));
}

inline Vec3 RestTailTip(Vec3 root, Vec3 right, Vec3 up, float facingSide)
{
    // Rest length must not depend on speed, movement phase or the current body frame.
    return root - right * facingSide + up;
}

inline Vec3 TailTorchGrip(Vec3 tip, Vec3 tangent, Vec3 capNormal)
{
    // Center of the opening in part 5, with its natural (wide) aspect ratio.
    return tip + tangent * .51f + capNormal * .26f;
}

// Tail atlas is six isolated parts, not an eight-frame walking sheet.
inline bool MeasureTailParts(const std::vector<unsigned char>& rgba,
                             int width,
                             int height,
                             std::array<WalkFrameRegion, 6>& parts)
{
    if (width < 6 || height < 4 || rgba.size() != size_t(width) * height * 4)
        return false;
    for (int index = 0; index < 6; ++index)
    {
        const int left = (index % 3) * width / 3, right = (index % 3 + 1) * width / 3;
        const int top = (index / 3) * height / 2, bottom = (index / 3 + 1) * height / 2;
        WalkFrameRegion box{right, bottom, left, top};
        for (int y = top; y < bottom; ++y)
            for (int x = left; x < right; ++x)
                if (rgba[(size_t(y) * width + x) * 4 + 3] >= 128)
                {
                    box.left = std::min(box.left, x);
                    box.top = std::min(box.top, y);
                    box.right = std::max(box.right, x + 1);
                    box.bottom = std::max(box.bottom, y + 1);
                }
        if (box.right <= box.left || box.bottom <= box.top)
            return false;
        parts[index] = box;
    }
    return true;
}
} // namespace tutorial
