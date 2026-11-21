#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include "../SimpleGame/GameManager.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <sstream>

using namespace tutorial;

namespace
{
void Press(World& world, unsigned char key)
{
    Input input;
    input.pressed[key] = true;
    world.Update(1.f / 60, input);
}

int FindItem(const Inventory& inventory, ResourceItem item)
{
    for (int i = 0; i < Inventory::Capacity; ++i)
    {
        if (inventory.At(i).item == item)
        {
            return i;
        }
    }
    return -1;
}

void Settle(World& world, Vec3 position)
{
    world.player = position;
    world.SynchronizeScene(false);
    const auto root = world.scene.Find("actors")->Id();
    for (int i = 0; i < 32; ++i)
    {
        world.firstLevel->infiniteWorld.Update(position, world.scene, root);
    }
    world.SynchronizeScene(false);
}

std::string Envelope(const std::string& payload, unsigned version)
{
    std::uint64_t checksum = 14695981039346656037ull;
    for (unsigned char byte : payload)
    {
        checksum = (checksum ^ byte) * 1099511628211ull;
    }
    return "ANIMAL_VILLAGE_SAVE " + std::to_string(version) + " " + std::to_string(payload.size()) + " " +
           std::to_string(checksum) + "\n" + payload;
}

void TestSurvivalEntry()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    assert(level.Terrain() == WorldTerrain::CampsiteOnly && level.intro.survivalMode);
    assert(!level.intro.Active() && !level.intro.speaking);
    assert(!level.welcomeActive && !level.welcomeComplete);
    assert(level.home.facilities.size() == 1 && level.home.facilities[0].kind == FacilityKind::Campfire);
    assert(Distance(level.home.facilities[0].position, WorldManager::StarterFirePosition()) == 0);
    assert(level.enemies.empty());
    for (const auto& resident : level.residents)
    {
        assert(Distance(resident.position, {}) >= 28.f);
    }
    std::string bytes, error;
    TimeWeatherSettings settings;
    double elapsed = 0;
    assert(SaveSystem::Encode(world, bytes, error));
    auto restored = SaveSystem::Decode(bytes, settings, elapsed, error);
    assert(restored && restored->firstLevel->Terrain() == WorldTerrain::CampsiteOnly);
    assert(!level.intro.talked && !level.intro.gifted && !level.intro.humanContact);
    assert(!level.cookingErrand.Completed());
    for (int i = 0; i < int(CraftingSystem::Recipes().size()); ++i)
    {
        assert(level.RecipeUnlocked(i) ==
               (CraftingSystem::Recipes()[i].unlock != RecipeUnlock::CookingErrandReward));
    }
    assert(CraftingSystem::Craft(level.inventory, 0));
    bool placeable = false;
    for (int i = 0; i < FirstLevel::CellCount; ++i)
    {
        const auto site = level.CellCenter(i);
        placeable = placeable || level.CanPlaceFacility(site, site + Vec3{4, 0, 0});
    }
    assert(placeable);
}

void TestEightMinuteClock()
{
    auto& clock = TimeWeatherManager::Instance();
    assert(clock.Configure({}));
    assert(clock.Settings().secondsPerDay == 480 && clock.Settings().daysPerSeason == 3);
    clock.Update(480);
    assert(clock.State().dayOfYear == 1 && std::abs(clock.State().hour - 8) < 1e-9);
    clock.Reset();
    clock.Update(4160);
    assert(clock.State().season == Season::Winter && clock.State().dayOfYear == 9);
    assert(clock.Configure({}));
}

