#include "../SimpleGame/TailAnimation.h"
#include <cassert>

using namespace tutorial;

int main()
{
    Vec3 root{1, 2, 3}, tip{4, 5, 6};
    Vec3 atStart = TailCurve(root, {2, 3, 4}, {3, 4, 5}, tip, 0);
    Vec3 atEnd = TailCurve(root, {2, 3, 4}, {3, 4, 5}, tip, 1);
    assert(atStart.x == root.x && atStart.y == root.y && atStart.z == root.z);
    assert(atEnd.x == tip.x && atEnd.y == tip.y && atEnd.z == tip.z);
    std::vector<unsigned char> pixels(60 * 40 * 4, 0);
    for (int i = 0; i < 6; ++i)
        for (int y = (i / 3) * 20 + 4; y < (i / 3) * 20 + 16; ++y)
            for (int x = (i % 3) * 20 + 3; x < (i % 3) * 20 + 17; ++x)
                pixels[(y * 60 + x) * 4 + 3] = 255;
    std::array<WalkFrameRegion, 6> parts;
    assert(MeasureTailParts(pixels, 60, 40, parts));
    assert(parts[0].left == 3 && parts[5].bottom == 36);
    assert(!MeasureTailParts({}, 60, 40, parts));
}
