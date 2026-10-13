#include "../SimpleGame/HarvestableObject.h"
#include "../SimpleGame/DayNightShadowController.h"
#include "../SimpleGame/FirstLevel.h"
#include <cassert>
#include <limits>

using namespace tutorial;

void TestProgression()
{
    StatComponent stats;
    stats.health = 1;
    assert(!stats.AddExperience(-1));
    assert(!stats.AddExperience(59));
    assert(stats.health == 1);
    assert(stats.AddExperience(101));
    assert(stats.level == 3 && stats.health == 124 && stats.Attack() == 22);
    assert(stats.experience == 0 && stats.totalExperience == 160);
    assert(stats.AddExperience(std::numeric_limits<int>::max()));
    assert(stats.level == 30 && stats.health == stats.MaxHealth());
    assert(stats.experience == 0);
}

void TestHarvest()
{
    StatComponent stats;
    Inventory inventory;
    Vec3 head{0, 1.75f, 2.4f};
    HarvestableObject fruit(ResourceItem::Banana, {0, 3.4f, 2.4f});
    assert(fruit.ApplyHit(HitSource::Body, 1, head, 999, stats, inventory) == HarvestResult::Miss);
    assert(fruit.Durability() == 28);
    assert(fruit.ApplyHit(HitSource::Neck, 1, {9, 0, 9}, 999, stats, inventory) == HarvestResult::Miss);
    assert(fruit.ApplyHit(HitSource::Neck, 1, head, 14, stats, inventory) == HarvestResult::Damaged);
    assert(fruit.ApplyHit(HitSource::Neck, 1, head, 14, stats, inventory) == HarvestResult::Miss);
    assert(stats.totalExperience == 0 && inventory.Count(ResourceItem::Banana) == 0);
    assert(fruit.ApplyHit(HitSource::Neck, 2, head, 14, stats, inventory) == HarvestResult::Collected);
    assert(stats.totalExperience == 40 && inventory.Count(ResourceItem::Banana) == 2);
    assert(fruit.ApplyHit(HitSource::Neck, 3, head, 999, stats, inventory) == HarvestResult::Miss);

    HarvestableObject seaweed(ResourceItem::Seaweed, {0, -.25f, 2.4f});
    stats.health = 1;
    assert(seaweed.ApplyHit(HitSource::Neck, 4, head, 99, stats, inventory) == HarvestResult::Collected);
    assert(stats.level == 2 && stats.health == stats.MaxHealth());
    assert(inventory.Count(ResourceItem::Seaweed) == 2);

    HarvestableObject full(ResourceItem::Snail, {0, -.25f, 2.4f});
    assert(inventory.Add(ResourceItem::Snail, 22 * 64));
    int exp = stats.totalExperience;
    assert(full.ApplyHit(HitSource::Neck, 5, head, 99, stats, inventory) == HarvestResult::InventoryFull);
    assert(!full.Depleted() && stats.totalExperience == exp);
}

void TestSolarCycle()
{
    DayNightShadowController controller;
    TimeWeatherState time;
    for (double hour : {0., 5.99, 18., 23.99})
    {
        time.hour = hour;
        controller.Update(time);
        assert(!controller.State().shadowsEnabled && controller.State().intensity < .1f);
        assert(controller.State().toSun.y <= .0001f);
    }
    time.hour = 6;
    controller.Update(time);
    assert(controller.State().shadowsEnabled);
    time.hour = 8;
    controller.Update(time);
    Vec3 morning = controller.State().toSun;
    time.hour = 16;
    controller.Update(time);
    assert(morning.x * controller.State().toSun.x < 0);
    time.hour = 12;
    controller.Update(time);
    assert(controller.State().shadowsEnabled && controller.State().intensity > .9f);
}

void TestPlacement()
{
    for (unsigned int seed = 1; seed <= 32; ++seed)
    {
        FirstLevel level(seed);
        assert(level.resources.size() >= 6 && level.Connected());
        for (const auto& resource : level.resources)
        {
            int cell = level.CellIndex(resource.position);
            // Tutorial samples use connected ground; natural resources retain their support terrain.
            assert(cell >= 0 && (level.cells[cell] == 0 || !level.CanWalk(resource.position)));
            bool reachable = false;
            for (int neighbor : {cell - 1, cell + 1, cell - FirstLevel::Side, cell + FirstLevel::Side})
            {
                if (level.cells[neighbor] != 0)
                    continue;
                Vec3 from = level.CellCenter(neighbor);
                Vec3 direction = (resource.position - from) * .25f;
                from = from + Vec3{direction.x, 0, direction.z};
                Transform pose;
                pose.position = from;
                pose.yaw = std::atan2(direction.x, direction.z);
                Vec3 head = SceneMatrix::FromTransform(pose).Point(NeckActionComponent::PeakOffset());
                reachable = reachable || (level.CanWalk(from) && level.CanHarvest(resource, from, head));
            }
            assert(reachable);
        }
    }
}

void TestWorldHarvest()
{
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    auto& level = *world.firstLevel;
    auto& resource = level.resources.front();
    int cell = level.CellIndex(resource.position);
    for (int neighbor : {cell - 1, cell + 1, cell - FirstLevel::Side, cell + FirstLevel::Side})
    {
        if (level.cells[neighbor] != 0)
            continue;
        Vec3 from = level.CellCenter(neighbor);
        Vec3 delta = (resource.position - from) * .25f;
        world.player = from + Vec3{delta.x, 0, delta.z};
        break;
    }
    Input input;
    input.pointerValid = input.moveClicked = true;
    input.moveTarget =
        resource.position - Vec3{resource.position.y, resource.position.y, resource.position.y};
    input.cursorWorld = input.moveTarget;
    world.Update(1.f / 60, input);
    assert(world.neckAction.Busy() && resource.Durability() == 28);
    for (int i = 0; i < 40; ++i)
        world.Update(1.f / 60, input);
    assert(resource.Durability() == 14 && level.stats.totalExperience == 0);
    input.moveClicked = true;
    world.Update(1.f / 60, input);
    for (int i = 0; i < 40; ++i)
        world.Update(1.f / 60, input);
    assert(resource.Depleted() && level.inventory.Count(resource.Item()) == 2);
    assert(level.stats.totalExperience == 40);
}

int main()
{
    TestProgression();
    TestHarvest();
    TestSolarCycle();
    TestPlacement();
    TestWorldHarvest();
}
