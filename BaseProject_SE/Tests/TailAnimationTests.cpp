#include "../SimpleGame/TailAnimation.h"
#include <cassert>

using namespace tutorial;

int main()
{
    const Vec3 idleLeft = IdleTailRoot({}, {3, 0, 0}, {0, 3, 0}, -1);
    const Vec3 idleRight = IdleTailRoot({}, {3, 0, 0}, {0, 3, 0}, 1);
    assert(idleLeft.x == -idleRight.x && idleLeft.y == idleRight.y);
    assert(idleLeft.y > .7f && idleLeft.y < .75f);
    const Vec3 idleBack = IdleTailRoot({}, {3, 0, 0}, {0, 3, 0}, 1, true);
    assert(std::abs(idleBack.x) < std::abs(idleRight.x));
    assert(idleBack.y > idleRight.y);
    const Vec3 restLeft = RestTailTip({}, {1, 0, 0}, {0, 1, 0}, -1);
    const Vec3 restRight = RestTailTip({}, {1, 0, 0}, {0, 1, 0}, 1);
    assert(restLeft.x == -restRight.x && restLeft.y == restRight.y);
    assert(restRight.x == -1.f && restRight.y == 1.f);
    const Vec3 walkBackLeft = IdleTailRoot({}, {3, 0, 0}, {0, 3, 0}, -1, true);
    assert(walkBackLeft.x == -idleBack.x && walkBackLeft.y == idleBack.y);
    Vec3 root{1, 2, 3}, tip{4, 5, 6};
    Vec3 atStart = TailCurve(root, {2, 3, 4}, {3, 4, 5}, tip, 0);
    Vec3 atEnd = TailCurve(root, {2, 3, 4}, {3, 4, 5}, tip, 1);
    assert(atStart.x == root.x && atStart.y == root.y && atStart.z == root.z);
    assert(atEnd.x == tip.x && atEnd.y == tip.y && atEnd.z == tip.z);
    const Vec3 leftNormal = TailCapNormal({-.8f, .6f, 0}, {1, 0, 0}, {0, 1, 0}, -1);
    const Vec3 rightNormal = TailCapNormal({.8f, .6f, 0}, {1, 0, 0}, {0, 1, 0}, 1);
    assert(leftNormal.x == -rightNormal.x && leftNormal.y == rightNormal.y);
    // The entry anchor mirrors as well as the hook silhouette.
    const Vec3 leftEntry = Vec3{-1, 2, 0} - leftNormal * .046f;
    const Vec3 rightEntry = Vec3{1, 2, 0} - rightNormal * .046f;
    assert(leftEntry.x == -rightEntry.x && leftEntry.y == rightEntry.y);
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
