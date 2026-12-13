#include "stdafx.h"
#include "DayNightShadowController.h"
#include "Profiler.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
void DayNightShadowController::Update(const TimeWeatherState& time)
{
    CpuScope scope(CpuMetric::DayNightShadow);
    double hour = std::isfinite(time.hour) ? std::fmod(time.hour + 24, 24) : 0;
    const double dayLength = time.sunset - time.sunrise;
    const bool night = hour < time.sunrise || hour >= time.sunset;
    const double phase = !night ? (hour - time.sunrise) / dayLength
        : 1. + (hour < time.sunrise ? hour + 24. - time.sunset : hour - time.sunset) / (24. - dayLength);
    float angle = static_cast<float>(phase * 3.141592653589793);
    // Tilt the solar orbit so the light camera never becomes parallel to world-up.
    state.toSun = {std::cos(angle), std::sin(angle) * .94f, std::sin(angle) * .3411744f};
    state.shadowsEnabled = !night;
    state.intensity = state.shadowsEnabled ? std::max(0.f, state.toSun.y) : .025f;
}

const DirectionalLightState& DayNightShadowController::State() const
{
    return state;
}
} // namespace tutorial
