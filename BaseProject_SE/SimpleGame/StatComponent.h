#pragma once

namespace tutorial
{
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
};
} // namespace tutorial
