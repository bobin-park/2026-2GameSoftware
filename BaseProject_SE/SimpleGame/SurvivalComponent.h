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
    double Fullness() const
    {
        return fullness;
    }

    void Reset()
    {
        fullness = 100;
        pendingDamage = 0;
    }

    void Feed(double amount)
    {
        if (std::isfinite(amount) && amount > 0)
        {
            fullness = std::min(100.0, fullness + amount);
            pendingDamage = 0;
        }
    }

    int Update(double seconds, int health)
    {
        if (!std::isfinite(seconds) || seconds <= 0 || health <= 0)
        {
            return 0;
        }
        constexpr double depletion = .125;
        const double fedTime = std::min(seconds, fullness / depletion);
        fullness = std::max(0.0, fullness - seconds * depletion);
        const double damage = std::min(double(health), pendingDamage + seconds - fedTime);
        const int applied = std::min(health, int(std::floor(damage + 1e-8)));
        pendingDamage = std::max(0.0, damage - applied);
        return applied;
    }

private:
    double fullness = 100;
    double pendingDamage = 0;
};
} // namespace tutorial
