#include "../SimpleGame/SaveSystem.h"
#include "../SimpleGame/GameManager.h"
#include "../SimpleGame/FirstLevel.h"
#include <cassert>
#include <cmath>
#include <sstream>
#include <Windows.h>
#include <fstream>
#include <iterator>

using namespace tutorial;

void TestRoundTrip()
{
    auto& clock = TimeWeatherManager::Instance();
    clock.Configure({240, 5});
    clock.Update(12.345);
    World original;
    original.StartFirstLevel(42);
    auto& level = *original.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    level.stats.gold = 37;
    level.stats.UnlockAnimalTrait(1);
    level.stats.survival.Update(500.25, level.stats.health);
    assert(CraftingSystem::Craft(level.inventory, 0));
    assert(level.inventory.Select(0, 2));
    assert(level.inventory.DamageSlot(2, 17));
    assert(level.inventory.Add(ResourceItem::ClimateHerb, 1));
    assert(level.inventory.Select(0, 3));
    assert(level.inventory.UseClimateHerb());
    assert(level.inventory.Select(0, 2));
    level.inventory.UpdateProtection(3.25f, 18, true);
    level.animals[1].affection = 65;
    level.welcomeActive = level.welcomeResin = true;
    level.herbsCollected[1] = true;
    original.friendships = 2;
    original.yaw = .75f;
    const double savedFullness = level.stats.survival.Fullness();
    const double savedClock = clock.CalendarSeconds();
    std::string bytes, error;
    assert(SaveSystem::Encode(original, bytes, error));
    TimeWeatherSettings settings;
    double seconds = -1;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && error.empty());
    const auto& copy = *restored->firstLevel;
    assert(copy.seed == 42 && copy.intro.stage == 8 && !copy.intro.speaking);
    assert(copy.stats.gold == 37 && copy.stats.HasAnimalTrait(1));
    assert(copy.inventory.Count(ResourceItem::Pickaxe) == 1);
    assert(copy.inventory.SelectedIndex() == 2 && copy.inventory.At(2).durability == 47);
    assert(copy.inventory.ClimateProtectionRemaining() == 56.75f);
    assert(copy.stats.survival.Fullness() == savedFullness);
    assert(copy.animals[1].affection == 65 && copy.herbsCollected[1]);
    assert(copy.welcomeActive && copy.welcomeResin && restored->friendships == 2);
    assert(restored->paused && restored->yaw == original.yaw);
    assert(settings.secondsPerDay == 240 && settings.daysPerSeason == 5 && seconds == savedClock);
    assert(clock.CalendarSeconds() == savedClock); // Decode never mutates the live calendar.
    assert(copy.resources.size() == level.resources.size());
    clock.Configure({});
}

void Settle(World& world, Vec3 position)
{
    world.SynchronizeScene(false);
    const ActorId root = world.scene.Find("actors")->Id();
    for (int i = 0; i < 32; ++i)
    {
        world.firstLevel->infiniteWorld.Update(position, world.scene, root);
    }
}

