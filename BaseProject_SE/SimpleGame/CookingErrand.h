#pragma once
#include "HarvestableObject.h"

namespace tutorial
{
enum class CookingErrandStage
{
    Available,
    Active,
    Completed
};

// Persistent one-shot state. Reach, dialogue and rewards belong to the caller.
struct CookingErrand
{
    CookingErrandStage stage = CookingErrandStage::Available;
    int issuer = -1;
    static constexpr int ExperienceReward = 40;
    static constexpr int GoldReward = 8;
    static constexpr int AffectionReward = 15;

    static const char* Id()
    {
        return "resident.cooking_first_meal";
    }

    bool Completed() const
    {
        return stage == CookingErrandStage::Completed;
    }

    bool Accept(int resident)
    {
        if (stage != CookingErrandStage::Available || resident < 0)
        {
            return false;
        }
        issuer = resident;
        stage = CookingErrandStage::Active;
        return true;
    }

    bool Deliver(int resident, Inventory& inventory)
    {
        if (stage != CookingErrandStage::Active || resident != issuer)
        {
            return false;
        }
        Inventory next = inventory;
        if (!next.Remove(ResourceItem::WarmMeal, 1))
        {
            return false;
        }
        inventory = next;
        stage = CookingErrandStage::Completed;
        return true;
    }
};
} // namespace tutorial
