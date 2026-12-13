#pragma once
#include "SceneTypes.h"

namespace tutorial
{
struct CameraView
{
    Vec3 right;
    Vec3 up;
    Vec3 forward;
    float yaw;

    static CameraView AtTurn(unsigned turn)
    {
        constexpr float diagonal = .70710678f;
        constexpr float sine[] = {0.f, diagonal, 1.f, diagonal, 0.f, -diagonal, -1.f, -diagonal};
        turn %= 8;
        const float s = sine[turn];
        const float c = sine[(turn + 2) % 8];
        const Vec3 groundForward{-(c + s) * diagonal, 0.f, -(c - s) * diagonal};
        return {{-groundForward.z, 0.f, groundForward.x},
                {groundForward.x * .57735027f, .81649658f, groundForward.z * .57735027f},
                {groundForward.x * .81649658f, -.57735027f, groundForward.z * .81649658f},
                turn * .78539816f};
    }
};
} // namespace tutorial
