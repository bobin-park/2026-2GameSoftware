#pragma once

namespace tutorial
{
struct TimeWeatherState;

// Core RPG progression. Equipment/inventory remain separate from base statistics.
class StatComponent
{
public:
    int level = 1;
    int experience = 0;
    int totalExperience = 0;
    int health = 100;
    int MaxHealth() const;
    int Attack() const;
    int RequiredExperience() const;
    bool AddExperience(int amount);
    double Temperature() const;
    bool TemperatureDangerous() const;
    void ResetTemperature();
    int UpdateTemperature(double seconds,
                          const TimeWeatherState& climate,
                          bool heatProtected,
                          bool coldProtected);

private:
    double temperature = 37;
    double pendingThermalDamage = 0;
};
} // namespace tutorial
