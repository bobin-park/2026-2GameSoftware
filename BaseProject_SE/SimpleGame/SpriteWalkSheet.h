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

inline float AdvanceWalkSheet(float phase, float distance, float strideLength)
{
    if (distance <= .0001f || distance >= 2.f)
        return phase;
    return std::fmod(phase + distance * 6.2831853f / std::max(1.f, strideLength), 6.2831853f);
}
} // namespace tutorial
