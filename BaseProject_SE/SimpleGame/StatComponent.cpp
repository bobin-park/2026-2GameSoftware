#include "stdafx.h"
#include "StatComponent.h"
#include "Profiler.h"
#include "TimeWeatherManager.h"
#include <algorithm>
#include <cstdint>
#include <cmath>

namespace tutorial
{
namespace
{
constexpr double NormalTemperature = 37;
constexpr double HotThreshold = 40;
constexpr double ColdThreshold = 10;
constexpr double HeatingPerSecond = .2;
constexpr double CoolingPerSecond = .6;
constexpr double RecoveryPerSecond = .5;
} // namespace

double StatComponent::Temperature() const
{
    return temperature;
}

bool StatComponent::TemperatureDangerous() const
{
    return temperature >= HotThreshold || temperature <= ColdThreshold;
}

void StatComponent::ResetTemperature()
{
    temperature = NormalTemperature;
    thermalTickProgress = 0;
}

int StatComponent::UpdateTemperature(double seconds,
                                     const TimeWeatherState& climate,
                                     bool heatProtected,
                                     bool coldProtected,
                                     bool nearCampfire,
                                     bool rainProtected, bool owlCloak)
{
    CpuScope scope(CpuMetric::Temperature);
    if (!std::isfinite(seconds) || seconds <= 0 || !std::isfinite(climate.temperatureCelsius) || health <= 0)
        return 0;

    bool heat = climate.season == Season::Summer &&
                (climate.weather == SeasonalWeather::HeatWave || nearCampfire) &&
                climate.temperatureCelsius >= 30 && !heatProtected;
    bool cold = (climate.temperatureCelsius < 8 ||
                 (climate.season == Season::Winter && climate.temperatureCelsius <= 0)) &&
                !coldProtected && !nearCampfire;
    const bool wetCold = climate.raining && !rainProtected && !nearCampfire && !coldProtected;
    const double cooling = cold ? CoolingPerSecond : .12;
    double rate = heat                              ? HeatingPerSecond
                  : (cold || wetCold)               ? -cooling * (HasAnimalTrait(1) ? .8 : 1.0) * (owlCloak && climate.isNight ? .75 : 1.0)
                  : temperature < NormalTemperature ? RecoveryPerSecond
                                                    : -RecoveryPerSecond;
    double duration = heat || cold || wetCold
                          ? seconds
                          : std::min(seconds, std::abs(NormalTemperature - temperature) / RecoveryPerSecond);

    // Integrate only the portion of this step spent beyond each threshold.
    // This avoids charging a whole frame when a threshold is crossed mid-step.
    auto boundedTime = [duration](double value)
    {
        return std::max(0.0, std::min(duration, value));
    };
    double hotTime = rate > 0 ? duration - boundedTime((HotThreshold - temperature) / rate)
                              : boundedTime((HotThreshold - temperature) / rate);
    double coldTime = rate < 0 ? duration - boundedTime((ColdThreshold - temperature) / rate)
                               : boundedTime((ColdThreshold - temperature) / rate);
    temperature = std::max(0.0, std::min(45.0, temperature + rate * duration));
    const double exposure = hotTime + coldTime;
    const double progress = thermalTickProgress + exposure / SurvivalComponent::DamageInterval;
    const double ticks = exposure > 0 ? std::floor(progress + 1e-8) : 0;
    const int applied = static_cast<int>(std::min(double(health), ticks * SurvivalComponent::DamagePerTick));
    health -= applied;
    thermalTickProgress = health > 0 && TemperatureDangerous() ? std::max(0.0, progress - ticks) : 0;
    Profiler::Add(PerfCounter::ThermalDamage, applied);
    return applied;
}

int StatComponent::MaxHealth() const
{
    return 100 + (level - 1) * 12;
}

int StatComponent::Attack() const
{
    return 14 + (level - 1) * 4;
}

std::int64_t StatComponent::RequiredExperience() const
{
    return 60 + std::int64_t(level - 1) * 40;
}

bool StatComponent::AddExperience(int amount)
{
    CpuScope scope(CpuMetric::StatProgression);
    if (amount <= 0)
        return false;
    constexpr auto maximum = (std::numeric_limits<std::int64_t>::max)() / 2;
    totalExperience = std::min(totalExperience + amount, maximum);
    std::int64_t remaining = experience + amount;
    bool leveled = false;
    while (level < LevelStorageLimit && remaining >= RequiredExperience())
    {
        remaining -= RequiredExperience();
        ++level;
        if (health > 0)
        {
            health = MaxHealth();
        }
        leveled = true;
        Profiler::Add(PerfCounter::LevelUps);
    }
    experience = std::min(remaining, RequiredExperience() - 1);
    return leveled;
}
} // namespace tutorial
