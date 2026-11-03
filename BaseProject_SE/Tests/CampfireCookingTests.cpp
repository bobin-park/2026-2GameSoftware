#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace tutorial;

int main()
{
    Inventory bag;
    bag.SetFreshnessContext(0, 480);
    assert(bag.Add(ResourceItem::Banana, 2));
    assert(bag.Select(0, 0));
    HomeFacility fire;
    fire.kind = FacilityKind::Campfire;
    fire.fuelSeconds = 1;
    assert(!fire.Roast(bag) && bag.Count(ResourceItem::Banana) == 2);
    fire.fuelSeconds = 60;
    bag.SetFreshnessContext(1440, 480);
    assert(fire.Roast(bag));
    assert(fire.fuelSeconds == 58 && bag.Count(ResourceItem::Banana) == 1);
    assert(bag.Count(ResourceItem::RoastedBanana) == 1);
    assert(std::abs(bag.Freshness(1) - .25f) < 1e-6f);
    assert(ItemNutrition(ResourceItem::RoastedBanana).fullness >
           ItemNutrition(ResourceItem::Banana).fullness);
    assert(bag.Select(0, 1));
    assert(!fire.Roast(bag) && fire.fuelSeconds == 58);

    Inventory full;
    assert(full.Add(ResourceItem::Banana, 2));
    assert(full.Add(ResourceItem::Stone, 64 * 23));
    assert(full.Select(0, 0));
    assert(!fire.Roast(full) && full.Count(ResourceItem::Banana) == 2 && fire.fuelSeconds == 58);
    Inventory coconut;
    assert(coconut.Add(ResourceItem::Coconut, 1) && coconut.Select(0, 0));
    assert(fire.Roast(coconut) && coconut.Count(ResourceItem::RoastedCoconut) == 1);

    TimeWeatherState winter;
    winter.season = Season::Winter;
    winter.weather = SeasonalWeather::SevereCold;
    winter.temperatureCelsius = -8;
    StatComponent stats;
    stats.UpdateTemperature(10, winter, false, false);
    const double cold = stats.Temperature();
    stats.UpdateTemperature(4, winter, false, false, true);
    assert(stats.Temperature() > cold);
    stats.UpdateTemperature(4, winter, false, false, false);
    assert(stats.Temperature() < cold + 2);
    TimeWeatherState summer;
    summer.season = Season::Summer;
    summer.temperatureCelsius = 32;
    stats.ResetTemperature();
    stats.UpdateTemperature(20, summer, false, false, true);
    assert(stats.Temperature() > 40 && stats.health < 100);
    stats.UpdateTemperature(10, summer, false, false, false);
    assert(stats.Temperature() == 37);

    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    assert(level.inventory.Add(ResourceItem::CampfireKit, 1));
    for (int i = 0; i < Inventory::Capacity; ++i)
    {
        if (level.inventory.At(i).item == ResourceItem::CampfireKit)
        {
            assert(level.inventory.Select(i / 8, i % 8));
            break;
        }
    }
    level.pendingPlacement = ResourceItem::CampfireKit;
    bool placed = false;
    for (int i = 0; i < FirstLevel::CellCount; ++i)
    {
        const Vec3 site = level.CellCenter(i);
        world.player = site + Vec3{4, 0, 0};
        if (level.CanWalk(site + Vec3{2.5f, 0, 0}) && level.CanPlaceFacility(site, world.player))
        {
            placed = level.PlaceFacility(world, site);
            world.player = site + Vec3{2.5f, 0, 0};
            break;
        }
    }
    assert(placed);
    world.SynchronizeScene(false);
    assert(level.inventory.Add(ResourceItem::Banana, 1));
    for (int i = 0; i < Inventory::Capacity; ++i)
    {
        if (level.inventory.At(i).item == ResourceItem::Banana)
        {
            assert(level.inventory.Select(i / 8, i % 8));
            break;
        }
    }
    assert(level.InteractFacility(world));
    assert(level.home.facilities[0].fuelSeconds == 58);
    assert(level.inventory.Count(ResourceItem::RoastedBanana) == 1);
    assert(level.inventory.Add(ResourceItem::RoastedBanana, 2));
    assert(level.inventory.Add(ResourceItem::RoastedCoconut, 3));
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->inventory.Count(ResourceItem::RoastedBanana) == 3);
    assert(restored->firstLevel->inventory.Count(ResourceItem::RoastedCoconut) == 3);
    // v9's layout is unchanged; test an actual legacy payload without the new food IDs.
    World old;
    old.StartFirstLevel(42);
    assert(SaveSystem::Encode(old, bytes, error));
    std::string payload = bytes.substr(bytes.find('\n') + 1);
    const auto bossRecord = payload.find("grizzly ");
    payload.erase(bossRecord, payload.find('\n', bossRecord) - bossRecord + 1);
    const auto explorationRecord = payload.find("exploration ");
    payload.erase(explorationRecord, payload.find('\n', explorationRecord) - explorationRecord + 1);
    const std::string recipeHeader = "recipes " + std::to_string(CraftingSystem::Recipes().size()) + "\n";
    payload.replace(payload.find(recipeHeader), recipeHeader.size(), "recipes 16\n");
    for (std::size_t i = 16; i < CraftingSystem::Recipes().size(); ++i)
    {
        const std::string line = std::string(CraftingSystem::Recipes()[i].id) + "\n";
        payload.erase(payload.find(line), line.size());
    }
    std::uint64_t checksum = 14695981039346656037ull;
    for (unsigned char byte : payload)
    {
        checksum = (checksum ^ byte) * 1099511628211ull;
    }
    bytes = "ANIMAL_VILLAGE_SAVE 9 " + std::to_string(payload.size()) + " " + std::to_string(checksum) +
            "\n" + payload;
    assert(SaveSystem::Decode(bytes, settings, seconds, error));
    std::puts(
        "PASS: camp cooking transaction/full bag/freshness, winter warmth, summer heat and save v10/v9.");
}
