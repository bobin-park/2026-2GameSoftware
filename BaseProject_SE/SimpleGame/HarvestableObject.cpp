#include "stdafx.h"
#include "HarvestableObject.h"
#include "Profiler.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
int Inventory::StackLimit(ResourceItem item)
{
    return MaxDurability(item) > 0 ? 1 : 64;
}

int Inventory::MaxDurability(ResourceItem item)
{
    switch (item)
    {
    case ResourceItem::Pickaxe:
    case ResourceItem::Axe:
        return 64;
    case ResourceItem::WinterCoat:
    case ResourceItem::Umbrella:
    case ResourceItem::IceBag:
        return 120;
    default:
        return 0;
    }
}

const ItemSlot& Inventory::At(int index) const
{
    static const ItemSlot empty;
    return index >= 0 && index < Capacity ? items[index] : empty;
}

bool Inventory::Add(ResourceItem item, int count)
{
    CpuScope scope(CpuMetric::InventoryMutation);
    if (item < ResourceItem::Banana || item >= ResourceItem::Count || count <= 0)
        return false;
    auto next = items;
    int remaining = count;
    int limit = StackLimit(item);
    for (auto& slot : next)
    {
        if (slot.item != item || slot.count >= limit)
            continue;
        int amount = std::min(remaining, limit - slot.count);
        slot.count += amount;
        remaining -= amount;
    }
    for (auto& slot : next)
    {
        if (remaining == 0)
            break;
        if (slot.count != 0)
            continue;
        int amount = std::min(remaining, limit);
        slot = {item, amount, MaxDurability(item)};
        remaining -= amount;
    }
    if (remaining != 0)
        return false;
    items = next;
    return true;
}

int Inventory::Count(ResourceItem item) const
{
    int result = 0;
    for (const auto& slot : items)
        if (slot.item == item)
            result += slot.count;
    return result;
}

void Inventory::ClearSlot(int index)
{
    items[index] = {};
    if (selected == index)
        selected = -1;
    if (worn == index)
    {
        worn = -1;
        protectionSeconds = 0;
    }
}

bool Inventory::Remove(ResourceItem item, int count)
{
    CpuScope scope(CpuMetric::InventoryMutation);
    if (count <= 0 || Count(item) < count)
        return false;
    for (int i = 0; i < Capacity && count > 0; ++i)
    {
        if (items[i].item != item)
            continue;
        int amount = std::min(count, items[i].count);
        items[i].count -= amount;
        count -= amount;
        if (items[i].count == 0)
            ClearSlot(i);
    }
    return true;
}

bool Inventory::RemoveSelected()
{
    if (At(selected).count == 0)
        return false;
    if (--items[selected].count == 0)
        ClearSlot(selected);
    return true;
}

void Inventory::GiveStarterMaterials()
{
    Add(ResourceItem::Wood, 5);
    Add(ResourceItem::Stone, 5);
}

ResourceItem Inventory::Slot(int page, int slot) const
{
    if (page < 0 || page >= PageCount || slot < 0 || slot >= 8)
        return ResourceItem::Count;
    return At(page * 8 + slot).item;
}

bool Inventory::Select(int page, int slot)
{
    ResourceItem item = Slot(page, slot);
    if (item == ResourceItem::Count)
        return false;
    selected = page * 8 + slot;
    if (item == ResourceItem::WinterCoat || item == ResourceItem::Umbrella || item == ResourceItem::IceBag)
    {
        worn = worn == selected ? -1 : selected;
        protectionSeconds = 0;
    }
    return true;
}

ResourceItem Inventory::Selected() const
{
    return At(selected).item;
}

int Inventory::SelectedIndex() const
{
    return selected;
}

int Inventory::WornIndex() const
{
    return worn;
}

bool Inventory::Equipped(ResourceItem item) const
{
    bool protection =
        item == ResourceItem::WinterCoat || item == ResourceItem::Umbrella || item == ResourceItem::IceBag;
    const auto& slot = At(protection ? worn : selected);
    return slot.count > 0 && slot.item == item && (MaxDurability(item) == 0 || slot.durability > 0);
}

