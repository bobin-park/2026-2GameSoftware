#pragma once
#include <cstdint>

namespace tutorial
{
// UV rectangles are normalized; image dimensions need not be divisible by four.
constexpr bool SupportsSpriteAtlasDimensions(std::uint32_t width, std::uint32_t height)
{
    return width >= 4 && height >= 4 && width <= 4096 && height <= 4096;
}

struct SpriteAtlasRect
{
    float left, top, right, bottom;
};

// Measured transparent gutters in world-atlas-eyes-v5.png (1254 x 1254).
// Generated artwork is NOT a uniform 4x4 grid. In particular the cottage
// extends beyond the first quarter, and the animal rows are taller.
constexpr SpriteAtlasRect SpriteAtlasRegion(int cell)
{
    return {cell / 4 == 3 && cell % 4 == 1 ? 365.f : cell % 4 * 313.5f,
            cell / 4 == 0   ? 0.f
            : cell / 4 == 1 ? 350.f
            : cell / 4 == 2 ? 695.f
                            : 982.f,
            cell / 4 == 3 && cell % 4 == 0 ? 365.f : (cell % 4 + 1) * 313.5f,
            cell / 4 == 0   ? 350.f
            : cell / 4 == 1 ? 695.f
            : cell / 4 == 2 ? 982.f
                            : 1254.f};
}
} // namespace tutorial
