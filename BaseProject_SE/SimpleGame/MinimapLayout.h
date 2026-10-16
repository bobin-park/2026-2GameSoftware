#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace tutorial
{
namespace minimap
{
constexpr float FrameX = 1010, FrameY = 8, FrameWidth = 266, FrameHeight = 274;
// Actual 1254x1254 PNG: opening x=180..1075, y=218..1087.
// Overlap two pixels beneath the opaque inner lip so filtering cannot expose the world.
constexpr float FrameSourceSize = 1254;
constexpr float X = FrameX + FrameWidth * 178 / FrameSourceSize;
constexpr float Y = FrameY + FrameHeight * 216 / FrameSourceSize;
constexpr float Width = FrameWidth * 900 / FrameSourceSize;
constexpr float Height = FrameHeight * 874 / FrameSourceSize;
constexpr float Scale = 2;

enum class Icon
{
    Player,
    Resident,
    Enemy,
    Human,
    Wood,
    Stone,
    Fruit,
    Goal
};

struct Rect
{
    float x, y, width, height;
    float u0, v0, u1, v1;
};

inline Rect SourceIconRect(Icon icon)
{
    // Bounds on a normalized 1280 reference canvas for markers-small-v4.png.
    const Rect regions[] = {{18, 338, 320, 273, 0, 0, 0, 0},
                            {337, 337, 274, 272, 0, 0, 0, 0},
                            {663, 344, 239, 268, 0, 0, 0, 0},
                            {970, 344, 233, 269, 0, 0, 0, 0},
                            {40, 679, 291, 312, 0, 0, 0, 0},
                            {350, 738, 289, 247, 0, 0, 0, 0},
                            {659, 714, 273, 256, 0, 0, 0, 0},
                            {979, 712, 240, 247, 0, 0, 0, 0}};
    Rect result = regions[static_cast<int>(icon)];
    result.u0 = result.x / 1280;
    result.v0 = result.y / 1280;
    result.u1 = (result.x + result.width) / 1280;
    result.v1 = (result.y + result.height) / 1280;
    return result;
}

constexpr int TileSize = 64, IconSize = 32, Padding = (TileSize - IconSize) / 2;
constexpr int AtlasWidth = TileSize * 4, AtlasHeight = TileSize * 2;

inline Rect IconRect(Icon icon)
{
    Rect result = SourceIconRect(icon);
    const int index = static_cast<int>(icon);
    result.u0 = float((index % 4) * TileSize + Padding) / AtlasWidth;
    result.v0 = float((index / 4) * TileSize + Padding) / AtlasHeight;
    result.u1 = result.u0 + float(IconSize) / AtlasWidth;
    result.v1 = result.v0 + float(IconSize) / AtlasHeight;
    return result;
}

// Initialization-only area resampling. Alpha-weighted RGB avoids colored/black fringes
// from transparent source pixels. Separate padded tiles prevent mip-level atlas bleeding.
inline std::vector<unsigned char> BuildSmallAtlas(const std::vector<unsigned char>& source,
                                                  unsigned width,
                                                  unsigned height)
{
    std::vector<unsigned char> atlas(AtlasWidth * AtlasHeight * 4, 0);
    if (!width || !height || source.size() != size_t(width) * height * 4)
        return atlas;

    for (int icon = 0; icon < 8; ++icon)
    {
        const Rect rect = SourceIconRect(static_cast<Icon>(icon));
        const double stepX = (rect.u1 - rect.u0) * width / IconSize;
        const double stepY = (rect.v1 - rect.v0) * height / IconSize;
        for (int y = 0; y < IconSize; ++y)
        {
            for (int x = 0; x < IconSize; ++x)
            {
                const double x0 = rect.u0 * width + x * stepX, x1 = x0 + stepX;
                const double y0 = rect.v0 * height + y * stepY, y1 = y0 + stepY;
                double alpha = 0, color[3]{};
                for (int sy = int(std::floor(y0)); sy < int(std::ceil(y1)); ++sy)
                {
                    for (int sx = int(std::floor(x0)); sx < int(std::ceil(x1)); ++sx)
                    {
                        if (sx < 0 || sy < 0 || sx >= int(width) || sy >= int(height))
                            continue;
                        const double weight = (std::min(x1, double(sx + 1)) - std::max(x0, double(sx))) *
                                              (std::min(y1, double(sy + 1)) - std::max(y0, double(sy)));
                        const size_t index = (size_t(sy) * width + sx) * 4;
                        const double coverage = source[index + 3] * weight;
                        alpha += coverage;
                        for (int channel = 0; channel < 3; ++channel)
                            color[channel] += source[index + channel] * coverage;
                    }
                }
                const size_t destination = (size_t((icon / 4) * TileSize + Padding + y) * AtlasWidth +
                                            (icon % 4) * TileSize + Padding + x) *
                                           4;
                if (alpha > 0)
                {
                    for (int channel = 0; channel < 3; ++channel)
                        atlas[destination + channel] =
                            static_cast<unsigned char>(color[channel] / alpha + .5);
                    atlas[destination + 3] =
                        static_cast<unsigned char>(std::min(255., alpha / (stepX * stepY) + .5));
                }
            }
        }
    }
    return atlas;
}

// Clip geometry and UV together so boundary icons are cropped rather than squashed.
inline bool Clip(Rect& rect)
{
    if (rect.width <= 0 || rect.height <= 0)
        return false;

    const float x0 = std::max(X, rect.x), y0 = std::max(Y, rect.y);
    const float x1 = std::min(X + Width, rect.x + rect.width);
    const float y1 = std::min(Y + Height, rect.y + rect.height);
    if (x1 <= x0 || y1 <= y0)
        return false;

    const float du = rect.u1 - rect.u0, dv = rect.v1 - rect.v0;
    const float u = rect.u0, v = rect.v0;
    rect.u0 = u + du * (x0 - rect.x) / rect.width;
    rect.u1 = u + du * (x1 - rect.x) / rect.width;
    rect.v0 = v + dv * (y0 - rect.y) / rect.height;
    rect.v1 = v + dv * (y1 - rect.y) / rect.height;
    rect.x = x0;
    rect.y = y0;
    rect.width = x1 - x0;
    rect.height = y1 - y0;
    return true;
}
} // namespace minimap
} // namespace tutorial
