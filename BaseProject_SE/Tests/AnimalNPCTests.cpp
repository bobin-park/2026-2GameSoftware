#include "AnimalNPC.h"
#include <cassert>

using namespace tutorial;

int main()
{
    AnimalNPC recipient;
    recipient.house = 0;
    recipient.affection = 90;
    Inventory treats;
    StatComponent recipientStats;
    TimeWeatherState giftTime;
    giftTime.hour = 12;
    assert(recipient.GiftValue(ResourceItem::CoconutTreat, Season::Winter) == 15);
    assert(treats.Add(ResourceItem::CoconutTreat, 2));
    assert(treats.Select(0, 0));
    giftTime.hour = 22;
    assert(recipient.Give(treats, recipientStats, giftTime) == 0);
    assert(treats.Count(ResourceItem::CoconutTreat) == 2);
    giftTime.hour = 12;
    assert(recipient.Give(treats, recipientStats, giftTime) == 10);
    assert(recipient.affection == 100);
    assert(treats.Count(ResourceItem::CoconutTreat) == 1);
    assert(recipientStats.HasAnimalTrait(0));
    assert(recipient.Give(treats, recipientStats, giftTime) == 0);
    assert(treats.Count(ResourceItem::CoconutTreat) == 1);
    AnimalNPC giraffe;
    giraffe.species = AnimalSpecies::Giraffe;
    TimeWeatherState daytime;
    daytime.hour = 12;
    assert(giraffe.Active(daytime));
    daytime.hour = 18;
    assert(!giraffe.Active(daytime));
    StatComponent giraffeStats;
    giraffeStats.UnlockAnimalTrait(4);
    assert(!giraffeStats.HasAnimalTrait(4)); // No unplanned reward mapped to an existing species.

    AnimalNPC bear;
    bear.species = AnimalSpecies::Bear;
    bear.house = 1;
    Inventory inventory;
    StatComponent stats;
    TimeWeatherState time;
    time.season = Season::Winter;
    time.hour = 12;
    assert(inventory.Add(ResourceItem::WinterCoat, 4));
    for (int slot = 0; slot < 4; ++slot)
    {
        assert(inventory.Select(0, slot));
        assert(bear.Give(inventory, stats, time) == 25);
    }
    assert(bear.affection == 100 && stats.HasAnimalTrait(1));
    assert(inventory.Add(ResourceItem::Wood, 2));
    assert(inventory.Select(0, 0));
    assert(bear.Give(inventory, stats, time) == 0);
    assert(inventory.Count(ResourceItem::Wood) == 2);

    AnimalNPC owl;
    owl.species = AnimalSpecies::Owl;
    owl.house = 3;
    assert(owl.Give(inventory, stats, time) == 0);
    time.hour = 18;
    assert(owl.Give(inventory, stats, time) == 5);
    assert(owl.GiftValue(ResourceItem::IceBag, Season::Summer) == 25);
    assert(owl.GiftValue(ResourceItem::IceBag, Season::Winter) == 5);
    time.hour = 6;
    assert(!owl.Active(time));
    time.hour = 0;
    assert(owl.Active(time));

    StatComponent normal;
    time.weather = SeasonalWeather::SevereCold;
    time.temperatureCelsius = -16;
    stats.UpdateTemperature(10, time, false, false);
    normal.UpdateTemperature(10, time, false, false);
    assert(stats.Temperature() > normal.Temperature());
    const auto before = stats.Temperature();
    stats.UpdateTemperature(1, time, false, true);
    assert(stats.Temperature() > before);
}
