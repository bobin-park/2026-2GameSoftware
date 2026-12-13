#pragma once
#include "SceneTypes.h"
#include <algorithm>

namespace tutorial
{
inline bool ResidentNeedsRecovery(int health, int maximum)
{
    return health > 0 && health <= maximum * .6;
}

inline bool ResidentIsExhausted(int health, int maximum)
{
    return health > 0 && health <= maximum / 4;
}

inline int ResidentChairRecovery(int maximum)
{
    return std::max(1, maximum / 4);
}

enum class ResidentFacilityActivity { Seat, Warm, Garden };

struct ResidentFacilityRest
{
    int prop = -1;
    ResidentFacilityActivity activity = ResidentFacilityActivity::Seat;
    Vec3 approach{};
    Vec3 seat{};
    float yaw = 0.f;
    float remaining = 0.f;
    float cooldown = 0.f;
    float approachTime = 0.f;
    unsigned visits = 0;

    static constexpr float VisitSeconds = 5.f;

    void End()
    {
        prop = -1;
        remaining = 0.f;
        approachTime = 0.f;
        cooldown = 13.f + static_cast<float>(visits % 7);
    }

    bool Advance(float dt)
    {
        if (remaining <= 0.f)
        {
            remaining = VisitSeconds;
        }
        remaining = std::max(0.f, remaining - dt);
        if (remaining == 0.f)
        {
            End();
        }
        return prop >= 0;
    }

    float SeatBlend() const
    {
        if (remaining <= 0.f || activity != ResidentFacilityActivity::Seat)
        {
            return 0.f;
        }
        const float blend = std::min({1.f, (VisitSeconds - remaining) / .46f, remaining / .38f});
        return blend * blend * (3.f - 2.f * blend);
    }
};
}
