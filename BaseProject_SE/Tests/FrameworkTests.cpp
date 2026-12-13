#include "../SimpleGame/GameManager.h"
#include "../SimpleGame/TimeWeatherManager.h"
#include "../SimpleGame/WorldManager.h"
#include "../SimpleGame/TutorialWorld.h"
#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include <cassert>
#include <cmath>
#include <limits>

using namespace tutorial;

void TestWeather()
{
    auto& clock = TimeWeatherManager::Instance();
    assert(&clock == &TimeWeatherManager::Instance());
    assert(clock.Configure({24, 1}));
    assert(clock.State().hour == 8 && clock.State().season == Season::Spring);
    assert(clock.State().weather == SeasonalWeather::Clear && !clock.State().raining);
    clock.Update(10);
    assert(!clock.State().isNight && clock.State().hour == 18 && clock.State().sunset == 19.5);
    clock.Update(6);
    assert(clock.State().season == Season::Summer);
    assert(clock.State().dayOfYear == 1);
    clock.Update(24);
    assert(clock.State().season == Season::Autumn);
    clock.Update(24);
    assert(clock.State().season == Season::Winter && clock.State().temperatureCelsius < 0);
    clock.Update(24);
    assert(clock.State().season == Season::Spring && clock.State().dayOfYear == 0);
    auto before = clock.State();
    clock.Update(-1);
    clock.Update(std::numeric_limits<double>::infinity());
    assert(clock.State().revision == before.revision);
    assert(!clock.Configure({0, 0}));
    clock.Update(96 * 1000);
    assert(std::abs(clock.State().hour - before.hour) < .0001);
    assert(clock.Configure(TimeWeatherSettings{}));
}

#ifndef NDEBUG
void TestDebugWeather()
{
    auto& clock = TimeWeatherManager::Instance();
    constexpr TimeWeatherSettings settings{24, 1};
    assert(clock.Configure(settings, 42));
    const double springMorning = clock.CalendarSeconds();
    assert(clock.CycleDebugWeather() && clock.State().weather == SeasonalWeather::YellowDust);
    assert(clock.CycleDebugWeather() && clock.State().raining && clock.State().HasPrecipitation());
    assert(clock.State().groundWetness > 0.f && clock.CalendarSeconds() == springMorning);
    clock.Update(1);
    assert(clock.State().raining);
    assert(!clock.CycleDebugWeather() && clock.State().weather == SeasonalWeather::Clear);
    clock.AdvanceDebugSeason();
    assert(clock.CycleDebugWeather() && clock.State().raining);
    assert(clock.CycleDebugWeather() && clock.State().weather == SeasonalWeather::HeatWave);
    clock.AdvanceDebugSeason();
    assert(clock.CycleDebugWeather() && clock.State().raining);
    clock.AdvanceDebugSeason();
    assert(clock.CycleDebugWeather() && clock.State().weather == SeasonalWeather::Snow);
    assert(clock.State().HasPrecipitation() && clock.State().snowCover > 0.f);
    const auto winterSeconds = clock.CalendarSeconds();
    clock.Update(24);
    assert(clock.State().season == Season::Spring && !clock.State().HasPrecipitation());
    assert(clock.Restore(settings, winterSeconds, 42));
    assert(clock.State().weather == SeasonalWeather::Clear);
}
#endif

void TestForecast()
{
    auto& clock = TimeWeatherManager::Instance();
    const TimeWeatherSettings settings{120, 3};
    const float minimum[] = {8, 26, 4, -26};
    const float maximum[] = {22, 40, 18, -12};
    for (int current = 0; current < 4; ++current)
    {
        assert(clock.Restore(settings, current * 360.0 + 40));
        const auto revision = clock.State().revision;
        const auto seconds = clock.CalendarSeconds();
        const auto forecast = clock.Forecast();
        const int next = (current + 1) % 4;
        assert(forecast.season == static_cast<Season>(next));
        assert(forecast.weather == static_cast<SeasonalWeather>(next));
        assert(std::abs(forecast.daysRemaining - 8.0 / 3) < 1e-9);
        assert(!forecast.imminent);
        assert(forecast.minimumTemperature == minimum[next] && forecast.maximumTemperature == maximum[next]);
        assert(TimeWeatherManager::PreparationAdvice(forecast.season)[0] != '\0');
        assert(clock.State().revision == revision && clock.CalendarSeconds() == seconds);
    }
    assert(clock.Restore(settings, 239.999));
    assert(!clock.Forecast().imminent);
    assert(clock.Restore(settings, 240));
    assert(clock.Forecast().imminent && clock.Forecast().daysRemaining == 1);
    assert(clock.Restore(settings, 359.999));
    assert(clock.Forecast().imminent && clock.Forecast().daysRemaining > 0);
    assert(clock.Restore(settings, 360));
    assert(clock.Forecast().season == Season::Autumn && clock.Forecast().daysRemaining == 3);
    assert(clock.Restore(settings, 1439.5));
    assert(clock.Forecast().season == Season::Spring && clock.Forecast().imminent);
    clock.Update(.5);
    assert(clock.Forecast().season == Season::Summer && clock.Forecast().daysRemaining == 3);
    assert(clock.Restore({60, 5}, 900));
    assert(clock.Forecast().season == Season::Spring && clock.Forecast().daysRemaining == 5);
    assert(clock.Configure(TimeWeatherSettings{}));
}

