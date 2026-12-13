#include "../SimpleGame/HarvestableObject.h"
#include <cassert>
#include <limits>
#include <set>
#include <string>

using namespace tutorial;

bool SelectItem(Inventory& inventory, ResourceItem item)
{
    for (int i = 0; i < Inventory::Capacity; ++i)
        if (inventory.At(i).item == item)
            return inventory.Select(i / 8, i % 8);
    return false;
}

void TestRecipes()
{
    Inventory inventory;
    assert(!CraftingSystem::Craft(inventory, 0));
    assert(!CraftingSystem::Craft(inventory, 99));
    inventory.GiveStarterMaterials();
    assert(CraftingSystem::Craft(inventory, 0));
    assert(inventory.Count(ResourceItem::Wood) == 3 && inventory.Count(ResourceItem::Stone) == 2);
    assert(CraftingSystem::Craft(inventory, 1));
    assert(inventory.Count(ResourceItem::Wood) == 0 && inventory.Count(ResourceItem::Stone) == 0);
    assert(inventory.Count(ResourceItem::Pickaxe) == 1 && inventory.Count(ResourceItem::Axe) == 1);
    assert(!CraftingSystem::Craft(inventory, 0));
    assert(inventory.Count(ResourceItem::Pickaxe) == 1);

    Inventory full;
    full.GiveStarterMaterials();
    assert(full.Add(ResourceItem::Pickaxe, 22));
    assert(!CraftingSystem::Craft(full, 0));
    assert(full.Count(ResourceItem::Wood) == 5 && full.Count(ResourceItem::Stone) == 5);
    assert(!full.Remove(ResourceItem::Wood, 6));
    assert(!full.Remove(ResourceItem::Wood, -1));
    assert(!full.Remove(ResourceItem::Count, 1));
    assert(full.Slot(std::numeric_limits<int>::max(), 0) == ResourceItem::Count);
    assert(!full.Select(3, 7));

    for (size_t i = 2; i < CraftingSystem::Recipes().size(); ++i)
    {
        Inventory supplies;
        supplies.Add(ResourceItem::Wood, 10);
        supplies.Add(ResourceItem::Stone, 10);
        supplies.Add(ResourceItem::Seaweed, 10);
        supplies.Add(ResourceItem::Banana, 10);
        supplies.Add(ResourceItem::Coconut, 10);
        supplies.Add(ResourceItem::PlantFiber, 10);
        supplies.Add(ResourceItem::Twig, 10);
        supplies.Add(ResourceItem::Clay, 10);
        supplies.Add(ResourceItem::Mushroom, 10);
        supplies.Add(ResourceItem::Resin, 10);
        supplies.Add(ResourceItem::Rope, 10);
        const auto& recipe = CraftingSystem::Recipes()[i];
        for (const auto& ingredient : recipe.extra)
        {
            const int missing = ingredient.count - supplies.Count(ingredient.item);
            if (missing > 0)
            {
                assert(supplies.Add(ingredient.item, missing));
            }
        }
        if (recipe.requiredTool != ResourceItem::Count)
        {
            supplies.Add(recipe.requiredTool, 1);
        }
        const int beforeOutput = supplies.Count(recipe.output);
        assert(CraftingSystem::Craft(supplies, i, true));
        assert(supplies.Count(recipe.output) == beforeOutput + 1);
        for (const auto item : {ResourceItem::Wood, ResourceItem::Stone, ResourceItem::Seaweed,
                                ResourceItem::Banana, ResourceItem::Coconut})
        {
            int used = 0;
            for (const auto& ingredient : recipe.Ingredients())
            {
                used += ingredient.item == item ? ingredient.count : 0;
            }
            assert(supplies.Count(item) == 10 - used);
        }
    }
    Inventory insufficient;
    insufficient.Add(ResourceItem::Seaweed, 2);
    insufficient.Add(ResourceItem::Banana, 1);
    assert(!CraftingSystem::Craft(insufficient, 5));
    assert(insufficient.Count(ResourceItem::Seaweed) == 2);
    assert(insufficient.Count(ResourceItem::Banana) == 1);
}

