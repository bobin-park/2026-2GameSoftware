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
            assert(npc.species ==
                   (chunk.second.biome == Biome::Desert   ? MonsterSpecies::Scorpion
                    : chunk.second.biome == Biome::Forest ? MonsterSpecies::Pillbug
                                                           : MonsterSpecies::Bee));
            assert(InfiniteWorldManager::OutsideVillageMap(npc.home));
            assert(ids.insert(npc.id).second && scene.Find(npc.id));
            assert(!scene.Blocks(npc.home));
            if (std::abs(chunk.first.x - center.x) <= 2 && std::abs(chunk.first.z - center.z) <= 2)
            {
                if (npc.role == HumanRole::Civilian)
                    civilianId = npc.id;
                else if (npc.species != MonsterSpecies::Pillbug)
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
    const bool bee = hunter->species == MonsterSpecies::Bee;
    const int firstDamage = manager.UpdateHumans(.1f, hunter->position, true, scene);
    if (bee)
    {
        assert(firstDamage == 0 && hunter->attackCooldown > HumanNPC::BeeImpact);
        assert(manager.UpdateHumans(.28f, hunter->position, true, scene) == 0);
        assert(manager.UpdateHumans(.18f, hunter->position, true, scene) >= 6);
    }
    else
    {
        assert(firstDamage == 0);
        assert(manager.UpdateHumans(.33f, hunter->position, true, scene) >= 10);
    }
    assert(hunter->state == HumanState::Chase && hunter->attackCooldown > 0);
    const float recoveryEnd = bee ? HumanNPC::BeeRecoveryEnd : HumanNPC::ScorpionRecoveryEnd;
    const float windupStart = bee ? HumanNPC::BeeWindupStart : HumanNPC::ScorpionWindupStart;
    assert(manager.UpdateHumans(hunter->attackCooldown - recoveryEnd + .01f,
                                hunter->position, true, scene) == 0);
    assert(hunter->attackCooldown == windupStart);
    assert(
        manager
            .HitHuman(hunterId, hunter->position, hunter->position + Vec3{0, 1.3f, 0}, 2, 999, stats, scene));
    assert(stats.totalExperience == 25);
    if (bee)
    {
        assert(hunter->beeDeathRemaining == HumanNPC::BeeDeathSeconds);
        assert(!scene.IsActive(scene.Find(hunterId)->Id()));
        manager.UpdateHumans(1.1f, hunter->position, false, scene);
        assert(hunter->beeDeathRemaining == 0);
    }
    Settle(manager, {1000, 0, 1000}, scene, root);
    Settle(manager, origin, scene, root);
    hunter = manager.FindHuman(hunterId);
    assert(hunter && hunter->health == 0 && !scene.IsActive(scene.Find(hunterId)->Id()));
    assert(!manager.HitHuman(hunterId, hunter->position, hunter->position, 3, 999, stats, scene));
    assert(stats.totalExperience == 25);
}

void TestScorpionPersistence()
{
    SceneGraph scene;
    const ActorId root = scene.Create("actors").Id();
    InfiniteWorldManager manager;
    manager.Reset(42, true, true, true, true, true, 1.5f, true, true);
    std::string id;
    Vec3 home;
    for (int x = 3; x <= 12 && id.empty(); ++x)
    {
        Settle(manager, {float(x * 32 + 16), 0, 112}, scene, root);
        for (const auto& entry : manager.Chunks())
        {
            for (const auto& npc : entry.second.humans)
            {
                if (npc.species == MonsterSpecies::Scorpion && manager.CanWalk(npc.home))
                {
                    id = npc.id;
                    home = npc.home;
                    break;
                }
            }
            if (!id.empty())
            {
                break;
            }
        }
    }
    assert(!id.empty());
    Settle(manager, home, scene, root);
    auto* npc = manager.FindHuman(id);
    assert(npc && npc->species == MonsterSpecies::Scorpion && npc->HitHeight() == .65f);
    assert(manager.UpdateHumans(.1f, home, true, scene) == 0);
    assert(manager.UpdateHumans(.15f, home, true, scene) == 0);
    assert(!npc->moving && Distance(npc->position, home) == 0);
    assert(manager.UpdateHumans(.18f, home, true, scene) >= 10);
    assert(npc->attackCooldown > 0 && !npc->moving);
    StatComponent stats;
    assert(manager.HitHuman(id, home, home + Vec3{0, .65f, 0}, 1, 999, stats, scene));
    assert(stats.totalExperience == 25);
    Settle(manager, {2000, 0, 2000}, scene, root);
    assert(!scene.Find(id));
    Settle(manager, home, scene, root);
    npc = manager.FindHuman(id);
    assert(npc && npc->species == MonsterSpecies::Scorpion && npc->health == 0);
    assert(!scene.IsActive(scene.Find(id)->Id()));
    assert(!manager.HitHuman(id, home, home + Vec3{0, .65f, 0}, 2, 999, stats, scene));
    assert(stats.totalExperience == 25);
}

