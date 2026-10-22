#pragma once
#include <array>
#include <algorithm>
#include <vector>

namespace tutorial
{
// N/E/S/W land-facing boundaries of an existing water cell; never changes map topology.
inline unsigned RiverShoreMask(const unsigned char* cells, int side, int x, int z)
{
    if (!cells || side <= 0 || x < 0 || z < 0 || x >= side || z >= side || cells[z * side + x] != 2)
    {
        return 0;
    }
    const int dx[] = {0, 1, 0, -1};
    const int dz[] = {-1, 0, 1, 0};
    unsigned mask = 0;
    for (int direction = 0; direction < 4; ++direction)
    {
        const int nx = x + dx[direction], nz = z + dz[direction];
        if (nx >= 0 && nz >= 0 && nx < side && nz < side && cells[nz * side + nx] != 2)
        {
            mask |= 1u << direction;
        }
    }
    return mask;
}

inline bool MeasureRiverBanks(const std::vector<unsigned char>& pixels,
                              unsigned width,
                              unsigned height,
                              std::array<float, 64>& rects)
{
    if (width < 4 || height < 4 || pixels.size() != size_t(width) * height * 4)
    {
        return false;
    }
    for (int part = 0; part < 16; ++part)
    {
        const int x0 = (part % 4) * width / 4, x1 = (part % 4 + 1) * width / 4;
        const int y0 = (part / 4) * height / 4, y1 = (part / 4 + 1) * height / 4;
        int left = x1, right = x0, top = y1, bottom = y0;
        for (int y = y0; y < y1; ++y)
        {
            for (int x = x0; x < x1; ++x)
            {
                if (pixels[(size_t(y) * width + x) * 4 + 3] >= 128)
                {
                    left = std::min(left, x);
                    right = std::max(right, x + 1);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y + 1);
                }
            }
        }
        if (right <= left || bottom <= top)
        {
            return false;
        }
        rects[part * 4] = (left + .5f) / width;
        rects[part * 4 + 1] = (top + .5f) / height;
        rects[part * 4 + 2] = (right - left - 1.f) / width;
        rects[part * 4 + 3] = (bottom - top - 1.f) / height;
    }
    return true;
}
} // namespace tutorial
