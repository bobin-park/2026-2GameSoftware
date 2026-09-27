#pragma once
#include "SceneTypes.h"
#include "TimeWeatherManager.h"

namespace tutorial
{
struct DirectionalLightState
{
    Vec3 toSun{0, 1, 0};
    float intensity = 1;
    bool shadowsEnabled = true;
};

class DayNightShadowController
{
public:
    void Update(const TimeWeatherState& time);
    const DirectionalLightState& State() const;

private:
    DirectionalLightState state;
};
} // namespace tutorial
