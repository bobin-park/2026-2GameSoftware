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
    float angle = static_cast<float>((hour - 6) / 24 * 6.283185307);
    // Tilt the solar orbit so the light camera never becomes parallel to world-up.
    state.toSun = {std::cos(angle), std::sin(angle) * .94f, std::sin(angle) * .3411744f};
    state.shadowsEnabled = hour >= 6 && hour < 18;
    state.intensity = state.shadowsEnabled ? std::max(0.f, state.toSun.y) : .025f;
}

const DirectionalLightState& DayNightShadowController::State() const
{
    return state;
}
} // namespace tutorial