void TestStreamRecords()
{
    World original;
    original.StartFirstLevel(42);
    auto& level = *original.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    level.infiniteWorld.SetTutorialGuidance(false);
    const Vec3 region{-100, 0, -100};
    Settle(original, region);
    std::string fruitId, civilianId;
    for (const auto& chunk : level.infiniteWorld.Chunks())
    {
        for (const auto& resource : chunk.second.resources)
        {
            if (fruitId.empty() && resource.harvest.KeepsTree() && resource.harvest.FruitCount() == 2)
            {
                fruitId = resource.id;
                const Vec3 from = resource.harvest.position + Vec3{0, -resource.harvest.position.y, -3};
                assert(level.infiniteWorld.Harvest(fruitId,
                                                   from,
                                                   resource.harvest.FruitPosition(0),
                                                   71,
                                                   100,
                                                   level.stats,
                                                   level.inventory,
                                                   original.scene) == HarvestResult::Collected);
            }
        }
        for (const auto& human : chunk.second.humans)
        {
            if (civilianId.empty() && human.role == HumanRole::Civilian)
            {
                civilianId = human.id;
            }
        }
    }
    assert(!fruitId.empty() && !civilianId.empty());
    for (int i = 0; i < 3; ++i)
    {
        auto* human = level.infiniteWorld.FindHuman(civilianId);
        human->socialCooldown = 0;
        level.infiniteWorld.InteractHuman(civilianId, human->position, level.inventory, original.scene);
    }
    assert(level.infiniteWorld.FindHuman(civilianId)->rewarded);
    const int herbs = level.inventory.Count(ResourceItem::ClimateHerb);
    Settle(original, {1000, 0, 1000});
    assert(!original.scene.Find(fruitId));
    std::string bytes, error;
    assert(SaveSystem::Encode(original, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored);
    Settle(*restored, region);
    auto& copy = *restored->firstLevel;
    bool foundFruit = false;
    for (const auto& chunk : copy.infiniteWorld.Chunks())
    {
        for (const auto& resource : chunk.second.resources)
        {
            if (resource.id == fruitId)
            {
                foundFruit = true;
                assert(!resource.harvest.FruitAvailable(0) && resource.harvest.FruitAvailable(1));
                assert(restored->scene.IsActive(restored->scene.Find(fruitId)->Id()));
            }
        }
    }
    assert(foundFruit);
    auto* human = copy.infiniteWorld.FindHuman(civilianId);
    assert(human && human->amity == 30 && human->rewarded);
    human->socialCooldown = 0;
    copy.infiniteWorld.InteractHuman(civilianId, human->position, copy.inventory, restored->scene);
    assert(copy.inventory.Count(ResourceItem::ClimateHerb) == herbs);
    assert(copy.infiniteWorld.Chunks().size() <= 49);
}

void TestTutorialAndFruit()
{
    World original;
    original.StartFirstLevel(42);
    auto& level = *original.firstLevel;
    level.intro.stage = 2;
    level.intro.speaking = false;
    level.intro.pickaxe = true;
    level.intro.bananas = 2;
    for (auto& resource : level.resources)
    {
        if (resource.KeepsTree())
        {
            const Vec3 fruit = resource.FruitPosition(0);
            assert(resource.ApplyHit(HitSource::Neck, 777, fruit, 100, level.stats, level.inventory) ==
                   HarvestResult::Collected);
            break;
        }
    }
    std::string bytes, error;
    assert(SaveSystem::Encode(original, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored);
    const auto& copy = *restored->firstLevel;
    assert(copy.intro.pickaxe && !copy.RecipeUnlocked(0) && copy.RecipeUnlocked(1));
    for (size_t i = 0; i < level.resources.size(); ++i)
    {
        assert(copy.resources[i].Durability() == level.resources[i].Durability());
        assert(copy.resources[i].FruitAvailable(0) == level.resources[i].FruitAvailable(0));
        assert(copy.resources[i].FruitAvailable(1) == level.resources[i].FruitAvailable(1));
    }
}

void TestRejectedData()
{
    World original;
    original.StartFirstLevel(42);
    std::string bytes, error;
    assert(SaveSystem::Encode(original, bytes, error));
    TimeWeatherSettings settings{333, 7};
    double seconds = 123;
    const double liveTime = TimeWeatherManager::Instance().CalendarSeconds();
    auto corrupt = bytes;
    corrupt[corrupt.size() - 3] ^= 1;
    assert(!SaveSystem::Decode(corrupt, settings, seconds, error));
    assert(!SaveSystem::Decode(bytes.substr(0, bytes.size() / 2), settings, seconds, error));
    auto future = bytes;
    future.replace(future.find(" 1 "), 3, " 9 ");
    assert(!SaveSystem::Decode(future, settings, seconds, error));
    assert(!SaveSystem::Decode("", settings, seconds, error));
    assert(settings.secondsPerDay == 333 && settings.daysPerSeason == 7 && seconds == 123);
    assert(original.firstLevel->seed == 42);
    assert(TimeWeatherManager::Instance().CalendarSeconds() == liveTime);
    original.firstLevel->stats.health = 0;
    assert(!SaveSystem::Encode(original, bytes, error));
}

void TestFractionalSurvivalDamage()
{
    World original;
    original.StartFirstLevel(42);
    auto& stats = original.firstLevel->stats;
    stats.health -= stats.survival.Update(666.9, stats.health);
    TimeWeatherState hot;
    hot.season = Season::Summer;
    hot.weather = SeasonalWeather::HeatWave;
    hot.temperatureCelsius = 36;
    stats.UpdateTemperature(15.125, hot, false, false);
    std::string bytes, error;
    assert(SaveSystem::Encode(original, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored);
    auto& copy = restored->firstLevel->stats;
    assert(copy.UpdateTemperature(.1, hot, false, false) == stats.UpdateTemperature(.1, hot, false, false));
    assert(copy.survival.Update(.9, copy.health) == stats.survival.Update(.9, stats.health));
    assert(copy.Temperature() == stats.Temperature());
}

std::string FileBytes(const std::wstring& path)
{
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

void TestFileTransactions()
{
    // All test file mutations are confined to a uniquely created OS temporary directory.
    wchar_t temporaryRoot[MAX_PATH]{};
    wchar_t uniquePath[MAX_PATH]{};
    const DWORD length = GetTempPathW(MAX_PATH, temporaryRoot);
    assert(length > 0 && length < MAX_PATH);
    assert(GetTempFileNameW(temporaryRoot, L"sgs", 0, uniquePath));
    assert(DeleteFileW(uniquePath));
    assert(CreateDirectoryW(uniquePath, nullptr));
    const std::wstring folder(uniquePath);
    const std::wstring path = folder + L"\\slot-1.sav";
    auto& game = GameManager::Instance();
    game.Initialize(42);
    game.GetWorld().firstLevel->stats.gold = 17;
    std::string error;
    assert(game.Save(error, path));
    const auto first = FileBytes(path);
    game.GetWorld().firstLevel->stats.gold = 29;
    assert(game.Save(error, path));
    assert(FileBytes(path + L".bak") == first);
    game.GetWorld().firstLevel->stats.gold = 0;
    assert(game.Load(error, path));
    assert(game.GetWorld().firstLevel->stats.gold == 29 && game.GetWorld().paused);
    World* previous = &game.GetWorld();
    const double clockBefore = TimeWeatherManager::Instance().CalendarSeconds();
    {
        std::ofstream broken(path, std::ios::binary | std::ios::trunc);
        broken << "damaged-save";
    }
    assert(!game.Save(error, path));
    assert(FileBytes(path) == "damaged-save"); // Invalid existing file is never overwritten.
    assert(FileBytes(path + L".bak") == first);
    assert(!game.Load(error, path));
    assert(&game.GetWorld() == previous && game.GetWorld().firstLevel->stats.gold == 29);
    assert(TimeWeatherManager::Instance().CalendarSeconds() == clockBefore);
    assert(!game.Load(error, folder + L"\\missing.sav"));
    assert(&game.GetWorld() == previous);
    game.Shutdown();
    assert(DeleteFileW(path.c_str()));
    assert(DeleteFileW((path + L".bak").c_str()));
    assert(RemoveDirectoryW(folder.c_str()));
}

int main()
{
    TestRoundTrip();
    TestTutorialAndFruit();
    TestStreamRecords();
    TestRejectedData();
    TestFractionalSurvivalDamage();
    TestFileTransactions();
}
