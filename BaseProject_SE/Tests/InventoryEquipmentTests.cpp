#include "../SimpleGame/HarvestableObject.h"
#include "../SimpleGame/InventoryBarLayout.h"
#include "../SimpleGame/SaveSystem.h"
#include "../SimpleGame/FirstLevel.h"
#include <cassert>
#include <cstdio>

using namespace tutorial;

void TestCapacityAndEquipment()
{
    Inventory inventory;
    inventory.UsePlayerLayout();
    assert(inventory.OrdinaryCapacity() == 7);
    assert(inventory.Add(ResourceItem::Axe, 7));
    assert(!inventory.Add(ResourceItem::Banana, 1));
    assert(!inventory.Select(0, 7) && !inventory.Select(1, 0));
    assert(inventory.Select(0, 0));
    assert(inventory.Equipped(ResourceItem::Axe));
    assert(inventory.Add(ResourceItem::Banana, 1));
    assert(inventory.Select(0, 0));
    inventory.WearTool(ResourceItem::Wood);
    assert(inventory.At(20).durability == 63);
    assert(inventory.Selected() == ResourceItem::Banana);
    assert(inventory.SelectEquipment(0));
    assert(!inventory.SelectEquipment(0)); // Full ordinary slots cannot silently discard equipment.
    assert(inventory.Remove(ResourceItem::Banana, 1));
    assert(inventory.SelectEquipment(0));
    assert(!inventory.Equipped(ResourceItem::Axe));
    assert(inventory.ValidPlayerLayout());
}

void TestIndependentSlotsAndDeath()
{
    Inventory inventory;
    inventory.UsePlayerLayout();
    const ResourceItem gear[] = {ResourceItem::Axe,
                                 ResourceItem::Torch,
                                 ResourceItem::FiberBag,
                                 ResourceItem::WinterCoat};
    for (int i = 0; i < 4; ++i)
    {
        assert(inventory.Add(gear[i], 1));
        assert(inventory.Select(0, 0));
        assert(inventory.At(20 + i).item == gear[i]);
    }
    assert(inventory.CarryLimit(ResourceItem::Wood) == 128);
    assert(inventory.Add(ResourceItem::Banana, 3));
    assert(inventory.Select(0, 0));
    inventory.UpdateTorch(2);
    assert(inventory.At(21).durability == 118);
    assert(inventory.Selected() == ResourceItem::Banana);
    assert(inventory.ValidPlayerLayout());
    Inventory dropped = inventory.TakeAll();
    assert(inventory.Empty() && inventory.ValidPlayerLayout());
    assert(inventory.OrdinaryCapacity() == 7 && dropped.OrdinaryCapacity() == 24);
    for (int i = 0; i < 24; ++i)
    {
        if (dropped.At(i).count > 0)
        {
            assert(dropped.TransferSlotTo(i, inventory));
        }
    }
    assert(dropped.Empty());
    for (auto item : gear)
    {
        assert(inventory.Count(item) == 1);
    }
    assert(inventory.Count(ResourceItem::Banana) == 3);
}

void TestLegacyOverflow()
{
    Inventory legacy;
    legacy.SetFreshnessContext(100, 480);
    assert(legacy.Add(ResourceItem::Banana, 64));
    assert(legacy.Add(ResourceItem::Axe, 23));
    assert(legacy.Select(0, 1));
    const auto freshness = legacy.At(0).freshUntil;
    Inventory overflow = legacy.UsePlayerLayout(true);
    assert(legacy.ValidPlayerLayout());
    assert(legacy.Count(ResourceItem::Axe) == 7);
    assert(overflow.Count(ResourceItem::Axe) == 16);
    assert(legacy.Count(ResourceItem::Banana) == 64 && legacy.At(0).freshUntil == freshness);
    assert(overflow.At(23).item == ResourceItem::Axe);
    assert(!overflow.PlayerLayout());
    assert(legacy.UsePlayerLayout().Empty());
}

void TestLayout()
{
    for (bool panel : {false, true})
    {
        for (int i = 0; i < 11; ++i)
        {
            auto rect = InventoryBarLayout::Cell(i, panel);
            assert(InventoryBarLayout::Hit(rect.x + rect.width / 2, rect.y + rect.height / 2, panel) == i);
            assert(InventoryBarLayout::ItemIndex(i) == (i < 7 ? i : i + 13));
        }
        assert(InventoryBarLayout::Hit(0, 0, panel) == -1);
    }
}

void TestSaveMigration()
{
    World world;
    world.StartFirstLevel(42);
    auto& inventory = world.firstLevel->inventory;
    inventory = Inventory{}; // Construct the former 24-slot payload.
    assert(inventory.Add(ResourceItem::Axe, 24));
    assert(inventory.Select(0, 0));
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    bytes.replace(20, 2, "14"); // v14 and v15 carry the same 24 physical slot records.
    TimeWeatherSettings settings;
    double seconds = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded);
    auto& level = *loaded->firstLevel;
    assert(level.inventory.ValidPlayerLayout());
    assert(level.inventory.Count(ResourceItem::Axe) == 8);
    assert(level.loot.size() == 1 && level.loot[0].deathDrop);
    assert(level.loot[0].contents.Count(ResourceItem::Axe) == 16);
    assert(SaveSystem::Encode(*loaded, bytes, error));
    auto again = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(again && again->firstLevel->inventory.ValidPlayerLayout());
    assert(again->firstLevel->inventory.Count(ResourceItem::Axe) == 8);
    assert(again->firstLevel->loot[0].contents.Count(ResourceItem::Axe) == 16);
}

int main()
{
    TestCapacityAndEquipment();
    TestIndependentSlotsAndDeath();
    TestLegacyOverflow();
    TestLayout();
    TestSaveMigration();
    std::puts("PASS: seven-slot capacity, equipment, death recovery, legacy overflow and UI hit layout");
}
