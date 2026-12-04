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
    assert(stats.survival.Update(739.5, stats.health) == 0);
    TimeWeatherState hot;
    hot.season = Season::Summer;
    hot.weather = SeasonalWeather::HeatWave;
    hot.temperatureCelsius = 36;
    assert(stats.UpdateTemperature(34.5, hot, false, false) == 0);
    std::string bytes, error;
    assert(SaveSystem::Encode(original, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored);
    auto& copy = restored->firstLevel->stats;
    assert(copy.Temperature() == stats.Temperature());
    assert(copy.UpdateTemperature(.5, hot, false, false) == 5);
    assert(copy.UpdateTemperature(.1, hot, false, false) == 0);
    assert(copy.survival.Update(.5, copy.health) == 5);
}

void TestResidentAppearanceRoundTrip()
{
    const auto rabbit = ResidentAppearance::Variant(AnimalSpecies::Rabbit, 0);
    const auto grayRabbit = ResidentAppearance::Variant(AnimalSpecies::Rabbit, 1);
    assert(rabbit.size != grayRabbit.size && grayRabbit.coat.r < rabbit.coat.r);

    World world;
    world.StartFirstLevel(42);
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored);
    const auto& before = world.firstLevel->animals;
    const auto& after = restored->firstLevel->animals;
    assert(before.size() == after.size());
    for (size_t i = 0; i < before.size(); ++i)
    {
        const auto a = before[i].appearance;
        const auto b = after[i].appearance;
        assert(a.size == b.size && a.coat.r == b.coat.r && a.coat.g == b.coat.g && a.coat.b == b.coat.b);
    }
}

void TestMovingDisplayedFurniture()
{
    for (const auto item : {ResourceItem::WoodenShelf, ResourceItem::TeaTable})
    {
        World world;
        world.StartFirstLevel(42);
        auto& level = *world.firstLevel;
        level.EnableBaseCamp();
        const Vec3 source = FirstLevel::BaseCampCenter() + Vec3{-8.f, 0.f, -6.f};
        const Vec3 destination = source + Vec3{4.f, 0.f, 0.f};
        world.player = source + Vec3{0.f, 0.f, 2.5f};
        assert(level.inventory.Add(item, 1));
        for (int slot = 0; slot < level.inventory.OrdinaryCapacity(); ++slot)
        {
            if (level.inventory.At(slot).item == item)
            {
                assert(level.inventory.Select(slot / 8, slot % 8));
                break;
            }
        }
        level.pendingPlacement = item;
        assert(level.PlaceFacility(world, source));
        const auto id = level.home.facilities.back().id;
        assert(level.home.Find(id)->storage.Add(ResourceItem::Banana, 1));
        const auto display = level.home.Find(id)->storage.At(0);
        level.inventory.Deselect();
        world.SynchronizeScene(false);

        Input move{};
        move.pointerValid = true;
        move.pointerUIX = move.clickUIX = 550.f;
        move.pointerUIY = move.clickUIY = 300.f;
        move.pressed['m'] = true;
        move.moveClicked = true;
        move.moveTarget = world.player;
        level.HandleInventoryInput(world, move);
        assert(level.movingFurniture == id && !level.placementValid);
        assert(Distance(level.home.Find(id)->position, source) == 0.f);
        move.pressed[27] = true;
        level.HandleInventoryInput(world, move);
        assert(level.movingFurniture == 0);
        assert(level.home.Find(id)->storage.At(0).count == 1);

        move.pressed['m'] = true;
        move.pressed['r'] = true;
        move.moveClicked = true;
        move.moveTarget = destination;
        level.HandleInventoryInput(world, move);
        world.SynchronizeScene(false);
        const auto* moved = level.home.Find(id);
        assert(level.movingFurniture == 0 && Distance(moved->position, destination) == 0.f);
        assert(moved->quarterTurns == 1 && moved->storage.At(0).freshUntil == display.freshUntil);
        assert(moved->storage.At(0).item == ResourceItem::Banana && moved->storage.At(0).count == 1);
        assert(world.CanWalk(source) && !world.CanWalk(destination));

        std::string bytes, error;
        TimeWeatherSettings settings;
        double seconds = 0;
        assert(SaveSystem::Encode(world, bytes, error));
        auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
        assert(restored);
        const auto* restoredFurniture = restored->firstLevel->home.Find(id);
        assert(restoredFurniture && Distance(restoredFurniture->position, destination) == 0.f);
        assert(restoredFurniture->quarterTurns == 1 && restoredFurniture->storage.At(0).item == ResourceItem::Banana);
    }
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

void TestBaseCampTravel()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    assert(level.InBaseCamp(world.player));
    assert(!level.CanUseReturnButton(world));
    level.baseTutorial = {};
    assert(level.home.facilities.size() == 1);
    assert(world.CanWalk(world.player));
    assert(!world.CanWalk(world.player + Vec3{FirstLevel::BaseCampHalfSize, 0, 0}));

    const auto firstBaseResource = level.resources.size() - FirstLevel::BaseCampResourceCount;
    const ResourceItem expected[] = {ResourceItem::Wood, ResourceItem::Stone};
    for (int i = 0; i < FirstLevel::BaseCampResourceCount; ++i)
    {
        const auto& resource = level.resources[firstBaseResource + i];
        assert(level.InBaseCamp(resource.position) && resource.Item() == expected[i]);
        assert(!world.CanWalk(resource.position));
    }
    Inventory tool;
    assert(tool.Add(ResourceItem::Axe, 1) && tool.Select(0, 0));
    auto& tree = level.resources[firstBaseResource];
    assert(tree.ApplyHit(HitSource::Neck, 1, tree.position, 1, level.stats, tool) == HarvestResult::Damaged);
    level.intro.stage = 8;

    Input input{};
    world.player = level.TravelHatch(world.player);
    input.pressed['r'] = true;
    world.Update(1.f / 60.f, input);
    assert(!level.InBaseCamp(world.player));
    assert(world.revealRequested);
    world.revealRequested = false;
    assert(Distance(world.player, Vec3{}) == 0.f);
    world.Update(1.f / 60.f, input);
    assert(!level.infiniteWorld.Chunks().empty());

    world.player = level.TravelHatch(world.player);
    input.pressed['r'] = true;
    world.Update(1.f / 60.f, input);
    assert(level.InBaseCamp(world.player));
    assert(world.revealRequested);
    assert(level.infiniteWorld.Chunks().empty());

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded && loaded->firstLevel->InBaseCamp(loaded->player));
    assert(loaded->firstLevel->resources.size() == firstBaseResource + FirstLevel::BaseCampResourceCount);
    assert(loaded->firstLevel->resources[firstBaseResource].Durability() == level.resources[firstBaseResource].Durability());
    assert(loaded->firstLevel->infiniteWorld.Chunks().empty());

    // Recreate the v44 resource tail in the original order and keep its payload checksum.
    const Vec3 center = FirstLevel::BaseCampCenter();
    const auto beforeStone = level.resources.begin() + firstBaseResource + 1;
    level.resources.insert(beforeStone,
                           {HarvestableObject(ResourceItem::Banana, center + Vec3{0.f, 0.f, 8.f}),
                            HarvestableObject(ResourceItem::Coconut, center + Vec3{6.f, 0.f, 5.f})});
    assert(SaveSystem::Encode(world, bytes, error));
    const auto version = bytes.find(' ') + 1;
    bytes.replace(version, bytes.find(' ', version) - version, "44");
    auto migrated = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(migrated && migrated->firstLevel->resources.size() == firstBaseResource + FirstLevel::BaseCampResourceCount);
    const auto& migratedResources = migrated->firstLevel->resources;
    assert(migratedResources[firstBaseResource].Item() == ResourceItem::Wood &&
           migratedResources[firstBaseResource].Durability() == level.resources[firstBaseResource].Durability());
    assert(migratedResources.back().Item() == ResourceItem::Stone);
    assert(migrated->CanWalk(center + Vec3{0.f, 0.f, 8.f}));
    assert(migrated->CanWalk(center + Vec3{6.f, 0.f, 5.f}));
    game.Shutdown();
}

