#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tutorial
{
struct WalkFrameRegion
{
    int left = 0, top = 0, right = 0, bottom = 0;
};

// One-time alpha analysis, not a per-frame image operation. Locate transparent
// gutters near the requested grid, then trim each frame independently.
inline bool MeasureWalkSheet(const std::vector<unsigned char>& rgba,
                             int width,
                             int height,
                             std::array<WalkFrameRegion, 8>& frames)
{
    if (width < 8 || height < 4 || rgba.size() != size_t(width) * height * 4)
        return false;
    std::vector<int> rows(height), columns(width);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            if (rgba[(size_t(y) * width + x) * 4 + 3] > 16)
            {
                ++rows[y];
                ++columns[x];
            }
    auto gap = [](const std::vector<int>& counts, int center, int radius)
    {
        int best = center;
        for (int i = std::max(1, center - radius); i < std::min(int(counts.size()) - 1, center + radius); ++i)
            if (counts[i] < counts[best] ||
                (counts[i] == counts[best] && std::abs(i - center) < std::abs(best - center)))
                best = i;
        return best;
    };
    int ys[] = {0, gap(rows, height / 2, height / 8), height};
    int xs[] = {0,
                gap(columns, width / 4, width / 16),
                gap(columns, width / 2, width / 16),
                gap(columns, width * 3 / 4, width / 16),
                width};
    for (int row = 0; row < 2; ++row)
        for (int col = 0; col < 4; ++col)
        {
            WalkFrameRegion box{xs[col + 1], ys[row + 1], xs[col], ys[row]};
            for (int y = ys[row]; y < ys[row + 1]; ++y)
                for (int x = xs[col]; x < xs[col + 1]; ++x)
                    if (rgba[(size_t(y) * width + x) * 4 + 3] > 16)
                    {
                        box.left = std::min(box.left, x);
                        box.top = std::min(box.top, y);
                        box.right = std::max(box.right, x + 1);
                        box.bottom = std::max(box.bottom, y + 1);
                    }
            if (box.right <= box.left || box.bottom <= box.top)
                return false;
            frames[row * 4 + col] = box;
        }
    return true;
}

inline int WalkSheetFrame(float phase, float yaw)
{
    const int step = int(std::floor(phase * (4.f / 6.2831853f))) % 4;
    const float x = std::sin(yaw), z = std::cos(yaw);
    return step + (x + z < 0 ? 4 : 0) + (x - z < 0 ? 8 : 0);
}

inline int IdleSheetFrame(float seconds, float yaw)
{
    // Four breathing poses over 0.7 seconds, independent of distance-driven walking.
    return WalkSheetFrame(seconds * (6.2831853f / .7f), yaw);
}

inline void AlignIdleSheet(std::array<WalkFrameRegion, 8>& frames, int width, int height)
{
    // Front/back rows have different authored baselines. Align each row independently,
    // then shift each frame's crop to its own sole, preserving a fixed card size per row.
    for (int row = 0; row < 2; ++row)
    {
        WalkFrameRegion common{width, height, 0, 0};
        for (int column = 0; column < 4; ++column)
        {
            const auto& box = frames[row * 4 + column];
            const int ox = column * width / 4, oy = row * height / 2;
            common.left = std::min(common.left, box.left - ox);
            common.right = std::max(common.right, box.right - ox);
            common.top = std::min(common.top, box.top - oy);
            common.bottom = std::max(common.bottom, box.bottom - oy);
        }
        for (int column = 0; column < 4; ++column)
        {
            auto& box = frames[row * 4 + column];
            const int ox = column * width / 4, oy = row * height / 2;
            const int shift = box.bottom - oy - common.bottom;
            box = {common.left + ox, common.top + oy + shift, common.right + ox, common.bottom + oy + shift};
        }
    }
}

// Texture-array layers are authored in this order; do not derive them from
// unrelated future world-atlas entries by unchecked arithmetic.
constexpr int WalkClipForCell(int cell)
{
    return cell == 16               ? 8
           : cell >= 0 && cell <= 3 ? 1
           : cell == 4              ? 2
           : cell == 5              ? 3
           : cell == 6              ? 4
           : cell == 7              ? 5
           : cell == 8              ? 6
           : cell == 9              ? 7
                                    : 0;
}

inline float AdvanceWalkSheet(float phase, float distance, float strideLength)
{
    if (distance <= .0001f || distance >= 2.f)
        return phase;
    return std::fmod(phase + distance * 6.2831853f / std::max(1.f, strideLength), 6.2831853f);
}

// Slow wandering residents still need a readable foot cycle. Never animate idle actors.
inline float AdvanceNpcWalk(float phase, float distance, float seconds, float strideLength, bool moving)
{
    if (!moving || distance >= 2.f || seconds <= 0)
        return phase;
    seconds = std::min(seconds, .1f);
    const float travel = distance * 6.2831853f / std::max(1.f, strideLength);
    const float minimumCadence = seconds * 6.2831853f * 1.5f; // Six frames per second.
    const float maximumCadence = seconds * 6.2831853f * 3.f;
    return std::fmod(phase + std::min(maximumCadence, std::max(travel, minimumCadence)), 6.2831853f);
}
} // namespace tutorial
