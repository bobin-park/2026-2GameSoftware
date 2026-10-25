#pragma once
#include "SpriteAtlasLayout.h"

namespace tutorial
{
// Normalized authored crops in home-facilities-v1.png; shared by UI and world.
constexpr SpriteAtlasRect HomeSpriteRegion(int kind)
{
    return kind == 0 ? SpriteAtlasRect{.07f, .17f, .42f, .85f} : SpriteAtlasRect{.55f, .16f, .98f, .85f};
}
} // namespace tutorial
