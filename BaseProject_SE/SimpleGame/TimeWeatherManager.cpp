#include "stdafx.h"
#include "TimeWeatherManager.h"
#include "Profiler.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace tutorial
{
namespace
{
constexpr float SeasonTemperatures[] = {18.f, 36.f, 14.f, -16.f};
constexpr double NightHours[] = {9., 8., 10., 11.};
}

float TimeWeatherState::LakeDrawdown(unsigned daysPerSeason) const
{
    const float seasonDay = static_cast<float>(dayOfYear % std::max(1u, daysPerSeason) + hour / 24.);
    const float seasonalDrawdown = season == Season::Summer ? std::min(1.f, seasonDay)
                                   : season == Season::Autumn ? std::max(0.f, 1.f - seasonDay) : 0.f;
    return seasonalDrawdown * (1.f - .72f * groundWetness);
}

TimeWeatherManager& TimeWeatherManager::Instance()
{
    static TimeWeatherManager manager;
    return manager;
}

TimeWeatherManager::TimeWeatherManager()
{
    Reset();
}

bool TimeWeatherManager::Configure(const TimeWeatherSettings& value, std::uint32_t seed)
{
    if (!std::isfinite(value.secondsPerDay) || value.secondsPerDay < .01 || value.secondsPerDay > 86400 ||
        value.daysPerSeason == 0 || value.daysPerSeason > 365)
        return false;
    settings = value;
    weatherSeed = seed;
    Reset();
    return true;
}

void TimeWeatherManager::Reset()
{
    BuildWeatherCalendar();
    yearSeconds = settings.secondsPerDay / 3; // First spring morning, 08:00.
    Refresh();
}

void TimeWeatherManager::Update(double seconds)
{
    CpuScope scope(CpuMetric::TimeWeather);
    if (!std::isfinite(seconds) || seconds <= 0)
        return;
#ifndef NDEBUG
    if (seconds >= settings.secondsPerDay)
    {
        debugWeatherActive = false;
    }
#endif
    const double yearLength = settings.secondsPerDay * settings.daysPerSeason * 4;
    yearSeconds = std::fmod(yearSeconds + std::fmod(seconds, yearLength), yearLength);
    Refresh();
}

#ifndef NDEBUG
void TimeWeatherManager::ToggleDebugDayNight()
{
    CpuScope scope(CpuMetric::TimeWeather);
    const double hour = state.isNight ? 12.0 : 21.0;
    yearSeconds = (state.dayOfYear + hour / 24.0) * settings.secondsPerDay;
    Refresh();
}

void TimeWeatherManager::AdvanceDebugSeason()
{
    CpuScope scope(CpuMetric::TimeWeather);
    const double dayLength = settings.secondsPerDay;
    const unsigned nextSeason = (static_cast<unsigned>(state.season) + 1) % 4;
    const double start = nextSeason * settings.daysPerSeason * dayLength;
    const double firstInstant = std::nextafter(start, start + dayLength);
    const double lastInstant = std::nextafter(start + dayLength, start);
    yearSeconds = std::max(firstInstant, std::min(lastInstant, start + std::fmod(yearSeconds, dayLength)));
    Refresh();
}

bool TimeWeatherManager::CycleDebugWeather()
{
    CpuScope scope(CpuMetric::TimeWeather);
    if (!debugWeatherActive)
    {
        debugWeatherDay = state.dayOfYear;
        debugWeatherActive = true;
        switch (state.season)
        {
        case Season::Spring: debugWeather = SeasonalWeather::YellowDust; break;
        case Season::Summer:
        case Season::Autumn: debugWeather = SeasonalWeather::Rain; break;
        case Season::Winter: debugWeather = SeasonalWeather::Snow; break;
        }
    }
    else if (debugWeather == SeasonalWeather::YellowDust)
    {
        debugWeather = SeasonalWeather::Rain;
    }
    else if (state.season == Season::Summer && debugWeather == SeasonalWeather::Rain)
    {
        debugWeather = SeasonalWeather::HeatWave;
    }
    else
    {
        debugWeatherActive = false;
    }

    Refresh();
    return debugWeatherActive;
}
#endif

void TimeWeatherManager::BuildWeatherCalendar()
{
#ifndef NDEBUG
    debugWeatherActive = false;
#endif
    const unsigned days = settings.daysPerSeason * 4;
    weatherCalendar.assign(days, SeasonalWeather::Clear);
    std::mt19937 random(weatherSeed ^ 0x29e1d483u);
    for (unsigned day = 1; day + 1 < days;)
    {
        if (random() % 100 >= 30)
        {
            ++day;
            continue;
        }
        const unsigned remainingInSeason = settings.daysPerSeason - day % settings.daysPerSeason;
        const unsigned duration = std::min(2u + static_cast<unsigned>(random() % 3u), remainingInSeason);
        const auto season = static_cast<Season>(day / settings.daysPerSeason);
        const bool primary = random() % 100 < 75;
        SeasonalWeather weather = SeasonalWeather::Rain;
        switch (season)
        {
        case Season::Spring: weather = primary ? SeasonalWeather::YellowDust : SeasonalWeather::Rain; break;
        case Season::Summer: weather = primary ? SeasonalWeather::Rain : SeasonalWeather::HeatWave; break;
        case Season::Autumn: weather = primary ? SeasonalWeather::AutumnLeaves : SeasonalWeather::Rain; break;
        case Season::Winter: weather = primary ? SeasonalWeather::Snow : SeasonalWeather::SevereCold; break;
        }
        std::fill_n(weatherCalendar.begin() + day, duration, weather);
        day += duration + 1; // Leave one clear day between events.
    }
    // Reserve the final summer day for the seasonal temperature peak.
    weatherCalendar[settings.daysPerSeason * 2 - 1] = SeasonalWeather::HeatWave;
}

void TimeWeatherManager::Refresh()
{
    state.dayOfYear = static_cast<unsigned int>(yearSeconds / settings.secondsPerDay);
    state.hour = std::fmod(yearSeconds, settings.secondsPerDay) / settings.secondsPerDay * 24;
    unsigned int index = state.dayOfYear / settings.daysPerSeason;
    state.season = static_cast<Season>(index);
    state.weather = weatherCalendar[state.dayOfYear];
#ifndef NDEBUG
    if (debugWeatherActive && state.dayOfYear == debugWeatherDay)
    {
        state.weather = debugWeather;
    }
    else
    {
        debugWeatherActive = false;
    }
#endif
    state.raining = state.weather == SeasonalWeather::Rain;
    state.sunrise = NightHours[index] * .5;
    state.sunset = 24. - state.sunrise;
    state.isNight = state.hour < state.sunrise || state.hour >= state.sunset;
    const double phase = !state.isNight ? (state.hour - state.sunrise) / (state.sunset - state.sunrise)
        : (state.hour < state.sunrise ? state.hour + 24. - state.sunset : state.hour - state.sunset) / NightHours[index];
    const float sun = static_cast<float>(std::sin(phase * 3.141592653589793)) * (state.isNight ? -1.f : 1.f);
    state.daylight = std::max(0.f, sun);
    state.temperatureCelsius = SeasonTemperatures[index] + 4.f * sun - 6.f * std::max(0.f, -sun);
    if (state.season == Season::Summer)
    {
        const bool peak = state.dayOfYear == settings.daysPerSeason * 2 - 1;
        state.temperatureCelsius += (peak ? 5.f : state.weather == SeasonalWeather::HeatWave ? 2.f : 0.f) *
                                    std::max(0.f, sun);
    }

    // Reconstruct ground conditions from the seeded calendar and the saved clock.
    // Three complete days cover the longest decay (60 calendar hours).
    state.groundWetness = 0;
    state.snowCover = 0;
    const auto days = static_cast<unsigned>(weatherCalendar.size());
    for (int daysAgo = 3; daysAgo >= 0; --daysAgo)
    {
        const unsigned day = (state.dayOfYear + days - static_cast<unsigned>(daysAgo)) % days;
        const bool freezing = day / settings.daysPerSeason == static_cast<unsigned>(Season::Winter);
        const auto weather = daysAgo == 0 ? state.weather : weatherCalendar[day];
        const float hours = daysAgo == 0 ? static_cast<float>(state.hour) : 24.f;
        const float moistureRate = weather == SeasonalWeather::Rain ? 1.f / 3.f : -1.f / 8.f;
        const float snowRate = weather == SeasonalWeather::Snow ? 1.f / 8.f :
                               freezing ? -1.f / 60.f : -1.f / 7.f;
        state.groundWetness = std::max(0.f, std::min(1.f, state.groundWetness + hours * moistureRate));
        state.snowCover = std::max(0.f, std::min(1.f, state.snowCover + hours * snowRate));
    }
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

WeatherForecast TimeWeatherManager::Forecast() const
{
    WeatherForecast result;
    const int current = static_cast<int>(state.season);
    const int next = (current + 1) % 4;
    const double seasonLength = settings.secondsPerDay * settings.daysPerSeason;
    const double progress = yearSeconds - current * seasonLength;
    result.season = static_cast<Season>(next);
    result.weather = static_cast<SeasonalWeather>(next);
    result.daysRemaining = std::max(0.0, seasonLength - progress) / settings.secondsPerDay;
    result.minimumTemperature = SeasonTemperatures[next] - 10;
    result.maximumTemperature = SeasonTemperatures[next] + 4;
    result.imminent = result.daysRemaining <= 1;
    return result;
}

double TimeWeatherManager::CalendarSeconds() const
{
    return yearSeconds;
}

bool TimeWeatherManager::Restore(const TimeWeatherSettings& value, double seconds, std::uint32_t seed)
{
    if (!std::isfinite(value.secondsPerDay) || value.secondsPerDay < .01 || value.secondsPerDay > 86400 ||
        value.daysPerSeason == 0 || value.daysPerSeason > 365 || !std::isfinite(seconds) || seconds < 0 ||
        seconds >= value.secondsPerDay * value.daysPerSeason * 4)
    {
        return false;
    }
    settings = value;
    weatherSeed = seed;
    BuildWeatherCalendar();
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

const char* TimeWeatherManager::PreparationAdvice(Season season)
{
    switch (season)
    {
    case Season::Summer:
        return "얼음주머니·우산 준비";
    case Season::Winter:
        return "방한복·기후 약초 준비";
    case Season::Autumn:
        return "음식 보관·겨울 방한복 준비";
    default:
        return "식량 보충·다음 탐험 준비";
    }
}

const char* TimeWeatherManager::WeatherName(SeasonalWeather value)
{
    switch (value)
    {
    case SeasonalWeather::Clear:
        return "맑음";
    case SeasonalWeather::Snow:
        return "눈";
    case SeasonalWeather::Rain:
        return "비";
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
