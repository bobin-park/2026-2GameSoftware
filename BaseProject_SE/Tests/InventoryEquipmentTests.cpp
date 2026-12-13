#include "../SimpleGame/HarvestableObject.h"
#include "../SimpleGame/InventoryBarLayout.h"
#include "../SimpleGame/SaveSystem.h"
#include "../SimpleGame/FirstLevel.h"
#include <cassert>
#include <cstdio>
#include <limits>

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
    const auto compactPanel = InventoryBarLayout::PanelBounds(false);
    const auto expandedPanel = InventoryBarLayout::PanelBounds(true);
    const float panelShift = expandedPanel.y - compactPanel.y;
    for (int i = 0; i < Inventory::PlayerSlots; ++i)
    {
        const auto compact = InventoryBarLayout::Cell(i, true, false);
        const auto expanded = InventoryBarLayout::Cell(i, true, true);
        assert(compact.x == expanded.x && expanded.y - compact.y == panelShift &&
               compact.width == expanded.width);
    }
    for (int i = 0; i < 6; ++i)
    {
        const auto first = InventoryBarLayout::Cell(i, true, true);
        const auto second = InventoryBarLayout::Cell(11 + i, true, true);
        assert(first.x == second.x && first.width == second.width && first.height == second.height);
        assert(second.y - first.y == InventoryBarLayout::PanelRowStep);
    }
    for (int i = 7; i < 11; ++i)
    {
        const auto compact = InventoryBarLayout::Cell(i, true, false);
        const auto expanded = InventoryBarLayout::Cell(i, true, true);
        assert(compact.x == expanded.x && expanded.y - compact.y == panelShift + InventoryBarLayout::PanelRowStep);
    }
    for (int i = 0; i < InventoryBarLayout::VisibleSlots(true, true); ++i)
    {
        const auto slot = InventoryBarLayout::Cell(i, true, true);
        assert(InventoryBarLayout::Hit(slot.x + slot.width * .5f, slot.y + slot.height * .5f, true, true) == i);
    }
}

void TestSaveMigration()
{
    World world;
    world.StartFirstLevel(42, true);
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

void TestDragDrop()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    world.elapsed = 100;
    level.inventory.SetFreshnessContext(100, 480);
    assert(level.inventory.Add(ResourceItem::Banana, 12));
    const auto original = level.inventory.At(2);
    const auto rect = InventoryBarLayout::Cell(2);
    Input input;
    input.pointerValid = input.moveClicked = input.leftHeld = true;
    input.clickUIX = input.pointerUIX = rect.x + 20;
    input.clickUIY = input.pointerUIY = rect.y + 20;
    level.HandleInventoryInput(world, input);
    assert(level.dragSlot == 2 && !input.moveClicked);
    assert(level.inventory.Count(ResourceItem::Banana) == 12);
    input.leftHeld = false;
    input.leftReleased = true;
    input.pointerUIX = 700;
    input.pointerUIY = 560;
    input.cursorWorld = world.player;
    level.HandleInventoryInput(world, input);
    assert(level.dragSlot == -1 && level.inventory.Count(ResourceItem::Banana) == 0);
    assert(level.loot.size() == 1 && level.loot[0].contents.Count(ResourceItem::Banana) == 12);
    assert(level.loot[0].contents.At(0).freshUntil == original.freshUntil);
    assert(level.loot[0].remainingTime == 0);

    // Persistent dropped stacks survive the existing save format.
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->loot[0].contents.Count(ResourceItem::Banana) == 12);
    assert(!level.DropInventorySlot(world, 0, {std::numeric_limits<float>::quiet_NaN(), 0, 0}));
    assert(level.inventory.Count(ResourceItem::Wood) == 5);

    // Cancel outside the window; no item mutation.
    input = Input{};
    const auto wood = InventoryBarLayout::Cell(0);
    input.pointerValid = input.moveClicked = input.leftHeld = true;
    input.clickUIX = wood.x + 20;
    input.clickUIY = wood.y + 20;
    level.HandleInventoryDrag(world, input);
    assert(level.dragSlot == 0);
    input.Clear();
    level.HandleInventoryDrag(world, input);
    assert(level.dragSlot == -1 && level.inventory.Count(ResourceItem::Wood) == 5);

    input = Input{};
    input.pointerValid = input.moveClicked = input.leftHeld = true;
    input.clickUIX = input.pointerUIX = wood.x + 20;
    input.clickUIY = input.pointerUIY = wood.y + 20;
    level.HandleInventoryInput(world, input);
    input.leftHeld = false;
    input.leftReleased = true;
    level.HandleInventoryInput(world, input);
    assert(level.inventory.Selected() == ResourceItem::Wood); // A click still selects.

    input = Input{};
    input.pointerValid = input.moveClicked = input.leftHeld = true;
    input.clickUIX = wood.x + 20;
    input.clickUIY = wood.y + 20;
    level.HandleInventoryDrag(world, input);
    input.leftHeld = false;
    input.leftReleased = true;
    input.pointerUIX = 1100;
    input.pointerUIY = 100; // Releasing over the minimap cancels the drop.
    level.HandleInventoryDrag(world, input);
    assert(level.inventory.Count(ResourceItem::Wood) == 5 && level.loot.size() == 1);

    // Equipment loses its effect on drop, and keeps the remaining durability.
    assert(level.inventory.Add(ResourceItem::Axe, 1));
    assert(level.inventory.Select(0, 2));
    level.inventory.WearTool(ResourceItem::Wood);
    assert(level.DropInventorySlot(world, 20, world.player));
    assert(!level.inventory.Equipped(ResourceItem::Axe) && level.inventory.ValidPlayerLayout());
    assert(level.loot.back().contents.At(0).durability == 63);
    world.SynchronizeScene(false);
    input = Input{};
    input.pressed['r'] = true;
    world.Update(1.f / 60, input);
    assert(level.inventory.Count(ResourceItem::Banana) == 12);
    assert(level.inventory.Count(ResourceItem::Axe) == 1);
    level.loot.resize(256);
    assert(!level.DropInventorySlot(world, 0, world.player));
    assert(level.inventory.Count(ResourceItem::Wood) == 5);
}

