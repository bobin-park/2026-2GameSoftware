#include "../SimpleGame/SpriteWorldLayout.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>

int main()
{
    assert(!tutorial::SpriteWalkDistance(0));
    assert(!tutorial::SpriteWalkDistance(2.f));
    tutorial::SceneMatrix matrix{};
    matrix.m[0] = matrix.m[5] = matrix.m[10] = matrix.m[15] = 1;
    const auto right = tutorial::SpriteAxis(matrix, {4, 0, 0});
    const auto up = tutorial::SpriteAxis(matrix, {0, 0, 4});
    assert(right.x == 4 && right.y == 0 && right.z == 0);
    assert(up.x == 0 && up.y == 0 && up.z == 4);

    // Adjacent cells stay four units wide, not unit-normal sized.
    assert(2.f + right.x * .5f == 6.f - right.x * .5f);
    matrix.m[12] = 100;
    matrix.m[0] = 2;
    assert(tutorial::SpriteAxis(matrix, {4, 0, 0}).x == 8);
    matrix.m[0] = 0;
    matrix.m[2] = -2;
    const auto rotated = tutorial::SpriteAxis(matrix, {4, 0, 0});
    assert(rotated.x == 0 && rotated.z == -8);

    assert(tutorial::SpriteFootDepth({2, 0, 3}) == tutorial::SpriteFootDepth({2, 7, 3}));
    assert(tutorial::SpriteShadowWithinRange({20, 0, 0}, {}, 20));
    assert(!tutorial::SpriteShadowWithinRange({30, 0, 0}, {}, 20));
    assert(tutorial::SmallHarvestSprite("resource/3", 2.2f));
    assert(tutorial::SmallHarvestSprite("stream/42/1/2/resource/3", 2.2f));
    assert(!tutorial::SmallHarvestSprite("resource/3", 6.f));
    assert(tutorial::ShouldCastSpriteShadow("resident/0", 3.6f, {10, 0, 0}, {}, 20, true));
    assert(!tutorial::ShouldCastSpriteShadow("resource/3", 2.2f, {10, 0, 0}, {}, 20, true));
    assert(!tutorial::ShouldCastSpriteShadow("resident/0", 3.6f, {10, 0, 0}, {}, 20, false));

    struct Part
    {
        float depth;
        int part;
    };

    std::array<Part, 5> parts{{{10, 0}, {0, 1}, {5, 2}, {5, 3}, {5, 4}}};
    std::stable_sort(parts.begin(),
                     parts.end(),
                     [](const Part& a, const Part& b)
                     {
                         return a.depth < b.depth;
                     });
    assert(parts[0].part == 1 && parts[4].part == 0);
    // Body, neck and coat remain consecutive and preserve their local order.
    assert(parts[1].part == 2 && parts[2].part == 3 && parts[3].part == 4);
}