#ifndef NDEBUG
void TestTutorialSkip()
{
    auto& game = GameManager::Instance();
    for (auto stage : {BaseTutorialStage::Tools, BaseTutorialStage::NightExploration})
    {
        game.Initialize(42);
        auto& world = game.GetWorld();
        auto& level = *world.firstLevel;
        level.baseTutorial.stage = stage;
        level.baseTutorial.fruitChoice = stage == BaseTutorialStage::Tools ? 0 : 2;
        const int wood = level.inventory.Count(ResourceItem::Wood);
        Input input{};
        input.Key('k', true);
        game.Update(1.f / 60.f, input);
        assert(level.baseTutorial.stage == BaseTutorialStage::Complete && !level.intro.Active());
        assert(level.inventory.Count(ResourceItem::Wood) == wood);
        std::string bytes, error;
        assert(SaveSystem::Encode(world, bytes, error));
        TimeWeatherSettings settings;
        double saved = 0;
        auto loaded = SaveSystem::Decode(bytes, settings, saved, error);
        assert(loaded && loaded->firstLevel->baseTutorial.stage == BaseTutorialStage::Complete);
        assert(loaded->firstLevel->baseTutorial.fruitChoice == level.baseTutorial.fruitChoice);
        game.Shutdown();
    }
}
#endif

void TestBaseTutorial()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    auto& tutorial = level.baseTutorial;
    auto& clock = TimeWeatherManager::Instance();
    Input input{};
    const auto press = [&](char key)
    {
        input.pressed[key] = true;
        game.Update(1.f / 60.f, input);
    };
    const auto craft = [&](int recipe)
    {
        level.craftingOpen = level.craftingCatalog = true;
        level.selectedRecipe = recipe;
        input.pointerValid = true;
        input.moveClicked = true;
        input.clickUIX = InventoryUILayout::CatalogMakeLeft + 2;
        input.clickUIY = InventoryUILayout::CatalogMakeTop + 2;
        game.Update(1.f / 60.f, input);
    };
    const auto select = [&](ResourceItem item)
    {
        for (int slot = 0; slot < level.inventory.OrdinaryCapacity(); ++slot)
        {
            if (level.inventory.At(slot).item == item)
            {
                return level.inventory.Select(slot / 8, slot % 8);
            }
        }
        return false;
    };

    assert(tutorial.stage == BaseTutorialStage::Tools);
    press('r');
    press('h');
    assert(level.InBaseCamp(world.player));
    craft(0);
    assert(level.itemMadeSoundPending);
    level.itemMadeSoundPending = false;
    craft(1);
    assert(level.itemMadeSoundPending);
    assert(tutorial.ChoosingFruit());
    press('2');
    assert(tutorial.stage == BaseTutorialStage::Meal && level.inventory.Count(ResourceItem::Coconut) == 1);
    assert(level.questCompleteSoundPending);
    level.questCompleteSoundPending = false;

    const auto first = level.resources.size() - FirstLevel::BaseCampResourceCount;
    const auto gather = [&](size_t index)
    {
        auto& resource = level.resources[index];
        world.player = resource.position + Vec3{0, 0, -2.5f};
        world.SynchronizeScene(false);
        const std::string target = "resource/" + std::to_string(index);
        for (int attempt = 0; attempt < 12 && !resource.Depleted(); ++attempt)
        {
            world.neckAction.Reset();
            assert(world.neckAction.StartTailGather(0, target, resource.position, true));
            level.ResolveNeckHit(world, resource.position, NeckAction::Gather);
        }
        world.neckAction.Reset();
        assert(resource.Depleted());
    };

    assert(select(ResourceItem::Axe));
    gather(first);
    press('r');
    assert(tutorial.wood);
    assert(level.pickupVisual > 0.f);
    assert(select(ResourceItem::Pickaxe));
    gather(first + 1);
    assert(tutorial.stone);

    size_t campfireRecipe = 0;
    while (CraftingSystem::Recipes()[campfireRecipe].output != ResourceItem::CampfireKit)
    {
        ++campfireRecipe;
    }
    craft(int(campfireRecipe));
    assert(select(ResourceItem::CampfireKit));
    level.pendingPlacement = ResourceItem::CampfireKit;
    const Vec3 fire = FirstLevel::BaseCampCenter() + Vec3{-4.f, 0, 0};
    world.player = FirstLevel::BaseCampCenter();
    assert(level.PlaceFacility(world, fire));
    assert(select(ResourceItem::Coconut));
    world.player = fire + Vec3{2, 0, 0};
    input.sprintHeld = true;
    press('r');
    input.sprintHeld = false;
    assert(tutorial.roasted);
    assert(select(ResourceItem::RoastedCoconut));
    press('r');
    assert(level.consumeVisual > 0.f && level.consumedItem == ResourceItem::RoastedCoconut);
    game.Update(1.f / 60.f, input);
    assert(tutorial.stage == BaseTutorialStage::NightExploration);
    assert(level.inventory.Count(ResourceItem::Torch) == 1);
    assert(level.questCompleteSoundPending);
    level.questCompleteSoundPending = false;
    assert(select(ResourceItem::Torch) && level.inventory.HasTailLight());
    assert(clock.State().isNight && std::abs(clock.State().hour - 20.0) < .001);
    const double night = clock.CalendarSeconds();
    world.player = level.TravelHatch(world.player);
    press('r');
    assert(!level.InBaseCamp(world.player) && clock.CalendarSeconds() == night);
    world.player = level.TravelHatch(world.player);
    press('r');
    assert(level.InBaseCamp(world.player) && tutorial.stage == BaseTutorialStage::NightExploration);
    assert(!level.questCompleteSoundPending);
    world.player = FirstLevel::BaseCampCenter() + Vec3{0, 0, 5.f};
    assert(!level.NearTravelHatch(world.player));
    press('h');
    assert(!level.InBaseCamp(world.player) && clock.CalendarSeconds() == night);

    const size_t tutorialResources = level.resources.size();
    const ResourceItem items[] = {ResourceItem::Mushroom, ResourceItem::Clay, ResourceItem::PlantFiber};
    size_t placed = 0;
    for (int cell = 0; cell < FirstLevel::CellCount && placed < 3; ++cell)
    {
        const Vec3 position = level.CellCenter(cell);
        HarvestableObject resource(items[placed], position);
        const Vec3 approach = position + Vec3{0, 0, -2.5f};
        if (level.cells[cell] == 0 && world.CanWalk(position) && world.CanWalk(approach) &&
            level.CanHarvest(resource, approach, position))
        {
            level.resources.push_back(resource);
            ++placed;
        }
    }
    assert(placed == 3);
    for (size_t index = tutorialResources; index < level.resources.size(); ++index)
    {
        auto& resource = level.resources[index];
        world.player = resource.position + Vec3{0, 0, -2.5f};
        world.SynchronizeScene(false);
        tutorial.exploredHarvest = false;
        input.moveClicked = input.pointerValid = true;
        input.clickUIX = 800.f;
        input.clickUIY = 400.f;
        input.moveTarget = resource.position;
        game.Update(1.f / 60.f, input);
        assert(world.neckAction.Busy());
        for (int frame = 0; frame < 40; ++frame)
        {
            game.Update(1.f / 60.f, input);
        }
        assert(resource.Depleted() && tutorial.exploredHarvest);
        assert(level.inventory.HasTailLight());
    }
    while (level.resources.size() > tutorialResources)
    {
        level.resources.pop_back();
    }

    assert(!level.NearTravelHatch(world.player));
    assert(level.CanUseReturnButton(world));
    input.moveClicked = input.pointerValid = true;
    input.clickUIX = InventoryUILayout::ReturnLeft + InventoryUILayout::ReturnSize / 2;
    input.clickUIY = InventoryUILayout::ReturnTop + InventoryUILayout::ReturnSize / 2;
    game.Update(1.f / 60.f, input);
    assert(level.InBaseCamp(world.player) && !level.CanUseReturnButton(world));
    assert(tutorial.stage == BaseTutorialStage::Greeting && !clock.State().isNight);
    assert(level.questCompleteSoundPending);
    level.questCompleteSoundPending = false;
    assert(std::abs(clock.State().hour - 8.0) < .001);

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double saved = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, saved, error);
    assert(loaded && loaded->firstLevel->baseTutorial.stage == BaseTutorialStage::Greeting);
    assert(loaded->firstLevel->baseTutorial.fruitChoice == 2 && saved == clock.CalendarSeconds());

    world.player = FirstLevel::BaseCampCenter() + Vec3{0, 0, 5.f};
    press('h');
    assert(!level.InBaseCamp(world.player) && clock.CalendarSeconds() == saved);
    world.SynchronizeScene(false);
    size_t resident = level.residents.size();
    for (size_t i = 0; i < level.residents.size(); ++i)
    {
        const Vec3 position = level.residents[i].position;
        if (world.ActorActive("resident/" + std::to_string(i)) && world.CanWalk(position) &&
            !level.NearTravelHatch(position))
        {
            resident = i;
            world.player = position;
            break;
        }
    }
    assert(resident < level.residents.size());
    const int affection = level.animals[resident].affection;
    for (int line = 0; line < 4 && tutorial.stage == BaseTutorialStage::Greeting; ++line)
    {
        press('r');
    }
    assert(tutorial.stage == BaseTutorialStage::Complete);
    assert(level.questCompleteSoundPending);
    assert(level.animals[resident].affection > affection);
    assert(clock.CalendarSeconds() > saved);
    game.Shutdown();
}