void TestCraftAvailability()
{
    std::set<std::string> ids;
    for (const auto& recipe : CraftingSystem::Recipes())
    {
        assert(recipe.id[0] != '\0');
        assert(ids.insert(recipe.id).second);
        assert(CraftingSystem::Category(recipe.output) == static_cast<int>(recipe.category));
    }

    Inventory empty;
    const auto& pickaxe = CraftingSystem::Recipes()[0];
    const auto locked = CraftingSystem::Evaluate(empty, pickaxe, false);
    assert(locked.status == CraftStatus::Locked);
    const auto missing = CraftingSystem::Evaluate(empty, pickaxe);
    assert(missing.status == CraftStatus::MissingMaterials && missing.missingCount == 2);
    assert(missing.missing[0].item == ResourceItem::Wood && missing.missing[0].count == 2);
    assert(missing.missing[1].item == ResourceItem::Stone && missing.missing[1].count == 3);

    Inventory packed;
    packed.GiveStarterMaterials();
    assert(packed.Add(ResourceItem::Axe, 22));
    assert(CraftingSystem::Evaluate(packed, pickaxe).status == CraftStatus::InventoryFull);
    assert(!CraftingSystem::Craft(packed, 0));
    assert(packed.Count(ResourceItem::Wood) == 5 && packed.Count(ResourceItem::Stone) == 5);

    Inventory exact;
    assert(exact.Add(ResourceItem::Wood, 2));
    assert(exact.Add(ResourceItem::Stone, 3));
    assert(exact.Add(ResourceItem::Axe, 22));
    assert(CraftingSystem::Evaluate(exact, pickaxe).Ready());
    assert(CraftingSystem::Craft(exact, 0));
    assert(exact.Count(ResourceItem::Pickaxe) == 1);

    CraftRecipe invalid = pickaxe;
    invalid.banana = -1;
    assert(CraftingSystem::Evaluate(empty, invalid).status == CraftStatus::InvalidRecipe);
    invalid = pickaxe;
    invalid.output = ResourceItem::Count;
    assert(CraftingSystem::Evaluate(empty, invalid).status == CraftStatus::InvalidRecipe);
}

void TestToolGateAndEquipment()
{
    Inventory inventory;
    StatComponent stats;
    Vec3 head{0, 1, 0};
    HarvestableObject rock(ResourceItem::Stone, head);
    assert(rock.ApplyHit(HitSource::Neck, 1, head, 99, stats, inventory) == HarvestResult::ToolRequired);
    assert(rock.Durability() == 28 && stats.totalExperience == 0);
    inventory.Add(ResourceItem::Pickaxe, 1);
    inventory.Add(ResourceItem::Axe, 1);
    assert(SelectItem(inventory, ResourceItem::Axe));
    assert(rock.ApplyHit(HitSource::Neck, 1, head, 99, stats, inventory) == HarvestResult::ToolRequired);
    assert(SelectItem(inventory, ResourceItem::Pickaxe));
    assert(rock.ApplyHit(HitSource::Neck, 1, head, 99, stats, inventory) == HarvestResult::Collected);
    assert(inventory.Count(ResourceItem::Stone) == 2 && stats.totalExperience == 0);
    HarvestableObject tree(ResourceItem::Wood, head);
    assert(tree.ApplyHit(HitSource::Neck, 2, head, 99, stats, inventory) == HarvestResult::ToolRequired);
    SelectItem(inventory, ResourceItem::Axe);
    assert(tree.ApplyHit(HitSource::Neck, 2, head, 99, stats, inventory) == HarvestResult::Collected);

    inventory.Add(ResourceItem::WinterCoat, 1);
    SelectItem(inventory, ResourceItem::WinterCoat);
    assert(inventory.ProtectsFromCold(-10) && !inventory.ProtectsFromCold(15));
    SelectItem(inventory, ResourceItem::Axe);
    assert(inventory.Equipped(ResourceItem::Axe) && inventory.Equipped(ResourceItem::WinterCoat));
    inventory.Add(ResourceItem::Umbrella, 1);
    SelectItem(inventory, ResourceItem::Umbrella);
    assert(!inventory.ProtectsFromCold(-10) && inventory.ProtectsFromRain());
    assert(inventory.ProtectsFromHeat(35, true) && !inventory.ProtectsFromHeat(35, false));
    inventory.Add(ResourceItem::IceBag, 1);
    SelectItem(inventory, ResourceItem::IceBag);
    assert(inventory.ProtectsFromHeat(35, false) && !inventory.ProtectsFromRain());
    SelectItem(inventory, ResourceItem::IceBag);
    assert(!inventory.ProtectsFromHeat(35, false));
}