void TestNearbyPalmAndSavedPosition()
{
    for (unsigned seed = 1; seed <= 200; ++seed)
    {
        FirstLevel level(seed, false, WorldTerrain::LakeSnails);
        FirstLevel same(seed, false, WorldTerrain::LakeSnails);
        int palms = 0;
        for (std::size_t i = 0; i < level.resources.size(); ++i)
        {
            const auto& resource = level.resources[i];
            if (resource.Item() != ResourceItem::Coconut)
            {
                continue;
            }
            ++palms;
            const Vec3 ground{resource.position.x, 0, resource.position.z};
            // Scatter offsets the trunk within its chosen ground tile.
            const int cell = level.CellIndex(ground);
            assert(cell >= 0 && level.cells[cell] == 0 && level.Connected());
            const Vec3 site = level.CellCenter(cell);
            assert(Distance(site, {}) >= 8 && Distance(site, {}) <= 16);
            assert(std::abs(site.x) >= 4 && std::abs(site.z) >= 4);
            assert(Distance(resource.position, same.resources[i].position) < .001f);
            for (std::size_t j = 0; j < level.resources.size(); ++j)
            {
                if (i != j)
                {
                    assert(level.CellIndex(ground) != level.CellIndex(level.resources[j].position));
                }
            }
        }
        assert(palms == 1);
    }
    World world;
    world.StartFirstLevel(42, false, WorldTerrain::LakeSnails);
    std::size_t palm = world.firstLevel->resources.size();
    for (std::size_t i = 0; i < world.firstLevel->resources.size(); ++i)
    {
        if (world.firstLevel->resources[i].Item() == ResourceItem::Coconut)
        {
            palm = i;
            break;
        }
    }
    assert(palm < world.firstLevel->resources.size());
    // Simulate a pre-change save whose palm is far from the entry. Loading must not move it.
    const Vec3 saved{-40, 3.4f, -40};
    world.firstLevel->resources[palm].position = saved;
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && error.empty());
    assert(Distance(restored->firstLevel->resources[palm].position, saved) < .001f);
    assert(restored->firstLevel->resources[palm].FruitCount() ==
           world.firstLevel->resources[palm].FruitCount());
    std::puts(
        "PASS: nearby palm placement across 200 seeds, deterministic slots and saved positions preserved.");
}

void TestDeathAndRecovery()
{
    World world;
    world.StartFirstLevel(42);
    Press(world, 'e');
    auto& level = *world.firstLevel;
    level.inventory.SetFreshnessContext(0, 480);
    assert(level.inventory.Add(ResourceItem::Banana, 2));
    assert(level.inventory.Add(ResourceItem::WinterCoat, 1));
    const int coat = FindItem(level.inventory, ResourceItem::WinterCoat);
    assert(level.inventory.DamageSlot(coat, 7));
    assert(level.inventory.Select(coat / 8, coat % 8));
    const int durability = level.inventory.At(coat).durability;
    const int banana = FindItem(level.inventory, ResourceItem::Banana);
    const double freshUntil = level.inventory.At(banana).freshUntil;
    const double freshSpan = level.inventory.At(banana).freshSpan;
    level.stats.gold = 17;
    level.stats.potions = 7;
    level.stats.charms = 2;
    const int experience = level.stats.totalExperience;
    world.player = {1, 0, 0};
    const auto deathPosition = world.player;
    level.stats.health = 0;
    Input input;
    world.Update(1.f / 60, input);
    assert(level.deathTimer > 0 && level.loot.size() == 1);
    const auto instance = level.loot.front().instance;
    const auto actorName = "loot/" + std::to_string(instance);
    assert(level.loot.front().deathDrop && level.loot.front().remainingTime == 0);
    assert(Distance(level.loot.front().position, deathPosition) < .001f);
    assert(level.inventory.Empty() && level.inventory.WornIndex() == -1);
    assert(level.loot.front().contents.WornIndex() == -1);
    assert(level.stats.gold == 0 && level.stats.potions == 0 && level.stats.charms == 0);
    assert(level.stats.totalExperience == experience);
    std::string bytes, error;
    assert(!SaveSystem::Encode(world, bytes, error));
    world.Update(1.f / 60, input);
    assert(level.loot.size() == 1); // One death cannot duplicate its bag.
    level.Update(world, input, 130);
    world.SynchronizeScene(false);
    assert(level.stats.health == level.stats.MaxHealth() && level.loot.size() == 1);
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && settings.secondsPerDay == 480);
    auto& copy = *restored->firstLevel;
    assert(copy.loot.size() == 1 && copy.loot.front().instance == instance);
    assert(copy.loot.front().contents.At(coat).durability == durability);
    assert(copy.loot.front().contents.At(banana).freshUntil == freshUntil);
    assert(copy.loot.front().contents.At(banana).freshSpan == freshSpan);
    assert(copy.intro.survivalMode && !copy.welcomeActive);
    restored->paused = false;
    restored->player = deathPosition;
    assert(copy.inventory.Add(ResourceItem::Axe, Inventory::Capacity));
    Press(*restored, 'e');
    assert(copy.loot.size() == 1 && copy.loot.front().contents.Count(ResourceItem::Banana) == 2);
    assert(copy.stats.gold == 17 && copy.stats.potions == 7 && copy.stats.charms == 2);
    copy.inventory = Inventory{};
    Press(*restored, 'e');
    assert(copy.loot.empty() && copy.inventory.Count(ResourceItem::Banana) == 2);
    assert(copy.inventory.At(FindItem(copy.inventory, ResourceItem::WinterCoat)).durability == durability);
    assert(copy.inventory.At(FindItem(copy.inventory, ResourceItem::Banana)).freshUntil == freshUntil);
    assert(copy.inventory.WornIndex() == -1 && !restored->scene.Find(actorName));
    Press(*restored, 'e');
    assert(copy.inventory.Count(ResourceItem::Banana) == 2 && copy.stats.gold == 17);
}

