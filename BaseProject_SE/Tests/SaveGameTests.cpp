#include "../SimpleGame/SaveSystem.h"
#include "../SimpleGame/GameManager.h"
#include "../SimpleGame/FirstLevel.h"
#include <cassert>
#include <cmath>
#include <sstream>
#include <Windows.h>
#include <fstream>
#include <iterator>
#include <cstdio>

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
    assert(level.inventory.DamageSlot(Inventory::EquipmentIndex(0), 17));
    assert(level.inventory.Add(ResourceItem::ClimateHerb, 1));
    assert(level.inventory.Select(0, 2));
    assert(level.inventory.UseClimateHerb());
    assert(level.inventory.SelectEquipment(0));
    level.inventory.UpdateProtection(3.25f, 18, true);
    level.animals[1].affection = 65;
    level.welcomeActive = level.welcomeResin = true;
    level.herbsCollected[1] = true;
    original.friendships = 2;
    original.yaw = .75f;
    const double savedFullness = level.stats.survival.Fullness();
    const double savedClock = clock.CalendarSeconds();
    level.inventory.SetFreshnessContext(0, 240);
    assert(level.inventory.Add(ResourceItem::Banana, 2));
    original.elapsed = 480;
    level.inventory.SetFreshnessContext(original.elapsed, 240);
    assert(level.inventory.Freshness(2) == .5f);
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
    assert(copy.inventory.SelectedIndex() == Inventory::EquipmentIndex(0) &&
           copy.inventory.At(Inventory::EquipmentIndex(0)).durability == 47);
    assert(copy.inventory.ClimateProtectionRemaining() == 56.75f);
    assert(copy.inventory.At(2).freshUntil == level.inventory.At(2).freshUntil);
    assert(copy.inventory.At(2).freshSpan == level.inventory.At(2).freshSpan);
    assert(copy.inventory.Freshness(2) == .5f);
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
    level.intro.survivalMode = false;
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
    future.replace(std::string("ANIMAL_VILLAGE_SAVE ").size(), 2, "99");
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

void TestUmbrellaSlotMigration()
{
    for (bool full : {false, true})
    {
        World world;
        world.StartFirstLevel(42, true);
        auto& inventory = world.firstLevel->inventory;
        assert(inventory.Add(ResourceItem::Umbrella, 1));
        assert(inventory.Select(0, 2));
        assert(inventory.Equipped(ResourceItem::Umbrella) && inventory.WornIndex() == -1);
        const int light = Inventory::EquipmentIndex(1);
        const int durability = inventory.At(light).durability;
        inventory.UpdateProtection(10, 20, false, true);
        assert(inventory.At(light).durability == durability - 1);
        if (full)
            assert(inventory.Add(ResourceItem::Axe, 5));
        std::string bytes, error;
        assert(SaveSystem::Encode(world, bytes, error));
        std::string payload = bytes.substr(bytes.find('\n') + 1);
        const auto replaceLine = [&](const std::string& prefix, const std::string& line)
        {
            const auto start = payload.find(prefix);
            assert(start != std::string::npos);
            payload.replace(start, payload.find('\n', start) - start, line);
        };
        replaceLine("inventory ", "inventory 23 23 0 0");
        replaceLine("slot 21 ", "slot 21 torch 1 73 0 0");
        replaceLine("slot 23 ", "slot 23 umbrella 1 119 0 0");
        TimeWeatherSettings settings;
        double seconds = 0;
        auto restored = SaveSystem::Decode(Envelope(payload, 15), settings, seconds, error);
        assert(restored);
        auto& level = *restored->firstLevel;
        assert(level.inventory.Equipped(ResourceItem::Umbrella));
        assert(level.inventory.At(light).durability == 119);
        assert(level.inventory.WornIndex() == -1);
        assert(level.inventory.Count(ResourceItem::Torch) == (full ? 0 : 1));
        if (full)
            assert(level.loot.back().contents.At(0).durability == 73);
    }
}

std::string VersionSevenPayload(const std::string& bytes)
{
    const std::string payload = bytes.substr(bytes.find('\n') + 1);
    assert(payload.find("loot 1 0\n") != std::string::npos);
    std::istringstream input(payload);
    std::string line, output;
    while (std::getline(input, line))
    {
        if (line.find("torch_clock ") == 0 || line.find("grizzly ") == 0 || line.find("exploration ") == 0)
        {
            continue;
        }
        if (line.find("tutorial ") == 0)
        {
            line.erase(9, 2); // Remove the v8 survival-mode flag; preserve the legacy stage and counters.
        }
        output += line + '\n';
    }
    return output;
}

