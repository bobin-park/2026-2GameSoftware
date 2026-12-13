#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include <cassert>
#include <cstdio>
#include <limits>

using namespace tutorial;

static_assert(MonsterDamageForTime(MonsterAttackDamage(MonsterSpecies::Bee), false) == 6,
              "Daytime damage remains at baseline");
static_assert(MonsterDamageForTime(MonsterAttackDamage(MonsterSpecies::Bee), true) == 8,
              "Nighttime bee damage rounds 7.5 to 8");
static_assert(MonsterDamageForTime(MonsterAttackDamage(MonsterSpecies::Pillbug), true) == 10,
              "Nighttime pillbug damage increases by 25 percent");
static_assert(MonsterDamageForTime(MonsterAttackDamage(MonsterSpecies::Scorpion), true) == 13,
              "Nighttime scorpion damage rounds 12.5 to 13");

void TestPatterns()
{
    GrizzlyBoss boss;
    const unsigned seed = 42;
    const Vec3 home = GrizzlyBoss::Home(seed);
    const Vec3 player = home + Vec3{0, 0, 2};
    const auto walk = [](Vec3)
    {
        return true;
    };
    boss.Reset(seed);
    assert(!boss.Start(seed, false, true, player));
    assert(!boss.Start(seed, true, false, player));
    assert(!boss.Start(seed, true, true, {std::numeric_limits<float>::quiet_NaN(), 0, 0}));
    assert(!boss.Start(seed, true, true, home + Vec3{20, 0, 0}));
    assert(boss.Start(seed, true, true, player));
    assert(!boss.Start(seed, true, true, player));
    boss.progress = 1;
    boss.Reset(seed);
    boss.stage = GrizzlyStage::Strike;
    boss.pattern = GrizzlyPattern::Leap;
    boss.jumpHeight = 2;
    assert(!boss.Hit(14, 31));
    boss.jumpHeight = 0;
    assert(boss.Hit(14, 31));
    boss.pattern = GrizzlyPattern::Sweep;
    boss.direction = {0, 0, 1};
    assert(boss.InImpact(boss.position + Vec3{0, 0, 2}));
    assert(!boss.InImpact(boss.position + Vec3{0, 0, -2}));
    boss.Reset(seed);
    assert(boss.Start(seed, true, true, player));
    bool seen[3]{};
    int impacts[3]{};
    int thisAttack = 0;
    GrizzlyStage previous = boss.stage;
    for (int i = 0; i < 1800; ++i)
    {
        int damage = boss.Update(.05f, seed, player, true, true, true, walk);
        seen[int(boss.pattern)] = true;
        if (damage)
        {
            assert(++thisAttack == 1);
            ++impacts[int(boss.pattern)];
        }
        if (boss.stage != previous && boss.stage == GrizzlyStage::Windup)
        {
            thisAttack = 0;
            assert(boss.timer >= .7f);
        }
        assert(Distance(boss.position, home) <= 10.001f);
        previous = boss.stage;
    }
    assert(seen[0] && seen[1] && seen[2]);
    assert(impacts[0] && impacts[1] && impacts[2]);
    boss.Reset(seed);
    assert(boss.Start(seed, true, true, player));
    for (int i = 0; i < 30; ++i)
    {
        boss.Update(.05f, seed, player, true, true, true, walk);
    }
    assert(boss.Hit(300, 1) && boss.phaseTwo && boss.stage == GrizzlyStage::Transition);
    assert(!boss.Hit(10, 1) && !boss.Hit(10, 2));
    for (int i = 0; i < 40; ++i)
    {
        boss.Update(.05f, seed, player, true, true, true, walk);
    }
    assert(boss.Hit(10, 2) && !boss.Hit(10, 2));
    assert(boss.health == 290);
    boss.Update(.05f, seed, home + Vec3{20, 0, 0}, true, true, true, walk);
    assert(!boss.Active() && boss.health == 600 && boss.progress == 1);
    assert(boss.Start(seed, true, true, player));
    boss.Update(.05f, seed, player, false, true, true, walk);
    assert(!boss.Active());
    assert(boss.Start(seed, true, true, player));
    boss.Update(.05f, seed, player, true, false, true, walk);
    assert(!boss.Active());
    assert(boss.Start(seed, true, true, player));
    boss.Update(.05f, seed, player, true, true, false, walk);
    assert(!boss.Active());
    assert(boss.Update(std::numeric_limits<float>::quiet_NaN(), seed, player, true, true, true, walk) == 0);
    assert(boss.Start(seed, true, true, player));
    boss.stage = GrizzlyStage::Recovery;
    assert(boss.Hit(10000, 30) && boss.progress == 2 && !boss.Active());
    boss.Reset(seed);
    assert(!boss.Start(seed, true, true, player));
}

