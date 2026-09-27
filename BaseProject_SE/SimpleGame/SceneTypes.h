#pragma once
#include <cmath>

namespace tutorial
{
struct Vec3
{
    float x, y, z;

    Vec3(float x = 0, float y = 0, float z = 0) : x(x), y(y), z(z)
    {
    }

    Vec3 operator+(Vec3 b) const
    {
        return {x + b.x, y + b.y, z + b.z};
    }

    Vec3 operator-(Vec3 b) const
    {
        return {x - b.x, y - b.y, z - b.z};
    }

    Vec3 operator*(float s) const
    {
        return {x * s, y * s, z * s};
    }
};

inline float Distance(Vec3 a, Vec3 b)
{
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z));
}

struct Transform
{
    Vec3 position;
    Vec3 scale{1, 1, 1};
    float yaw = 0;
    float pitch = 0;
};

struct Color
{
    float r, g, b;

    Color(float r = 1, float g = 1, float b = 1) : r(r), g(g), b(b)
    {
    }
};
} // namespace tutorial