void TestResidentInvitation()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    level.baseTutorial = {};
    world.player = world.camera = {};
    world.SynchronizeScene(false);

    size_t target = level.residents.size();
    for (size_t i = 0; i < level.residents.size(); ++i)
    {
        const Vec3 position = level.residents[i].position;
        if (world.ActorActive("resident/" + std::to_string(i)) && world.CanWalk(position) &&
            !level.NearTravelHatch(position))
        {
            target = i;
            world.player = position;
            break;
        }
    }
    assert(target < level.residents.size());
    Input input{};
    const auto press = [&](unsigned char key)
    {
        input.pressed[key] = true;
        game.Update(1.f / 60.f, input);
    };

    auto& animal = level.animals[target];
    auto& resident = level.residents[target];
    animal.affection = 98;
    press('r');
    assert(level.dialogueResident == int(target) && !level.ResidentInvitationPending());
    press(27);

    animal.affection = 99;
    const Vec3 explorationPosition = resident.position;
    press('r');
    assert(level.ResidentInvitationPending());
    press('2');
    assert(!animal.visitingBase && !level.ResidentInvitationPending());
    assert(Distance(resident.position, explorationPosition) == 0.f);
    for (int line = 0; line < 4 && level.dialogueResident >= 0; ++line)
    {
        press('r');
    }
    assert(animal.affection == 100 && !level.ResidentInvitationPending());
    assert(level.giftExchange.remaining > 0.f && level.giftExchange.resident == int(target) &&
           level.giftExchange.playerReceives);

    press('r');
    assert(level.ResidentInvitationPending());
    press('1');
    assert(animal.visitingBase && level.InBaseCamp(resident.position) && !level.ResidentInvitationPending());

    world.player = level.TravelHatch(world.player);
    press('r');
    assert(level.InBaseCamp(world.player));
    const Vec3 arrival = resident.position;
    for (int frame = 0; frame < 240; ++frame)
    {
        game.Update(1.f / 60.f, input);
    }
    assert(level.InBaseCamp(resident.position) && Distance(arrival, resident.position) > .1f);

    world.player = resident.position;
    world.SynchronizeScene(false);
    for (int slot = 0; slot < level.inventory.OrdinaryCapacity(); ++slot)
    {
        if (level.inventory.At(slot).item == ResourceItem::Stone)
        {
            const auto cell = InventoryBarLayout::Cell(slot);
            Input drag{};
            drag.pointerValid = drag.moveClicked = drag.leftReleased = true;
            drag.clickUIX = cell.x + cell.width * .5f;
            drag.clickUIY = cell.y + cell.height * .5f;
            drag.pointerUIX = 640.f;
            drag.pointerUIY = 400.f;
            drag.cursorWorld = resident.position;
            game.Update(1.f / 60.f, drag);
            break;
        }
    }
    assert(level.giftExchange.remaining > 0.f && level.giftExchange.resident == int(target) &&
           !level.giftExchange.playerReceives && level.giftExchange.item == ResourceItem::Stone);
    assert(level.dislikedGiftReaction && animal.affection == 95);

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double saved = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, saved, error);
    assert(loaded && loaded->firstLevel->animals[target].visitingBase);
    assert(loaded->firstLevel->residents[target].wander);
    assert(Distance(loaded->firstLevel->residents[target].position, resident.position) == 0.f);
    game.Shutdown();
}

