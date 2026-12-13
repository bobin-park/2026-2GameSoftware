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

inline bool IsPottedFlower(ResourceItem item)
{
    return item == ResourceItem::NightFlower;
}

struct HomeFacility
{
    static constexpr int StorageCapacity = 12;
    static constexpr int ShelfCapacity = 3;
    static constexpr float TeaTableTop = .47f;
    std::uint64_t id = 0;
    FacilityKind kind = FacilityKind::Storage;
    Vec3 position;
    int quarterTurns = 0;
    bool gateOpen = false;
    ResourceItem decoration = ResourceItem::Count;
    ResourceItem flower = ResourceItem::Count;
    Inventory storage;
    ResourceItem crop = ResourceItem::Count;
    double readyAt = 0;
    double fuelSeconds = 0;
    bool clayPot = false;

    int DisplayCapacity() const
    {
        return decoration == ResourceItem::WoodenShelf ? ShelfCapacity
             : decoration == ResourceItem::TeaTable ? 1 : 0;
    }

    bool AcceptsDisplayItem(ResourceItem item) const
    {
        return decoration != ResourceItem::TeaTable || item == ResourceItem::Banana ||
               item == ResourceItem::Coconut || item == ResourceItem::NightFlowerTea ||
               item == ResourceItem::HoneyNightFlowerTea;
    }

    bool HasStorage() const
    {
        return kind == FacilityKind::Storage || decoration == ResourceItem::LowCabinet;
    }

    bool PlantFlower(Inventory& inventory)
    {
        const auto selected = inventory.Selected();
        if (decoration != ResourceItem::FlowerPot || flower != ResourceItem::Count || !IsPottedFlower(selected) ||
            !inventory.RemoveSelected())
        {
            return false;
        }
        flower = selected;
        return true;
    }

    bool TakeFlower(Inventory& inventory)
    {
        if (decoration != ResourceItem::FlowerPot || !IsPottedFlower(flower) || !inventory.Add(flower, 1))
        {
            return false;
        }
        flower = ResourceItem::Count;
        return true;
    }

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

inline bool IsDiningTable(ResourceItem item)
{
    return item >= ResourceItem::WoodDiningTable && item <= ResourceItem::PearlDiningTable;
}

inline bool IsDiningFurniture(ResourceItem item)
{
    return IsDiningTable(item) || item == ResourceItem::WoodenChair;
}

inline Vec3 DiningFurnitureHalfSize(ResourceItem item, int quarterTurns = 0)
{
    const Vec3 size = IsDiningTable(item) ? Vec3{.95f, 0, .60f} : Vec3{.38f, 0, .38f};
    return quarterTurns % 2 ? Vec3{size.z, 0, size.x} : size;
}

inline bool IsSofa(ResourceItem item)
{
    return item == ResourceItem::SingleSofa || item == ResourceItem::DoubleSofa;
}

inline bool IsSeat(ResourceItem item)
{
    return item == ResourceItem::WoodenChair || IsSofa(item) || item == ResourceItem::RockingChair;
}

inline bool IsLoungeFurniture(ResourceItem item)
{
    return IsSofa(item) || item == ResourceItem::RockingChair || item == ResourceItem::TeaTable;
}

inline Vec3 LoungeFurnitureHalfSize(ResourceItem item)
{
    if (item == ResourceItem::TeaTable)
    {
        return {.58f, 0, .36f};
    }
    if (item == ResourceItem::RockingChair)
    {
        return {.42f, 0, .55f};
    }
    return {item == ResourceItem::DoubleSofa ? .87f : .50f, 0, .43f};
}

struct FurnitureDimensions
{
    float scale = 1.f;
    Vec3 meshHalfSize{};
    float meshHeight = 0.f;
    float seatHeight = 0.f;

    Vec3 HalfSize(int quarterTurns = 0) const
    {
        const Vec3 size{meshHalfSize.x * scale, 0.f, meshHalfSize.z * scale};
        return quarterTurns % 2 ? Vec3{size.z, 0.f, size.x} : size;
    }

