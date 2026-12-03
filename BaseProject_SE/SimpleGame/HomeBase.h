#pragma once
#include "HarvestableObject.h"
#include "TimeWeatherManager.h"
#include <vector>
#include <string>
#include <cmath>

namespace tutorial
{
enum class FacilityKind
{
    Storage,
    Cooking,
    Garden,
    Campfire,
    DryingRack,
    Decoration
};

struct HomeFacility
{
    static constexpr int StorageCapacity = 12;
    std::uint64_t id = 0;
    FacilityKind kind = FacilityKind::Storage;
    Vec3 position;
    ResourceItem decoration = ResourceItem::Count;
    Inventory storage;
    ResourceItem crop = ResourceItem::Count;
    double readyAt = 0;
    double fuelSeconds = 0;
    bool clayPot = false;

    bool PlacePot(Inventory& inventory)
    {
        if (kind != FacilityKind::Campfire || clayPot || inventory.Selected() != ResourceItem::ClayPot ||
            !inventory.RemoveSelected())
        {
            return false;
        }
        clayPot = true;
        return true;
    }

    bool TakePot(Inventory& inventory)
    {
        if (kind != FacilityKind::Campfire || !clayPot || !inventory.Add(ResourceItem::ClayPot, 1))
        {
            return false;
        }
        clayPot = false;
        return true;
    }

    bool Dry(Inventory& inventory, double now, double day)
    {
        if (kind != FacilityKind::DryingRack || !std::isfinite(now) || !std::isfinite(day) || day <= 0)
        {
            return false;
        }
        if (crop != ResourceItem::Count)
        {
            if (now < readyAt || !inventory.AddDried(crop))
            {
                return false;
            }
            crop = ResourceItem::Count;
            readyAt = 0;
            return true;
        }
        const auto item = inventory.Selected();
        if ((item != ResourceItem::Banana && item != ResourceItem::Mushroom &&
             item != ResourceItem::Seaweed) ||
            inventory.Freshness(inventory.SelectedIndex()) <= .25f || !inventory.RemoveSelected())
        {
            return false;
        }
        crop = item;
        readyAt = now + day * .5;
        return true;
    }

    bool Roast(Inventory& inventory)
    {
        if (kind != FacilityKind::Campfire || !std::isfinite(fuelSeconds) || fuelSeconds < 2 ||
            !inventory.RoastSelected())
        {
            return false;
        }
        fuelSeconds -= 2;
        return true;
    }

    bool Refuel(Inventory& inventory)
    {
        if (kind != FacilityKind::Campfire || !std::isfinite(fuelSeconds) || fuelSeconds < 0 ||
            fuelSeconds > 180 || !inventory.Remove(ResourceItem::Wood, 1))
        {
            return false;
        }
        fuelSeconds += 60;
        return true;
    }

    void Burn(double seconds)
    {
        if (kind == FacilityKind::Campfire && std::isfinite(seconds) && seconds > 0)
        {
            fuelSeconds = std::max(0., fuelSeconds - seconds);
        }
    }

    static double GrowthDays(ResourceItem item)
    {
        return item == ResourceItem::Banana ? 2 : item == ResourceItem::Coconut ? 3 : 0;
    }

    bool Ready(double now) const
    {
        return kind == FacilityKind::Garden && crop != ResourceItem::Count && std::isfinite(now) &&
               now >= readyAt;
    }

    bool Plant(Inventory& inventory, double now, double dayLength)
    {
        const ResourceItem seed = inventory.Selected();
        if (kind != FacilityKind::Garden || crop != ResourceItem::Count ||
            (seed != ResourceItem::Banana && seed != ResourceItem::Coconut) || !std::isfinite(now) ||
            now < 0 || now > 1e9 || !std::isfinite(dayLength) || dayLength < .01 || dayLength > 86400)
        {
            return false;
        }
        if (!inventory.RemoveSelected())
        {
            return false;
        }
        crop = seed;
        readyAt = now + dayLength * GrowthDays(seed);
        return true;
    }

    static ResourceItem SeasonalCrop(Season season)
    {
        return season == Season::Summer   ? ResourceItem::Banana
               : season == Season::Autumn ? ResourceItem::Coconut
                                          : ResourceItem::Count;
    }

    int HarvestCount(Season season) const
    {
        const int base = crop == ResourceItem::Banana ? 3 : crop == ResourceItem::Coconut ? 4 : 0;
        return base > 0 ? base + (SeasonalCrop(season) == crop ? 1 : 0) : 0;
    }

    bool Harvest(Inventory& inventory, double now, Season season = Season::Spring)
    {
        if (!Ready(now) || !inventory.Add(crop, HarvestCount(season)))
        {
            return false;
        }
        crop = ResourceItem::Count;
        readyAt = 0;
        return true;
    }

    std::string ActorName(std::uint32_t seed) const
    {
        return "home/" + std::to_string(seed) + "/" + std::to_string(id);
    }
};

inline bool IsBaseDecor(ResourceItem item)
{
    return item >= ResourceItem::WoodTile && item <= ResourceItem::SleepingBag;
}

inline bool IsFloorDecor(ResourceItem item)
{
    return item >= ResourceItem::WoodTile && item <= ResourceItem::StoneTile;
}

inline bool IsFenceDecor(ResourceItem item)
{
    return item >= ResourceItem::WoodFence && item <= ResourceItem::WovenFence;
}

inline bool IsFacilityKit(ResourceItem item)
{
    return IsBaseDecor(item) || item == ResourceItem::StorageKit || item == ResourceItem::CookingKit ||
           item == ResourceItem::GardenKit || item == ResourceItem::CampfireKit ||
           item == ResourceItem::DryingRackKit;
}

struct HomeBase
{
    static constexpr int MaximumUtilityFacilities = 16;
    static constexpr int MaximumFacilities = 128;
    std::vector<HomeFacility> facilities;
    std::uint64_t nextId = 1;

    HomeFacility* Find(std::uint64_t id)
    {
        for (auto& facility : facilities)
        {
            if (facility.id == id)
            {
                return &facility;
            }
        }
        return nullptr;
    }

    const HomeFacility* Find(std::uint64_t id) const
    {
        for (const auto& facility : facilities)
        {
            if (facility.id == id)
            {
                return &facility;
            }
        }
        return nullptr;
    }
};

struct StorageUILayout
{
    static constexpr int Left = 190, Top = 200, Width = 660, Height = 420;
    static constexpr int BagLeft = 220, ChestLeft = 540, GridTop = 310, Cell = 48, Columns = 6;
};
} // namespace tutorial
