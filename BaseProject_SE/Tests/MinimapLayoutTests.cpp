#include "../SimpleGame/MinimapLayout.h"
#include <cassert>
#include <cmath>

int main()
{
    using namespace tutorial::minimap;
    // The full transparent opening of the actual PNG must be covered on all four sides.
    assert(X <= FrameX + FrameWidth * 180 / 1254.f);
    assert(Y <= FrameY + FrameHeight * 218 / 1254.f);
    assert(X + Width >= FrameX + FrameWidth * 1076 / 1254.f);
    assert(Y + Height >= FrameY + FrameHeight * 1088 / 1254.f);
    Rect left{X - 5, Y + 5, 10, 10, .2f, .3f, .6f, .7f};
    assert(Clip(left));
    assert(left.x == X && left.width == 5);
    assert(std::abs(left.u0 - .4f) < .0001f);
    assert(std::abs(left.u1 - .6f) < .0001f);
    Rect corner{X + Width - 5, Y + Height - 5, 10, 10, 0, 0, 1, 1};
    assert(Clip(corner));
    assert(std::abs(corner.width - 5) < .001f && std::abs(corner.height - 5) < .001f);
    assert(std::abs(corner.u1 - .5f) < .001f && std::abs(corner.v1 - .5f) < .001f);
    Rect outside{X - 20, Y, 10, 10, 0, 0, 1, 1};
    assert(!Clip(outside));
    Rect empty{X, Y, 0, 10, 0, 0, 1, 1};
    assert(!Clip(empty));
    for (int i = 0; i < 8; ++i)
    {
        Rect icon = IconRect(static_cast<Icon>(i));
        assert(icon.u0 >= 0 && icon.v0 >= 0 && icon.u1 <= 1 && icon.v1 <= 1);
        assert(icon.u1 > icon.u0 && icon.v1 > icon.v0);
        assert(std::abs((icon.u1 - icon.u0) * AtlasWidth - IconSize) < .001f);
    }
    std::vector<unsigned char> solid(128 * 128 * 4);
    for (size_t i = 0; i < solid.size(); i += 4)
    {
        solid[i] = 200;
        solid[i + 1] = 100;
        solid[i + 2] = 50;
        solid[i + 3] = 128;
    }
    const auto atlas = BuildSmallAtlas(solid, 128, 128);
    assert(atlas.size() == AtlasWidth * AtlasHeight * 4);
    for (int icon = 0; icon < 8; ++icon)
    {
        const size_t index =
            ((icon / 4) * TileSize + Padding) * AtlasWidth * 4 + ((icon % 4) * TileSize + Padding) * 4;
        assert(atlas[index] == 200 && atlas[index + 1] == 100 && atlas[index + 2] == 50);
        assert(atlas[index + 3] == 128);
        assert(atlas[index - Padding * 4 + 3] == 0);
    }
    for (size_t i = 3; i < solid.size(); i += 4)
        solid[i] = 0;
    const auto transparent = BuildSmallAtlas(solid, 128, 128);
    for (unsigned char channel : transparent)
        assert(channel == 0);
    assert(FrameX >= 1008 && FrameX + FrameWidth <= 1280);
    assert(Y + Height < 300);
}