void TestBaseShop()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    level.stats.gold = 40;
    assert(level.inventory.Add(ResourceItem::Wood, 5));
    const int startingWood = level.inventory.Count(ResourceItem::Wood);
    Input input{};
    const auto click = [&](float x, float y)
    {
        input.moveClicked = input.pointerValid = true;
        input.clickUIX = x;
        input.clickUIY = y;
        game.Update(1.f / 60.f, input);
    };
    click(InventoryUILayout::ReturnLeft + 5, InventoryUILayout::ReturnTop + 5);
    assert(level.baseShopOpen);
    click(InventoryUILayout::ShopBuyLeft + 5, InventoryUILayout::ShopExpandTop + 5);
    assert(level.CurrentBaseCampHalfSize() == 12.f);
    assert(level.inventory.Count(ResourceItem::Wood) == startingWood);
    assert(level.inventory.Add(ResourceItem::Rope, 2));
    click(InventoryUILayout::ShopBuyLeft + 5, InventoryUILayout::ShopExpandTop + 5);
    assert(level.CurrentBaseCampHalfSize() == 16.f && level.stats.gold == 40);
    assert(level.inventory.Count(ResourceItem::Wood) == startingWood - 6);
    click(InventoryUILayout::ShopBuyLeft + 5, InventoryUILayout::ShopExpandTop + 5);
    assert(level.CurrentBaseCampHalfSize() == 16.f);
    click(InventoryUILayout::ShopBuyLeft + 5, InventoryUILayout::ShopItemTop + 5);
    assert(level.inventory.Count(ResourceItem::WoodTile) == 1 && level.stats.gold == 40);
    assert(level.itemMadeSoundPending);
    assert(level.inventory.Count(ResourceItem::Wood) == startingWood - 8);
    assert(level.inventory.Count(ResourceItem::Rope) == 1);

    click(InventoryUILayout::ShopTabLeft + InventoryUILayout::ShopTabWidth + 5,
          InventoryUILayout::ShopTabTop + 5);
    assert(level.baseShopCategory == 1);
    assert(level.inventory.Add(ResourceItem::Twig, 1));
    click(InventoryUILayout::ShopBuyLeft + 5, InventoryUILayout::ShopItemTop + 5);
    assert(level.inventory.Count(ResourceItem::WoodFence) == 1);

    click(InventoryUILayout::ShopTabLeft + 2 * InventoryUILayout::ShopTabWidth + 5,
          InventoryUILayout::ShopTabTop + 5);
    assert(level.baseShopCategory == 2);
    level.itemMadeSoundPending = false;
    click(InventoryUILayout::ShopBuyLeft + 5, InventoryUILayout::ShopItemTop + 5);
    assert(!level.itemMadeSoundPending);
    assert(level.inventory.Count(ResourceItem::Bed) == 0);
    assert(level.inventory.Count(ResourceItem::Rope) == 1);
    assert(level.inventory.Remove(ResourceItem::Rope, 1));
    assert(level.inventory.Add(ResourceItem::CoconutTreat, 1));
    assert(level.inventory.Add(ResourceItem::VenomSac, 2));
    assert(level.inventory.Add(ResourceItem::PillbugShell, 1));
    click(InventoryUILayout::ShopBuyLeft + 5, InventoryUILayout::ShopExpandTop + 5);
    assert(level.CurrentBaseCampHalfSize() == 20.f && level.stats.gold == 40);
    assert(level.inventory.Count(ResourceItem::CoconutTreat) == 0);
    assert(level.inventory.Count(ResourceItem::VenomSac) == 0);
    assert(level.inventory.Count(ResourceItem::PillbugShell) == 0);
    click(990, 500);
    assert(!level.baseShopOpen && !input.moveClicked);
    const Vec3 newGround = FirstLevel::BaseCampCenter() + Vec3{18, 0, 0};
    assert(world.CanWalk(newGround));
    world.player = newGround - Vec3{3, 0, 0};
    for (int slot = 0; slot < level.inventory.OrdinaryCapacity(); ++slot)
    {
        if (level.inventory.At(slot).item == ResourceItem::WoodTile)
        {
            assert(level.inventory.Select(0, slot));
            break;
        }
    }
    level.pendingPlacement = ResourceItem::WoodTile;
    input.cursorWorld = input.moveTarget = newGround;
    click(990, 500);
    assert(level.inventory.Count(ResourceItem::WoodTile) == 0);
    assert(level.home.facilities.back().decoration == ResourceItem::WoodTile);
    assert(world.CanWalk(newGround));
    world.player = newGround;
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double saved = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, saved, error);
    assert(loaded && loaded->firstLevel->CurrentBaseCampHalfSize() == 20.f);
    assert(loaded->firstLevel->inventory.Count(ResourceItem::WoodFence) == 1);
    assert(loaded->firstLevel->home.facilities.back().decoration == ResourceItem::WoodTile);
    assert(Distance(loaded->firstLevel->home.facilities.back().position, newGround) == 0.f);
    assert(loaded->CanWalk(newGround));
    game.Shutdown();
}

