#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include <cassert>
#include <cmath>

using namespace tutorial;

namespace
{
void Select(Inventory& inventory, ResourceItem item)
{
    for (int i = 0; i < Inventory::Capacity; ++i)
    {
        if (inventory.At(i).item == item)
        {
            assert(inventory.Select(i / 8, i % 8));
            return;
        }
    }
    assert(false);
}

void TestRecipesAndBag()
{
    Inventory inventory;
    assert(inventory.Add(ResourceItem::PlantFiber, 3));
    assert(CraftingSystem::Craft(inventory, 16));
    assert(inventory.Count(ResourceItem::PlantFiber) == 0);
    assert(inventory.Count(ResourceItem::Rope) == 1);
    assert(!CraftingSystem::Craft(inventory, 17));
    assert(inventory.Count(ResourceItem::Rope) == 1);
    assert(inventory.Add(ResourceItem::FiberBag, 1));
    assert(inventory.Add(ResourceItem::Clay, 128));
    Select(inventory, ResourceItem::Clay);
    assert(inventory.At(inventory.SelectedIndex()).count == 128);
    assert(inventory.Remove(ResourceItem::FiberBag, 1));
    assert(inventory.Count(ResourceItem::Clay) == 128);

    Inventory soup;
    assert(soup.Add(ResourceItem::Mushroom, 2));
    assert(soup.Add(ResourceItem::Seaweed, 2));
    assert(!CraftingSystem::Craft(soup, 21, true));
    assert(soup.Count(ResourceItem::Mushroom) == 2);
    assert(soup.Add(ResourceItem::ClayPot, 1));
    assert(!CraftingSystem::Craft(soup, 21, false));
    assert(CraftingSystem::Craft(soup, 21, true));
    assert(soup.Count(ResourceItem::ClayPot) == 1);
    assert(soup.Count(ResourceItem::MushroomSoup) == 1);
}

void TestFoodSelectionAndEating()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    level.stats.health = 50;
    assert(level.inventory.Add(ResourceItem::Banana, 3));
    Input input;
    input.pressed['3'] = true;
    level.HandleInventoryInput(world, input);
    level.Update(world, input, 0);
    assert(level.inventory.Selected() == ResourceItem::Banana);
    assert(level.inventory.Count(ResourceItem::Banana) == 3 && level.stats.health == 50);
    world.journal = true;
    input.Clear();
    input.pressed['e'] = true;
    level.Update(world, input, 0);
    assert(level.inventory.Count(ResourceItem::Banana) == 2 && level.stats.health == 70);
    world.journal = false;
    input.Clear();
    input.pressed['e'] = true;
    input.sprintHeld = true;
    level.Update(world, input, 0);
    assert(level.inventory.Count(ResourceItem::Banana) == 2 && level.stats.health == 70);
    input.Clear();
    input.pressed['e'] = true;
    level.Update(world, input, 0);
    assert(level.inventory.Count(ResourceItem::Banana) == 1 && level.stats.health == 90);
    level.stats.health = level.stats.MaxHealth();
    level.stats.survival.Reset();
    assert(level.EatSelectedFood());
    assert(level.inventory.Count(ResourceItem::Banana) == 1);
}

void TestCampfirePot()
{
    HomeFacility campfire;
    campfire.kind = FacilityKind::Campfire;
    campfire.fuelSeconds = 45;
    Inventory inventory;
    assert(inventory.Add(ResourceItem::ClayPot, 1));
    Select(inventory, ResourceItem::ClayPot);
    assert(campfire.PlacePot(inventory));
    assert(campfire.clayPot && inventory.Count(ResourceItem::ClayPot) == 0);
    assert(!campfire.PlacePot(inventory));
    assert(inventory.Add(ResourceItem::Mushroom, 2));
    assert(inventory.Add(ResourceItem::Seaweed, 2));
    assert(!CraftingSystem::Craft(inventory, 21, false, true));
    assert(CraftingSystem::Craft(inventory, 21, true, true));
    assert(inventory.Count(ResourceItem::MushroomSoup) == 1);
    assert(campfire.clayPot && inventory.Count(ResourceItem::ClayPot) == 0);
    Inventory full;
    assert(full.Add(ResourceItem::Pickaxe, Inventory::Capacity));
    assert(!campfire.TakePot(full) && campfire.clayPot);
    assert(campfire.TakePot(inventory));
    assert(!campfire.TakePot(inventory));
    assert(inventory.Count(ResourceItem::ClayPot) == 1);
    Select(inventory, ResourceItem::ClayPot);
    inventory.Deselect();
    assert(inventory.Selected() == ResourceItem::Count);

    World original;
    original.StartFirstLevel(42);
    auto& level = *original.firstLevel;
    campfire.id = level.home.nextId++;
    level.intro.stage = 8;
    level.intro.speaking = false;
    campfire.clayPot = true;
    bool placed = false;
    for (int i = 0; i < FirstLevel::CellCount; ++i)
    {
        const Vec3 position = level.CellCenter(i);
        if (level.CanPlaceFacility(position, original.player))
        {
            campfire.position = position;
            placed = true;
            break;
        }
    }
    assert(placed);
    level.home.facilities.push_back(campfire);
    std::string bytes, error;
    assert(SaveSystem::Encode(original, bytes, error));
    TimeWeatherSettings settings;
    double calendar = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, calendar, error);
    assert(loaded && loaded->firstLevel->home.facilities[0].clayPot);
    assert(loaded->firstLevel->home.facilities[0].fuelSeconds == 45);

    // A v13 campfire has only fuel, so old saves must default to no mounted pot.
    auto payload = bytes.substr(bytes.find('\n') + 1);
    const auto fuel = payload.find("\n45 1\n");
    assert(fuel != std::string::npos);
    payload.replace(fuel, 6, "\n45\n");
    std::uint64_t hash = 14695981039346656037ull;
    for (unsigned char byte : payload)
    {
        hash = (hash ^ byte) * 1099511628211ull;
    }
    const std::string legacy = "ANIMAL_VILLAGE_SAVE 13 " + std::to_string(payload.size()) + " " +
                               std::to_string(hash) + "\n" + payload;
    loaded = SaveSystem::Decode(legacy, settings, calendar, error);
    assert(loaded && !loaded->firstLevel->home.facilities[0].clayPot);
}