void TestStreamingAndRepeatedDeath()
{
    World world;
    world.StartFirstLevel(42);
    Press(world, 'e');
    auto& level = *world.firstLevel;
    Settle(world, {-192, 0, -192});
    assert(level.CanWalk(world.player));
    level.stats.health = 0;
    Input input;
    world.Update(1.f / 60, input);
    const auto id = level.loot.front().instance;
    const auto name = "loot/" + std::to_string(id);
    assert(world.scene.Find(name));
    level.Update(world, input, 3);
    Settle(world, {});
    assert(!world.scene.Find(name) && !world.scene.WasDestroyed(name));
    assert(level.loot.size() == 1);
    world.paused = true;
    input.pressed['n'] = true;
    level.Update(world, input, 0);
    assert(level.loot.size() == 1 && level.seed == 42);
    world.paused = false;
    assert(level.inventory.Add(ResourceItem::Stone, 3));
    level.stats.health = 0;
    world.Update(1.f / 60, input);
    assert(level.loot.size() == 2 && level.loot[0].instance != level.loot[1].instance);
    level.Update(world, input, 3);
    Settle(world, {-192, 0, -192});
    assert(world.scene.Find(name) && level.loot.front().instance == id);
    Press(world, 'e');
    assert(level.loot.size() == 1 && level.inventory.Count(ResourceItem::Wood) == 5);
}

void TestLegacyCalendarAndMode()
{
    auto& clock = TimeWeatherManager::Instance();
    assert(clock.Configure({120, 3}));
    World world;
    world.StartFirstLevel(42, true);
    auto& intro = world.firstLevel->intro;
    intro.survivalMode = false;
    intro.stage = 5;
    intro.speaking = false;
    intro.talked = true;
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    std::string payload = bytes.substr(bytes.find('\n') + 1);
    const auto bossRecord = payload.find("grizzly ");
    payload.erase(bossRecord, payload.find('\n', bossRecord) - bossRecord + 1);
    const auto explorationRecord = payload.find("exploration ");
    payload.erase(explorationRecord, payload.find('\n', explorationRecord) - explorationRecord + 1);
    const auto flag = payload.find("tutorial 0 ");
    assert(flag != std::string::npos);
    payload.erase(flag + 9, 2);
    const auto torchClock = payload.find("torch_clock ");
    payload.erase(torchClock, payload.find('\n', torchClock) - torchClock + 1);
    const std::string recipes = "recipes " + std::to_string(CraftingSystem::Recipes().size()) + "\n";
    payload.replace(payload.find(recipes), recipes.size(), "recipes 14\n");
    for (std::size_t i = 14; i < CraftingSystem::Recipes().size(); ++i)
    {
        const std::string line = std::string(CraftingSystem::Recipes()[i].id) + "\n";
        payload.erase(payload.find(line), line.size());
    }
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(Envelope(payload, 7), settings, seconds, error);
    assert(restored && settings.secondsPerDay == 120);
    assert(!restored->firstLevel->intro.survivalMode && restored->firstLevel->intro.stage == 5);
    assert(restored->firstLevel->intro.talked && !restored->firstLevel->intro.gifted);
    assert(clock.Configure({}));
}