void TestPlanter()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    auto& inventory = level.inventory;
    assert(inventory.Add(ResourceItem::Stone, 3));
    assert(inventory.Add(ResourceItem::Clay, 3));
    assert(inventory.Add(ResourceItem::Snail, 1));
    assert(inventory.Add(ResourceItem::Wood, 4));
    assert(inventory.Add(ResourceItem::Twig, 2));
    const auto click = [&](int x, int y)
    {
        Input input{};
        input.moveClicked = input.pointerValid = true;
        input.clickUIX = x;
        input.clickUIY = y;
        game.Update(1.f / 60.f, input);
    };
    const int fourthProduct = InventoryUILayout::ShopItemTop + InventoryUILayout::ShopItemStep * 3 + 5;
    click(InventoryUILayout::ReturnLeft + 5, InventoryUILayout::ReturnTop + 5);
    click(InventoryUILayout::ShopBuyLeft + 5, fourthProduct);
    assert(inventory.Count(ResourceItem::MosaicTile) == 1);
    click(InventoryUILayout::ShopTabLeft + InventoryUILayout::ShopTabWidth * 2 + 5, InventoryUILayout::ShopTabTop + 5);
    click(InventoryUILayout::ShopBuyLeft + 5, fourthProduct);
    assert(inventory.Count(ResourceItem::FlowerPot) == 1);
    click(InventoryUILayout::ShopBuyLeft + 5, fourthProduct + InventoryUILayout::ShopItemStep);
    assert(inventory.Count(ResourceItem::WoodenShelf) == 1 && inventory.Count(ResourceItem::Twig) == 0);
    click(990, 500);

    const auto select = [&](ResourceItem item)
    {
        for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
        {
            if (inventory.At(slot).item == item)
            {
                assert(inventory.Select(slot / 8, slot % 8));
                return;
            }
        }
        assert(false);
    };
    const Vec3 shelfSite = FirstLevel::BaseCampCenter() + Vec3{-8, 0, -6};
    world.player = shelfSite + Vec3{0, 0, 2.5f};
    select(ResourceItem::WoodenShelf);
    level.pendingPlacement = ResourceItem::WoodenShelf;
    Input rotate{};
    rotate.pointerValid = true;
    rotate.cursorWorld = shelfSite;
    rotate.pressed['r'] = true;
    level.HandleInventoryInput(world, rotate);
    assert(level.placementQuarterTurns == 1);
    assert(level.PlaceFacility(world, shelfSite));
    assert(level.pendingHarvestSound == FirstLevel::HarvestSound::FurniturePlace);
    const auto shelfId = level.home.facilities.back().id;
    assert(level.home.Find(shelfId)->quarterTurns == 1);
    assert(!world.CanWalk(shelfSite + Vec3{0, 0, .70f}));
    assert(world.CanWalk(shelfSite + Vec3{.70f, 0, 0}));
    world.SynchronizeScene(false);
    assert(inventory.Add(ResourceItem::Banana, 2));
    select(ResourceItem::Banana);
    Input display{};
    display.pressed['r'] = true;
    game.Update(1.f / 60.f, display);
    assert(level.home.Find(shelfId)->storage.At(0).item == ResourceItem::Banana);
    assert(level.home.Find(shelfId)->storage.At(0).count == 1);
    assert(inventory.Count(ResourceItem::Banana) == 1);

    const Vec3 site = FirstLevel::BaseCampCenter() + Vec3{8, 0, -8};
    world.player = site + Vec3{0, 0, 2.5f};
    for (const auto item : {ResourceItem::MosaicTile, ResourceItem::FlowerPot})
    {
        select(item);
        level.pendingPlacement = item;
        assert(level.PlaceFacility(world, site));
        if (item == ResourceItem::MosaicTile)
        {
            assert(world.CanWalk(site));
        }
    }
    world.SynchronizeScene(false);
    assert(inventory.Add(ResourceItem::NightFlower, 1));
    select(ResourceItem::NightFlower);
    Input use{};
    use.pressed['r'] = true;
    game.Update(1.f / 60.f, use);
    const auto id = level.home.facilities.back().id;
    assert(level.home.Find(id)->flower == ResourceItem::NightFlower);
    assert(inventory.Count(ResourceItem::NightFlower) == 0);

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->home.Find(id)->flower == ResourceItem::NightFlower);
    const auto* shelf = restored->firstLevel->home.Find(shelfId);
    assert(shelf && shelf->decoration == ResourceItem::WoodenShelf && Distance(shelf->position, shelfSite) == 0);
    assert(shelf->quarterTurns == 1);
    assert(shelf->storage.At(0).item == ResourceItem::Banana && shelf->storage.At(0).count == 1);
    world.player = shelfSite + Vec3{0, 0, 2.5f};
    inventory.Deselect();
    display.pressed['r'] = true;
    game.Update(1.f / 60.f, display);
    assert(level.home.Find(shelfId)->storage.At(0).count == 0);
    assert(inventory.Count(ResourceItem::Banana) == 2);
    world.player = site + Vec3{0, 0, 2.5f};

    inventory.Deselect();
    use.pressed['r'] = true;
    game.Update(1.f / 60.f, use);
    assert(level.home.Find(id)->flower == ResourceItem::Count);
    assert(inventory.Count(ResourceItem::NightFlower) == 1);
    select(ResourceItem::NightFlower);
    use.pressed['r'] = true;
    game.Update(1.f / 60.f, use);
    assert(inventory.Add(ResourceItem::Axe, 1));
    select(ResourceItem::Axe);
    const std::string actorName = level.home.Find(id)->ActorName(level.seed);
    Input dismantle{};
    dismantle.moveClicked = dismantle.pointerValid = true;
    dismantle.clickUIX = 800;
    dismantle.clickUIY = 450;
    dismantle.moveTarget = dismantle.cursorWorld = site;
    game.Update(.25f, dismantle);
    assert(!level.home.Find(id) && !world.scene.Find(actorName));
    assert(world.CanWalk(site));
    assert(level.loot.back().contents.Count(ResourceItem::FlowerPot) == 1);
    assert(level.loot.back().contents.Count(ResourceItem::NightFlower) == 1);
    assert(inventory.At(Inventory::EquipmentIndex(0)).durability == Inventory::MaxDurability(ResourceItem::Axe) - 1);
    game.Shutdown();
}

void TestNewFloorTiles()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    auto& inventory = level.inventory;
    assert(inventory.Add(ResourceItem::Clay, 3));
    assert(inventory.Add(ResourceItem::Snail, 1));
    assert(inventory.Add(ResourceItem::Seaweed, 1));
    const auto click = [&](int x, int y)
    {
        Input input{};
        input.moveClicked = input.pointerValid = true;
        input.clickUIX = x;
        input.clickUIY = y;
        game.Update(1.f / 60.f, input);
    };
    click(InventoryUILayout::ReturnLeft + 5, InventoryUILayout::ReturnTop + 5);
    for (int row : {4, 5})
    {
        click(InventoryUILayout::ShopBuyLeft + 5,
              InventoryUILayout::ShopItemTop + InventoryUILayout::ShopItemStep * row + 5);
    }
    assert(inventory.Count(ResourceItem::Clay) == 0);
    assert(inventory.Count(ResourceItem::Snail) == 0 && inventory.Count(ResourceItem::Seaweed) == 0);
    click(990, 500);

    const Vec3 center = FirstLevel::BaseCampCenter();
    const Vec3 positions[] = {center + Vec3{6, 0, -8}, center + Vec3{8, 0, -8}};
    world.player = center + Vec3{7, 0, -10};
    const ResourceItem tiles[] = {ResourceItem::ShellInlayTile, ResourceItem::TealGlazedTile};
    for (int index = 0; index < 2; ++index)
    {
        const auto item = tiles[index];
        assert(inventory.Count(item) == 1);
        for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
        {
            if (inventory.At(slot).item == item)
            {
                assert(inventory.Select(slot / 8, slot % 8));
                break;
            }
        }
        level.pendingPlacement = item;
        assert(level.PlaceFacility(world, positions[index]) && world.CanWalk(positions[index]));
        assert(level.pendingHarvestSound == FirstLevel::HarvestSound::TilePlace);
    }

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored);
    const auto& facilities = restored->firstLevel->home.facilities;
    assert(facilities.size() >= 2);
    for (int index = 0; index < 2; ++index)
    {
        const auto& tile = facilities[facilities.size() - 2 + index];
        assert(tile.decoration == tiles[index] && Distance(tile.position, positions[index]) == 0.f);
        assert(restored->CanWalk(positions[index]));
    }
    world.SynchronizeScene(false);
    assert(inventory.Add(ResourceItem::Pickaxe, 1));
    for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
    {
        if (inventory.At(slot).item == ResourceItem::Pickaxe)
        {
            assert(inventory.Select(slot / 8, slot % 8));
            break;
        }
    }
    const auto id = level.home.facilities.back().id;
    assert(!level.CanDismantleFacility(*level.home.Find(id), center));
    Input dismantle{};
    dismantle.moveClicked = dismantle.pointerValid = true;
    dismantle.clickUIX = 800;
    dismantle.clickUIY = 450;
    dismantle.moveTarget = dismantle.cursorWorld = positions[1];
    game.Update(.25f, dismantle);
    assert(!level.home.Find(id) && world.CanWalk(positions[1]));
    assert(level.loot.back().contents.Count(ResourceItem::TealGlazedTile) == 1);
    assert(SaveSystem::Encode(world, bytes, error));
    restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && !restored->firstLevel->home.Find(id));
    assert(restored->firstLevel->loot.back().contents.Count(ResourceItem::TealGlazedTile) == 1);

    assert(inventory.Add(ResourceItem::WoodTile, 2));
    for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
    {
        if (inventory.At(slot).item == ResourceItem::WoodTile)
        {
            assert(inventory.Select(slot / 8, slot % 8));
            break;
        }
    }
    level.pendingPlacement = ResourceItem::WoodTile;
    Input place{};
    place.moveClicked = place.pointerValid = true;
    place.clickUIX = 800;
    place.clickUIY = 450;
    place.cursorWorld = positions[0];
    place.moveTarget = positions[1];
    level.HandleInventoryInput(world, place);
    assert(level.home.facilities.back().decoration == ResourceItem::WoodTile);
    assert(Distance(level.home.facilities.back().position, positions[1]) == 0.f);
    assert(level.pendingPlacement == ResourceItem::WoodTile && inventory.Count(ResourceItem::WoodTile) == 1);

    place.moveClicked = true;
    level.HandleInventoryInput(world, place);
    assert(!level.placementValid && inventory.Count(ResourceItem::WoodTile) == 1);

    Input cancel{};
    cancel.pressed[27] = true;
    level.HandleInventoryInput(world, cancel);
    assert(level.pendingPlacement == ResourceItem::Count && !level.placementPreviewVisible);
    game.Shutdown();
}

