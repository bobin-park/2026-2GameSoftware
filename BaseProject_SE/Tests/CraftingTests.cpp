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
        const auto& recipe = CraftingSystem::Recipes()[i];
        assert(CraftingSystem::Craft(supplies, i));
        assert(supplies.Count(recipe.output) == 1);
        assert(supplies.Count(ResourceItem::Wood) == 10 - recipe.wood);
        assert(supplies.Count(ResourceItem::Stone) == 10 - recipe.stone);
        assert(supplies.Count(ResourceItem::Seaweed) == 10 - recipe.seaweed);
        assert(supplies.Count(ResourceItem::Banana) == 10 - recipe.banana);
        assert(supplies.Count(ResourceItem::Coconut) == 10 - recipe.coconut);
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
    assert(inventory.Count(ResourceItem::Stone) == 2 && stats.totalExperience == 40);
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

int main()
{
    TestCraftAvailability();
    TestStacksAndDurability();
    TestRecipes();
    TestToolGateAndEquipment();
}