void TestSeasonalWeatherBoundaries()
{
    auto& clock = TimeWeatherManager::Instance();
    constexpr TimeWeatherSettings settings{24, 3};
    bool rainInSeason[4]{};
    for (std::uint32_t seed = 0; seed < 128; ++seed)
    {
        assert(clock.Configure(settings, seed));
        assert(clock.State().weather == SeasonalWeather::Clear);
        for (unsigned day = 0; day < 4 * settings.daysPerSeason; ++day)
        {
            assert(clock.Restore(settings, day * settings.secondsPerDay + 12, seed));
            const auto& state = clock.State();
            const auto weather = state.weather;
            if (weather == SeasonalWeather::Rain)
            {
                rainInSeason[static_cast<unsigned>(state.season)] = true;
            }
            if (state.season == Season::Spring)
            {
                assert(weather == SeasonalWeather::Clear || weather == SeasonalWeather::YellowDust ||
                       weather == SeasonalWeather::Rain);
            }
            else if (state.season == Season::Summer)
            {
                assert(weather == SeasonalWeather::Clear || weather == SeasonalWeather::Rain ||
                       weather == SeasonalWeather::HeatWave);
            }
            else if (state.season == Season::Autumn)
            {
                assert(weather == SeasonalWeather::Clear || weather == SeasonalWeather::AutumnLeaves ||
                       weather == SeasonalWeather::Rain);
            }
            else
            {
                assert(weather == SeasonalWeather::Clear || weather == SeasonalWeather::Snow ||
                       weather == SeasonalWeather::SevereCold);
            }
            assert(state.HasPrecipitation() == (weather == SeasonalWeather::Rain || weather == SeasonalWeather::Snow));
        }
    }
    assert(rainInSeason[0] && rainInSeason[1] && rainInSeason[2] && !rainInSeason[3]);
    assert(clock.Configure(TimeWeatherSettings{}));
}

void TestGeneration()
{
    WorldManager manager;
    int mapsWithLake = 0;
    int smallestLake = 9;
    int largestLake = 0;
    bool hasNearStartObstacle = false;
    for (std::uint32_t seed = 0; seed < 128; ++seed)
    {
        const auto campsite = manager.Generate(seed);
        const auto sameCampsite = manager.Generate(seed);
        assert(campsite.cells == sameCampsite.cells && campsite.houseCells == sameCampsite.houseCells);
        auto campsiteWithFire = campsite.cells;
        const int starterFire = WorldManager::CellIndex(WorldManager::StarterFirePosition());
        assert(campsiteWithFire[starterFire] == 0);
        campsiteWithFire[starterFire] = 1;
        assert(WorldManager::Connected(campsiteWithFire));
        for (int i = 0; i < GeneratedWorld::CellCount; ++i)
        {
            if (campsite.cells[i] == 2 || campsite.cells[i] == 3)
            {
                assert(Distance(WorldManager::CellCenter(i), {}) >= 28.f);
            }
        }
        auto map = manager.Generate(seed, false, WorldTerrain::LakeSnails);
        auto duplicate = manager.Generate(seed, false, WorldTerrain::LakeSnails);
        assert(map.cells == duplicate.cells && map.layers == duplicate.layers);
        assert(WorldManager::Connected(map.cells));
        bool layers[3]{};
        for (int i = 0; i < GeneratedWorld::CellCount; ++i)
        {
            if (map.cells[i] == 0)
                layers[static_cast<int>(map.layers[i])] = true;
            int x = i % GeneratedWorld::Side, z = i / GeneratedWorld::Side;
            if (x == 0 || z == 0 || x == 24 || z == 24)
                assert(map.cells[i] == 0);
            if (map.cells[i] == 1)
                assert(InfiniteWorldManager::IsResourceTile(seed, x, z));
        }
        assert(layers[0] && layers[1] && layers[2]);
        assert(map.houseCells.size() == 6);
        for (int house : map.houseCells)
        {
            assert(map.cells[house] == 3 && map.layers[house] == WorldLayer::Village);
            const Vec3 position = WorldManager::CellCenter(house);
            assert(Distance(position, {}) >= 12.f && Distance(position, {}) <= 26.f);
            for (int other : map.houseCells)
                assert(other == house || Distance(position, WorldManager::CellCenter(other)) >= 8.f);
        }
        auto withFire = map.cells;
        const int fire = WorldManager::CellIndex(WorldManager::StarterFirePosition());
        assert(withFire[fire] == 0);
        withFire[fire] = 1;
        assert(WorldManager::Connected(withFire));

        int nearbyWater = 0;
        for (int i = 0; i < GeneratedWorld::CellCount; ++i)
        {
            const Vec3 position = WorldManager::CellCenter(i);
            if (map.cells[i] == 2)
            {
                assert(Distance(position, {}) >= 14.f && Distance(position, {}) <= 34.f);
                ++nearbyWater;
            }
            if (map.cells[i] == 1 && Distance(position, {}) <= 8.f)
            {
                hasNearStartObstacle = true;
            }
        }
        assert(nearbyWater >= 5 && nearbyWater <= 9);

        const auto oldMap = manager.Generate(seed, false, WorldTerrain::Ring);
        const auto optionalLakeMap = manager.Generate(seed, false, WorldTerrain::RingWithLakes);
        assert(oldMap.layers == optionalLakeMap.layers && oldMap.houseCells == optionalLakeMap.houseCells);
        int addedWater = 0;
        for (int i = 0; i < GeneratedWorld::CellCount; ++i)
        {
            if (optionalLakeMap.cells[i] != oldMap.cells[i])
            {
                assert(optionalLakeMap.cells[i] == 2 && oldMap.cells[i] <= 1);
                ++addedWater;
            }
        }
        if (addedWater > 0)
        {
            assert(addedWater >= 5 && addedWater <= 9);
            ++mapsWithLake;
            smallestLake = std::min(smallestLake, addedWater);
            largestLake = std::max(largestLake, addedWater);
        }
    }
    assert(mapsWithLake > 0 && mapsWithLake < 128 && smallestLake < largestLake);
    assert(hasNearStartObstacle);
    assert(manager.Generate(1).cells != manager.Generate(2).cells);
}

