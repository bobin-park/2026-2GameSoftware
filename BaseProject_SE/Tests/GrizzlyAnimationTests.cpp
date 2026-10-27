#include "../SimpleGame/GrizzlyAnimation.h"
#include <cassert>
#include <cstdio>
#include <limits>

using namespace tutorial;

int main()
{
    const Vec3 left = GrizzlySpriteOrigin({10, 2, 5}, {1, 0, 0}, {0, 1, 0}, 1, false, 0);
    const Vec3 right = GrizzlySpriteOrigin({10, 2, 5}, {1, 0, 0}, {0, 1, 0}, 1, true, 0);
    assert(std::abs(left.x + right.x - 20) < 1e-5f && left.y == right.y);
    const Vec3 large = GrizzlySpriteOrigin({}, {1, 0, 0}, {0, 1, 0}, 2, false, 0);
    const Vec3 small = GrizzlySpriteOrigin({}, {1, 0, 0}, {0, 1, 0}, 1, false, 0);
    assert(std::abs(large.x - small.x * 2) < 1e-5f && std::abs(large.y - small.y * 2) < 1e-5f);
    GrizzlyBoss boss;
    boss.Reset(42);
    assert(SampleGrizzlySprite(boss, 0).clip == GrizzlyClip::Idle);
    assert(SampleGrizzlySprite(boss, std::numeric_limits<float>::quiet_NaN()).frame == 0);
    boss.stage = GrizzlyStage::Chase;
    assert(SampleGrizzlySprite(boss, 1.25f).clip == GrizzlyClip::Walk);
    assert(SampleGrizzlySprite(boss, 1.25f).frame == 2);
    for (int p = 0; p < 3; ++p)
    {
        boss.pattern = static_cast<GrizzlyPattern>(p);
        boss.stage = GrizzlyStage::Windup;
        boss.elapsed = .5f;
        boss.timer = .5f;
        auto sample = SampleGrizzlySprite(boss, 0);
        assert(int(sample.clip) == 2 + p * 2 && sample.frame == 4);
        boss.stage = GrizzlyStage::Strike;
        boss.elapsed = 0;
        boss.timer = .22f;
        sample = SampleGrizzlySprite(boss, 0);
        assert(int(sample.clip) == 3 + p * 2 && sample.frame == 0);
        boss.elapsed = 1;
        boss.timer = 0;
        assert(SampleGrizzlySprite(boss, 0).frame == 7);
    }
    boss.stage = GrizzlyStage::Transition;
    boss.hitVisualRemaining = .22f;
    assert(SampleGrizzlySprite(boss, 0).clip == GrizzlyClip::Roar);
    boss.stage = GrizzlyStage::Windup;
    assert(SampleGrizzlySprite(boss, 0).clip != GrizzlyClip::Hit);
    boss.stage = GrizzlyStage::Recovery;
    assert(SampleGrizzlySprite(boss, 0).clip == GrizzlyClip::Hit);
    boss.hitVisualRemaining = 0;
    assert(SampleGrizzlySprite(boss, 0).clip == GrizzlyClip::Recovery);
    assert(boss.Hit(10000, 1));
    assert(!boss.Active() && boss.progress == 2 && boss.deathVisualRemaining == 1.4f);
    auto sample = SampleGrizzlySprite(boss, 0);
    assert(sample.clip == GrizzlyClip::Death && sample.frame == 0 && sample.Tile() == 88);
    boss.Update(.7f,
                42,
                GrizzlyBoss::Home(42),
                true,
                true,
                true,
                [](Vec3)
                {
                    return true;
                });
    assert(boss.progress == 2 && !boss.Active());
    assert(SampleGrizzlySprite(boss, 0).frame == 4);
    boss.Reset(42);
    assert(boss.deathVisualRemaining == 0 && boss.hitVisualRemaining == 0);
    std::puts(
        "PASS: grizzly clip/frame mapping, impact frame zero, action priority and transient death timer.");
}
