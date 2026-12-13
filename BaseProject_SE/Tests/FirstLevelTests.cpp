// Optional CPU-only tests. Compile with FirstLevel.cpp and TutorialWorld.cpp.
#include "../SimpleGame/FirstLevel.h"
#include <cassert>
#include <iostream>

using namespace tutorial;

void TestMaps()
{
    for (unsigned int seed = 1; seed <= 200; ++seed)
    {
        FirstLevel level(seed);
        FirstLevel same(seed);
        assert(level.cells == same.cells);
        assert(level.Connected() && level.CanWalk({}));
        assert(level.enemies.empty());
        assert(level.houses.size() == 6);
        for (const auto& house : level.houses)
            assert(!level.CanWalk(house.position));
        for (Vec3 site : level.herbSites)
            assert(level.CanWalk(site));

        for (int i = 0; i < FirstLevel::CellCount; ++i)
        {
            if (level.cells[i] != 0)
                continue;
            Vec3 center = level.CellCenter(i);
            assert(level.CanWalk(center));
            for (int next : {i + 1, i + FirstLevel::Side})
            {
                if (next >= FirstLevel::CellCount || level.cells[next] != 0)
                    continue;
                if (std::abs(i % FirstLevel::Side - next % FirstLevel::Side) > 1)
                    continue;
                assert(level.ClearSegment(center, level.CellCenter(next)));
            }
        }

        for (const auto& enemy : level.enemies)
        {
            assert(level.CanWalk(enemy.actor.home));
            assert(Distance(enemy.actor.home, {}) > 14.f);
        }
    }
}

void TestProgression()
{
    PlayerStats stats;
    assert(!stats.AddExperience(59));
    assert(stats.AddExperience(1));
    assert(stats.level == 2 && stats.experience == 0);
    assert(stats.MaxHealth() == 112 && stats.Attack() == 18 && stats.Defense() == 3);
    assert(stats.AddExperience(100 + 140 + 180));
    assert(stats.level == 5 && stats.experience == 0);
    stats.charms = 2;
    assert(stats.Attack() == 34);
    assert(stats.AddExperience(100000));
    assert(stats.level > 30 && stats.experience < stats.RequiredExperience());
    assert(!stats.AddExperience(25));
}

void TestCombatAndItems()
{
    World world;
    world.StartFirstLevel(7);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    auto& level = *world.firstLevel;
    level.enemies.clear();
    level.guardActive = true;
    LevelEnemy enemy;
    enemy.actor.home = enemy.actor.position = {0, 0, NeckActionComponent::PeakOffset().z};
    enemy.nextWaypoint = enemy.actor.position;
    enemy.health = 1;
    level.enemies.push_back(enemy);
    Input input;
    input.pointerValid = input.moveClicked = true;
    input.cursorWorld = input.moveTarget = enemy.actor.position;
    world.Update(1.f / 60, input);
    assert(level.stats.kills == 0);
    for (int i = 0; i < 16; ++i)
        world.Update(1.f / 60, input);
    assert(level.stats.kills == 1 && level.stats.totalExperience == 30);
    assert(level.loot.size() == 1);

    for (int i = 0; i < 600; ++i)
        world.Update(1.f / 60, input);
    assert(level.stats.kills == 1);

    input.Clear();
    world.player = {0, 0, 2};
    input.Key('r', true);
    world.Update(1.f / 60, input);
    assert(level.loot.empty());
    assert(level.stats.gold == 4 && level.stats.potions == 4);
    world.Update(1.f / 60, input);
    assert(level.stats.gold == 4);

    input.Clear();
    level.stats.health = 10;
    input.Key('q', true);
    world.Update(1.f / 60, input);
    assert(level.stats.health == 55 && level.stats.potions == 3);

    input.Clear();
    world.paused = true;
    unsigned int revision = world.sceneRevision;
    input.Key('n', true);
    world.Update(1.f / 60, input);
    assert(level.seed == 8 && level.stats.totalExperience == 0);
    assert(world.sceneRevision == revision + 1 && level.Connected());

    input.Clear();
    world.paused = true;
    input.Key('r', true);
    world.Update(1.f / 60, input);
    assert(level.stats.level == 1 && level.stats.totalExperience == 0);
    assert(level.seed == 9 && level.stats.gold == 0);
}

void TestMovementAndRecovery()
{
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    auto& level = *world.firstLevel;
    level.enemies.clear();
    Input input;
    input.Key('w', true);
    world.Update(1.f / 60, input);
    float walked = Distance(world.player, {});
    world.player = {};
    input.sprintHeld = true;
    world.Update(1.f / 60, input);
    assert(std::abs(Distance(world.player, {}) / walked - 6.5f / 3.8f) < .001f);

    input.Clear();
    world.player = {0, 0, 1.5f};
    level.cells[level.CellIndex({0, 0, 4})] = 1;
    world.SynchronizeScene(false);
    assert(!level.ClearSegment(world.player, {0, 0, 6.5f}));
    level.stats.health = 0;
    level.deathTimer = .01f;
    int xp = level.stats.totalExperience;
    world.Update(1.f / 60, input);
    assert(Distance(world.player, {}) == 0);
    assert(level.stats.health == level.stats.MaxHealth());
    assert(level.stats.totalExperience == xp);
}

void TestVillageMissions()
{
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    auto& level = *world.firstLevel;
    assert(level.residents.size() == world.residents.size());
    assert(!level.residents.empty() && level.enemies.empty());
    auto press = [&](char key)
    {
        Input input;
        input.Key(key, true);
        world.Update(1.f / 60, input);
    };
    world.player = level.GuidePosition();
    press('f');
    assert(level.enemies.empty());
    for (int round = 0; round < 3; ++round)
    {
        world.player = level.GuidePosition();
        press('r');
        assert(level.errandActive);
        for (Vec3 site : level.herbSites)
        {
            world.player = site;
            // Test mission accounting separately from the neck animation timeline.
            level.ResolveNeckHit(world, site + Vec3{0, 1.65f, 0}, NeckAction::Gather);
        }
        world.player = level.GuidePosition();
        press('r');
        assert(!level.errandActive && level.errandsCompleted == round + 1);
        assert(level.enemies.empty());
    }
    assert(level.stats.totalExperience == 0 && level.stats.charms == 1);
    press('f');
    assert(level.guardActive && level.enemies.size() == 2);
    press('f');
    assert(level.enemies.size() == 2);
    for (auto& enemy : level.enemies)
    {
        assert(level.CanWalk(enemy.actor.position));
        assert(Distance(enemy.actor.position, {}) > 24);
        enemy.health = 0;
    }
    press('r');
    assert(level.guardCompleted && !level.guardActive && level.enemies.empty());
    assert(level.stats.totalExperience == 0);
    press('f');
    assert(level.enemies.empty());
}

int main()
{
    TestMaps();
    TestVillageMissions();
    TestProgression();
    TestCombatAndItems();
    TestMovementAndRecovery();
    std::cout << "First-level regression tests passed.\n";
}
