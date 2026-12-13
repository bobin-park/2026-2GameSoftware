#include "stdafx.h"
#include "TimeWeatherManager.h"
#include "HarvestableObject.h"
#include "Profiler.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
double Inventory::ShelfLifeDays(ResourceItem item)
{
    switch (item)
    {
    case ResourceItem::Banana:
    case ResourceItem::Carrot:
        return 4;
    case ResourceItem::Coconut:
        return 6;
    case ResourceItem::Mushroom:
    case ResourceItem::MushroomSoup:
    case ResourceItem::NightFlowerTea:
    case ResourceItem::HoneyNightFlowerTea:
    case ResourceItem::BananaSkewer:
    case ResourceItem::HoneySkewer:
    case ResourceItem::Seaweed:
    case ResourceItem::Snail:
    case ResourceItem::WarmMeal:
    case ResourceItem::RoastedBanana:
    case ResourceItem::RoastedCoconut:
        return 2;
    case ResourceItem::FruitMeal:
    case ResourceItem::PicnicWrap:
        return 3;
    case ResourceItem::TrailRation:
        return 6;
    case ResourceItem::CoconutTreat:
        return 5;
    default:
        return 0;
    }
}

void Inventory::SetFreshnessContext(double now, double secondsPerDay, bool preservedStorage)
{
    if (std::isfinite(now) && now >= 0 && std::isfinite(secondsPerDay) && secondsPerDay >= .01 &&
        secondsPerDay <= 86400)
    {
        const double scale = preservedStorage ? 2 : 1;
        if (scale != freshnessScale)
        {
            const double factor = scale / freshnessScale;
            for (auto& slot : items)
            {
                if (slot.freshSpan > 0)
                {
                    slot.freshUntil = now + std::max(0.0, slot.freshUntil - now) * factor;
                    slot.freshSpan *= factor;
                }
            }
        }
        freshnessNow = now;
        freshnessDay = secondsPerDay;
        freshnessScale = scale;
    }
}

float Inventory::Freshness(const ItemSlot& slot, double now)
{
    if (ShelfLifeDays(slot.item) == 0 || slot.freshSpan <= 0)
    {
        return 1;
    }
    return float(std::max(0.0, std::min(1.0, (slot.freshUntil - now) / slot.freshSpan)));
}

float Inventory::Freshness(int index) const
{
    return Freshness(At(index), freshnessNow);
}

int Inventory::StackLimit(ResourceItem item)
{
    return MaxDurability(item) > 0 || item == ResourceItem::StorageKit || item == ResourceItem::CookingKit ||
                   item == ResourceItem::GardenKit || item == ResourceItem::CampfireKit ||
                   item == ResourceItem::DryingRackKit || item == ResourceItem::FiberBag ||
                   item == ResourceItem::ClayPot || item == ResourceItem::FieldNotebook ||
                   item == ResourceItem::Bucket || item == ResourceItem::WaterBucket ||
                   item == ResourceItem::VenomSpear || item == ResourceItem::ShellVest ||
                   item == ResourceItem::OwlCloak || item == ResourceItem::NightLantern ||
                   item == ResourceItem::BananaBoomerang || item == ResourceItem::Staff
               ? 1
               : 64;
}

bool Inventory::BulkMaterial(ResourceItem item)
{
    return item == ResourceItem::Wood || item == ResourceItem::Stone ||
           (item >= ResourceItem::PlantFiber && item <= ResourceItem::Resin) || item == ResourceItem::Rope;
}

int Inventory::CarryLimit(ResourceItem item) const
{
    const bool bag = playerLayout ? Equipped(ResourceItem::FiberBag) : Count(ResourceItem::FiberBag) > 0;
    return StackLimit(item) * (BulkMaterial(item) && bag ? 2 : 1);
}

bool Inventory::AddDried(ResourceItem item)
{
    CpuScope scope(CpuMetric::InventoryMutation);
    if (item != ResourceItem::Banana && item != ResourceItem::Mushroom && item != ResourceItem::Seaweed)
    {
        return false;
    }
    Inventory next = *this;
    // A separate slot avoids refreshing an existing stack's older food.
    for (int i = 0; i < OrdinaryCapacity(); ++i)
    {
        if (next.items[i].count == 0)
        {
            const double span = 6 * freshnessDay * freshnessScale;
            next.items[i] = {item, 1, 0, freshnessNow + span, span};
            *this = next;
            return true;
        }
    }
    return false;
}