std::string LegacyPayload(const std::string& bytes)
{
    const std::string payload = VersionSevenPayload(bytes);
    // These migration fixtures deliberately contain no facilities/storage slot rows.
    assert(payload.find("home 1 0\n") != std::string::npos);
    std::istringstream input(payload);
    std::string line, output;
    while (std::getline(input, line))
    {
        if (line.find("slot ") == 0)
        {
            line.erase(line.find_last_of(' '));
            line.erase(line.find_last_of(' '));
        }
        output += line + '\n';
    }
    return output;
}

void TestVersionOneMigration()
{
    World original;
    original.StartFirstLevel(42, true);
    std::string bytes, error;
    assert(SaveSystem::Encode(original, bytes, error));
    std::string payload = LegacyPayload(bytes);
    const auto home = payload.find("home ");
    const auto recipes = payload.find("recipes ", home);
    assert(home != std::string::npos && recipes != std::string::npos);
    payload.erase(home, recipes - home);
    const std::string recipeHeader = "recipes " + std::to_string(CraftingSystem::Recipes().size()) + "\n";
    payload.replace(payload.find(recipeHeader), recipeHeader.size(), "recipes 8\n");
    for (size_t i = 8; i < CraftingSystem::Recipes().size(); ++i)
    {
        const std::string line = std::string(CraftingSystem::Recipes()[i].id) + "\n";
        payload.erase(payload.find(line), line.size());
    }
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(Envelope(payload, 1), settings, seconds, error);
    assert(restored && restored->firstLevel->home.facilities.empty());
    assert(restored->firstLevel->inventory.Count(ResourceItem::Wood) == 5);
}

void TestCookingErrand()
{
    World original;
    original.StartFirstLevel(42, true);
    auto& level = *original.firstLevel;
    const int cook = level.CookingResidentIndex();
    assert(cook >= 0);
    assert(!level.cookingErrand.Accept(-1));
    assert(level.cookingErrand.Accept(cook));
    assert(!level.cookingErrand.Accept(cook));
    assert(!level.cookingErrand.Deliver(cook, level.inventory));
    assert(level.inventory.Add(ResourceItem::WarmMeal, 2));
    assert(!level.cookingErrand.Deliver(cook + 1, level.inventory));
    assert(level.inventory.Count(ResourceItem::WarmMeal) == 2);
    std::string bytes, error;
    TimeWeatherSettings settings;
    double seconds = 0;
    assert(SaveSystem::Encode(original, bytes, error));
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->cookingErrand.stage == CookingErrandStage::Active);
    assert(restored->firstLevel->cookingErrand.issuer == cook);
    assert(level.cookingErrand.Deliver(cook, level.inventory));
    assert(level.inventory.Count(ResourceItem::WarmMeal) == 1);
    assert(!level.cookingErrand.Deliver(cook, level.inventory));
    assert(level.inventory.Count(ResourceItem::WarmMeal) == 1);
    assert(SaveSystem::Encode(original, bytes, error));
    restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->cookingErrand.Completed());
    std::string payload = LegacyPayload(bytes);
    const auto quest = payload.find("cooking_errand ");
    assert(quest != std::string::npos);
    payload.erase(quest, payload.find('\n', quest) - quest + 1);
    const std::string recipeHeader = "recipes " + std::to_string(CraftingSystem::Recipes().size()) + "\n";
    payload.replace(payload.find(recipeHeader), recipeHeader.size(), "recipes 11\n");
    for (size_t i = 11; i < CraftingSystem::Recipes().size(); ++i)
    {
        const std::string recipe = std::string(CraftingSystem::Recipes()[i].id) + "\n";
        payload.erase(payload.find(recipe), recipe.size());
    }
    restored = SaveSystem::Decode(Envelope(payload, 2), settings, seconds, error);
    assert(restored && restored->firstLevel->cookingErrand.stage == CookingErrandStage::Available);

    payload = LegacyPayload(bytes);
    payload.replace(payload.find(recipeHeader), recipeHeader.size(), "recipes 12\n");
    for (size_t i = 12; i < CraftingSystem::Recipes().size(); ++i)
    {
        const std::string line = std::string(CraftingSystem::Recipes()[i].id) + "\n";
        payload.erase(payload.find(line), line.size());
    }
    restored = SaveSystem::Decode(Envelope(payload, 3), settings, seconds, error);
    assert(restored && restored->firstLevel->cookingErrand.Completed());
    assert(level.inventory.Add(ResourceItem::CoconutTreat, 3));
    assert(SaveSystem::Encode(original, bytes, error));
    restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->inventory.Count(ResourceItem::CoconutTreat) == 3);
    payload = LegacyPayload(bytes);
    payload.replace(payload.find(recipeHeader), recipeHeader.size(), "recipes 13\n");
    for (std::size_t i = 13; i < CraftingSystem::Recipes().size(); ++i)
    {
        const std::string recipe = std::string(CraftingSystem::Recipes()[i].id) + "\n";
        payload.erase(payload.find(recipe), recipe.size());
    }
    restored = SaveSystem::Decode(Envelope(payload, 4), settings, seconds, error);
    assert(restored && restored->firstLevel->inventory.Count(ResourceItem::CoconutTreat) == 3);
}

