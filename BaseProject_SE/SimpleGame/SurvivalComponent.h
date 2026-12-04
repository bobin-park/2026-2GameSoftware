#pragma once
#include <algorithm>
#include <cmath>

namespace tutorial
{
// Small standalone survival model. The caller controls pause/tutorial/death time ownership.
class SurvivalComponent
{
    friend class SaveSystem;

public:
    static constexpr double DamageInterval = 20.0;
    static constexpr int DamagePerTick = 5;

    double Fullness() const
    {
        return fullness;
    }

    void Reset()
    {
        fullness = 100;
        healthTickProgress = 0;
    }

    void Feed(double amount)
    {
        if (std::isfinite(amount) && amount > 0)
        {
            const bool wasHungry = fullness <= LowFullness;
            fullness = std::min(100.0, fullness + amount);
            if (wasHungry && fullness > LowFullness)
            {
                healthTickProgress = 0;
            }
        }
    }

    bool CanSprint() const
    {
        return fullness > LowFullness;
    }

    // Positive values deal damage. Negative values restore health.
    int Update(double seconds, int health, bool running = false, int maxHealth = 0,
               bool thermalDanger = false)
    {
        if (!std::isfinite(seconds) || seconds <= 0 || health <= 0)
        {
            return 0;
        }

        const double before = fullness;
        const double depletion = running ? .25 : .125;
        fullness = std::max(0.0, before - seconds * depletion);

        constexpr double recoveryFullness = 97.0;
        const bool hungry = fullness <= LowFullness;
        if (hungry && thermalDanger)
        {
            healthTickProgress = 0;
            return 0;
        }
        const bool recovering = before >= recoveryFullness && health < maxHealth;
        const double hungryTime = hungry ? seconds - std::max(0.0, (before - LowFullness) / depletion) : 0.0;
        const double recoveryTime = recovering ? std::min(seconds, (before - recoveryFullness) / depletion) : 0.0;
        if (before > LowFullness && (hungry || !recovering))
        {
            healthTickProgress = 0;
        }
        const double interval = hungry ? DamageInterval : 10.0;
        const double progress = healthTickProgress + (hungry ? hungryTime : recoveryTime) / interval;
        const double ticks = std::floor(progress + 1e-8);
        healthTickProgress = hungry || (recovering && fullness >= recoveryFullness)
                                 ? std::max(0.0, progress - ticks) : 0.0;
        if (hungry)
        {
            return static_cast<int>(std::min(double(health), ticks * DamagePerTick));
        }
        return recovering ? -static_cast<int>(std::min(double(maxHealth - health), ticks * 5)) : 0;
    }
private:
    static constexpr double LowFullness = 10.0;
    double fullness = 100;
    double healthTickProgress = 0;
};
} // namespace tutorial