void TestPillbugRoll()
{
    using Phase = PillbugAttack::Phase;
    SceneGraph scene;
    const ActorId root = scene.Create("actors").Id();
    InfiniteWorldManager manager;
    manager.Reset(42);
    std::string pillbugId;
    Vec3 direction;
    for (int x = 3; x <= 18 && pillbugId.empty(); ++x)
    {
        Settle(manager, {float(x * 32 + 16), 0, 112}, scene, root);
        for (const auto& entry : manager.Chunks())
        {
            for (const auto& npc : entry.second.humans)
            {
                if (npc.species != MonsterSpecies::Pillbug)
                {
                    continue;
                }
                for (Vec3 axis : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}})
                {
                    bool clear = true;
                    for (int step = 0; step <= 44 && clear; ++step)
                    {
                        const Vec3 point = npc.home + axis * (.2f * step);
                        clear = manager.Loaded(point) && InfiniteWorldManager::OutsideVillageMap(point) &&
                                !scene.Blocks(point, .45f);
                    }
                    if (clear)
                    {
                        pillbugId = npc.id;
                        direction = axis;
                        break;
                    }
                }
                if (!pillbugId.empty())
                {
                    break;
                }
            }
            if (!pillbugId.empty())
            {
                break;
            }
        }
    }
    HumanNPC* pillbug = manager.FindHuman(pillbugId);
    assert(pillbug);
    for (const auto& entry : manager.Chunks())
    {
        for (const auto& npc : entry.second.humans)
        {
            if (npc.id != pillbug->id)
            {
                scene.Find(npc.id)->SetActive(false);
            }
        }
    }
    const Vec3 home = pillbug->home;
    const Vec3 target = home + direction * 7.f;
    assert(manager.UpdateHumans(.05f, target, true, scene) == 0);
    assert(pillbug->pillbug.phase == Phase::Curling && Distance(home, pillbug->position) == 0);
    assert(manager.UpdateHumans(.25f, target, true, scene) == 0);
    assert(pillbug->pillbug.phase == Phase::Curling && Distance(home, pillbug->position) == 0);
    assert(manager.UpdateHumans(.25f, target, true, scene) == 0);
    assert(pillbug->pillbug.phase == Phase::Rolling && Distance(home, pillbug->position) == 0);
    assert(manager.UpdateHumans(.10f, target, true, scene) == 0);
    assert(Distance(home, pillbug->position) > 1.3f);
    int damage = 0;
    for (int step = 0; step < 15; ++step)
    {
        damage += manager.UpdateHumans(.05f, target, true, scene);
    }
    assert(damage == 8 && pillbug->pillbug.landedHit);
    assert(Distance(home, pillbug->position) > 8.5f && pillbug->pillbug.phase == Phase::Uncurling);
    manager.UpdateHumans(.4f, target, true, scene);
    assert(pillbug->pillbug.phase == Phase::Ready);

    pillbug->position = home;
    scene.SetWorldPosition(scene.Find(pillbug->id)->Id(), home);
    assert(manager.UpdateHumans(.05f, target, true, scene) == 0);
    assert(pillbug->pillbug.phase == Phase::Curling && Distance(home, pillbug->position) == 0);
    assert(manager.UpdateHumans(PillbugAttack::CurlSeconds, target, true, scene) == 0);
    Actor& obstacle = scene.Create("roll obstacle");
    scene.SetWorldPosition(obstacle.Id(), home + direction * 1.f);
    scene.SetCollider(obstacle.Id(), {.2f, .2f, false});
    assert(manager.UpdateHumans(.58f, target, true, scene) == 0);
    assert(pillbug->pillbug.phase == Phase::Uncurling && Distance(home, pillbug->position) < 1.f);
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
    TestScorpionPersistence();
    TestPillbugRoll();
    TestClimateReward();
}
