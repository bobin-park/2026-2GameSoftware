#pragma once
#include <cstdint>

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
    SevereCold
};

struct TimeWeatherSettings
{
    double secondsPerDay = 120;
    unsigned int daysPerSeason = 3;
};

struct TimeWeatherState
{
    Season season = Season::Spring;
    SeasonalWeather weather = SeasonalWeather::YellowDust;
    unsigned int dayOfYear = 0;
    double hour = 8;
    float temperatureCelsius = 18;
    float daylight = 1;
    bool isNight = false;
    std::uint64_t revision = 0;
};

// Main-thread singleton. Consumers read state; no rendering or gameplay side effects.
class TimeWeatherManager
{
public:
    static TimeWeatherManager& Instance();
    TimeWeatherManager(const TimeWeatherManager&) = delete;
    TimeWeatherManager& operator=(const TimeWeatherManager&) = delete;
    bool Configure(const TimeWeatherSettings& settings);
    void Reset();
    void Update(double seconds);
    const TimeWeatherState& State() const;
    const TimeWeatherSettings& Settings() const;
    double CalendarSeconds() const;
    bool Restore(const TimeWeatherSettings& value, double seconds);
    static const char* SeasonName(Season season);
    static const char* WeatherName(SeasonalWeather weather);

private:
    TimeWeatherManager();
    void Refresh();
    TimeWeatherSettings settings;
    TimeWeatherState state;
    double yearSeconds = 0;
};
} // namespace tutorial
