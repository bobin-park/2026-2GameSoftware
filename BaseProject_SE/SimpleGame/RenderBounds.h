#pragma once
#include "SceneGraph.h"

namespace tutorial
{
struct RenderBounds
{
    Vec3 low{}, high{};
    bool valid = false;
    void Include(Vec3 point);
    bool Visible(const float* matrix, float margin = 3) const;
    RenderBounds Transformed(const SceneMatrix& matrix) const;
};

} // namespace tutorial