void TestRepair()
{
    GeneratedWorld map;
    map.cells.fill(1);
    map.cells[GeneratedWorld::CellCount / 2] = 0;
    map.cells[26] = 0;
    map.cells[27] = 3;
    assert(!WorldManager::Connected(map.cells));
    assert(WorldManager::RepairConnectivity(map));
    assert(WorldManager::Connected(map.cells) && map.carvedCells > 0);
    assert(map.cells[27] == 3);
    map.cells[GeneratedWorld::CellCount / 2] = 3;
    assert(!WorldManager::RepairConnectivity(map));
}

void TestGameLifecycle()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    assert(&game == &GameManager::Instance());
    auto& clock = TimeWeatherManager::Instance();
    Input input;
    game.GetWorld().paused = true;
    auto revision = clock.State().revision;
    game.Update(1.f / 60, input);
    assert(clock.State().revision == revision);
    game.GetWorld().paused = false;
    game.GetWorld().firstLevel->baseTutorial = {};
    game.GetWorld().firstLevel->intro.stage = 8;
    game.GetWorld().firstLevel->intro.speaking = false;
    game.Update(1.f / 60, input);
    assert(clock.State().revision > revision);
    game.Shutdown();
    game.Initialize(43);
    assert(clock.State().hour == 8);
    game.Shutdown();
}

void TestCampsiteSave()
{
    World world;
    world.StartFirstLevel(42);
    world.SynchronizeScene(false);
    const auto& level = *world.firstLevel;
    assert(level.home.facilities.empty());
    assert(!world.ActorActive("lantern"));
    for (const auto& resident : level.residents)
        assert(Distance(resident.home, world.player) >= 8);

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && !restored->firstLevel->UsesLegacyStart());
    assert(restored->firstLevel->cells == level.cells);
    assert(restored->firstLevel->home.facilities.empty());
}

void TestStreamLakes()
{
    InfiniteWorldManager manager;
    SceneGraph graph;
    const ActorId root = graph.Create("stream-test").Id();
    manager.Reset(42, true);
    const Vec3 start{-160, 0, -160};
    for (int i = 0; i < 32; ++i)
    {
        manager.Update(start, graph, root);
    }
    std::string lakeId;
    Vec3 center;
    for (const auto& entry : manager.Chunks())
    {
        const auto& chunk = entry.second;
        if (chunk.lakeShape >= 0)
        {
            lakeId = chunk.id + "/lake";
            center = chunk.lakeCenter;
            assert(graph.Find(lakeId) && graph.Blocks(center) && !manager.CanWalk(center));
            const auto& offsets = InfiniteWorldManager::LakeOffsets(chunk.lakeShape);
            assert(offsets.size() >= 2 && offsets.size() <= 5);
            for (Vec3 offset : offsets)
            {
                assert(graph.Blocks(center + offset) && !manager.CanWalk(center + offset));
            }
            assert(!graph.Blocks(center - Vec3{4, 0, 0}));
            break;
        }
    }
    assert(!lakeId.empty());
    manager.Update({480, 0, 480}, graph, root);
    assert(!graph.Find(lakeId));
    for (int i = 0; i < 32; ++i)
    {
        manager.Update(start, graph, root);
    }
    assert(graph.Find(lakeId) && graph.Blocks(center));
}