void TestNewGameClockReset()
{
    auto& clock = TimeWeatherManager::Instance();
    assert(clock.Configure({120, 3}));
    auto& game = GameManager::Instance();
    game.Initialize(42);
    assert(clock.Settings().secondsPerDay == 480 && clock.State().hour == 8);
    auto& world = game.GetWorld();
    assert(clock.Configure({120, 3}));
    world.paused = true;
    Press(world, 'r');
    assert(clock.Settings().secondsPerDay == 480 && clock.State().hour == 8);
    assert(world.firstLevel->intro.survivalMode && !world.firstLevel->intro.speaking);
    game.Shutdown();
}

void TestMonsterRewards()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    auto& inventory = level.inventory;
    const auto recipe = [](ResourceItem output)
    {
        const auto& recipes = CraftingSystem::Recipes();
        const auto found = std::find_if(recipes.begin(), recipes.end(),
                                        [output](const CraftRecipe& entry) { return entry.output == output; });
        assert(found != recipes.end());
        return std::size_t(found - recipes.begin());
    };
    assert(inventory.Add(ResourceItem::HoneyDrop, 2));
    assert(inventory.Add(ResourceItem::BananaSkewer, 1));
    assert(!CraftingSystem::Craft(inventory, recipe(ResourceItem::HoneySkewer)));
    assert(CraftingSystem::Craft(inventory, recipe(ResourceItem::HoneySkewer), true));
    assert(ItemNutrition(ResourceItem::HoneySkewer).fullness == 55);
    level.stats.survival.Update(100, level.stats.health);
    const float before = level.stats.survival.Fullness();
    assert(inventory.Select(0, FindItem(inventory, ResourceItem::HoneyDrop)));
    Press(world, 'e');
    assert(inventory.Count(ResourceItem::HoneyDrop) == 0 && level.stats.survival.Fullness() > before);

    assert(inventory.Add(ResourceItem::PillbugShell, 2));
    assert(inventory.Add(ResourceItem::Rope, 2));
    assert(CraftingSystem::Craft(inventory, recipe(ResourceItem::ShellVest)));
    assert(inventory.Select(0, FindItem(inventory, ResourceItem::ShellVest)));
    assert(level.Defense() == level.stats.Defense() + 3);
    assert(inventory.Add(ResourceItem::Twig, 2));
    assert(inventory.Add(ResourceItem::VenomSac, 1));
    assert(CraftingSystem::Craft(inventory, recipe(ResourceItem::VenomSpear)));
    assert(inventory.Select(0, FindItem(inventory, ResourceItem::VenomSpear)));
    assert(inventory.Equipped(ResourceItem::VenomSpear));

    const ResourceItem drops[] = {ResourceItem::HoneyDrop, ResourceItem::VenomSac, ResourceItem::PillbugShell};
    bool seen[3] = {};
    for (int step = 0; step < 15 && !(seen[0] && seen[1] && seen[2]); ++step)
    {
        Settle(world, {112.f + step * 128.f, 0, 112});
        for (const auto& chunk : level.infiniteWorld.Chunks())
        {
            for (const auto& monster : chunk.second.humans)
            {
                const auto species = static_cast<int>(monster.species);
                if (seen[species] || !level.infiniteWorld.CanWalk(monster.position) ||
                    !world.ActorActive(monster.id))
                {
                    continue;
                }
                auto* target = level.infiniteWorld.FindHuman(monster.id);
                world.player = target->position;
                target->health = 1;
                world.neckAction.Reset();
                assert(world.neckAction.Start(NeckAction::Attack, 0, target->id));
                const Vec3 hit = target->position + Vec3{0, target->HitHeight(), 0};
                const auto count = level.loot.size();
                level.ResolveNeckHit(world, hit, NeckAction::Attack);
                assert(target->health == 0 && level.loot.size() == count + 1);
                assert(level.loot.back().contents.Count(drops[species]) == 1);
                level.ResolveNeckHit(world, hit, NeckAction::Attack);
                assert(level.loot.size() == count + 1);
                seen[species] = true;
            }
        }
    }
    assert(seen[0] && seen[1] && seen[2]);
    world.neckAction.Reset();
    std::string poisoned;
    Vec3 poisonPosition;
    for (const auto& chunk : level.infiniteWorld.Chunks())
    {
        for (const auto& monster : chunk.second.humans)
        {
            if (monster.health > 0 && world.ActorActive(monster.id) &&
                level.infiniteWorld.CanWalk(monster.position))
            {
                poisoned = monster.id;
                poisonPosition = monster.position;
                break;
            }
        }
        if (!poisoned.empty())
        {
            break;
        }
    }
    assert(!poisoned.empty());
    Settle(world, poisonPosition);
    auto* target = level.infiniteWorld.FindHuman(poisoned);
    assert(target);
    const auto poisonDrop = drops[static_cast<int>(target->species)];
    target->health = level.stats.Attack() + 1;
    assert(world.neckAction.Start(NeckAction::Attack, 0, target->id));
    level.ResolveNeckHit(world, target->position + Vec3{0, target->HitHeight(), 0}, NeckAction::Attack);
    assert(target->health == 1 && target->venom.remaining > 0);
    world.neckAction.Reset();
    for (int frame = 0; frame < 70; ++frame)
    {
        Input input;
        world.Update(1.f / 60, input);
    }
    assert(level.loot.size() == 4 && level.loot.back().contents.Count(poisonDrop) == 1);
    assert(level.infiniteWorld.FindHuman(poisoned)->health == 0);
    std::string bytes, error;
    TimeWeatherSettings settings;
    double elapsed = 0;
    assert(SaveSystem::Encode(world, bytes, error));
    auto restored = SaveSystem::Decode(bytes, settings, elapsed, error);
    assert(restored && restored->firstLevel->loot.size() == 4);
    assert(restored->firstLevel->inventory.Equipped(ResourceItem::VenomSpear));
    assert(restored->firstLevel->inventory.Equipped(ResourceItem::ShellVest));

    MonsterVenom venom;
    venom.Apply();
    assert(venom.Tick(.75f) == 0);
    venom.Apply();
    assert(venom.Tick(.25f) == 2);
    assert(venom.Tick(2.75f) == 4);
    assert(venom.Tick(1.f) == 0);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--monster-rewards")
    {
        TestMonsterRewards();
        std::puts("PASS: monster drops, food, crafting, equipment, venom, and save round trip.");
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--campsite")
    {
        TestSurvivalEntry();
        TestNearbyPalmAndSavedPosition();
        TestNewGameClockReset();
        std::puts("PASS: campsite-only start, restart, and old/new save compatibility.");
        return 0;
    }
    TestEightMinuteClock();
    TestNearbyPalmAndSavedPosition();
    TestSurvivalEntry();
    TestDeathAndRecovery();
    TestStreamingAndRepeatedDeath();
    TestLegacyCalendarAndMode();
    TestNewGameClockReset();
    std::puts("PASS: survival entry, 480-second day, death recovery/save/streaming and v7 compatibility.");
}
