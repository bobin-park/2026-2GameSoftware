#pragma once
#include "SceneTypes.h"
#include <cstdint>
#include <string>

namespace tutorial
{
namespace LegacyDenLayout
{
// Preserve old resource layouts and the save record identifier.
inline Vec3 Home(std::uint32_t seed)
{
    switch (seed % 4)
    {
    case 0:
        return {94, 0, 30};
    case 1:
        return {-98, 0, 30};
    case 2:
        return {30, 0, 94};
    default:
        return {30, 0, -98};
    }
}

inline bool Reserved(std::uint32_t seed, Vec3 point)
{
    return Distance(point, Home(seed)) <= 15;
}

inline std::string Id(std::uint32_t seed)
{
    return "boss/" + std::to_string(seed) + "/hibernating_grizzly";
}

}
}