void TestLakeSnailPlacement()
{
    InfiniteWorldManager manager;
    SceneGraph graph;
    int snails = 0;
    for (std::uint32_t seed : {42u, 73u, 124u})
    {
        manager.Reset(seed, true, true, true, true, true, 1.5f, true, true);
        graph.Clear();
        const ActorId stream = graph.Create("snail-stream").Id();
        for (int i = 0; i < 32; ++i)
        {
            manager.Update({-160, 0, -160}, graph, stream);
        }
        for (const auto& entry : manager.Chunks())
        {
            const auto& chunk = entry.second;
            for (const auto& resource : chunk.resources)
            {
                if (resource.harvest.Item() != ResourceItem::Snail)
                {
                    continue;
                }
                ++snails;
                assert(chunk.lakeShape >= 0);
                bool inside = false;
                for (Vec3 offset : InfiniteWorldManager::LakeOffsets(chunk.lakeShape))
                {
                    inside = inside || Distance(resource.harvest.position, chunk.lakeCenter + offset) < 1.5f;
                }
                assert(inside && resource.harvest.position.y < 0);
            }
        }
    }
    assert(snails > 0);
}

int main(int argc, char** argv)
{
    if (argc > 1 && std::string(argv[1]) == "--weather-only")
    {
        TestWeather();
        TestForecast();
        TestSeasonalWeatherBoundaries();
#ifndef NDEBUG
        TestDebugWeather();
#endif
        return 0;
    }
#ifndef NDEBUG
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& clock = TimeWeatherManager::Instance();
    const double hour = clock.State().hour;
    const auto revision = clock.State().revision;
    Input input{};
    for (auto season : {Season::Summer, Season::Autumn, Season::Winter, Season::Spring})
    {
        input.Key(Input::DebugNextSeason, true);
        game.Update(0.f, input);
        assert(clock.State().season == season);
        assert(std::abs(clock.State().hour - hour) < .0001);
        input.Key(Input::DebugNextSeason, false);
    }
    assert(clock.State().revision == revision + 4);
    input.Key(Input::DebugNextWeather, true);
    game.Update(0.f, input);
    assert(clock.State().weather == SeasonalWeather::YellowDust);
    input.Key(Input::DebugNextWeather, false);
    input.Key(Input::DebugNextWeather, true);
    game.Update(0.f, input);
    assert(clock.State().raining && clock.State().HasPrecipitation());
    input.Key(Input::DebugNextWeather, false);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    level.baseTutorial.stage = BaseTutorialStage::NightExploration;
    game.Update(0.f, input);
    assert(!clock.State().isNight && !level.baseTutorial.explorationStarted);
    world.player = level.TravelHatch(world.player);
    input.pressed['r'] = true;
    game.Update(1.f / 60.f, input);
    assert(clock.State().isNight);
    const auto date = clock.State().dayOfYear;
    input.Key(Input::DebugToggleDayNight, true);
    game.Update(0.f, input);
    assert(!clock.State().isNight && std::abs(clock.State().hour - 12.0) < .0001);
    input.Key(Input::DebugToggleDayNight, false);
    game.Update(0.f, input);
    assert(!clock.State().isNight);
    input.Key(Input::DebugToggleDayNight, true);
    game.Update(0.f, input);
    assert(clock.State().isNight && std::abs(clock.State().hour - 21.0) < .0001);
    assert(clock.State().dayOfYear == date && clock.State().season == Season::Spring);
    input.Key(Input::DebugToggleDayNight, false);
    level.baseTutorial.exploredHarvest = true;
    world.player = level.TravelHatch(world.player);
    input.pressed['r'] = true;
    game.Update(1.f / 60.f, input);
    assert(level.baseTutorial.stage == BaseTutorialStage::Greeting);
    assert(!clock.State().isNight && std::abs(clock.State().hour - 8.0) < .01);
    game.Shutdown();
#endif
    TestWeather();
    TestForecast();
    TestSeasonalWeatherBoundaries();
    TestGeneration();
    TestCampsiteSave();
    TestStreamLakes();
    TestLakeSnailPlacement();
    TestRepair();
    TestGameLifecycle();
}
