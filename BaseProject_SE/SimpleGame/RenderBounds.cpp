#include "stdafx.h"
#include "RenderBounds.h"
#include <algorithm>

namespace tutorial
{
void RenderBounds::Include(Vec3 p)
{
    if (!valid)
    {
        low = high = p;
        valid = true;
        return;
    }
    low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
}

RenderBounds RenderBounds::Transformed(const SceneMatrix& matrix) const
{
    RenderBounds result;
    if (!valid)
        return result;
    // Local padding covers limb animation before arbitrary Actor scale/rotation.
    for (int i = 0; i < 8; ++i)
        result.Include(matrix.Point({i & 1 ? high.x + .3f : low.x - .3f,
                                     i & 2 ? high.y + .3f : low.y - .3f,
                                     i & 4 ? high.z + .3f : low.z - .3f}));
    return result;
}

bool RenderBounds::Visible(const float* m, float margin) const
{
    if (!valid)
        return false;
    unsigned outside = 63;
    for (int i = 0; i < 8; ++i)
    {
        Vec3 p{i & 1 ? high.x + margin : low.x - margin,
               i & 2 ? high.y + margin : low.y - margin,
               i & 4 ? high.z + margin : low.z - margin};
        float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
        float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
        float z = m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14];
        float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
        outside &= (x < -w ? 1u : 0u) | (x > w ? 2u : 0u) | (y < -w ? 4u : 0u) | (y > w ? 8u : 0u) |
                   (z < -w ? 16u : 0u) | (z > w ? 32u : 0u);
    }
    return outside == 0;
}

} // namespace tutorial
