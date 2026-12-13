#pragma once
#include "SceneTypes.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>

namespace tutorial
{
enum class GrizzlyStage
{
    Sleeping,
    Emerging,
    Chase,
    Windup,
    Strike,
    Recovery,
    Transition,
    Defeated
};

enum class GrizzlyPattern
{
    Sweep,
    Slam,
    Leap
};

// One bounded encounter. Only progress (0 unseen, 1 found, 2 defeated, 3 claimed) persists.
// Transient combat always resumes as a safe, full-health retry after loading or eviction.
class GrizzlyBoss
{
public:
    static constexpr int MaximumHealth = 600;
    int progress = 0;
    int health = MaximumHealth;
    int level = 1;
    bool phaseTwo = false;
    bool confirmation = false;
    GrizzlyStage stage = GrizzlyStage::Sleeping;
    GrizzlyPattern pattern = GrizzlyPattern::Sweep;
    Vec3 position, target, direction{0, 0, 1};
    float timer = 0;
    float elapsed = 0;
    float jumpHeight = 0;
    // Presentation only; never serialized or used to gate combat/reward rules.
    float hitVisualRemaining = 0;
    float deathVisualRemaining = 0;

    static Vec3 Home(std::uint32_t seed)
    {
        switch (seed % 4)
        {
        case 0:
            return {94, 0, 30};
        case 1:
            return {-98, 0, 30};
        case 2:
            return {30, 0, 94};
        default:
            return {30, 0, -98};
        }
    }

    static bool Reserved(std::uint32_t seed, Vec3 point)
    {
        return Distance(point, Home(seed)) <= 15;
    }

    static std::string Id(std::uint32_t seed)
    {
        return "boss/" + std::to_string(seed) + "/hibernating_grizzly";
    }

    bool Active() const
    {
        return stage != GrizzlyStage::Sleeping && stage != GrizzlyStage::Defeated;
    }

    int MaxHealth() const
    {
        return MaximumHealth + (level - 1) * 4;
    }

    void EnsureLevel(int minimumLevel)
    {
        const int previousMax = MaxHealth();
        level = std::max(level, minimumLevel);
        if (health > 0)
        {
            health += MaxHealth() - previousMax;
        }
    }

    void Reset(std::uint32_t seed)
    {
        position = target = Home(seed);
        health = MaxHealth();
        phaseTwo = confirmation = false;
        stage = progress >= 2 ? GrizzlyStage::Defeated : GrizzlyStage::Sleeping;
        timer = elapsed = jumpHeight = 0;
        hitVisualRemaining = deathVisualRemaining = 0;
        sequence = 0;
        lastStrike = 0;
        impact = false;
    }

    bool Start(std::uint32_t seed, bool winter, bool loaded, Vec3 player)
    {
        if (!winter || !loaded || progress >= 2 || Active() || !std::isfinite(player.x) ||
            !std::isfinite(player.y) || !std::isfinite(player.z) || Distance(player, Home(seed)) > 4)
        {
            return false;
        }
        progress = 1;
        Reset(seed);
        Enter(GrizzlyStage::Emerging, 1.3f);
        return true;
    }

    bool Hit(int damage, std::uint64_t strike)
    {
        if (!Active() || stage == GrizzlyStage::Emerging || stage == GrizzlyStage::Transition ||
            (stage == GrizzlyStage::Strike && pattern == GrizzlyPattern::Leap && jumpHeight > .25f) ||
            damage <= 0 || strike == 0 || strike == lastStrike)
        {
            return false;
        }
        lastStrike = strike;
        hitVisualRemaining = .22f;
        health = std::max(0, health - damage);
        if (health == 0)
        {
            progress = 2;
            stage = GrizzlyStage::Defeated;
            timer = jumpHeight = 0;
            hitVisualRemaining = 0;
            deathVisualRemaining = 1.4f;
        }
        else if (!phaseTwo && health <= MaxHealth() / 2)
        {
            phaseTwo = true;
            sequence = 0;
            jumpHeight = 0;
            Enter(GrizzlyStage::Transition, 1.6f);
        }
        return true;
    }

    float Radius() const
    {
        return pattern == GrizzlyPattern::Sweep ? 3.5f : pattern == GrizzlyPattern::Slam ? 2.4f : 2.8f;
    }

    Vec3 ImpactCenter() const
    {
        return pattern == GrizzlyPattern::Sweep ? position : target;
    }

    bool InImpact(Vec3 player) const
    {
        Vec3 offset = player - ImpactCenter();
        offset.y = 0;
        const float distance = Distance(offset, {});
        if (distance > Radius() + .4f)
        {
            return false;
        }
        return pattern != GrizzlyPattern::Sweep || distance < .01f ||
               (offset.x * direction.x + offset.z * direction.z) / distance >= .15f;
    }