bool Inventory::DamageSlot(int index, int amount)
{
    CpuScope scope(CpuMetric::InventoryMutation);
    if (index < 0 || index >= Capacity || amount <= 0 || MaxDurability(items[index].item) == 0)
        return false;
    int lost = std::min(items[index].durability, amount);
    Profiler::Add(PerfCounter::ItemWear, lost);
    items[index].durability -= lost;
    if (items[index].durability == 0)
    {
        Profiler::Add(PerfCounter::ItemBroken);
        ClearSlot(index);
    }
    return true;
}

void Inventory::WearTool(ResourceItem resource)
{
    if (resource == ResourceItem::Stone || resource == ResourceItem::Wood)
        DamageSlot(selected, 1);
}

void Inventory::UpdateProtection(float seconds, float temperature, bool sunlight)
{
    if (!std::isfinite(seconds) || seconds <= 0)
        return;
    climateProtectionSeconds = std::max(0.f, climateProtectionSeconds - seconds);
    bool clothingActive = (temperature < 0 && Equipped(ResourceItem::WinterCoat)) ||
                          (temperature >= 30 && (Equipped(ResourceItem::IceBag) ||
                                                 (sunlight && Equipped(ResourceItem::Umbrella))));
    if (!clothingActive)
        return;
    protectionSeconds += seconds;
    // Ten seconds of effective environmental protection consumes one durability point.
    if (protectionSeconds >= 10 && worn >= 0)
    {
        int amount = int(std::min(float(At(worn).durability), std::floor(protectionSeconds / 10)));
        protectionSeconds = std::fmod(protectionSeconds, 10.f);
        DamageSlot(worn, amount);
    }
}

bool Inventory::CanHarvest(ResourceItem resource) const
{
    return resource == ResourceItem::Stone  ? Equipped(ResourceItem::Pickaxe)
           : resource == ResourceItem::Wood ? Equipped(ResourceItem::Axe)
                                            : true;
}

bool Inventory::ProtectsFromCold(float temperature) const
{
    return temperature < 0 && (climateProtectionSeconds > 0 || Equipped(ResourceItem::WinterCoat));
}

bool Inventory::ProtectsFromHeat(float temperature, bool sunlight) const
{
    return temperature >= 30 && (climateProtectionSeconds > 0 || Equipped(ResourceItem::IceBag) ||
                                 (sunlight && Equipped(ResourceItem::Umbrella)));
}

bool Inventory::UseClimateHerb()
{
    if (Selected() != ResourceItem::ClimateHerb || !RemoveSelected())
        return false;
    climateProtectionSeconds = 60;
    return true;
}

float Inventory::ClimateProtectionRemaining() const
{
    return climateProtectionSeconds;
}

bool Inventory::ProtectsFromRain() const
{
    return Equipped(ResourceItem::Umbrella);
}

const std::array<CraftRecipe, 8>& CraftingSystem::Recipes()
{
    static const std::array<CraftRecipe, 8> recipes = {
        {{ResourceItem::Pickaxe, 2, 3, 0, "바위 채집용 / 선택하여 사용"},
         {ResourceItem::Axe, 3, 2, 0, "목재 채집용 / 선택하여 사용"},
         {ResourceItem::WinterCoat, 2, 0, 4, "영하 방한 / 재선택 시 해제"},
         {ResourceItem::Umbrella, 3, 0, 2, "비·뜨거운 햇빛 차단"},
         {ResourceItem::IceBag, 0, 3, 2, "30도 이상 더위 보호"},
         {ResourceItem::TrailRation, 0, 0, 2, "포만감 +55 / 체력 +12", 2, 0},
         {ResourceItem::FruitMeal, 0, 0, 0, "포만감 +65 / 체력 +30", 2, 1},
         {ResourceItem::HerbalPoultice, 1, 0, 3, "체력 +40 / 선택해 사용"}}};
    return recipes;
}