void TestStacksAndDurability()
{
    Inventory inventory;
    assert(inventory.Add(ResourceItem::Banana, 65));
    assert(inventory.At(0).count == 64 && inventory.At(1).count == 1);
    assert(inventory.Add(ResourceItem::Axe, 2));
    assert(inventory.At(2).count == 1 && inventory.At(3).count == 1);
    assert(inventory.At(2).durability == 64);
    inventory.Select(0, 2);
    assert(inventory.DamageSlot(2, 40));
    assert(inventory.At(2).durability == 24 && inventory.At(3).durability == 64);
    inventory.DamageSlot(2, 24);
    assert(inventory.At(2).count == 0 && inventory.SelectedIndex() == -1);
    inventory.Select(0, 1);
    assert(inventory.RemoveSelected());
    assert(inventory.At(0).count == 64 && inventory.At(1).count == 0);
    assert(!inventory.Add(ResourceItem::Axe, 25));
    assert(inventory.Count(ResourceItem::Axe) == 1);
    inventory.Add(ResourceItem::WinterCoat, 1);
    SelectItem(inventory, ResourceItem::WinterCoat);
    int worn = inventory.WornIndex();
    inventory.UpdateProtection(9, -10, false);
    assert(inventory.At(worn).durability == 120);
    inventory.UpdateProtection(1, -10, false);
    assert(inventory.At(worn).durability == 119);
    inventory.UpdateProtection(100, 20, true);
    assert(inventory.At(worn).durability == 119);
    inventory.DamageSlot(worn, 119);
    assert(inventory.WornIndex() == -1 && !inventory.ProtectsFromCold(-10));

    Inventory packed;
    packed.Add(ResourceItem::Wood, 2);
    packed.Add(ResourceItem::Stone, 3);
    packed.Add(ResourceItem::Axe, 22);
    assert(CraftingSystem::CanCraft(packed, CraftingSystem::Recipes()[0]));
    assert(CraftingSystem::Craft(packed, 0)); // Consumed stacks free output space.
}

void TestFreshness()
{
    Inventory fresh, old, full;
    old.SetFreshnessContext(0, 120);
    fresh.SetFreshnessContext(1000, 120);
    assert(fresh.Add(ResourceItem::Banana, 64));
    assert(old.Add(ResourceItem::Banana, 64));
    const double expiry = old.At(0).freshUntil;
    assert(old.TransferSlotTo(0, fresh));
    assert(fresh.At(1).freshUntil == expiry);
    assert(fresh.Remove(ResourceItem::Banana, 1));
    assert(fresh.At(0).count == 64 && fresh.At(1).count == 63);
    assert(full.Add(ResourceItem::Axe, Inventory::Capacity));
    assert(!fresh.TransferSlotTo(1, full));
    assert(fresh.At(1).count == 63 && fresh.At(1).freshUntil == expiry);

    Inventory merged;
    merged.SetFreshnessContext(0, 120);
    assert(merged.Add(ResourceItem::Banana, 1));
    merged.SetFreshnessContext(240, 120);
    assert(merged.Freshness(0) == .5f);
    assert(merged.Add(ResourceItem::Banana, 1));
    assert(merged.At(0).count == 2 && merged.At(0).freshUntil == expiry);
    assert(merged.Freshness(0) == .5f);
    Inventory storage;
    storage.SetFreshnessContext(240, 120);
    assert(merged.TransferSlotTo(0, storage, 12));
    assert(storage.At(0).freshUntil == expiry && storage.Freshness(0) == .5f);
    assert(storage.TransferSlotTo(0, merged));
    assert(merged.At(0).freshUntil == expiry);
    merged.SetFreshnessContext(10000, 120);
    assert(merged.Freshness(0) == 0 && merged.Count(ResourceItem::Banana) == 2);
    assert(merged.Select(0, 0) && merged.RemoveSelected());
    assert(merged.Count(ResourceItem::Banana) == 1);
    assert(Inventory::ShelfLifeDays(ResourceItem::HerbalPoultice) == 0);
    Inventory packed;
    assert(packed.Add(ResourceItem::Banana, 1));
    assert(packed.Add(ResourceItem::Axe, 23));
    const double originalExpiry = packed.At(0).freshUntil;
    packed.SetFreshnessContext(200, 120);
    assert(!packed.Add(ResourceItem::Banana, 64));
    assert(packed.At(0).count == 1 && packed.At(0).freshUntil == originalExpiry);
}

