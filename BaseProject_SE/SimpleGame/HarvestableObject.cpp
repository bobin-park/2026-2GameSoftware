#include "stdafx.h"
#include "HarvestableObject.h"
#include "Profiler.h"
#include <algorithm>

namespace tutorial
{
bool Inventory::Add(ResourceItem item, int count)
{
    size_t index = static_cast<size_t>(item);
    if (index >= items.size() || count <= 0 || count > 9999 - items[index])
        return false;
    items[index] += count;
    return true;
}

int Inventory::Count(ResourceItem item) const
{
    size_t index = static_cast<size_t>(item);
    return index < items.size() ? items[index] : 0;
}

bool Inventory::Remove(ResourceItem item, int count)
{
    if (count <= 0 || Count(item) < count)
        return false;
    items[static_cast<size_t>(item)] -= count;
    return true;
}

void Inventory::GiveStarterMaterials()
{
    Add(ResourceItem::Wood, 5);
    Add(ResourceItem::Stone, 5);
}

ResourceItem Inventory::Slot(int page, int slot)
{
    static const ResourceItem slots[] = {ResourceItem::Wood,
                                         ResourceItem::Stone,
                                         ResourceItem::Pickaxe,
                                         ResourceItem::Axe,
                                         ResourceItem::WinterCoat,
                                         ResourceItem::Umbrella,
                                         ResourceItem::IceBag,
                                         ResourceItem::Banana,
                                         ResourceItem::Coconut,
                                         ResourceItem::Seaweed,
                                         ResourceItem::Snail};
    if (page < 0 || page > 1 || slot < 0 || slot >= 8)
        return ResourceItem::Count;
    int index = page * 8 + slot;
    if (index >= 11)
        return ResourceItem::Count;
    return slots[index];
}

bool Inventory::Select(int page, int slot)
{
    ResourceItem item = Slot(page, slot);
    if (Count(item) == 0)
        return false;
    selected = item;
    if (item == ResourceItem::WinterCoat || item == ResourceItem::Umbrella || item == ResourceItem::IceBag)
        worn = worn == item ? ResourceItem::Count : item;
    return true;
}

ResourceItem Inventory::Selected() const
{
    return Count(selected) > 0 ? selected : ResourceItem::Count;
}

bool Inventory::Equipped(ResourceItem item) const
{
    bool protection =
        item == ResourceItem::WinterCoat || item == ResourceItem::Umbrella || item == ResourceItem::IceBag;
    return Count(item) > 0 && (protection ? worn == item : selected == item);
}

bool Inventory::CanHarvest(ResourceItem resource) const
{
    return resource == ResourceItem::Stone  ? Equipped(ResourceItem::Pickaxe)
           : resource == ResourceItem::Wood ? Equipped(ResourceItem::Axe)
                                            : true;
}

bool Inventory::ProtectsFromCold(float temperature) const
{
    return temperature < 0 && Equipped(ResourceItem::WinterCoat);
}

bool Inventory::ProtectsFromHeat(float temperature, bool sunlight) const
{
    return temperature >= 30 &&
           (Equipped(ResourceItem::IceBag) || (sunlight && Equipped(ResourceItem::Umbrella)));
}

bool Inventory::ProtectsFromRain() const
{
    return Equipped(ResourceItem::Umbrella);
}

const std::array<CraftRecipe, 5>& CraftingSystem::Recipes()
{
    static const std::array<CraftRecipe, 5> recipes = {
        {{ResourceItem::Pickaxe, 2, 3, 0, "바위 채집용 / 선택하여 사용"},
         {ResourceItem::Axe, 3, 2, 0, "목재 채집용 / 선택하여 사용"},
         {ResourceItem::WinterCoat, 2, 0, 4, "영하 방한 / 재선택 시 해제"},
         {ResourceItem::Umbrella, 3, 0, 2, "비·뜨거운 햇빛 차단"},
         {ResourceItem::IceBag, 0, 3, 2, "30도 이상 더위 보호"}}};
    return recipes;
}

bool CraftingSystem::CanCraft(const Inventory& inventory, const CraftRecipe& recipe)
{
    return inventory.Count(ResourceItem::Wood) >= recipe.wood &&
           inventory.Count(ResourceItem::Stone) >= recipe.stone &&
           inventory.Count(ResourceItem::Seaweed) >= recipe.seaweed && inventory.Count(recipe.output) < 9999;
}

bool CraftingSystem::Craft(Inventory& inventory, std::size_t recipeIndex)
{
    CpuScope scope(CpuMetric::Crafting);
    Profiler::Add(PerfCounter::CraftAttempts);
    if (recipeIndex >= Recipes().size() || !CanCraft(inventory, Recipes()[recipeIndex]))
        return false;
    const auto& recipe = Recipes()[recipeIndex];
    // Commit a complete transaction; a failed output insertion cannot consume materials.
    Inventory next = inventory;
    if (recipe.wood > 0)
        next.Remove(ResourceItem::Wood, recipe.wood);
    if (recipe.stone > 0)
        next.Remove(ResourceItem::Stone, recipe.stone);
    if (recipe.seaweed > 0)
        next.Remove(ResourceItem::Seaweed, recipe.seaweed);
    if (!next.Add(recipe.output, 1))
        return false;
    inventory = next;
    Profiler::Add(PerfCounter::CraftSuccess);
    return true;
}

HarvestableObject::HarvestableObject(ResourceItem kind, Vec3 at) : position(at), item(kind)
{
    durability = kind == ResourceItem::Coconut ? 42 : 28;
}

ResourceItem HarvestableObject::Item() const
{
    return item;
}

int HarvestableObject::Durability() const
{
    return durability;
}

bool HarvestableObject::Depleted() const
{
    return durability == 0;
}

bool HarvestableObject::Aquatic() const
{
    return item == ResourceItem::Seaweed || item == ResourceItem::Snail;
}

bool HarvestableObject::InNeckRange(Vec3 head) const
{
    // Dedicated vertical neck sweep, not the player's ground/body collider.
    return std::abs(head.x - position.x) <= .85f && std::abs(head.z - position.z) <= .85f &&
           std::abs(head.y - position.y) <= 2.2f;
}

HarvestResult HarvestableObject::ApplyHit(HitSource source,
                                          std::uint64_t strike,
                                          Vec3 head,
                                          int damage,
                                          StatComponent& stats,
                                          Inventory& inventory)
{
    CpuScope scope(CpuMetric::Harvest);
    if (source != HitSource::Neck || strike == 0 || strike == lastStrike || Depleted() || damage <= 0 ||
        !InNeckRange(head))
        return HarvestResult::Miss;
    if (!inventory.CanHarvest(item))
    {
        Profiler::Add(PerfCounter::HarvestToolBlocked);
        return HarvestResult::ToolRequired;
    }
    lastStrike = strike;
    if (damage < durability)
    {
        durability -= damage;
        Profiler::Add(PerfCounter::HarvestHits);
        return HarvestResult::Damaged;
    }
    // Reserve the whole reward before consuming the resource or awarding experience.
    if (!inventory.Add(item, 2))
        return HarvestResult::InventoryFull;
    durability = 0;
    stats.AddExperience(40);
    Profiler::Add(PerfCounter::HarvestHits);
    Profiler::Add(PerfCounter::HarvestRewards);
    return HarvestResult::Collected;
}

const char* HarvestableObject::Name(ResourceItem value)
{
    switch (value)
    {
    case ResourceItem::Banana:
        return "바나나";
    case ResourceItem::Coconut:
        return "코코넛";
    case ResourceItem::Seaweed:
        return "미역";
    case ResourceItem::Snail:
        return "다슬기";
    case ResourceItem::Stone:
        return "돌";
    case ResourceItem::Wood:
        return "목재";
    case ResourceItem::Pickaxe:
        return "곡괭이";
    case ResourceItem::Axe:
        return "도끼";
    case ResourceItem::WinterCoat:
        return "방한복";
    case ResourceItem::Umbrella:
        return "우산";
    case ResourceItem::IceBag:
        return "얼음주머니";
    default:
        return "알 수 없음";
    }
}
} // namespace tutorial