    constexpr float Height() const { return meshHeight * scale; }
    constexpr float SeatHeight() const { return seatHeight * scale; }
};

// Measured bounds of the shared models used in both player bases and settlements.
inline FurnitureDimensions SurvivalFacilitySize(FacilityKind kind)
{
    switch (kind)
    {
    case FacilityKind::Storage: return {2.6f, {.475f, 0, .32f}, .62f};
    case FacilityKind::Cooking: return {2.6f, {.475f, 0, .29f}, .86f};
    case FacilityKind::Garden: return {2.6f, {.475f, 0, .34f}, .33f};
    case FacilityKind::Campfire: return {2.6f, {.50f, 0, .495f}, .23f};
    case FacilityKind::DryingRack: return {2.6f, {.475f, 0, .225f}, .95f};
    default: return {};
    }
}

constexpr float InstalledClayPotScale = 1.6f;

// Mesh extents are measured from the shipped decor meshes in world coordinates.
// Tiles and fences keep their two-unit grid pitch.
inline FurnitureDimensions FurnitureSize(ResourceItem item)
{
    switch (item)
    {
    case ResourceItem::Bed:
        return {1.95f, {.62f, 0.f, .92f}, .98f};
    case ResourceItem::Tent:
        return {1.85f, {.97f, 0.f, .94f}, 1.17f};
    case ResourceItem::SleepingBag:
        return {2.00f, {.43f, 0.f, .89f}, .25f};
    case ResourceItem::FlowerPot:
        return {1.30f, {.39f, 0.f, .39f}, .52f};
    case ResourceItem::WoodenShelf:
        return {1.50f, {.74f, 0.f, .36f}, 1.51f};
    case ResourceItem::LowCabinet:
        return {1.55f, {.78f, 0.f, .38f}, .67f};
    case ResourceItem::WoodDiningTable:
    case ResourceItem::MarbleDiningTable:
    case ResourceItem::PearlDiningTable:
        return {1.65f, {.95f, 0.f, .58f}, .92f};
    case ResourceItem::WoodenChair:
        return {1.75f, {.36f, 0.f, .34f}, 1.02f, .52f};
    case ResourceItem::SingleSofa:
        return {1.70f, {.49f, 0.f, .41f}, .82f, .46f};
    case ResourceItem::DoubleSofa:
        return {1.70f, {.86f, 0.f, .41f}, .82f, .46f};
    case ResourceItem::RockingChair:
        return {1.70f, {.39f, 0.f, .55f}, 1.13f, .53f};
    case ResourceItem::TeaTable:
        return {1.55f, {.57f, 0.f, .35f}, HomeFacility::TeaTableTop};
    default:
        return {};
    }
}

inline bool IsBaseDecor(ResourceItem item)
{
    return (item >= ResourceItem::WoodTile && item <= ResourceItem::SleepingBag) ||
           item == ResourceItem::MosaicTile || item == ResourceItem::FlowerPot ||
           item == ResourceItem::ShellInlayTile || item == ResourceItem::TealGlazedTile ||
           item == ResourceItem::WoodenShelf || item == ResourceItem::WoodenGate || item == ResourceItem::LowCabinet ||
           IsDiningFurniture(item) || IsLoungeFurniture(item);
}

inline bool IsFloorDecor(ResourceItem item)
{
    return (item >= ResourceItem::WoodTile && item <= ResourceItem::StoneTile) || item == ResourceItem::MosaicTile ||
           item == ResourceItem::ShellInlayTile || item == ResourceItem::TealGlazedTile;
}

inline bool IsFenceDecor(ResourceItem item)
{
    return (item >= ResourceItem::WoodFence && item <= ResourceItem::WovenFence) || item == ResourceItem::WoodenGate;
}

inline bool IsRotatableDecor(ResourceItem item)
{
    return IsBaseDecor(item) && !IsFloorDecor(item);
}

inline float DecorYaw(int quarterTurns)
{
    return quarterTurns * 1.57079632679f;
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
    static constexpr float DecorGridStep = 2.f;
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