void TestDryingAndSave()
{
    World original;
    original.StartFirstLevel(42);
    auto& level = *original.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    level.discoveryMask = 31;
    assert(level.inventory.Add(ResourceItem::Mushroom, 1));
    Select(level.inventory, ResourceItem::Mushroom);
    HomeFacility rack;
    rack.id = level.home.nextId++;
    rack.kind = FacilityKind::DryingRack;
    bool placed = false;
    for (int i = 0; i < FirstLevel::CellCount; ++i)
    {
        const auto position = level.CellCenter(i);
        if (level.CanPlaceFacility(position, original.player))
        {
            rack.position = position;
            placed = true;
            break;
        }
    }
    assert(placed);
    assert(rack.Dry(level.inventory, 0, 480));
    assert(!rack.Dry(level.inventory, 239, 480));
    level.home.facilities.push_back(rack);
    std::string bytes, error;
    assert(SaveSystem::Encode(original, bytes, error));
    TimeWeatherSettings settings;
    double calendar = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, calendar, error);
    assert(loaded);
    auto& restored = *loaded->firstLevel;
    assert(restored.discoveryMask == 31);
    assert(restored.home.facilities[0].kind == FacilityKind::DryingRack);
    assert(restored.home.facilities[0].crop == ResourceItem::Mushroom);
    Inventory full;
    assert(full.Add(ResourceItem::Pickaxe, Inventory::Capacity));
    assert(!restored.home.facilities[0].Dry(full, 240, 480));
    assert(restored.home.facilities[0].crop == ResourceItem::Mushroom);
    restored.inventory.SetFreshnessContext(240, 480);
    assert(restored.home.facilities[0].Dry(restored.inventory, 240, 480));
    Select(restored.inventory, ResourceItem::Mushroom);
    assert(restored.inventory.At(restored.inventory.SelectedIndex()).freshSpan == 2880);
    assert(restored.home.facilities[0].crop == ResourceItem::Count);
}

void TestClimateAndGathering()
{
    auto& clock = TimeWeatherManager::Instance();
    assert(clock.Restore({480, 3}, 240));
    const float noon = clock.State().temperatureCelsius;
    assert(clock.Restore({480, 3}, 0));
    assert(std::abs(noon - clock.State().temperatureCelsius - 14) < .001f);
    assert(clock.Restore({480, 3}, 300));
    assert(clock.State().raining);
    StatComponent wet, protectedStats;
    wet.UpdateTemperature(10, clock.State(), false, false, false, false);
    protectedStats.UpdateTemperature(10, clock.State(), false, false, false, true);
    assert(wet.Temperature() < protectedStats.Temperature());
    Inventory inventory;
    assert(!inventory.CanHarvest(ResourceItem::Resin));
    assert(inventory.Add(ResourceItem::Axe, 1));
    Select(inventory, ResourceItem::Axe);
    assert(inventory.CanHarvest(ResourceItem::Resin));
    assert(inventory.Add(ResourceItem::RainCover, 1));
    Select(inventory, ResourceItem::RainCover);
    assert(inventory.ProtectsFromRain());
    inventory.UpdateProtection(10, 18, false, true);
    assert(inventory.At(inventory.WornIndex()).durability == 119);
}

void TestStreamResources()
{
    SceneGraph scene;
    const auto root = scene.Create("actors").Id();
    InfiniteWorldManager manager;
    manager.Reset(42);
    const Vec3 origin{-100, 0, -100};
    for (int i = 0; i < 32; ++i)
    {
        manager.Update(origin, scene, root);
    }
    unsigned found = 0;
    std::string target;
    Vec3 position;
    for (const auto& chunk : manager.Chunks())
    {
        for (const auto& resource : chunk.second.resources)
        {
            const auto item = resource.harvest.Item();
            if (item >= ResourceItem::PlantFiber && item <= ResourceItem::Resin &&
                !resource.harvest.Depleted())
            {
                found |= 1u << (int(item) - int(ResourceItem::PlantFiber));
                if (item == ResourceItem::PlantFiber)
                {
                    target = resource.id;
                    position = resource.harvest.position;
                }
            }
        }
    }
    assert(found == 13 && !target.empty());
    Inventory inventory;
    StatComponent stats;
    assert(manager.Harvest(target, position + Vec3{0, 0, 1.5f}, position, 1, 999, stats, inventory, scene) ==
           HarvestResult::Collected);
    for (int i = 0; i < 32; ++i)
    {
        manager.Update({3000, 0, 3000}, scene, root);
    }
    assert(scene.Find(target) == nullptr);
    for (int i = 0; i < 32; ++i)
    {
        manager.Update(origin, scene, root);
    }
    assert(scene.Find(target) && !scene.IsActive(scene.Find(target)->Id()));
}
} // namespace

int main()
{
    TestFoodSelectionAndEating();
    TestCampfirePot();
    TestRecipesAndBag();
    TestDryingAndSave();
    TestClimateAndGathering();
    TestStreamResources();
}
