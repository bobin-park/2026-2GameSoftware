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
    default:
        return "알 수 없음";
    }
}
} // namespace tutorial
