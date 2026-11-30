#pragma once
#include "HarvestableObject.h"
#include "TimeWeatherManager.h"

namespace tutorial
{
inline unsigned ResourceSeasonPercent(ResourceItem item, Season season)
{
    switch (item)
    {
    case ResourceItem::PlantFiber:
        return season == Season::Spring ? 150 : 30;
    case ResourceItem::Seaweed:
        return season == Season::Spring ? 150 : season == Season::Winter ? 30 : 100;
    case ResourceItem::Wood:
        return season == Season::Summer ? 150 : 100;
    case ResourceItem::Banana:
        return season == Season::Summer ? 150 : season == Season::Winter ? 0 : 30;
    case ResourceItem::Mushroom:
        return season == Season::Autumn ? 150 : season == Season::Winter ? 0 : 30;
    case ResourceItem::Twig:
        return season == Season::Autumn ? 150 : 100;
    case ResourceItem::Resin:
        return season == Season::Summer ? 150 : season == Season::Winter ? 30 : 100;
    case ResourceItem::Snail:
        return season == Season::Winter ? 30 : 100;
    default:
        return 100;
    }
}
}