int Inventory::MaxDurability(ResourceItem item)
{
    switch (item)
    {
    case ResourceItem::Torch:
        return 120;
    case ResourceItem::ResinTorch:
        return 240;
    case ResourceItem::WaxTorch:
        return 360;
    case ResourceItem::Pickaxe:
    case ResourceItem::Axe:
        return 64;
    case ResourceItem::RainCover:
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
    int limit = CarryLimit(item);
    const double freshSpan = ShelfLifeDays(item) * freshnessDay * freshnessScale;
    const double freshUntil = freshSpan > 0 ? freshnessNow + freshSpan : 0;
    for (int i = 0; i < OrdinaryCapacity(); ++i)
    {
        auto& slot = next[i];
        if (slot.item != item || slot.count >= limit)
            continue;
        if (remaining == 0)
        {
            break;
        }
        int amount = std::min(remaining, std::max(0, limit - slot.count));
        if (freshSpan > 0)
        {
            slot.freshUntil = std::min(slot.freshUntil, freshUntil);
            slot.freshSpan = std::max(slot.freshSpan, freshSpan);
        }
        slot.count += amount;
        remaining -= amount;
    }
    for (int i = 0; i < OrdinaryCapacity(); ++i)
    {
        auto& slot = next[i];
        if (remaining == 0)
            break;
        if (slot.count != 0)
            continue;
        int amount = std::min(remaining, limit);
        slot = {item, amount, MaxDurability(item), freshUntil, freshSpan};
        remaining -= amount;
    }
    if (remaining != 0)
        return false;
    items = next;
    return true;
}

int Inventory::EquipmentCategory(ResourceItem item)
{
    if (item == ResourceItem::Axe || item == ResourceItem::Pickaxe || item == ResourceItem::ClayPot ||
        item == ResourceItem::FieldNotebook || item == ResourceItem::VenomSpear || item == ResourceItem::Bucket ||
        item == ResourceItem::WaterBucket || IsCraftedWeapon(item))
        return 0;
    if (item == ResourceItem::Torch || item == ResourceItem::ResinTorch || item == ResourceItem::WaxTorch ||
        item == ResourceItem::NightLantern || item == ResourceItem::Umbrella)
        return 1;
    if (item == ResourceItem::FiberBag)
        return 2;
    if (item == ResourceItem::WinterCoat || item == ResourceItem::IceBag ||
        item == ResourceItem::RainCover || item == ResourceItem::ShellVest || item == ResourceItem::OwlCloak)
        return 3;
    return -1;
}

ResourceItem Inventory::Tool() const
{
    return playerLayout ? At(EquipmentIndex(0)).item : Selected();
}

bool Inventory::FillBucket()
{
    const int slot = playerLayout ? EquipmentIndex(0) : SelectedIndex();
    if (slot < 0 || slot >= Capacity || items[slot].item != ResourceItem::Bucket || items[slot].count != 1)
    {
        return false;
    }
    items[slot].item = ResourceItem::WaterBucket;
    return true;
}

bool Inventory::UseBucketWater()
{
    auto& tool = items[EquipmentIndex(0)];
    if (playerLayout && tool.item == ResourceItem::WaterBucket && tool.count == 1)
    {
        tool.item = ResourceItem::Bucket;
        return true;
    }
    for (int index = 0; index < OrdinaryCapacity(); ++index)
    {
        auto& slot = items[index];
        if (slot.item == ResourceItem::WaterBucket && slot.count == 1)
        {
            slot.item = ResourceItem::Bucket;
            return true;
        }
    }
    return false;
}

bool Inventory::BagCanBeRemoved() const
{
    if (playerLayout)
    {
        for (int i = PlayerSlots; i < BagSlots; ++i)
        {
            if (At(i).count > 0)
            {
                return false;
            }
        }
    }
    return true;
}

bool Inventory::SelectEquipment(int category)
{
    if (!playerLayout || category < 0 || category >= EquipmentSlots)
        return false;
    const int index = EquipmentIndex(category);
    if (At(index).count <= 0)
        return false;
    if (selected != index)
    {
        selected = index;
        return true;
    }
    if (category == 2 && !BagCanBeRemoved())
    {
        return false;
    }
    for (int i = 0; i < (category == 2 ? PlayerSlots : OrdinaryCapacity()); ++i)
    {
        if (items[i].count == 0)
        {
            items[i] = items[index];
            ClearSlot(index);
            selected = -1;
            return true;
        }
    }
    return false;
}

Inventory Inventory::UsePlayerLayout(bool legacy)
{
    Inventory overflow;
    if (playerLayout && !legacy)
        return overflow;
    Inventory source = *this;
    Inventory next;
    next.playerLayout = true;
    next.freshnessNow = freshnessNow;
    next.freshnessDay = freshnessDay;
    next.freshnessScale = freshnessScale;
    next.climateProtectionSeconds = climateProtectionSeconds;
    next.protectionSeconds = protectionSeconds;
    next.torchSeconds = torchSeconds;
    for (int i = 0; i < Capacity; ++i)
    {
        const auto& slot = source.items[i];
        if (slot.count <= 0)
            continue;
        const int category = EquipmentCategory(slot.item);
        const bool equipped = category == 3 || slot.item == ResourceItem::Umbrella ? i == worn
                              : category == 2 ? next.At(EquipmentIndex(2)).count == 0
                              : (slot.item == ResourceItem::Torch || slot.item == ResourceItem::ResinTorch ||
                                 slot.item == ResourceItem::WaxTorch)
                                  ? i == selected && At(worn).item != ResourceItem::Umbrella
                                  : i == selected;
        if (category >= 0 && equipped)
        {
            const int destination = EquipmentIndex(category);
            next.items[destination] = slot;
            if (category == 3)
                next.worn = destination;
            if (i == selected)
                next.selected = destination;
            source.items[i] = {};
        }
    }
    for (int i = 0; i < Capacity; ++i)
    {
        const auto& slot = source.items[i];
        if (slot.count <= 0)
            continue;
        // Moving a complete existing stack preserves its original freshness and over-limit amounts.
        int empty = -1;
        for (int j = 0; j < next.OrdinaryCapacity(); ++j)
            if (next.items[j].count == 0)
            {
                empty = j;
                break;
            }
        if (empty < 0)
            continue;
        next.items[empty] = slot;
        if (i == selected)
            next.selected = empty;
        source.items[i] = {};
    }
    source.playerLayout = false;
    source.selected = source.worn = -1;
    source.protectionSeconds = source.climateProtectionSeconds = source.torchSeconds = 0;
    *this = next;
    return source;
}

bool Inventory::ValidPlayerLayout() const
{
    if (!playerLayout)
        return false;
    for (int i = OrdinaryCapacity(); i < EquipmentFirst; ++i)
        if (items[i].count != 0)
            return false;
    for (int category = 0; category < EquipmentSlots; ++category)
    {
        const auto& slot = At(EquipmentIndex(category));
        if (slot.count > 0 && ((slot.item != ResourceItem::CoconutBomb && slot.count != 1) ||
                              EquipmentCategory(slot.item) != category))
            return false;
    }
    return worn == (At(EquipmentIndex(3)).count > 0 ? EquipmentIndex(3) : -1);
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
    if (playerLayout && index == EquipmentIndex(1))
    {
        torchSeconds = 0;
    }
}

bool Inventory::Remove(ResourceItem item, int count)
{
    CpuScope scope(CpuMetric::InventoryMutation);
    if (count <= 0 || Count(item) < count ||
        (item == ResourceItem::FiberBag && !BagCanBeRemoved() && count > Count(item) - 1))
        return false;
    std::array<int, Capacity> order;
    for (int i = 0; i < Capacity; ++i)
    {
        order[i] = i;
    }
    if (ShelfLifeDays(item) > 0)
    {
        std::stable_sort(order.begin(),
                         order.end(),
                         [this](int a, int b)
                         {
                             return items[a].freshUntil < items[b].freshUntil;
                         });
    }
    for (int i : order)
    {
        if (count == 0)
        {
            break;
        }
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
    return RemoveOne(selected);
}

bool Inventory::RemoveOne(int index)
{
    if (At(index).count == 0 || (playerLayout && index == EquipmentIndex(2) && !BagCanBeRemoved()))
    {
        return false;
    }
    if (--items[index].count == 0)
    {
        ClearSlot(index);
    }
    return true;
}

bool Inventory::RoastSelected()
{
    const ResourceItem raw = Selected();
    if (raw != ResourceItem::Banana && raw != ResourceItem::Coconut)
    {
        return false;
    }
    const float freshness = Freshness(selected);
    const ResourceItem cooked =
        raw == ResourceItem::Banana ? ResourceItem::RoastedBanana : ResourceItem::RoastedCoconut;
    Inventory next = *this;
    if (!next.RemoveSelected() || !next.Add(cooked, 1))
    {
        return false;
    }
    // Cooking must not turn stale ingredients fresh; merged stacks keep the oldest date.
    for (auto& slot : next.items)
    {
        if (slot.item == cooked)
        {
            slot.freshUntil = std::min(slot.freshUntil, freshnessNow + freshness * slot.freshSpan);
        }
    }
    *this = next;
    return true;
}

void Inventory::GiveStarterMaterials()
{
    Add(ResourceItem::Wood, 5);
    Add(ResourceItem::Stone, 5);
}

#ifndef NDEBUG
bool Inventory::GiveDeveloperMaterials()
{
    // Use ordinary stacks and freshness; never replace equipment or grant a partial bundle.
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
    Inventory next = *this;
    for (const auto item : materials)
    {
        if (!next.Add(item, 37))
        {
            return false;
        }
    }
    *this = next;
    return true;
}
#endif

ResourceItem Inventory::Slot(int page, int slot) const
{
    if (playerLayout)
    {
        return page == 0 && slot >= 0 && slot < OrdinaryCapacity() ? At(slot).item : ResourceItem::Count;
    }
    if (page < 0 || page >= PageCount || slot < 0 || slot >= 8)
        return ResourceItem::Count;
    return At(page * 8 + slot).item;
}

bool Inventory::Select(int page, int slot)
{
    ResourceItem item = Slot(page, slot);
    if (item == ResourceItem::Count)
        return false;
    if (playerLayout)
    {
        const int category = EquipmentCategory(item);
        if (category >= 0)
        {
            const int destination = EquipmentIndex(category);
            std::swap(items[slot], items[destination]);
            selected = destination;
            if (category == 3)
            {
                worn = destination;
                protectionSeconds = 0;
            }
            if (category == 1)
            {
                torchSeconds = 0;
            }
        }
        else
        {
            selected = slot;
        }
        return true;
    }
    selected = page * 8 + slot;
    if (item == ResourceItem::WinterCoat || item == ResourceItem::Umbrella || item == ResourceItem::IceBag ||
        item == ResourceItem::RainCover)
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
    if (playerLayout)
    {
        const int category = EquipmentCategory(item);
        if (category < 0)
        {
            return false;
        }
        const auto& slot = At(EquipmentIndex(category));
        return slot.item == item && slot.count > 0 && (MaxDurability(item) == 0 || slot.durability > 0);
    }
    bool protection = item == ResourceItem::WinterCoat || item == ResourceItem::Umbrella ||
                      item == ResourceItem::IceBag || item == ResourceItem::RainCover;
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
    if (resource == ResourceItem::Stone || resource == ResourceItem::Wood || resource == ResourceItem::Resin)
        DamageSlot(playerLayout ? EquipmentIndex(0) : selected, 1);
}

void Inventory::UpdateProtection(float seconds, float temperature, bool sunlight, bool raining)
{
    if (!std::isfinite(seconds) || seconds <= 0)
        return;
    climateProtectionSeconds = std::max(0.f, climateProtectionSeconds - seconds);
    const bool umbrellaActive =
        Equipped(ResourceItem::Umbrella) && (raining || (temperature >= 30 && sunlight));
    const bool clothingActive = (raining && Equipped(ResourceItem::RainCover)) ||
                                (temperature < 8 && Equipped(ResourceItem::WinterCoat)) ||
                                (temperature >= 30 && Equipped(ResourceItem::IceBag));
    if (!clothingActive && !umbrellaActive)
        return;
    protectionSeconds += seconds;
    // Ten seconds of effective environmental protection consumes one durability point.
    if (protectionSeconds >= 10)
    {
        const float elapsed = std::floor(protectionSeconds / 10);
        protectionSeconds = std::fmod(protectionSeconds, 10.f);
        const auto wear = [&](int index)
        {
            DamageSlot(index, int(std::min(float(At(index).durability), elapsed)));
        };
        if (clothingActive || (umbrellaActive && !playerLayout))
            wear(worn);
        if (umbrellaActive && playerLayout)
            wear(EquipmentIndex(1));
    }
}

bool Inventory::CanHarvest(ResourceItem resource) const
{
    return resource == ResourceItem::Stone ? Equipped(ResourceItem::Pickaxe)
           : (resource == ResourceItem::Wood || resource == ResourceItem::Resin) ? Equipped(ResourceItem::Axe)
                                                                                 : true;
}

bool Inventory::ProtectsFromCold(float temperature) const
{
    return temperature < 8 && (climateProtectionSeconds > 0 || Equipped(ResourceItem::WinterCoat));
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
    return Equipped(ResourceItem::Umbrella) || Equipped(ResourceItem::RainCover);
}

bool Inventory::Empty() const
{
    return std::all_of(items.begin(),
                       items.end(),
                       [](const ItemSlot& slot)
                       {
                           return slot.count == 0;
                       });
}

Inventory Inventory::TakeAll()
{
    CpuScope scope(CpuMetric::InventoryMutation);
    Inventory contents = *this;
    contents.playerLayout = false;
    contents.selected = contents.worn = -1;
    contents.protectionSeconds = contents.climateProtectionSeconds = 0;
    contents.torchSeconds = 0;
    items = {};
    selected = worn = -1;
    protectionSeconds = climateProtectionSeconds = 0;
    torchSeconds = 0;
    return contents;
}

bool Inventory::ExtractSlot(int index, Inventory& contents)
{
    CpuScope scope(CpuMetric::InventoryMutation);
    if ((playerLayout && index == EquipmentIndex(2) && !BagCanBeRemoved()) || this == &contents ||
        !contents.Empty() || index < 0 || index >= Capacity || At(index).count <= 0 ||
        (playerLayout && index >= OrdinaryCapacity() && index < EquipmentFirst))
    {
        return false;
    }
    Inventory result;
    result.freshnessNow = freshnessNow;
    result.freshnessDay = freshnessDay;
    result.freshnessScale = freshnessScale;
    result.items[0] = items[index];
    contents = result;
    ClearSlot(index);
    return true;
}

bool Inventory::DisplaySelectedOne(Inventory& destination, int slot)
{
    if (this == &destination || destination.playerLayout || slot < 0 || slot >= Capacity ||
        destination.At(slot).count != 0 || At(selected).count == 0)
    {
        return false;
    }
    ItemSlot display = At(selected);
    display.count = 1;
    if (!RemoveSelected())
    {
        return false;
    }
    destination.items[slot] = display;
    return true;
}

bool Inventory::TransferSlotTo(int index, Inventory& destination, int destinationCapacity)
{
    CpuScope scope(CpuMetric::InventoryMutation);
    if (this == &destination || index < 0 || index >= Capacity || index == worn ||
        (playerLayout && index >= EquipmentFirst) || items[index].count <= 0 || destinationCapacity <= 0 ||
        destinationCapacity > Capacity)
    {
        return false;
    }
    Inventory target = destination;
    destinationCapacity = std::min(destinationCapacity, target.OrdinaryCapacity());
    ItemSlot source = items[index];
    if (source.freshSpan > 0 && freshnessScale != target.freshnessScale)
    {
        const double now = std::max(freshnessNow, target.freshnessNow);
        const double factor = target.freshnessScale / freshnessScale;
        source.freshUntil = now + std::max(0.0, source.freshUntil - now) * factor;
        source.freshSpan *= factor;
        target.freshnessNow = now;
    }
    int remaining = source.count;
    const int limit = target.CarryLimit(source.item);
    for (int i = 0; i < destinationCapacity; ++i)
    {
        auto& slot = target.items[i];
        if (slot.item == source.item && limit > 1)
        {
            const int moved = std::min(remaining, std::max(0, limit - slot.count));
            if (moved > 0 && source.freshSpan > 0)
            {
                slot.freshUntil = std::min(slot.freshUntil, source.freshUntil);
                slot.freshSpan = std::max(slot.freshSpan, source.freshSpan);
            }
            slot.count += moved;
            remaining -= moved;
        }
    }
    for (int i = 0; i < destinationCapacity && remaining > 0; ++i)
    {
        auto& slot = target.items[i];
        if (slot.count == 0)
        {
            slot = source;
            slot.count = std::min(remaining, limit);
            remaining -= slot.count;
        }
    }
    if (remaining > 0)
    {
        return false;
    }
    destination = target;
    ClearSlot(index);
    return true;
}

void Inventory::UpdateTorch(float seconds)
{
    if (!HasBurningTorch() || !std::isfinite(seconds) || seconds <= 0)
    {
        return;
    }
    torchSeconds += std::min(seconds, 3600.f);
    const int spent = int(torchSeconds);
    torchSeconds -= spent;
    if (spent > 0)
    {
        DamageSlot(playerLayout ? EquipmentIndex(1) : selected, spent);
    }
}

const std::array<CraftRecipe, 35>& CraftingSystem::Recipes()
{
    static const std::array<CraftRecipe, 35> recipes = {
        {{ResourceItem::Pickaxe,
          2,
          3,
          0,
          "바위 채집용 / 선택하여 사용",
          0,
          0,
          "tool.pickaxe",
          RecipeCategory::Tools,
          RecipeUnlock::FirstPickaxe},
         {ResourceItem::Axe,
          3,
          2,
          0,
          "목재 채집용 / 선택하여 사용",
          0,
          0,
          "tool.axe",
          RecipeCategory::Tools,
          RecipeUnlock::FirstAxe},
         {ResourceItem::WinterCoat,
          2,
          0,
          4,
          "영하 방한 / 재선택 시 해제",
          0,
          0,
          "clothing.winter_coat",
          RecipeCategory::Clothing,
          RecipeUnlock::FirstCoat},
         {ResourceItem::Umbrella,
          3,
          0,
          2,
          "비·뜨거운 햇빛 차단",
          0,
          0,
          "clothing.umbrella",
          RecipeCategory::Clothing},
         {ResourceItem::IceBag,
          0,
          3,
          2,
          "30도 이상 더위 보호",
          0,
          0,
          "survival.ice_bag",
          RecipeCategory::Survival},
         {ResourceItem::TrailRation,
          0,
          0,
          2,
          "포만감 +55 / 체력 +12",
          2,
          0,
          "food.trail_ration",
          RecipeCategory::Food},
         {ResourceItem::FruitMeal,
          0,
          0,
          0,
          "포만감 +65 / 체력 +30",
          2,
          1,
          "food.fruit_meal",
          RecipeCategory::Food},
         {ResourceItem::HerbalPoultice,
          1,
          0,
          3,
          "체력 +40 / 선택해 사용",
          0,
          0,
          "survival.herbal_poultice",
          RecipeCategory::Survival},
         {ResourceItem::StorageKit,
          6,
          2,
          0,
          "12칸 보관함 / 선택 후 땅 클릭 설치",
          0,
          0,
          "home.storage_kit",
          RecipeCategory::Survival},
         {ResourceItem::CookingKit,
          4,
          6,
          0,
          "조리대 / 선택 후 땅 클릭 설치",
          0,
          0,
          "home.cooking_kit",
          RecipeCategory::Survival},
         {ResourceItem::WarmMeal,
          0,
          0,
          2,
          "따뜻한 한 끼 / 포만 +60 · 체력 +35",
          1,
          1,
          "food.warm_meal",
          RecipeCategory::Food,
          RecipeUnlock::AfterTutorial,
          true},
         {ResourceItem::PicnicWrap,
          0,
          0,
          1,
          "휴대용 간식 / 포만 +35 · 체력 +8",
          1,
          0,
          "food.picnic_wrap",
          RecipeCategory::Food,
          RecipeUnlock::CookingErrandReward,
          false,
          "소담의 음식 의뢰 완료 후 배우기"},
         {ResourceItem::CoconutTreat,
          0,
          0,
          0,
          "주민 선물 / 친밀도 +15 · 먹으면 포만 +20 / 체력 +5",
          1,
          2,
          "food.coconut_treat",
          RecipeCategory::Food,
          RecipeUnlock::AfterTutorial,
          true},
         {ResourceItem::GardenKit,
          4,
          2,
          0,
          "작은 텃밭 / 최대 2개 · 선택 후 땅 클릭 설치",
          0,
          0,
          "home.garden_kit",
          RecipeCategory::Survival},
         {ResourceItem::Torch,
          1,
          0,
          0,
          "꼬리 칸에 장착하는 야간 조명",
          0,
          0,
          "survival.torch",
          RecipeCategory::Tools,
          RecipeUnlock::AfterTutorial,
          false,
          "기초 생존 제작",
          {{{ResourceItem::PlantFiber, 1}}}},
         {ResourceItem::CampfireKit,
          4,
          4,
          0,
          "모닥불 설치 / R 목재 1개로 60초 보충 · 최대 240초",
          0,
          0,
          "home.campfire_kit",
          RecipeCategory::Survival},
         {ResourceItem::Rope,
          0,
          0,
          0,
          "식물 섬유를 꼬아 만드는 제작 재료",
          0,
          0,
          "survival.rope",
          RecipeCategory::Survival,
          RecipeUnlock::AfterTutorial,
          false,
          "기초 생존 제작",
          {{{ResourceItem::PlantFiber, 3}}}},
         {ResourceItem::FiberBag,
          0,
          0,
          0,
          "가방 착용 시 일반 소지 칸 7 → 13 / 재료 묶음 64 → 128",
          0,
          0,
          "survival.fiber_bag",
          RecipeCategory::Survival,
          RecipeUnlock::AfterTutorial,
          false,
          "기초 생존 제작",
          {{{ResourceItem::PlantFiber, 5}, {ResourceItem::Rope, 1}}}},
         {ResourceItem::ClayPot,
          0,
          2,
          0,
          "모닥불 앞 R로 올리기 / 빈손 R로 회수",
          0,
          0,
          "survival.clay_pot",
          RecipeCategory::Survival,
          RecipeUnlock::AfterTutorial,
          false,
          "기초 생존 제작",
          {{{ResourceItem::Clay, 3}}}},
         {ResourceItem::DryingRackKit,
          4,
          0,
          0,
          "설치 후 R / 바나나·버섯·미역 1개를 반나절 건조",
          0,
          0,
          "home.drying_rack",
          RecipeCategory::Survival,
          RecipeUnlock::AfterTutorial,
          false,
          "기초 생존 제작",
          {{{ResourceItem::Rope, 1}, {ResourceItem::Twig, 4}}}},
         {ResourceItem::RainCover,
          0,
          0,
          0,
          "선택해 착용 / 비로 인한 체온 변화 보호",
          0,
          0,
          "clothing.rain_cover",
          RecipeCategory::Clothing,
          RecipeUnlock::AfterTutorial,
          false,
          "기초 생존 제작",
          {{{ResourceItem::PlantFiber, 4}, {ResourceItem::Resin, 1}, {ResourceItem::Rope, 1}}}},
         {ResourceItem::MushroomSoup,
          0,
          0,
          1,
          "냄비 필요 / 빈 양동이 반환 / 포만 +50 · 체력 +25",
          0,
          0,
          "food.mushroom_soup",
          RecipeCategory::Food,
          RecipeUnlock::AfterTutorial,
          true,
          "기초 생존 제작",
          {{{ResourceItem::Mushroom, 1}, {ResourceItem::WaterBucket, 1}}},
          ResourceItem::ClayPot},
         {ResourceItem::BananaSkewer,
          0,
          0,
          0,
          "불 또는 조리대 필요 / 포만 +40 · 체력 +15",
          2,
          0,
          "food.banana_skewer",
          RecipeCategory::Food,
          RecipeUnlock::AfterTutorial,
          true,
          "기초 생존 제작",
          {{{ResourceItem::Twig, 1}}}},
         {ResourceItem::FieldNotebook,
          0,
          0,
          0,
          "선택하면 탐사 기록 열기 / J 닫기",
          0,
          0,
          "exploration.field_notebook",
          RecipeCategory::Survival,
          RecipeUnlock::AfterTutorial,
          false,
          "기초 생존 제작",
          {{{ResourceItem::PlantFiber, 2}, {ResourceItem::Twig, 1}}}},
         {ResourceItem::HoneySkewer, 0, 0, 0,
          "불 또는 조리대 필요 / 포만 +55 · 체력 +15", 0, 0,
          "food.honey_skewer", RecipeCategory::Food, RecipeUnlock::AfterTutorial, true,
          "기초 생존 제작", {{{ResourceItem::BananaSkewer, 1}, {ResourceItem::HoneyDrop, 1}}}},
         {ResourceItem::VenomSpear, 0, 0, 0,
          "도구 칸 착용 / 적중 시 3초 동안 매초 독 피해 2", 0, 0,
          "weapon.venom_spear", RecipeCategory::Tools, RecipeUnlock::AfterTutorial, false,
          "기초 생존 제작",
          {{{ResourceItem::Twig, 2}, {ResourceItem::Rope, 1}, {ResourceItem::VenomSac, 1}}}},
         {ResourceItem::ShellVest, 0, 0, 0,
          "의류 칸 착용 / 물리 방어 +3", 0, 0,
          "clothing.shell_vest", RecipeCategory::Clothing, RecipeUnlock::AfterTutorial, false,
          "기초 생존 제작", {{{ResourceItem::PillbugShell, 2}, {ResourceItem::Rope, 1}}}},
         {ResourceItem::Bucket, 0, 0, 0,
          "도구 칸에 장착할 수 있는 나무 양동이", 0, 0,
          "tool.bucket", RecipeCategory::Tools, RecipeUnlock::AfterTutorial, false,
          "기초 생존 제작", {{{ResourceItem::Wood, 2}, {ResourceItem::Rope, 1}}}},
         {ResourceItem::NightFlowerTea, 0, 0, 0,
          "냄비 필요 / 빈 양동이 반환 / 포만 +8 · 체력 +18", 0, 0,
          "food.night_flower_tea", RecipeCategory::Food, RecipeUnlock::AfterTutorial, true,
          "기초 생존 제작", {{{ResourceItem::NightFlower, 1}, {ResourceItem::WaterBucket, 1}}},
          ResourceItem::ClayPot},
         {ResourceItem::HoneyNightFlowerTea, 0, 0, 0,
          "밤꽃차에 꿀을 더한 차 / 포만 +18 · 체력 +28", 0, 0,
          "food.honey_night_flower_tea", RecipeCategory::Food, RecipeUnlock::AfterTutorial, false,
          "기초 생존 제작", {{{ResourceItem::NightFlowerTea, 1}, {ResourceItem::HoneyDrop, 1}}}},
         {ResourceItem::ResinTorch, 0, 0, 0,
          "꼬리 칸에 장착 / 기본 횃불의 2배인 240초 연소", 0, 0,
          "tool.resin_torch", RecipeCategory::Tools, RecipeUnlock::AfterTutorial, false,
          "기초 생존 제작", {{{ResourceItem::Torch, 1}, {ResourceItem::Resin, 2}}}},
         {ResourceItem::BananaBoomerang, 0, 0, 0,
          "경로의 적을 관통하고 돌아옵니다. 돌아온 뒤 다시 던질 수 있습니다.", 2, 0,
          "weapon.banana_boomerang", RecipeCategory::Tools, RecipeUnlock::AfterTutorial, false,
          "튜토리얼 진행 후 제작 가능",
          {{{ResourceItem::Twig, 2}, {ResourceItem::PlantFiber, 2}}}},
         {ResourceItem::Staff, 4, 2, 0,
          "앞쪽을 빠르게 휘둘러 타격하는 긴 근접 무기입니다.", 0, 0,
          "weapon.staff", RecipeCategory::Tools, RecipeUnlock::AfterTutorial, false,
          "튜토리얼 진행 후 제작 가능",
          {{{ResourceItem::Rope, 1}}}},
         {ResourceItem::CoconutBomb, 0, 0, 0,
          "착탄 지점 주변의 적에게 피해를 입힙니다. 한 번에 1개를 소모합니다.", 0, 1,
          "weapon.coconut_bomb", RecipeCategory::Tools, RecipeUnlock::AfterTutorial, false,
          "튜토리얼 진행 후 제작 가능",
          {{{ResourceItem::Resin, 1}, {ResourceItem::PlantFiber, 2}}}},
         {ResourceItem::WaxTorch, 0, 0, 0,
          "꼬리 칸에 장착 / 기본 횃불의 3배인 360초 연소", 0, 0,
          "tool.wax_torch", RecipeCategory::Tools, RecipeUnlock::AfterTutorial, false,
          "여왕 말벌 처치", {{{ResourceItem::Torch, 1}, {ResourceItem::QueenWax, 1}}}}}};
    return recipes;
}

static bool TakeCraftIngredients(Inventory& next, const CraftRecipe& recipe)
{
    for (const auto& ingredient : recipe.Ingredients())
    {
        if (ingredient.item == ResourceItem::WaterBucket)
        {
            for (int count = 0; count < ingredient.count; ++count)
            {
                if (!next.UseBucketWater())
                {
                    return false;
                }
            }
        }
        else if (ingredient.count > 0 && !next.Remove(ingredient.item, ingredient.count))
        {
            return false;
        }
    }
    return true;
}

CraftAvailability CraftingSystem::Evaluate(const Inventory& inventory,
                                           const CraftRecipe& recipe,
                                           bool unlocked,
                                           bool cookingStation,
                                           bool installedClayPot)
{
    CraftAvailability result;
    if (recipe.output < ResourceItem::Banana || recipe.output >= ResourceItem::Count)
    {
        return result;
    }
    const auto ingredients = recipe.Ingredients();
    for (const auto& ingredient : ingredients)
    {
        if (ingredient.count < 0)
        {
            return result;
        }
    }
    if (!unlocked)
    {
        result.status = CraftStatus::Locked;
        result.unlockHint = recipe.unlockHint;
        return result;
    }
    if (recipe.needsCookingStation && !cookingStation)
    {
        result.status = CraftStatus::StationRequired;
        return result;
    }
    for (const auto& ingredient : ingredients)
    {
        const int shortage = ingredient.count - inventory.Count(ingredient.item);
        if (shortage > 0)
        {
            result.missing[result.missingCount++] = {ingredient.item, shortage};
        }
    }
    if (recipe.requiredTool != ResourceItem::Count && inventory.Count(recipe.requiredTool) == 0 &&
        !(recipe.requiredTool == ResourceItem::ClayPot && installedClayPot && cookingStation))
    {
        result.missing[result.missingCount++] = {recipe.requiredTool, 1};
    }
    if (result.missingCount > 0)
    {
        result.status = CraftStatus::MissingMaterials;
        return result;
    }

    Inventory next = inventory;
    if (!TakeCraftIngredients(next, recipe))
    {
        return result;
    }
    result.status = next.Add(recipe.output, 1) ? CraftStatus::Ready : CraftStatus::InventoryFull;
    return result;
}

const char* CraftingSystem::StatusText(CraftStatus status)
{
    switch (status)
    {
    case CraftStatus::Ready:
        return "제작 가능";
    case CraftStatus::Locked:
        return "튜토리얼 진행 후 제작 가능";
    case CraftStatus::MissingMaterials:
        return "필요한 재료가 부족합니다";
    case CraftStatus::InventoryFull:
        return "가방에 완성품을 넣을 공간이 없습니다";
    case CraftStatus::StationRequired:
        return "조리대 또는 불이 켜진 모닥불 가까이에서 제작하세요";
    default:
        return "제작법 정보를 확인할 수 없습니다";
    }
}

bool CraftingSystem::CanCraft(const Inventory& inventory,
                              const CraftRecipe& recipe,
                              bool cookingStation,
                              bool installedClayPot)
{
    return Evaluate(inventory, recipe, true, cookingStation, installedClayPot).Ready();
}

bool CraftingSystem::Craft(Inventory& inventory,
                           std::size_t recipeIndex,
                           bool cookingStation,
                           bool installedClayPot)
{
    CpuScope scope(CpuMetric::Crafting);
    Profiler::Add(PerfCounter::CraftAttempts);
    if (recipeIndex >= Recipes().size() ||
        !CanCraft(inventory, Recipes()[recipeIndex], cookingStation, installedClayPot))
        return false;
    const auto& recipe = Recipes()[recipeIndex];
    // Commit a complete transaction; a failed output insertion cannot consume materials.
    Inventory next = inventory;
    if (!TakeCraftIngredients(next, recipe) || !next.Add(recipe.output, 1))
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

void HarvestableObject::ScheduleFruitRegrowth(double now, unsigned variation)
{
    if (!KeepsTree() || fruitReadyAt > 0)
    {
        return;
    }
    const auto& clock = TimeWeatherManager::Instance();
    const unsigned days = 3 + variation % 3 + (clock.State().season == Season::Autumn ? 2 : 0);
    fruitReadyAt = now + days * clock.Settings().secondsPerDay;
}

void HarvestableObject::ClearFruit()
{
    if (KeepsTree())
    {
        fruitMask = 0;
        durability = 0;
    }
}

bool HarvestableObject::RefreshFruit(double now)
{
    if (!KeepsTree() || fruitMask == (1u << fruitCount) - 1)
    {
        return false;
    }
    ScheduleFruitRegrowth(now, static_cast<unsigned>(lastStrike));
    if (now < fruitReadyAt || TimeWeatherManager::Instance().State().season == Season::Winter)
    {
        return false;
    }
    SetFruitCount(fruitCount);
    fruitReadyAt = 0;
    return true;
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
    return KeepsTree() ? 1 : collectedReward;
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

namespace
{
unsigned HarvestNight(const TimeWeatherManager& clock)
{
    const auto& time = clock.State();
    const unsigned days = 4 * clock.Settings().daysPerSeason;
    return (time.dayOfYear + days - (time.hour < time.sunrise ? 1 : 0)) % days;
}
}

bool HarvestableObject::Nocturnal() const
{
    return item == ResourceItem::Snail || item == ResourceItem::NightFlower;
}

bool HarvestableObject::AvailableToHarvest() const
{
    const auto& weather = TimeWeatherManager::Instance().State();
    return !Depleted() && (!Aquatic() || !weather.LakeFrozen()) && (!Nocturnal() || weather.isNight);
}

bool HarvestableObject::AvailableForLifeForage(bool resident) const
{
    return AvailableToHarvest() &&
           (resident || item == ResourceItem::PlantFiber || item == ResourceItem::Mushroom ||
            item == ResourceItem::Clay || KeepsTree());
}

bool HarvestableObject::TakeLifeForage(double elapsed, bool resident)
{
    if (!AvailableForLifeForage(resident))
    {
        return false;
    }
    if (!KeepsTree())
    {
        durability = 0;
        ScheduleGrassRegrowth(elapsed);
        if (Nocturnal())
        {
            fruitReadyAt = -double(HarvestNight(TimeWeatherManager::Instance()) + 1);
        }
        return true;
    }
    if (KeepsTree())
    {
        for (unsigned i = 0; i < fruitCount; ++i)
        {
            if (FruitAvailable(i))
            {
                fruitMask &= ~(1u << i);
                --durability;
                ScheduleFruitRegrowth(elapsed, static_cast<unsigned>(elapsed));
                return true;
            }
        }
    }
    return false;
}

void HarvestableObject::ScheduleGrassRegrowth(double now)
{
    if (item == ResourceItem::PlantFiber && Depleted() && fruitReadyAt == 0.)
    {
        fruitReadyAt = now + TimeWeatherManager::Instance().Settings().secondsPerDay * .25;
    }
}

bool HarvestableObject::RefreshGrass(double now)
{
    ScheduleGrassRegrowth(now);
    if (item != ResourceItem::PlantFiber || !Depleted() || now < fruitReadyAt)
    {
        return false;
    }
    durability = 1;
    fruitReadyAt = 0.;
    return true;
}

bool HarvestableObject::RefreshNocturnal()
{
    if (!Nocturnal() || !Depleted())
    {
        return false;
    }

    const auto& clock = TimeWeatherManager::Instance();
    if (!clock.State().isNight || (Aquatic() && clock.State().LakeFrozen()) ||
        fruitReadyAt == -double(HarvestNight(clock) + 1))
    {
        return false;
    }
    durability = 1;
    fruitReadyAt = 0;
    return true;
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
                                          Inventory& inventory,
                                          int woodReward,
                                          bool dropWood)
{
    CpuScope scope(CpuMetric::Harvest);
    if (item == ResourceItem::Wood && (woodReward < 2 || woodReward > 3))
    {
        return HarvestResult::Miss;
    }
    if (source != HitSource::Neck || strike == 0 || strike == lastStrike || !AvailableToHarvest() || damage <= 0 ||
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
        Profiler::Add(PerfCounter::HarvestHits);
        Profiler::Add(PerfCounter::HarvestRewards);
        return HarvestResult::Collected;
    }
    if ((item == ResourceItem::Wood || item == ResourceItem::Stone) && damage < durability)
    {
        durability -= damage;
        inventory.WearTool(item);
        Profiler::Add(PerfCounter::HarvestHits);
        return HarvestResult::Damaged;
    }
    // Reserve the whole reward before consuming the resource.
    const int reward = item == ResourceItem::Wood ? woodReward : (Nocturnal() || item == ResourceItem::Carrot) ? 1 : 2;
    if (!(item == ResourceItem::Wood && dropWood) && !inventory.Add(item, reward))
        return HarvestResult::InventoryFull;
    collectedReward = reward;
    durability = 0;
    if (Nocturnal())
    {
        fruitReadyAt = -double(HarvestNight(TimeWeatherManager::Instance()) + 1);
    }
    inventory.WearTool(item);
    Profiler::Add(PerfCounter::HarvestHits);
    Profiler::Add(PerfCounter::HarvestRewards);
    return HarvestResult::Collected;
}

const char* HarvestableObject::Name(ResourceItem value)
{
    switch (value)
    {
    case ResourceItem::BananaBoomerang:
        return "바나나 부메랑";
    case ResourceItem::Staff:
        return "여의봉";
    case ResourceItem::CoconutBomb:
        return "코코넛 폭탄";
    case ResourceItem::WoodTile:
        return "나무 타일";
    case ResourceItem::MarbleTile:
        return "대리석 타일";
    case ResourceItem::StoneTile:
        return "석재 타일";
    case ResourceItem::WoodFence:
        return "나무 울타리";
    case ResourceItem::StoneFence:
        return "돌 울타리";
    case ResourceItem::WovenFence:
        return "엮은 울타리";
    case ResourceItem::Bed:
        return "침대";
    case ResourceItem::Tent:
        return "텐트";
    case ResourceItem::MosaicTile:
        return "모자이크 타일";
    case ResourceItem::FlowerPot:
        return "화분";
    case ResourceItem::ShellInlayTile:
        return "조개 장식 타일";
    case ResourceItem::TealGlazedTile:
        return "청록 유약 타일";
    case ResourceItem::WoodenShelf:
        return "나무 선반";
    case ResourceItem::WoodenGate:
        return "나무 울타리 문";
    case ResourceItem::Carrot:
        return "당근";
    case ResourceItem::LowCabinet:
        return "낮은 수납장";
    case ResourceItem::WoodDiningTable:
        return "나무 식탁";
    case ResourceItem::MarbleDiningTable:
        return "대리석 식탁";
    case ResourceItem::PearlDiningTable:
        return "자개 식탁";
    case ResourceItem::WoodenChair:
        return "나무 의자";
    case ResourceItem::SingleSofa:
        return "1인용 소파";
    case ResourceItem::DoubleSofa:
        return "2인용 소파";
    case ResourceItem::RockingChair:
        return "흔들의자";
    case ResourceItem::TeaTable:
        return "낮은 티테이블";
    case ResourceItem::NightFlowerTea:
        return "밤꽃차";
    case ResourceItem::HoneyNightFlowerTea:
        return "꿀 밤꽃차";
    case ResourceItem::ResinTorch:
        return "수지 횃불";
    case ResourceItem::WaterBucket:
        return "물이 든 양동이";
    case ResourceItem::Bucket:
        return "양동이";
    case ResourceItem::SleepingBag:
        return "침낭";
    case ResourceItem::NightFlower:
        return "밤꽃";
    case ResourceItem::PlantFiber:
        return "식물 섬유";
    case ResourceItem::Twig:
        return "나뭇가지";
    case ResourceItem::Clay:
        return "점토";
    case ResourceItem::Mushroom:
        return "버섯";
    case ResourceItem::Resin:
        return "나무 수지";
    case ResourceItem::Rope:
        return "밧줄";
    case ResourceItem::FiberBag:
        return "섬유 가방";
    case ResourceItem::ClayPot:
        return "점토 냄비";
    case ResourceItem::DryingRackKit:
        return "건조대 설치 꾸러미";
    case ResourceItem::RainCover:
        return "방수 덮개";
    case ResourceItem::MushroomSoup:
        return "버섯 미역 수프";
    case ResourceItem::BananaSkewer:
        return "구운 바나나 꼬치";
    case ResourceItem::FieldNotebook:
        return "탐사 수첩";
    case ResourceItem::QueenWax:
        return "여왕벌 밀랍";
    case ResourceItem::Antidote:
        return "독 해독제";
    case ResourceItem::WaxTorch:
        return "밀랍 횃불";
    case ResourceItem::HoneyDrop:
        return "꿀방울";
    case ResourceItem::VenomSac:
        return "독주머니";
    case ResourceItem::PillbugShell:
        return "콩벌레 등껍질";
    case ResourceItem::HoneySkewer:
        return "꿀 바나나 꼬치";
    case ResourceItem::VenomSpear:
        return "독침 창";
    case ResourceItem::ShellVest:
        return "등껍질 조끼";
    case ResourceItem::OwlCloak:
        return "부엉이 깃 망토";
    case ResourceItem::NightLantern:
        return "밤길 등불";
    case ResourceItem::WinterFur:
        return "거수의 겨울털";
    case ResourceItem::RoastedBanana:
        return "구운 바나나";
    case ResourceItem::RoastedCoconut:
        return "구운 코코넛";
    case ResourceItem::Torch:
        return "꼬리 횃불";
    case ResourceItem::CampfireKit:
        return "모닥불 설치 꾸러미";
    case ResourceItem::StorageKit:
        return "보관함 설치 꾸러미";
    case ResourceItem::CookingKit:
        return "조리대 설치 꾸러미";
    case ResourceItem::WarmMeal:
        return "따뜻한 한 끼";
    case ResourceItem::PicnicWrap:
        return "나들이 과일쌈";
    case ResourceItem::CoconutTreat:
        return "코코넛 과자";
    case ResourceItem::GardenKit:
        return "텃밭 설치 꾸러미";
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