bool CraftingSystem::CanCraft(const Inventory& inventory, const CraftRecipe& recipe)
{
    Inventory next = inventory;
    if (recipe.wood < 0 || recipe.stone < 0 || recipe.seaweed < 0 || recipe.banana < 0 || recipe.coconut < 0)
        return false;
    return (recipe.wood == 0 || next.Remove(ResourceItem::Wood, recipe.wood)) &&
           (recipe.stone == 0 || next.Remove(ResourceItem::Stone, recipe.stone)) &&
           (recipe.seaweed == 0 || next.Remove(ResourceItem::Seaweed, recipe.seaweed)) &&
           (recipe.banana == 0 || next.Remove(ResourceItem::Banana, recipe.banana)) &&
           (recipe.coconut == 0 || next.Remove(ResourceItem::Coconut, recipe.coconut)) &&
           next.Add(recipe.output, 1);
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
    if (recipe.banana > 0)
        next.Remove(ResourceItem::Banana, recipe.banana);
    if (recipe.coconut > 0)
        next.Remove(ResourceItem::Coconut, recipe.coconut);
    if (!next.Add(recipe.output, 1))
        return false;
    inventory = next;
    Profiler::Add(PerfCounter::CraftSuccess);
    return true;
}

HarvestableObject::HarvestableObject(ResourceItem kind, Vec3 at) : position(at), item(kind)
{
    durability = kind == ResourceItem::Coconut ? 42 : 28;
    if (KeepsTree())
        SetFruitCount(1);
}

void HarvestableObject::SetFruitCount(unsigned count)
{
    if (!KeepsTree())
        return;
    fruitCount = std::max(1u, std::min(2u, count));
    fruitMask = (1u << fruitCount) - 1;
    durability = static_cast<int>(fruitCount);
}

unsigned HarvestableObject::FruitCount() const
{
    return KeepsTree() ? fruitCount : 0;
}

bool HarvestableObject::FruitAvailable(unsigned index) const
{
    return KeepsTree() && index < fruitCount && (fruitMask & (1u << index)) != 0;
}

Vec3 HarvestableObject::FruitPosition(unsigned index) const
{
    if (fruitCount == 1)
        return position;
    const float side = index == 0 ? -1.f : 1.f;
    return position + Vec3{side * .65f, index == 0 ? .1f : -.1f, -side * .65f};
}

int HarvestableObject::RewardCount() const
{
    return KeepsTree() ? 1 : 2;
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
    if (KeepsTree())
    {
        for (unsigned i = 0; i < fruitCount; ++i)
        {
            Vec3 target = FruitPosition(i);
            if (FruitAvailable(i) && std::abs(head.x - target.x) <= .85f &&
                std::abs(head.z - target.z) <= .85f && std::abs(head.y - target.y) <= 2.2f)
                return true;
        }
        return false;
    }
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
    if (KeepsTree())
    {
        unsigned selected = fruitCount;
        float closest = 100000.f;
        for (unsigned i = 0; i < fruitCount; ++i)
        {
            if (!FruitAvailable(i))
                continue;
            Vec3 delta = head - FruitPosition(i);
            if (std::abs(delta.x) > .85f || std::abs(delta.z) > .85f || std::abs(delta.y) > 2.2f)
                continue;
            float distance = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            if (distance < closest)
            {
                selected = i;
                closest = distance;
            }
        }
        if (selected == fruitCount)
            return HarvestResult::Miss;
        if (!inventory.Add(item, 1))
            return HarvestResult::InventoryFull;
        fruitMask &= ~(1u << selected);
        --durability;
        stats.AddExperience(40);
        Profiler::Add(PerfCounter::HarvestHits);
        Profiler::Add(PerfCounter::HarvestRewards);
        return HarvestResult::Collected;
    }
    if (damage < durability)
    {
        durability -= damage;
        inventory.WearTool(item);
        Profiler::Add(PerfCounter::HarvestHits);
        return HarvestResult::Damaged;
    }
    // Reserve the whole reward before consuming the resource or awarding experience.
    if (!inventory.Add(item, 2))
        return HarvestResult::InventoryFull;
    durability = 0;
    inventory.WearTool(item);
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
    case ResourceItem::ClimateHerb:
        return "기후 약초";
    case ResourceItem::TrailRation:
        return "휴대 식량";
    case ResourceItem::FruitMeal:
        return "과일 도시락";
    case ResourceItem::HerbalPoultice:
        return "응급 찜질팩";
    default:
        return "알 수 없음";
    }
}
} // namespace tutorial
