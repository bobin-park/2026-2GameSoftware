#pragma once
#include "SurvivalComponent.h"
#include <cstdint>
#include <limits>

namespace tutorial
{
struct TimeWeatherState;

// Core RPG progression. Equipment/inventory remain separate from base statistics.
class StatComponent
{
    friend class SaveSystem;

public:
    static constexpr int LevelStorageLimit = (std::numeric_limits<int>::max)() / 48;
    int level = 1;
    std::int64_t experience = 0;
    std::int64_t totalExperience = 0;
    int health = 100;
    SurvivalComponent survival;

    void UnlockAnimalTrait(unsigned species)
    {
        if (species < 4)
        {
            animalTraits |= 1u << species;
        }
    }

    bool HasAnimalTrait(unsigned species) const
    {
        return species < 4 && (animalTraits & (1u << species)) != 0;
    }

    int MaxHealth() const;
    int Attack() const;
    std::int64_t RequiredExperience() const;
    bool AddExperience(int amount);
    double Temperature() const;
    bool TemperatureDangerous() const;
    void ResetTemperature();
    int UpdateTemperature(double seconds,
                          const TimeWeatherState& climate,
                          bool heatProtected,
                          bool coldProtected,
                          bool nearCampfire = false,
                          bool rainProtected = false, bool owlCloak = false);

private:
    unsigned animalTraits = 0;
    double temperature = 37;
    double thermalTickProgress = 0;
};
} // namespace tutorial
