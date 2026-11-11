#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include "../SimpleGame/TailAnimation.h"
#include <cassert>
#include <limits>
#include <cstdio>

using namespace tutorial;

int Find(const Inventory& inventory, ResourceItem item)
{
    for (int i = 0; i < Inventory::Capacity; ++i)
    {
        if (inventory.At(i).item == item)
        {
            return i;
        }
    }
    return -1;
}

int main()
{
    Inventory inventory;
    assert(inventory.Add(ResourceItem::Wood, 30));
    assert(inventory.Add(ResourceItem::Stone, 20));
    assert(inventory.Add(ResourceItem::Seaweed, 5));
    assert(CraftingSystem::Recipes().size() == 24);
    assert(CraftingSystem::Craft(inventory, 14));
    assert(CraftingSystem::Craft(inventory, 15));
    const int torch = Find(inventory, ResourceItem::Torch);
    assert(torch >= 0 && inventory.Select(torch / 8, torch % 8));
    inventory.UpdateTorch(.25f);
    assert(inventory.At(torch).durability == 120);
    inventory.UpdateTorch(.75f);
    assert(inventory.At(torch).durability == 119);
    inventory.UpdateTorch(std::numeric_limits<float>::quiet_NaN());
    inventory.UpdateTorch(-1);
    assert(inventory.At(torch).durability == 119);
    const int wood = Find(inventory, ResourceItem::Wood);
    assert(inventory.Select(wood / 8, wood % 8));
    inventory.UpdateTorch(10);
    assert(inventory.At(torch).durability == 119);
    HomeFacility camp;
    camp.kind = FacilityKind::Campfire;
    assert(camp.Refuel(inventory) && camp.fuelSeconds == 60);
    assert(camp.Refuel(inventory) && camp.Refuel(inventory) && camp.Refuel(inventory));
    const int before = inventory.Count(ResourceItem::Wood);
    assert(camp.fuelSeconds == 240 && !camp.Refuel(inventory));
    assert(inventory.Count(ResourceItem::Wood) == before);
    camp.Burn(std::numeric_limits<double>::quiet_NaN());
    camp.Burn(-1);
    assert(camp.fuelSeconds == 240);
    camp.Burn(300);
    assert(camp.fuelSeconds == 0 && camp.kind == FacilityKind::Campfire);
    assert(camp.Refuel(inventory));

    World world;
    world.StartFirstLevel(42, true);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    level.inventory = inventory;
    const int kit = Find(level.inventory, ResourceItem::CampfireKit);
    assert(level.inventory.Select(kit / 8, kit % 8));
    level.pendingPlacement = ResourceItem::CampfireKit;
    bool placed = false;
    for (int i = 0; i < FirstLevel::CellCount; ++i)
    {
        const auto site = level.CellCenter(i);
        world.player = site + Vec3{4, 0, 0};
        if (level.CanWalk(world.player) && level.CanPlaceFacility(site, world.player))
        {
            placed = level.PlaceFacility(world, site);
            break;
        }
    }
    assert(placed && level.home.facilities.size() == 1 && level.home.facilities[0].fuelSeconds == 60);
    const int held = Find(level.inventory, ResourceItem::Torch);
    assert(level.inventory.Select(held / 8, held % 8));
    world.SynchronizeScene(false);
    const auto* actor = world.scene.Find("player/tail/torch");
    assert(actor && world.scene.IsActive(actor->Id()));
    const auto grip = TailTorchGrip({1, 2, 3}, {1, 0, 0}, {0, 1, 0});
    assert(std::abs(grip.x - 1.51f) < 1e-5f && std::abs(grip.y - 2.26f) < 1e-5f);
    const auto mirroredGrip = TailTorchGrip({-1, 2, 3}, {-1, 0, 0}, {0, 1, 0});
    assert(std::abs(grip.x + mirroredGrip.x) < 1e-5f);
    assert(std::abs(grip.y - mirroredGrip.y) < 1e-5f);
    level.inventory.UpdateTorch(.25f);
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    assert(bytes.find("ANIMAL_VILLAGE_SAVE 13 ") == 0);
    TimeWeatherSettings settings;
    double time = 0;
    auto restored = SaveSystem::Decode(bytes, settings, time, error);
    assert(restored && error.empty());
    auto& copy = *restored->firstLevel;
    assert(copy.home.facilities.size() == 1 && copy.home.facilities[0].fuelSeconds == 60);
    assert(copy.inventory.Equipped(ResourceItem::Torch));
    copy.inventory.UpdateTorch(.75f);
    assert(copy.inventory.At(held).durability == 118);
    Input input;
    copy.Update(*restored, input, 10);
    assert(copy.home.facilities[0].fuelSeconds == 60 && copy.inventory.At(held).durability == 118);
    restored->paused = false;
    copy.Update(*restored, input, 1);
    assert(copy.home.facilities[0].fuelSeconds == 59 && copy.inventory.At(held).durability == 117);
    copy.inventory.UpdateTorch(120);
    restored->SynchronizeScene(false);
    assert(!copy.inventory.Equipped(ResourceItem::Torch));
    assert(!restored->ActorActive("player/tail/torch"));
    std::puts(
        "PASS: fire crafting, camp placement/refuel/burn, tail anchor, torch selection/expiry, pause and v10 save.");
}