void TestBagExpansion()
{
    World world;
    world.StartFirstLevel(42);
    auto& inventory = world.firstLevel->inventory;
    inventory = Inventory{};
    inventory.UsePlayerLayout();
    assert(inventory.Add(ResourceItem::FiberBag, 1));
    assert(inventory.OrdinaryCapacity() == 7);
    assert(inventory.Select(0, 0));
    assert(inventory.OrdinaryCapacity() == 13);
    assert(inventory.Add(ResourceItem::Axe, 13));
    assert(!inventory.Add(ResourceItem::Stone, 1));
    assert(!inventory.SelectEquipment(2));
    assert(!inventory.Remove(ResourceItem::FiberBag, 1));
    Inventory dropped;
    assert(!inventory.ExtractSlot(22, dropped));
    assert(inventory.ValidPlayerLayout());

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->inventory.OrdinaryCapacity() == 13);
    assert(restored->firstLevel->inventory.At(12).item == ResourceItem::Axe);
    for (bool panel : {false, true})
    {
        for (int i = 0; i < (panel ? 17 : 11); ++i)
        {
            const auto rect = InventoryBarLayout::Cell(i, panel, true);
            assert(InventoryBarLayout::Hit(rect.x + rect.width / 2, rect.y + rect.height / 2, panel, true) ==
                   i);
        }
    }
    assert(InventoryBarLayout::Cell(11, false, true).width == 0);
    assert(inventory.Select(0, 12));
    assert(inventory.Equipped(ResourceItem::Axe));
    assert(inventory.Remove(ResourceItem::Axe, 13));
    assert(inventory.SelectEquipment(2));
    assert(inventory.SelectEquipment(2));
    assert(inventory.OrdinaryCapacity() == 7 && inventory.ValidPlayerLayout());
}

int main()
{
    TestCapacityAndEquipment();
    TestIndependentSlotsAndDeath();
    TestLegacyOverflow();
    TestLayout();
    TestSaveMigration();
    TestDragDrop();
    TestBagExpansion();
    std::puts(
        "PASS: seven-slot capacity, equipment, migration, drag/drop, cancellation, save and R recovery");
}
