#pragma once
#include "GrizzlyBoss.h"

namespace tutorial
{
enum class GrizzlyClip
{
    Idle,
    Walk,
    SweepWindup,
    SweepStrike,
    SlamWindup,
    SlamStrike,
    LeapWindup,
    LeapStrike,
    Recovery,
    Roar,
    Hit,
    Death
};

struct GrizzlySpriteFrame
{
    GrizzlyClip clip = GrizzlyClip::Idle;
    int frame = 0;

    int Tile() const
    {
        return int(clip) * 8 + frame;
    }
};

inline Vec3 GrizzlySpriteOrigin(Vec3 foot, Vec3 right, Vec3 up, float scale, bool mirrored, float height)
{
    // V2: fixed 12-unit bake canvas, camera center X=-.8, idle bottom alpha row=29/256.
    // Mirroring the asymmetric canvas must also mirror its horizontal anchor compensation.
    return foot + Vec3{0, height, 0} + right * ((mirrored ? .76f : -.76f) * scale) -
           up * (11.4f * .11328125f * scale);
}

inline GrizzlySpriteFrame SampleGrizzlySprite(const GrizzlyBoss& boss, float clock)
{
    GrizzlySpriteFrame sample;
    float progress = boss.elapsed / std::max(.001f, boss.elapsed + std::max(0.f, boss.timer));
    if (boss.stage == GrizzlyStage::Defeated)
    {
        sample.clip = GrizzlyClip::Death;
        progress = 1 - boss.deathVisualRemaining / 1.4f;
    }
    else if (boss.stage == GrizzlyStage::Emerging || boss.stage == GrizzlyStage::Transition)
    {
        sample.clip = GrizzlyClip::Roar;
    }
    else if (boss.stage == GrizzlyStage::Windup || boss.stage == GrizzlyStage::Strike)
    {
        const int offset = boss.stage == GrizzlyStage::Strike ? 1 : 0;
        sample.clip = static_cast<GrizzlyClip>(2 + int(boss.pattern) * 2 + offset);
    }
    else if (boss.hitVisualRemaining > 0)
    {
        sample.clip = GrizzlyClip::Hit;
        progress = 1 - boss.hitVisualRemaining / .22f;
    }
    else if (boss.stage == GrizzlyStage::Recovery)
    {
        sample.clip = GrizzlyClip::Recovery;
    }
    else
    {
        sample.clip = boss.stage == GrizzlyStage::Chase ? GrizzlyClip::Walk : GrizzlyClip::Idle;
        const float time = std::isfinite(clock) ? std::max(0.f, clock) : 0;
        sample.frame = int(std::fmod(time * (sample.clip == GrizzlyClip::Walk ? 8.f : 4.f), 8.f));
        return sample;
    }
    sample.frame = std::max(0, std::min(7, int(std::max(0.f, std::min(1.f, progress)) * 8)));
    return sample;
}
} // namespace tutorial