void Settle(World& world, Vec3 player)
{
    world.player = player;
    world.SynchronizeScene(false);
    const ActorId root = world.scene.Find("actors")->Id();
    for (int i = 0; i < 32; ++i)
    {
        world.firstLevel->infiniteWorld.Update(player, world.scene, root);
    }
    world.SynchronizeScene(false);
}

void TestIntegration()
{
    auto& clock = TimeWeatherManager::Instance();
    const auto oldSettings = clock.Settings();
    const double oldTime = clock.CalendarSeconds();
    assert(clock.Restore({480, 3}, 9 * 480 + 160));
    assert(clock.State().season == Season::Winter);
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    const Vec3 home = GrizzlyBoss::Home(level.seed);
    Settle(world, home + Vec3{0, 0, 2});
    assert(level.CanWalk(home));
    for (const auto& entry : level.infiniteWorld.Chunks())
    {
        for (const auto& resource : entry.second.resources)
        {
            assert(!GrizzlyBoss::Reserved(level.seed, resource.harvest.position));
        }
    }
    assert(level.InteractBoss(world) && level.grizzly.confirmation && !level.grizzly.Active());
    assert(level.InteractBoss(world) && level.grizzly.Active());
    // Loading an in-progress battle is a full-health retry, not an active attack.
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded && loaded->firstLevel->grizzly.progress == 1);
    assert(!loaded->firstLevel->grizzly.Active() && loaded->firstLevel->grizzly.health == 600);
    // Existing combat hook works without the resident guard quest; duplicate events do not hurt twice.
    level.grizzly.stage = GrizzlyStage::Recovery;
    assert(!level.guardActive);
    assert(world.neckAction.Start(NeckAction::Attack, 0, GrizzlyBoss::Id(level.seed)));
    level.ResolveNeckHit(world, level.grizzly.position + Vec3{0, 1.3f, 0}, NeckAction::Attack);
    const int health = level.grizzly.health;
    assert(health < 600);
    level.ResolveNeckHit(world, level.grizzly.position + Vec3{0, 1.3f, 0}, NeckAction::Attack);
    assert(level.grizzly.health == health);
    // Eviction removes all owned actors and cancels the running encounter.
    Settle(world, {-500, 0, -500});
    level.UpdateBoss(world, .05f);
    assert(!level.grizzly.Active());
    assert(!world.scene.Find(GrizzlyBoss::Id(level.seed)));
    assert(!world.scene.Find(GrizzlyBoss::Id(level.seed) + "/warning"));
    Settle(world, home + Vec3{0, 0, 2});
    level.grizzly.progress = 2;
    level.grizzly.Reset(level.seed);
    level.inventory = {};
    level.inventory.UsePlayerLayout();
    assert(level.inventory.Add(ResourceItem::Stone, 64 * level.inventory.OrdinaryCapacity()));
    assert(level.InteractBoss(world) && level.grizzly.progress == 2);
    assert(SaveSystem::Encode(world, bytes, error));
    loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded && loaded->firstLevel->grizzly.progress == 2);
    level.inventory = {};
    level.inventory.UsePlayerLayout();
    assert(level.InteractBoss(world) && level.grizzly.progress == 3);
    assert(level.inventory.Count(ResourceItem::WinterFur) == 3);
    const int experience = level.stats.totalExperience;
    assert(level.InteractBoss(world) && level.inventory.Count(ResourceItem::WinterFur) == 3);
    assert(level.stats.totalExperience == experience);
    assert(SaveSystem::Encode(world, bytes, error));
    loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded && loaded->firstLevel->grizzly.progress == 3);
    assert(loaded->firstLevel->inventory.Count(ResourceItem::WinterFur) == 3);
    assert(clock.Restore(oldSettings, oldTime));
}

int main()
{
    for (unsigned seed = 0; seed < 200; ++seed)
    {
        assert(InfiniteWorldManager::OutsideVillageMap(GrizzlyBoss::Home(seed)));
        assert(Distance(GrizzlyBoss::Home(seed), {}) > 80);
    }
    TestPatterns();
    TestIntegration();
    std::puts(
        "PASS: grizzly winter confirmation, 3 patterns/2 phases, combat/eviction/retry and unique saved rewards.");
}