void TestWoodenGate()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    assert(level.inventory.Add(ResourceItem::Wood, 3));
    assert(level.inventory.Add(ResourceItem::Twig, 1));
    assert(level.inventory.Add(ResourceItem::Rope, 1));
    const auto click = [&](int x, int y)
    {
        Input input{};
        input.moveClicked = input.pointerValid = true;
        input.clickUIX = x;
        input.clickUIY = y;
        game.Update(1.f / 60.f, input);
    };
    click(InventoryUILayout::ReturnLeft + 5, InventoryUILayout::ReturnTop + 5);
    click(InventoryUILayout::ShopTabLeft + InventoryUILayout::ShopTabWidth + 5, InventoryUILayout::ShopTabTop + 5);
    click(InventoryUILayout::ShopBuyLeft + 5, InventoryUILayout::ShopItemTop + 3 * InventoryUILayout::ShopItemStep + 5);
    assert(level.inventory.Count(ResourceItem::WoodenGate) == 1);
    click(990, 500);

    for (int slot = 0; slot < level.inventory.OrdinaryCapacity(); ++slot)
    {
        if (level.inventory.At(slot).item == ResourceItem::WoodenGate)
        {
            assert(level.inventory.Select(slot / 8, slot % 8));
            break;
        }
    }
    const Vec3 site = FirstLevel::BaseCampCenter() + Vec3{-8, 0, -6};
    world.player = site + Vec3{0, 0, -2};
    level.pendingPlacement = ResourceItem::WoodenGate;
    assert(level.PlaceFacility(world, site));
    const auto id = level.home.facilities.back().id;
    assert(!world.CanWalk(site));
    world.SynchronizeScene(false);
    Input use{};
    use.pressed['r'] = true;
    game.Update(1.f / 60.f, use);
    assert(level.home.Find(id)->gateOpen && world.CanWalk(site));
    assert(!world.CanWalk(site + Vec3{-.76f, 0, .9f}));

    world.player = site;
    use.pressed['r'] = true;
    game.Update(1.f / 60.f, use);
    assert(level.home.Find(id)->gateOpen);
    world.player = site + Vec3{0, 0, 2.f};
    use.pressed['r'] = true;
    game.Update(1.f / 60.f, use);
    assert(!level.home.Find(id)->gateOpen && !world.CanWalk(site));
    use.pressed['r'] = true;
    game.Update(1.f / 60.f, use);
    assert(level.home.Find(id)->gateOpen);

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->home.Find(id)->gateOpen && restored->CanWalk(site));
    game.Shutdown();
}

void TestCarrotPull()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    const auto carrot = std::find_if(level.resources.begin(), level.resources.end(), [](const HarvestableObject& item)
    {
        return item.Item() == ResourceItem::Carrot;
    });
    assert(carrot != level.resources.end());
    assert(level.groundBiomes[level.CellIndex(carrot->position)] == Biome::Grassland);
    world.player = carrot->position + Vec3{0, 0, 1.4f};
    world.SynchronizeScene(false);
    Input click{};
    click.moveClicked = click.pointerValid = true;
    click.clickUIX = 800;
    click.clickUIY = 500;
    click.moveTarget = click.cursorWorld = carrot->position;
    game.Update(.25f, click);
    assert(carrot->Depleted());
    assert(level.inventory.Count(ResourceItem::Carrot) == 1);
    assert(level.pendingHarvestSound == FirstLevel::HarvestSound::CarrotPull);
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double saved = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, saved, error);
    assert(loaded && loaded->firstLevel->inventory.Count(ResourceItem::Carrot) == 1);
    game.Shutdown();
}

void TestWaterBucket()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    assert(level.inventory.Add(ResourceItem::Bucket, 1));
    for (int slot = 0; slot < level.inventory.OrdinaryCapacity(); ++slot)
    {
        if (level.inventory.At(slot).item == ResourceItem::Bucket)
        {
            assert(level.inventory.Select(0, slot));
            break;
        }
    }
    assert(level.inventory.Tool() == ResourceItem::Bucket);
    assert(!level.CanFillBucket(FirstLevel::BaseCampCenter()));

    bool found = false;
    for (int cell = 0; cell < FirstLevel::CellCount && !found; ++cell)
    {
        if (level.cells[cell] != 2)
        {
            continue;
        }
        const Vec3 center = level.CellCenter(cell);
        for (const Vec3 direction : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}})
        {
            const Vec3 bank = center + direction * (FirstLevel::CellSize * .5f + 1.f);
            if (world.CanWalk(bank) && level.CanFillBucket(bank))
            {
                world.player = bank;
                found = true;
                break;
            }
        }
    }
    assert(found);
    Input input{};
    input.pressed['r'] = true;
    game.Update(1.f / 60.f, input);
    assert(level.inventory.Tool() == ResourceItem::WaterBucket);
    assert(level.pendingHarvestSound == FirstLevel::HarvestSound::BucketFill);
    assert(!level.inventory.FillBucket());

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double saved = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, saved, error);
    assert(loaded && loaded->firstLevel->inventory.Tool() == ResourceItem::WaterBucket);
    game.Shutdown();
}