void TestVersionFiveFreshnessMigration()
{
    World world;
    world.StartFirstLevel(42, true);
    world.elapsed = 300;
    auto& bag = world.firstLevel->inventory;
    assert(bag.Add(ResourceItem::Banana, 1));
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    const auto oldRecipes = [](std::string payload)
    {
        const std::string header = "recipes " + std::to_string(CraftingSystem::Recipes().size()) + "\n";
        payload.replace(payload.find(header), header.size(), "recipes 14\n");
        for (std::size_t i = 14; i < CraftingSystem::Recipes().size(); ++i)
        {
            const std::string line = std::string(CraftingSystem::Recipes()[i].id) + "\n";
            payload.erase(payload.find(line), line.size());
        }
        return payload;
    };
    auto restored =
        SaveSystem::Decode(Envelope(oldRecipes(LegacyPayload(bytes)), 5), settings, seconds, error);
    assert(restored && restored->firstLevel->inventory.Freshness(2) == 1);
    assert(restored->firstLevel->inventory.At(2).freshUntil > restored->elapsed);
    restored =
        SaveSystem::Decode(Envelope(oldRecipes(VersionSevenPayload(bytes)), 6), settings, seconds, error);
    assert(restored && restored->firstLevel->inventory.At(2).freshUntil == bag.At(2).freshUntil);
    std::string invalid = oldRecipes(VersionSevenPayload(bytes));
    const auto slot = invalid.find("slot 2 banana ");
    assert(slot != std::string::npos);
    invalid.replace(slot, invalid.find('\n', slot) - slot, "slot 2 banana 1 0 999999999 1");
    assert(!SaveSystem::Decode(Envelope(invalid, 6), settings, seconds, error));
}

void TestFreshnessAcrossMapRegeneration()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    level.inventory.SetFreshnessContext(0, 120);
    assert(level.inventory.Add(ResourceItem::Banana, 1));
    world.elapsed = 360;
    level.inventory.SetFreshnessContext(world.elapsed, 120);
    assert(level.inventory.Freshness(2) == .25f);
    world.paused = true;
    Input input;
    input.pressed['n'] = true;
    level.Update(world, input, 0);
    assert(world.elapsed == 360 && level.inventory.Freshness(2) == .25f);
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
    const bool initialSaved = game.Save(error, path);
    if (!initialSaved)
    {
        std::fprintf(stderr, "Initial save failed: %s (win32=%lu)\n", error.c_str(), GetLastError());
    }
    assert(initialSaved);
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

int main(int argc, char** argv)
{
    TestRoundTrip();
    TestTutorialAndFruit();
    TestStreamRecords();
    TestRejectedData();
    TestFractionalSurvivalDamage();
    TestVersionOneMigration();
    TestUmbrellaSlotMigration();
    TestCookingErrand();
    TestVersionFiveFreshnessMigration();
    TestFreshnessAcrossMapRegeneration();
    if (argc > 1 && std::string(argv[1]) == "--memory-only")
    {
        std::puts("PASS: in-memory save/restore/migration cases; disk transaction test not run.");
        return 0;
    }
    TestFileTransactions();
}