    // Damage is a one-shot request, applied through FirstLevel's defense/invulnerability/death rules.
    int Update(float seconds,
               std::uint32_t seed,
               Vec3 player,
               bool alive,
               bool winter,
               bool loaded,
               const std::function<bool(Vec3)>& walkable)
    {
        if (!std::isfinite(seconds) || seconds <= 0)
        {
            return 0;
        }
        hitVisualRemaining = std::max(0.f, hitVisualRemaining - seconds);
        deathVisualRemaining = std::max(0.f, deathVisualRemaining - seconds);
        if (!alive || !winter || !loaded || !std::isfinite(player.x) || !std::isfinite(player.y) ||
            !std::isfinite(player.z) || Distance(player, Home(seed)) > 14)
        {
            Reset(seed);
            return 0;
        }
        if (!Active())
        {
            return 0;
        }
        if (hitVisualRemaining > 0.f)
        {
            return 0;
        }
        // The normal caller uses fixed updates. Bound work on unexpected long frames.
        const float dt = std::min(seconds, .25f);
        timer -= dt;
        elapsed += dt;
        if (stage == GrizzlyStage::Emerging || stage == GrizzlyStage::Transition)
        {
            if (timer <= 0)
            {
                Enter(GrizzlyStage::Chase, 1.5f);
            }
        }
        else if (stage == GrizzlyStage::Chase)
        {
            const Vec3 delta = player - position;
            const float distance = Distance(delta, {});
            if (distance > .01f)
            {
                direction = delta * (1 / distance);
            }
            if (distance > 3.1f && timer > 0)
            {
                Vec3 next = position + direction * std::min(distance, dt * (phaseTwo ? 3.f : 2.3f));
                if (Distance(next, Home(seed)) <= 10 && walkable(next))
                {
                    position = next;
                }
            }
            else
            {
                static const GrizzlyPattern first[] = {GrizzlyPattern::Sweep,
                                                       GrizzlyPattern::Slam,
                                                       GrizzlyPattern::Leap};
                static const GrizzlyPattern second[] = {GrizzlyPattern::Sweep,
                                                        GrizzlyPattern::Slam,
                                                        GrizzlyPattern::Leap,
                                                        GrizzlyPattern::Sweep};
                pattern = phaseTwo ? second[sequence % 4] : first[sequence % 3];
                ++sequence;
                target = pattern == GrizzlyPattern::Leap ? player : position + direction * 2;
                if (pattern == GrizzlyPattern::Leap)
                {
                    Vec3 jump = target - position;
                    const float length = Distance(jump, {});
                    if (length > 6)
                    {
                        target = position + jump * (6 / length);
                    }
                }
                if (Distance(target, Home(seed)) > 10 || !walkable(target))
                {
                    target = position;
                }
                Enter(GrizzlyStage::Windup, phaseTwo ? .85f : 1.15f);
            }
        }
        else if (stage == GrizzlyStage::Windup && timer <= 0)
        {
            launch = position;
            Enter(GrizzlyStage::Strike, pattern == GrizzlyPattern::Leap ? .65f : .22f);
        }
        else if (stage == GrizzlyStage::Strike)
        {
            if (pattern == GrizzlyPattern::Leap)
            {
                const float t = std::min(1.f, elapsed / .65f);
                Vec3 next = launch + (target - launch) * t;
                // Reserved arena is clear; reject any later obstacle or unloaded landing.
                if (!walkable(next))
                {
                    Reset(seed);
                    return 0;
                }
                position = next;
                jumpHeight = std::sin(t * 3.14159265f) * 3;
            }
            if (!impact && (pattern != GrizzlyPattern::Leap || timer <= 0))
            {
                impact = true;
                if (InImpact(player))
                {
                    return phaseTwo ? 26 : 20;
                }
            }
            if (timer <= 0)
            {
                jumpHeight = 0;
                Enter(GrizzlyStage::Recovery, phaseTwo && sequence % 2 == 1 ? .55f : 1.4f);
            }
        }
        else if (stage == GrizzlyStage::Recovery && timer <= 0)
        {
            Enter(GrizzlyStage::Chase, phaseTwo ? .3f : .8f);
        }
        return 0;
    }

    const char* PatternName() const
    {
        return pattern == GrizzlyPattern::Sweep  ? "휩쓸기 · 옆/뒤로 피하세요"
               : pattern == GrizzlyPattern::Slam ? "내려찍기 · 원 밖으로 피하세요"
                                                 : "솟구침 · 착지 표시에서 벗어나세요";
    }

private:
    Vec3 launch;
    unsigned sequence = 0;
    std::uint64_t lastStrike = 0;
    bool impact = false;

    void Enter(GrizzlyStage next, float duration)
    {
        stage = next;
        timer = duration;
        elapsed = 0;
        impact = false;
    }
};
} // namespace tutorial