void TestLowCabinet()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    auto& inventory = level.inventory;
    assert(inventory.Add(ResourceItem::Wood, 6));
    assert(inventory.Add(ResourceItem::Twig, 2));

    const auto click = [&](int x, int y)
    {
        Input input{};
        input.moveClicked = input.pointerValid = true;
        input.clickUIX = x;
        input.clickUIY = y;
        game.Update(1.f / 60.f, input);
    };
    click(InventoryUILayout::ReturnLeft + 5, InventoryUILayout::ReturnTop + 5);
    click(InventoryUILayout::ShopTabLeft + InventoryUILayout::ShopTabWidth * 2 + 5,
          InventoryUILayout::ShopTabTop + 5);
    click(InventoryUILayout::ShopBuyLeft + 5,
          InventoryUILayout::ShopItemTop + InventoryUILayout::ShopItemStep * 5 + 5);
    assert(inventory.Count(ResourceItem::LowCabinet) == 1);
    click(990, 500);

    const Vec3 site = FirstLevel::BaseCampCenter() + Vec3{6, 0, -8};
    world.player = site + Vec3{0, 0, 2.5f};
    for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
    {
        if (inventory.At(slot).item == ResourceItem::LowCabinet)
        {
            assert(inventory.Select(slot / 8, slot % 8));
            break;
        }
    }
    level.pendingPlacement = ResourceItem::LowCabinet;
    level.placementQuarterTurns = 1;
    assert(level.PlaceFacility(world, site));
    const auto id = level.home.facilities.back().id;
    assert(level.home.Find(id)->HasStorage());
    assert(!world.CanWalk(site));
    world.SynchronizeScene(false);

    Input use{};
    use.pressed['r'] = true;
    game.Update(1.f / 60.f, use);
    assert(level.openStorage == id);

    assert(inventory.Add(ResourceItem::Banana, 2));
    for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
    {
        if (inventory.At(slot).item == ResourceItem::Banana)
        {
            click(StorageUILayout::BagLeft + slot % 6 * StorageUILayout::Cell + 4,
                  StorageUILayout::GridTop + slot / 6 * StorageUILayout::Cell + 4);
            break;
        }
    }
    assert(inventory.Count(ResourceItem::Banana) == 0);
    assert(level.home.Find(id)->storage.Count(ResourceItem::Banana) == 2);

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->home.Find(id));
    const auto* cabinet = restored->firstLevel->home.Find(id);
    assert(cabinet->decoration == ResourceItem::LowCabinet && cabinet->quarterTurns == 1);
    assert(cabinet->storage.Count(ResourceItem::Banana) == 2);
    click(StorageUILayout::ChestLeft + 4, StorageUILayout::GridTop + 4);
    assert(inventory.Count(ResourceItem::Banana) == 2);
    game.Shutdown();
}

void TestDiningTables()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    auto& inventory = level.inventory;
    assert(inventory.Add(ResourceItem::Wood, 16));
    assert(inventory.Add(ResourceItem::Twig, 3));
    assert(inventory.Add(ResourceItem::MarbleTile, 2));
    assert(inventory.Add(ResourceItem::ShellInlayTile, 2));
    const auto click = [&](int x, int y)
    {
        Input input{};
        input.moveClicked = input.pointerValid = true;
        input.clickUIX = x;
        input.clickUIY = y;
        game.Update(1.f / 60.f, input);
    };
    click(InventoryUILayout::ReturnLeft + 5, InventoryUILayout::ReturnTop + 5);
    click(InventoryUILayout::ShopTabLeft + InventoryUILayout::ShopTabWidth * 3 + 5,
          InventoryUILayout::ShopTabTop + 5);
    for (int row = 0; row < 4; ++row)
    {
        click(InventoryUILayout::ShopBuyLeft + 5,
              InventoryUILayout::ShopItemTop + InventoryUILayout::ShopItemStep * row + 5);
    }
    assert(inventory.Count(ResourceItem::MarbleTile) == 0 && inventory.Count(ResourceItem::ShellInlayTile) == 0);
    click(990, 500);

    const ResourceItem models[] = {ResourceItem::WoodDiningTable, ResourceItem::MarbleDiningTable,
                                   ResourceItem::PearlDiningTable};
    const Vec3 center = FirstLevel::BaseCampCenter();
    std::uint64_t ids[3]{};
    for (int i = 0; i < 3; ++i)
    {
        const auto item = models[i];
        assert(inventory.Count(item) == 1);
        for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
        {
            if (inventory.At(slot).item == item)
            {
                assert(inventory.Select(slot / 8, slot % 8));
                break;
            }
        }
        Vec3 site;
        bool found = false;
        for (int z = -8; z <= 8 && !found; z += 2)
        {
            for (int x = -8; x <= 8; x += 2)
            {
                site = center + Vec3{float(x), 0, float(z)};
                const Vec3 approach = site + Vec3{0, 0, 2.5f};
                if (world.CanWalk(approach) && level.CanPlaceFacility(site, approach, false, item))
                {
                    world.player = approach;
                    found = true;
                    break;
                }
            }
        }
        assert(found);
        level.pendingPlacement = item;
        level.placementQuarterTurns = i;
        assert(level.PlaceFacility(world, site));
        assert(!world.CanWalk(site));
        ids[i] = level.home.facilities.back().id;
    }

    assert(inventory.Count(ResourceItem::WoodenChair) == 1);
    for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
    {
        if (inventory.At(slot).item == ResourceItem::WoodenChair)
        {
            assert(inventory.Select(slot / 8, slot % 8));
            break;
        }
    }
    Vec3 chairSite;
    bool adjacent = false;
    for (const auto id : ids)
    {
        const Vec3 tableSite = level.home.Find(id)->position;
        for (const Vec3 offset : {Vec3{1.52f, 0, 0}, Vec3{-1.52f, 0, 0}, Vec3{0, 0, 1.52f}, Vec3{0, 0, -1.52f}})
        {
            const Vec3 approach = tableSite + offset * 2.2f;
            assert(!level.CanPlaceFacility(tableSite, approach, false, ResourceItem::WoodenChair));
            if (world.CanWalk(approach) &&
                level.CanPlaceFacility(tableSite + offset, approach, false, ResourceItem::WoodenChair))
            {
                chairSite = tableSite + offset;
                world.player = approach;
                adjacent = true;
                break;
            }
        }
        if (adjacent)
        {
            break;
        }
    }
    assert(adjacent);
    level.pendingPlacement = ResourceItem::WoodenChair;
    level.placementQuarterTurns = 2;
    assert(level.PlaceFacility(world, chairSite) && !world.CanWalk(chairSite));
    const auto chairId = level.home.facilities.back().id;

    std::string bytes, error;
    TimeWeatherSettings settings;
    double seconds = 0;
    assert(SaveSystem::Encode(world, bytes, error));
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored);
    const auto* chair = restored->firstLevel->home.Find(chairId);
    assert(chair && chair->decoration == ResourceItem::WoodenChair && chair->quarterTurns == 2);
    for (int i = 0; i < 3; ++i)
    {
        const auto* table = restored->firstLevel->home.Find(ids[i]);
        assert(table && table->decoration == models[i] && table->quarterTurns == i);
    }
    game.Shutdown();
}

