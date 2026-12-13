#include "../SimpleGame/StatComponent.h"
#include "../SimpleGame/TimeWeatherManager.h"
#include <cassert>
#include <cmath>
#include <limits>

using namespace tutorial;

TimeWeatherState Heat()
{
    TimeWeatherState result;
    result.season = Season::Summer;
    result.weather = SeasonalWeather::HeatWave;
    result.temperatureCelsius = 36;
    return result;
}

TimeWeatherState Cold()
{
    TimeWeatherState result;
    result.season = Season::Winter;
    result.weather = SeasonalWeather::SevereCold;
    result.temperatureCelsius = -16;
    return result;
}

void TestThresholdsAndRecovery()
{
    StatComponent hot;
    assert(hot.Temperature() == 37);
    assert(hot.UpdateTemperature(20, Heat(), false, false) == 0);
    assert(std::abs(hot.Temperature() - 41) < 1e-8 && hot.health == 100);
    assert(hot.TemperatureDangerous());
    assert(hot.UpdateTemperature(8, Heat(), true, false) == 0);
    assert(hot.Temperature() == 37 && hot.health == 100);
    assert(hot.UpdateTemperature(34, Heat(), false, false) == 0);
    assert(hot.UpdateTemperature(1, Heat(), false, false) == 5);
    hot.UpdateTemperature(100, Heat(), true, false);
    assert(hot.Temperature() == 37 && hot.health == 95);

    StatComponent cold;
    assert(cold.UpdateTemperature(50, Cold(), false, false) == 0);
    assert(std::abs(cold.Temperature() - 7) < 1e-8);
    assert(cold.UpdateTemperature(6, Cold(), false, true) == 0);
    assert(cold.health == 100 && std::abs(cold.Temperature() - 10) < 1e-8);
    cold.UpdateTemperature(100, TimeWeatherState{}, false, false);
    assert(cold.Temperature() == 37 && cold.health == 100);
    assert(cold.UpdateTemperature(64, Cold(), false, false) == 0);
    assert(cold.UpdateTemperature(1, Cold(), false, false) == 5);
}

void TestTimeStepAndDeath()
{
    StatComponent whole, split;
    whole.UpdateTemperature(35, Heat(), false, false);
    for (int i = 0; i < 2100; ++i)
        split.UpdateTemperature(1.0 / 60, Heat(), false, false);
    assert(split.health == whole.health);
    assert(std::abs(split.Temperature() - whole.Temperature()) < 1e-8);
    whole.UpdateTemperature(1000, Heat(), false, false);
    assert(whole.health == 0 && whole.Temperature() <= 45);
    double before = whole.Temperature();
    whole.UpdateTemperature(10, Cold(), false, false);
    assert(whole.Temperature() == before);
    whole.ResetTemperature();
    whole.health = whole.MaxHealth();
    assert(whole.Temperature() == 37);
    whole.UpdateTemperature(-1, Heat(), false, false);
    whole.UpdateTemperature(std::numeric_limits<double>::infinity(), Heat(), false, false);
    assert(whole.Temperature() == 37 && whole.health == 100);
    auto invalid = Heat();
    invalid.temperatureCelsius = std::numeric_limits<float>::quiet_NaN();
    whole.UpdateTemperature(100, invalid, false, false);
    assert(whole.Temperature() == 37);
}

int main()
{
    TestThresholdsAndRecovery();
    TestTimeStepAndDeath();
}