void TestPreservedStorageAndNutrition()
{
    Inventory bag, chest;
    bag.SetFreshnessContext(0, 120);
    assert(bag.Add(ResourceItem::Banana, 1));
    bag.SetFreshnessContext(240, 120);
    chest.SetFreshnessContext(240, 120, true);
    assert(bag.TransferSlotTo(0, chest, 12));
    assert(chest.At(0).freshUntil == 720 && chest.At(0).freshSpan == 960);
    assert(chest.Freshness(0) == .5f);
    bag.SetFreshnessContext(360, 120);
    chest.SetFreshnessContext(360, 120, true);
    assert(chest.Freshness(0) == .375f);
    assert(chest.TransferSlotTo(0, bag));
    assert(bag.At(0).freshUntil == 540 && bag.At(0).freshSpan == 480);
    for (int i = 0; i < 10; ++i)
    {
        assert(bag.TransferSlotTo(0, chest, 12));
        assert(chest.TransferSlotTo(0, bag));
        assert(bag.At(0).freshUntil == 540 && bag.Freshness(0) == .375f);
    }
    Inventory fullChest;
    fullChest.SetFreshnessContext(360, 120, true);
    assert(fullChest.Add(ResourceItem::Axe, 12));
    assert(!bag.TransferSlotTo(0, fullChest, 12));
    assert(bag.At(0).freshUntil == 540 && bag.At(0).freshSpan == 480);
    bag.SetFreshnessContext(1000, 120);
    chest.SetFreshnessContext(1000, 120, true);
    assert(bag.TransferSlotTo(0, chest, 12));
    assert(chest.Freshness(0) == 0);
    assert(chest.TransferSlotTo(0, bag) && bag.Freshness(0) == 0);
    assert(ItemNutrition(ResourceItem::Banana, .251f).health == 20);
    assert(ItemNutrition(ResourceItem::Banana, .25f).health == 15);
    assert(ItemNutrition(ResourceItem::Banana, .25f).fullness == 13);
    assert(ItemNutrition(ResourceItem::Banana, 0).health == 10);
    assert(ItemNutrition(ResourceItem::Banana, 0).fullness == 9);
    assert(ItemNutrition(ResourceItem::HerbalPoultice, 0).health == 40);
    Inventory longLife, shortLife;
    longLife.SetFreshnessContext(0, 240);
    assert(longLife.Add(ResourceItem::Banana, 1));
    longLife.SetFreshnessContext(900, 240);
    const float previousFreshness = longLife.Freshness(0);
    shortLife.SetFreshnessContext(900, 10);
    assert(shortLife.Add(ResourceItem::Banana, 1));
    assert(shortLife.TransferSlotTo(0, longLife));
    assert(longLife.Freshness(0) <= previousFreshness);
}

#ifndef NDEBUG
void TestDeveloperMaterials()
{
    const ResourceItem materials[] = {ResourceItem::Wood,
                                      ResourceItem::Stone,
                                      ResourceItem::Seaweed,
                                      ResourceItem::Banana,
                                      ResourceItem::Coconut,
                                      ResourceItem::PlantFiber,
                                      ResourceItem::Twig,
                                      ResourceItem::Clay,
                                      ResourceItem::Mushroom,
                                      ResourceItem::Resin};
    Inventory inventory;
    inventory.SetFreshnessContext(1000, 480);
    inventory.GiveStarterMaterials();
    assert(inventory.Add(ResourceItem::Pickaxe, 1));
    assert(SelectItem(inventory, ResourceItem::Pickaxe));
    const int selected = inventory.SelectedIndex();
    assert(inventory.GiveDeveloperMaterials());
    for (const auto item : materials)
    {
        const int starter = item == ResourceItem::Wood || item == ResourceItem::Stone ? 5 : 0;
        assert(inventory.Count(item) == starter + 37);
    }
    assert(inventory.SelectedIndex() == selected);
    assert(inventory.At(selected).durability == Inventory::MaxDurability(ResourceItem::Pickaxe));
    for (int i = 0; i < Inventory::Capacity; ++i)
    {
        assert(inventory.At(i).count <= inventory.CarryLimit(inventory.At(i).item));
        assert(inventory.Freshness(i) == 1);
    }

    // The first two additions would fit; failure later must also undo those additions.
    Inventory packed;
    packed.GiveStarterMaterials();
    assert(packed.Add(ResourceItem::Pickaxe, 19));
    assert(!packed.GiveDeveloperMaterials());
    assert(packed.Count(ResourceItem::Wood) == 5);
    assert(packed.Count(ResourceItem::Stone) == 5);
    assert(packed.Count(ResourceItem::Seaweed) == 0);
    assert(packed.Count(ResourceItem::Pickaxe) == 19);
}
#endif

int main()
{
#ifndef NDEBUG
    TestDeveloperMaterials();
#endif
    TestPreservedStorageAndNutrition();
    TestFreshness();
    Inventory ingredients;
    assert(ingredients.Add(ResourceItem::Banana, 1));
    assert(ingredients.Add(ResourceItem::Coconut, 2));
    const auto& treat = CraftingSystem::Recipes()[12];
    assert(treat.output == ResourceItem::CoconutTreat);
    assert(CraftingSystem::Evaluate(ingredients, treat).status == CraftStatus::StationRequired);
    assert(!CraftingSystem::Craft(ingredients, 12));
    assert(ingredients.Count(ResourceItem::Banana) == 1);
    assert(ingredients.Count(ResourceItem::Coconut) == 2);
    assert(CraftingSystem::Craft(ingredients, 12, true));
    assert(ingredients.Count(ResourceItem::CoconutTreat) == 1);
    assert(ingredients.Count(ResourceItem::Banana) == 0);
    assert(ingredients.Count(ResourceItem::Coconut) == 0);
    assert(ItemNutrition(ResourceItem::CoconutTreat).fullness == 20);
    TestCraftAvailability();
    TestStacksAndDurability();
    TestRecipes();
    TestToolGateAndEquipment();
}