void TestSofas()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    auto& inventory = level.inventory;
    assert(inventory.Add(ResourceItem::Wood, 19));
    assert(inventory.Add(ResourceItem::PlantFiber, 14));
    assert(inventory.Add(ResourceItem::Twig, 4));
    const auto click = [&](int x, int y)
    {
        Input input{};
        input.moveClicked = input.pointerValid = true;
        input.clickUIX = x;
        input.clickUIY = y;
        game.Update(1.f / 60.f, input);
    };
    click(InventoryUILayout::ReturnLeft + 5, InventoryUILayout::ReturnTop + 5);
    click(InventoryUILayout::ShopTabLeft + InventoryUILayout::ShopTabWidth * 4 + 5,
          InventoryUILayout::ShopTabTop + 5);
    for (int row = 0; row < 4; ++row)
    {
        click(InventoryUILayout::ShopBuyLeft + 5,
              InventoryUILayout::ShopItemTop + InventoryUILayout::ShopItemStep * row + 5);
    }
    assert(inventory.Count(ResourceItem::PlantFiber) == 0);
    click(990, 500);

    const ResourceItem lounge[] = {ResourceItem::SingleSofa, ResourceItem::DoubleSofa,
                                   ResourceItem::RockingChair, ResourceItem::TeaTable};
    const Vec3 center = FirstLevel::BaseCampCenter();
    std::uint64_t ids[4]{};
    for (int i = 0; i < 4; ++i)
    {
        const auto item = lounge[i];
        assert(inventory.Count(item) == 1);
        for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
        {
            if (inventory.At(slot).item == item)
            {
                assert(inventory.Select(slot / 8, slot % 8));
                break;
            }
        }
        Vec3 site;
        bool found = false;
        for (int z = -8; z <= 8 && !found; z += 2)
        {
            for (int x = -8; x <= 8; x += 2)
            {
                site = center + Vec3{float(x), 0, float(z)};
                const Vec3 approach = site + Vec3{0, 0, 2.5f};
                if (world.CanWalk(approach) && level.CanPlaceFacility(site, approach, false, item))
                {
                    world.player = approach;
                    found = true;
                    break;
                }
            }
        }
        assert(found);
        level.pendingPlacement = item;
        level.placementQuarterTurns = (i + 1) % 4;
        assert(level.PlaceFacility(world, site) && !world.CanWalk(site));
        ids[i] = level.home.facilities.back().id;
    }

    std::string bytes, error;
    TimeWeatherSettings settings;
    double seconds = 0;
    assert(SaveSystem::Encode(world, bytes, error));
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored);
    for (int i = 0; i < 4; ++i)
    {
        const auto* furniture = restored->firstLevel->home.Find(ids[i]);
        assert(furniture && furniture->decoration == lounge[i] && furniture->quarterTurns == (i + 1) % 4);
    }
    auto* teaTable = level.home.Find(ids[3]);
    assert(teaTable && teaTable->DisplayCapacity() == 1);
    assert(inventory.Add(ResourceItem::NightFlowerTea, 2));
    for (int slot = 0; slot < inventory.OrdinaryCapacity(); ++slot)
    {
        if (inventory.At(slot).item == ResourceItem::NightFlowerTea)
        {
            assert(inventory.Select(slot / 8, slot % 8));
            break;
        }
    }
    world.SynchronizeScene(false);
    assert(level.InteractFacility(world, true));
    assert(teaTable->storage.Count(ResourceItem::NightFlowerTea) == 1);
    assert(level.InteractFacility(world, true));
    assert(inventory.Count(ResourceItem::NightFlowerTea) == 1);
    assert(SaveSystem::Encode(world, bytes, error));
    auto withDisplay = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(withDisplay && withDisplay->firstLevel->home.Find(ids[3])->storage.Count(ResourceItem::NightFlowerTea) == 1);
    inventory.Deselect();
    assert(level.InteractFacility(world, true));
    assert(teaTable->storage.Count(ResourceItem::NightFlowerTea) == 0);
    assert(inventory.Count(ResourceItem::NightFlowerTea) == 2);
    const auto* rocker = level.home.Find(ids[2]);
    Transform front;
    front.yaw = DecorYaw(rocker->quarterTurns);
    world.player = rocker->position + SceneMatrix::FromTransform(front).Normal({0, 0, 1.12f});
    world.SynchronizeScene(false);
    Input useSeat{};
    useSeat.Key('r', true);
    game.Update(1.f / 60.f, useSeat);
    assert(level.seat.facility == rocker->id);
    useSeat.Key('r', false);
    for (int frame = 0; frame < 72; ++frame)
    {
        game.Update(1.f / 60.f, useSeat);
    }
    assert(level.seat.Weight() == 1.f && std::abs(level.seat.Pitch()) > .001f);
    useSeat.Key('r', true);
    game.Update(1.f / 60.f, useSeat);
    assert(level.seat.rising);
    useSeat.Key('r', false);
    for (int frame = 0; frame < 30; ++frame)
    {
        game.Update(1.f / 60.f, useSeat);
    }
    assert(!level.seat.facility);
    game.Shutdown();
}

int main(int argc, char** argv)
{
    if (argc > 1 && std::string(argv[1]) == "--sofas-only")
    {
        TestSofas();
        std::puts("PASS: lounge furniture exchanges, placement, rotations, tea table display and save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--dining-tables-only")
    {
        TestDiningTables();
        std::puts("PASS: three dining tables and wooden chair exchange, adjacent placement, rotation and save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--low-cabinet-only")
    {
        TestLowCabinet();
        std::puts("PASS: low cabinet shop, rotation, storage transfers and save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--new-tiles-only")
    {
        TestNewFloorTiles();
        std::puts("PASS: shell inlay and glazed tile shop, adjacent placement and save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--wooden-gate-only")
    {
        TestWoodenGate();
        std::puts("PASS: wooden gate shop, opening, closing, doorway collision and save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--planter-only")
    {
        TestPlanter();
        std::puts("PASS: mosaic, planter and shelf purchases, placement, flower interaction and save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--water-bucket-only")
    {
        TestWaterBucket();
        std::puts("PASS: shore interaction and water bucket save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--carrot-only")
    {
        TestCarrotPull();
        std::puts("PASS: carrot spawn, harvest, sound event and save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--base-camp-only")
    {
        TestBaseCampTravel();
#ifndef NDEBUG
        TestTutorialSkip();
#endif
        TestBaseTutorial();
        TestResidentInvitation();
        TestBaseShop();
        std::puts("PASS: base camp travel, tutorial, resident invitations and save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--survival-tick-only")
    {
        TestFractionalSurvivalDamage();
        std::puts("PASS: survival damage tick progress survives saving and loading.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--furniture-move-only")
    {
        TestMovingDisplayedFurniture();
        std::puts("PASS: furniture movement, cancellation, collision and display save round trip.");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--resident-appearance-only")
    {
        TestResidentAppearanceRoundTrip();
        std::puts("PASS: resident appearance variation and save round trip.");
        return 0;
    }
    TestResidentAppearanceRoundTrip();
    TestMovingDisplayedFurniture();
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
    TestBaseCampTravel();
    TestBaseTutorial();
    TestResidentInvitation();
    TestBaseShop();
    TestPlanter();
    TestNewFloorTiles();
    TestWoodenGate();
    TestWaterBucket();
    if (argc > 1 && std::string(argv[1]) == "--memory-only")
    {
        std::puts("PASS: in-memory save/restore/migration cases; disk transaction test not run.");
        return 0;
    }
    TestFileTransactions();
}
