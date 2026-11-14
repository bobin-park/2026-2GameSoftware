#include "../SimpleGame/InfiniteWorldManager.h"
#include "../SimpleGame/TimeWeatherManager.h"
#include <cassert>
#include <cmath>
#include <set>

using namespace tutorial;

void Settle(InfiniteWorldManager& manager, Vec3 player, SceneGraph& scene, ActorId root)
{
    for (int i = 0; i < 32; ++i)
        manager.Update(player, scene, root);
}

void TestStates()
{
    HumanNPC hunter;
    hunter.role = HumanRole::Hunter;
    hunter.position = hunter.home = {80, 0, 80};
    HunterNPC::Think(hunter, {85, 0, 80}, true, true);
    assert(hunter.state == HumanState::Chase);
    hunter.position = {84, 0, 80};
    HunterNPC::Think(hunter, {0, 0, 0}, false, false);
    assert(hunter.state == HumanState::Return && Distance(hunter.goal, hunter.home) == 0);
    hunter.state = HumanState::Chase;
    HunterNPC::Think(hunter, {120, 0, 80}, true, true);
    assert(hunter.state == HumanState::Return);
    HumanNPC civilian;
    civilian.position = civilian.home = {80, 0, 80};
    civilian.fear = 8;
    CivilianNPC::Think(civilian, {81, 0, 80});
    assert(civilian.state == HumanState::Flee && civilian.goal.x < civilian.position.x);
}

void TestStreamingMonsters()
{
    SceneGraph scene;
    ActorId root = scene.Create("actors").Id();
    InfiniteWorldManager manager;
    manager.Reset(42);
    Vec3 origin{100, 0, 100};
    Settle(manager, origin, scene, root);
    std::set<std::string> ids;
    std::string civilianId;
    std::string hunterId;
    ChunkCoordinate center = InfiniteWorldManager::Coordinate(origin);
    for (const auto& chunk : manager.Chunks())
    {
        assert(chunk.second.humans.size() <= 1);
        for (const auto& npc : chunk.second.humans)
        {
            assert(npc.role == HumanRole::Hunter);
            assert(InfiniteWorldManager::OutsideVillageMap(npc.home));
            assert(ids.insert(npc.id).second && scene.Find(npc.id));
            assert(!scene.Blocks(npc.home));
            if (std::abs(chunk.first.x - center.x) <= 2 && std::abs(chunk.first.z - center.z) <= 2)
            {
                if (npc.role == HumanRole::Civilian)
                    civilianId = npc.id;
                else
                    hunterId = npc.id;
            }
        }
    }
    assert(ids.size() <= 49 && civilianId.empty());
    assert(manager.NearestCivilian(origin, scene).empty());
    StatComponent stats;
    assert(manager.UpdateHumans(.1f, {0, 0, 0}, true, scene) == 0);
    assert(!hunterId.empty());
    HumanNPC* hunter = manager.FindHuman(hunterId);
    hunter->attackCooldown = 0;
    assert(manager.UpdateHumans(.1f, hunter->position, true, scene) >= 8);
    assert(hunter->state == HumanState::Chase && hunter->attackCooldown > 0);
    assert(
        manager
            .HitHuman(hunterId, hunter->position, hunter->position + Vec3{0, 1.3f, 0}, 2, 999, stats, scene));
    assert(stats.totalExperience == 25);
    Settle(manager, {1000, 0, 1000}, scene, root);
    Settle(manager, origin, scene, root);
    hunter = manager.FindHuman(hunterId);
    assert(hunter && hunter->health == 0 && !scene.IsActive(scene.Find(hunterId)->Id()));
    assert(!manager.HitHuman(hunterId, hunter->position, hunter->position, 3, 999, stats, scene));
    assert(stats.totalExperience == 25);
}

void TestClimateReward()
{
    Inventory inventory;
    assert(Inventory::StackLimit(ResourceItem::ClimateHerb) == 64);
    inventory.Add(ResourceItem::ClimateHerb, 2);
    inventory.Select(0, 0);
    assert(inventory.UseClimateHerb() && inventory.Count(ResourceItem::ClimateHerb) == 1);
    assert(inventory.ProtectsFromCold(-16) && inventory.ProtectsFromHeat(36, false));
    TimeWeatherState hot;
    hot.season = Season::Summer;
    hot.weather = SeasonalWeather::HeatWave;
    hot.temperatureCelsius = 36;
    StatComponent stats;
    stats.UpdateTemperature(20, hot, inventory.ProtectsFromHeat(36, false), false);
    assert(stats.Temperature() == 37 && stats.health == 100);
    inventory.UpdateProtection(60, 36, false);
    assert(!inventory.ProtectsFromHeat(36, false));
    stats.UpdateTemperature(20, hot, false, false);
    assert(stats.health == 75);
}

int main()
{
    TestStates();
    TestStreamingMonsters();
    TestClimateReward();
}
