#pragma once
#include <cstdint>
#include <vector>

namespace tutorial
{
enum class Season
{
    Spring,
    Summer,
    Autumn,
    Winter
};
enum class SeasonalWeather
{
    YellowDust,
    HeatWave,
    AutumnLeaves,
    SevereCold,
    Rain,
    Snow,
    Clear
};

struct TimeWeatherSettings
{
    double secondsPerDay = 480;
    unsigned int daysPerSeason = 3;
};

struct TimeWeatherState
{
    double sunrise = 6.;
    double sunset = 18.;
    Season season = Season::Spring;
    SeasonalWeather weather = SeasonalWeather::Clear;
    unsigned int dayOfYear = 0;
    double hour = 8;
    float temperatureCelsius = 18;
    float daylight = 1;
    bool isNight = false;
    bool raining = false;
    float groundWetness = 0;
    float snowCover = 0;
    std::uint64_t revision = 0;

    bool LakeFrozen() const
    {
        return season == Season::Winter;
    }

    float LakeDrawdown(unsigned daysPerSeason) const;

    bool HasPrecipitation() const
    {
        return (season != Season::Winter && raining) ||
               (season == Season::Winter && weather == SeasonalWeather::Snow);
    }
};

constexpr double SnowStartHour = 9.;
constexpr double SnowEndHour = 15.;

struct WeatherForecast
{
    Season season = Season::Summer;
    SeasonalWeather weather = SeasonalWeather::HeatWave;
    double daysRemaining = 0;
    float minimumTemperature = 0;
    float maximumTemperature = 0;
    bool imminent = false;
};

// Main-thread singleton. Consumers read state; no rendering or gameplay side effects.
class TimeWeatherManager
{
public:
    static TimeWeatherManager& Instance();
    TimeWeatherManager(const TimeWeatherManager&) = delete;
    TimeWeatherManager& operator=(const TimeWeatherManager&) = delete;
    bool Configure(const TimeWeatherSettings& settings, std::uint32_t seed = 0);
    void Reset();
    void Update(double seconds);
#ifndef NDEBUG
    void AdvanceDebugSeason();
    void ToggleDebugDayNight();
    bool CycleDebugWeather();
#endif
    const TimeWeatherState& State() const;
    const TimeWeatherSettings& Settings() const;
    WeatherForecast Forecast() const;
    double CalendarSeconds() const;
    bool Restore(const TimeWeatherSettings& value, double seconds, std::uint32_t seed = 0);
    static const char* SeasonName(Season season);
    static const char* WeatherName(SeasonalWeather weather);
    static const char* PreparationAdvice(Season season);

private:
    TimeWeatherManager();
    void Refresh();
    void BuildWeatherCalendar();
    std::uint32_t weatherSeed = 0;
    std::vector<SeasonalWeather> weatherCalendar;
    TimeWeatherSettings settings;
    TimeWeatherState state;
    double yearSeconds = 0;
#ifndef NDEBUG
    bool debugWeatherActive = false;
    unsigned debugWeatherDay = 0;
    SeasonalWeather debugWeather = SeasonalWeather::Clear;
#endif
};
} // namespace tutorial
