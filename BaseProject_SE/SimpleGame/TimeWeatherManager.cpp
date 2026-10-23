#include "stdafx.h"
#include "TimeWeatherManager.h"
#include "Profiler.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
TimeWeatherManager& TimeWeatherManager::Instance()
{
    static TimeWeatherManager manager;
    return manager;
}

TimeWeatherManager::TimeWeatherManager()
{
    Reset();
}

bool TimeWeatherManager::Configure(const TimeWeatherSettings& value)
{
    if (!std::isfinite(value.secondsPerDay) || value.secondsPerDay < .01 || value.secondsPerDay > 86400 ||
        value.daysPerSeason == 0 || value.daysPerSeason > 365)
        return false;
    settings = value;
    Reset();
    return true;
}

void TimeWeatherManager::Reset()
{
    yearSeconds = settings.secondsPerDay / 3; // First spring morning, 08:00.
    Refresh();
}

void TimeWeatherManager::Update(double seconds)
{
    CpuScope scope(CpuMetric::TimeWeather);
    if (!std::isfinite(seconds) || seconds <= 0)
        return;
    const double yearLength = settings.secondsPerDay * settings.daysPerSeason * 4;
    yearSeconds = std::fmod(yearSeconds + std::fmod(seconds, yearLength), yearLength);
    Refresh();
}

void TimeWeatherManager::Refresh()
{
    state.dayOfYear = static_cast<unsigned int>(yearSeconds / settings.secondsPerDay);
    state.hour = std::fmod(yearSeconds, settings.secondsPerDay) / settings.secondsPerDay * 24;
    unsigned int index = state.dayOfYear / settings.daysPerSeason;
    state.season = static_cast<Season>(index);
    state.weather = static_cast<SeasonalWeather>(index);
    state.isNight = state.hour < 6 || state.hour >= 18;
    float sun = static_cast<float>(std::sin((state.hour - 6) / 24 * 6.283185307));
    state.daylight = std::max(0.f, sun);
    const float temperatures[] = {18.f, 36.f, 14.f, -16.f};
    state.temperatureCelsius = temperatures[index] + 4.f * sun;
    ++state.revision;
}

const TimeWeatherState& TimeWeatherManager::State() const
{
    return state;
}

const TimeWeatherSettings& TimeWeatherManager::Settings() const
{
    return settings;
}

double TimeWeatherManager::CalendarSeconds() const
{
    return yearSeconds;
}

bool TimeWeatherManager::Restore(const TimeWeatherSettings& value, double seconds)
{
    if (!std::isfinite(value.secondsPerDay) || value.secondsPerDay < .01 || value.secondsPerDay > 86400 ||
        value.daysPerSeason == 0 || value.daysPerSeason > 365 || !std::isfinite(seconds) || seconds < 0 ||
        seconds >= value.secondsPerDay * value.daysPerSeason * 4)
    {
        return false;
    }
    settings = value;
    yearSeconds = seconds;
    Refresh();
    return true;
}

const char* TimeWeatherManager::SeasonName(Season value)
{
    switch (value)
    {
    case Season::Spring:
        return "봄";
    case Season::Summer:
        return "여름";
    case Season::Autumn:
        return "가을";
    case Season::Winter:
        return "겨울";
    }
    return "알 수 없음";
}

const char* TimeWeatherManager::WeatherName(SeasonalWeather value)
{
    switch (value)
    {
    case SeasonalWeather::YellowDust:
        return "황사";
    case SeasonalWeather::HeatWave:
        return "폭염";
    case SeasonalWeather::AutumnLeaves:
        return "단풍";
    case SeasonalWeather::SevereCold:
        return "혹한";
    }
    return "알 수 없음";
}
} // namespace tutorial
