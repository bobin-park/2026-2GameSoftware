#include "../SimpleGame/InfiniteWorldManager.h"
#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/TimeWeatherManager.h"
#include "../SimpleGame/InventoryBarLayout.h"
#include <cassert>
#include <set>

using namespace tutorial;

void Settle(InfiniteWorldManager& manager, Vec3 position, SceneGraph& graph, ActorId root)
{
    for (int i = 0; i < 32; ++i)
        manager.Update(position, graph, root);
}

void TestStreamingAndPersistence()
{
    SceneGraph graph;
    ActorId root = graph.Create("actors").Id();
    InfiniteWorldManager manager;
    manager.Reset(42);
    Vec3 origin{-100, 0, -100};
    manager.Update(origin, graph, root);
    assert(manager.Chunks().size() <= 2);
    Settle(manager, origin, graph, root);
    assert(manager.Chunks().size() <= 49 && manager.Loaded(origin));
    std::set<std::string> ids;
    bool kinds[3]{};
    const StreamResource* selected = nullptr;
    for (const auto& entry : manager.Chunks())
    {
        for (Vec3 tile : entry.second.tiles)
            assert(InfiniteWorldManager::OutsideVillageMap(tile));
        for (const auto& resource : entry.second.resources)
        {
            assert(ids.insert(resource.id).second);
            assert(graph.Find(resource.id));
            kinds[static_cast<int>(resource.kind)] = true;
            if (!selected && resource.kind == BasicResourceKind::FruitTree &&
                resource.harvest.FruitCount() == 1)
                selected = &resource;
        }
    }
    assert(selected && kinds[0] && kinds[1] && kinds[2]);
    std::string id = selected->id;
    Vec3 position = selected->harvest.position;
    ResourceItem item = selected->harvest.Item();
    Vec3 from = position + Vec3{0, -position.y, -3};
    Vec3 head = selected->harvest.FruitPosition(0);
    StatComponent stats;
    Inventory inventory;
    inventory.Add(ResourceItem::Pickaxe, 1);
    inventory.Add(ResourceItem::Axe, 1);
    if (item == ResourceItem::Stone)
        inventory.Select(0, 0);
    else if (item == ResourceItem::Wood)
        inventory.Select(0, 1);
    assert(manager.Harvest(id, from, head, 1, 14, stats, inventory, graph) == HarvestResult::Collected);
    assert(inventory.Count(item) == 1);
    Settle(manager, {1000, 0, 1000}, graph, root);
    assert(!graph.Find(id) && !manager.Loaded(origin));
    assert(manager.Chunks().size() <= 49);
    assert(graph.Size() < 1000);
    Settle(manager, origin, graph, root);
    assert(graph.Find(id));
    assert(manager.Harvest(id, from, head, 2, 14, stats, inventory, graph) == HarvestResult::Miss);
    assert(inventory.Count(item) == 1 && stats.totalExperience == 0);
    Settle(manager, {1000, 0, 1000}, graph, root);
    Settle(manager, origin, graph, root);
    assert(graph.IsActive(graph.Find(id)->Id())); // Harvested fruit tree keeps its trunk/collider.
    assert(!manager.CanWalk(position));
    assert(manager.Harvest(id, from, head, 4, 99, stats, inventory, graph) == HarvestResult::Miss);
    assert(inventory.Count(item) == 1);

    for (int i = 1; i <= 20; ++i)
        Settle(manager, {float(i * 160), 0, float(i * -160)}, graph, root);
    assert(manager.Chunks().size() <= 49);
    assert(graph.Size() < 1000);
}

void TestCoordinatesAndConnections()
{
    assert(InfiniteWorldManager::Coordinate({-50.01f, 0, -50.01f}).x == -1);
    assert(InfiniteWorldManager::Coordinate({-50, 0, -50}).x == 0);
    SceneGraph graph;
    ActorId root = graph.Create("actors").Id();
    InfiniteWorldManager manager;
    manager.Reset(77);
    Settle(manager, {100, 0, 100}, graph, root);
    // Every even row/column is clear, including seams and negative coordinates.
    for (const auto& entry : manager.Chunks())
        for (Vec3 tile : entry.second.tiles)
        {
            int x = int(std::round((tile.x + 48) / 4));
            int z = int(std::round((tile.z + 48) / 4));
            if (x % 2 == 0 || z % 2 == 0)
                assert(manager.CanWalk(tile));
        }
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    Input input;
    for (int i = 0; i < 32; ++i)
        world.Update(0, input);
    assert(world.firstLevel->Connected());
    assert(world.CanWalk({0, 0, -49}));
    assert(world.CanWalk({0, 0, -51}));
    assert(world.firstLevel->ClearSegment({0, 0, -47}, {0, 0, -55}));
}

void TestCraftingInput()
{
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    auto& level = *world.firstLevel;
    Input input;
    assert(level.inventory.Count(ResourceItem::Wood) == 5);
    input.pressed['c'] = true;
    world.Update(0, input);
    assert(!level.craftingOpen);
    input.pressed['1'] = true;
    world.Update(0, input);
    assert(level.inventory.Count(ResourceItem::Pickaxe) == 0);
    auto clickCraftUI = [&](float x, float y)
    {
        input.moveClicked = input.pointerValid = true;
        input.clickUIX = x;
        input.clickUIY = y;
        world.Update(0, input);
    };
    clickCraftUI(InventoryUILayout::CatalogButtonLeft + 5, InventoryUILayout::CraftPageTop + 5);
    clickCraftUI(InventoryUILayout::CatalogGridLeft + 5, InventoryUILayout::CatalogGridTop + 5);
    assert(level.craftingOpen);
    assert(level.selectedRecipe == 0);
    assert(level.inventory.Count(ResourceItem::Pickaxe) == 0);
    clickCraftUI(InventoryUILayout::CatalogMakeLeft + 5, InventoryUILayout::CatalogMakeTop + 5);
    assert(level.inventory.Count(ResourceItem::Pickaxe) == 1);
    assert(level.inventory.Count(ResourceItem::Wood) == 3);
    clickCraftUI(InventoryUILayout::CatalogGridLeft + InventoryUILayout::CatalogCell + 5,
                 InventoryUILayout::CatalogGridTop + 5);
    assert(level.selectedRecipe == 1);
    assert(level.inventory.Count(ResourceItem::Axe) == 0);
    clickCraftUI(InventoryUILayout::CatalogMakeLeft + 5, InventoryUILayout::CatalogMakeTop + 5);
    assert(level.inventory.Count(ResourceItem::Axe) == 1);
    // Failed output/material transaction preserves the remaining inventory.
    const int remainingWood = level.inventory.Count(ResourceItem::Wood);
    clickCraftUI(InventoryUILayout::CatalogMakeLeft + 5, InventoryUILayout::CatalogMakeTop + 5);
    assert(level.inventory.Count(ResourceItem::Wood) == remainingWood);
    input.moveClicked = input.pointerValid = true;
    input.clickUIX = 700;
    input.clickUIY = 400;
    level.HandleInventoryInput(world, input);
    assert(!input.moveClicked && !level.craftingOpen); // Outside click closes the catalog.
    clickCraftUI(InventoryUILayout::CatalogButtonLeft + 5, InventoryUILayout::CraftPageTop + 5);
    input.moveClicked = false;
    const float craftTime = world.time;
    world.Update(.05f, input);
    assert(level.craftingOpen && world.time > craftTime);
    input.pressed[27] = true;
    world.Update(0, input);
    assert(!level.craftingOpen && !world.paused);
    input.pressed['3'] = true;
    world.Update(0, input);
    assert(level.inventory.Equipped(ResourceItem::Pickaxe));
    int axeIndex = 0;
    while (axeIndex < Inventory::PlayerSlots && level.inventory.At(axeIndex).item != ResourceItem::Axe)
    {
        ++axeIndex;
    }
    assert(axeIndex < Inventory::PlayerSlots);
    const auto axeSlot = InventoryBarLayout::Cell(axeIndex, false);
    clickCraftUI(axeSlot.x + axeSlot.width / 2, axeSlot.y + axeSlot.height / 2);
    assert(level.inventory.Equipped(ResourceItem::Axe));
    input.pressed['\t'] = true;
    world.Update(0, input);
    assert(world.journal && !level.craftingOpen);
    const auto emptySlot = InventoryBarLayout::Cell(5, true);
    clickCraftUI(emptySlot.x + emptySlot.width / 2, emptySlot.y + emptySlot.height / 2);
    assert(level.inventory.SelectedIndex() == -1);
    input.pressed[27] = true;
    world.Update(0, input);
    assert(!world.journal && !world.paused);
    level.intro.survivalMode = false; // The following assertions cover the preserved legacy gates.
    level.intro.stage = 2;
    assert(level.RecipeUnlocked(0) && level.RecipeUnlocked(1));
    assert(!level.RecipeUnlocked(2));
    level.intro.pickaxe = true;
    assert(!level.RecipeUnlocked(0));
    level.intro.stage = 4;
    assert(level.RecipeUnlocked(2) && !level.RecipeUnlocked(1));
}

void TestSurvivalGameplay()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.intro.survivalMode = false;
    level.intro.stage = 0;
    level.intro.speaking = true;
    Input input;
    world.Update(1, input);
    assert(level.stats.survival.Fullness() == 100); // Tutorial protection.
    level.intro.stage = 8;
    level.intro.speaking = false;
    level.stats.survival.Update(100, level.stats.health);
    assert(level.inventory.Add(ResourceItem::Banana, 1));
    input.pressed['3'] = true;
    world.Update(0, input);
    assert(level.inventory.Count(ResourceItem::Banana) == 1); // Selection carries food without eating it.
    input.pressed['r'] = true;
    world.Update(0, input);
    assert(level.inventory.Count(ResourceItem::Banana) == 0);
    assert(level.stats.survival.Fullness() == 100); // Eating works even at full HP.
    world.paused = true;
    world.Update(1, input);
    assert(level.stats.survival.Fullness() == 100);
    world.paused = false;
    world.journal = true;
    world.Update(1, input);
    assert(level.stats.survival.Fullness() < 100); // Inventory is not pause.
    world.journal = false;
    input.pointerValid = input.moveClicked = true;
    input.clickUIX = InventoryUILayout::CatalogButtonLeft + InventoryUILayout::CatalogButtonWidth - 5;
    input.clickUIY = InventoryUILayout::CraftPageTop + 5;
    world.Update(0, input);
    assert(level.craftingOpen && level.craftingCatalog);
    input.pointerValid = input.moveClicked = true;
    input.clickUIX = InventoryUILayout::CategoryLeft + InventoryUILayout::CategoryWidth * 2 + 5;
    input.clickUIY = InventoryUILayout::CategoryTop + 5;
    world.Update(0, input);
    assert(level.craftingCategory == 2 && level.selectedRecipe == -1);
    input.pointerValid = input.moveClicked = true;
    input.clickUIX = InventoryUILayout::CatalogGridLeft + 10;
    input.clickUIY = InventoryUILayout::CatalogGridTop + 10;
    world.Update(0, input);
    assert(level.selectedRecipe == 5 && level.craftingOpen);
    assert(level.inventory.Add(ResourceItem::Banana, 2));
    assert(level.inventory.Add(ResourceItem::Seaweed, 2));
    assert(level.RecipeAvailability(5).Ready());
    input.pointerValid = input.moveClicked = true;
    input.clickUIX = InventoryUILayout::CatalogMakeLeft + 5;
    input.clickUIY = InventoryUILayout::CatalogMakeTop + 5;
    world.Update(0, input);
    assert(level.inventory.Count(ResourceItem::TrailRation) == 1);
    assert(level.selectedRecipe == 5 && level.craftingOpen);
    assert(!input.moveClicked);
    world.Update(0, input);
    assert(level.inventory.Count(ResourceItem::TrailRation) == 1); // No repeated held-click crafting.
    assert(level.RecipeAvailability(5).status == CraftStatus::MissingMaterials);
    input.pressed[27] = true;
    world.Update(0, input);
    assert(!level.craftingOpen);
}

void TestTemperatureLifecycle()
{
    auto& clock = TimeWeatherManager::Instance();
    clock.Reset();
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    auto& level = *world.firstLevel;
    TimeWeatherState heat;
    heat.season = Season::Summer;
    heat.weather = SeasonalWeather::HeatWave;
    heat.temperatureCelsius = 36;
    level.stats.UpdateTemperature(35, heat, false, false);
    assert(level.stats.health == 95);
    Input input;
    world.paused = true;
    world.Update(1, input);
    assert(level.stats.health == 95 && level.stats.Temperature() == 44);
    world.paused = false;
    world.journal = true;
    world.Update(1, input);
    assert(level.stats.health == 95 && level.stats.Temperature() < 44); // Inventory does not pause recovery.
    level.stats.health = 0;
    world.Update(1, input);
    assert(level.stats.health == 0 && level.deathTimer > 0);
    world.Update(2, input);
    assert(level.stats.health == level.stats.MaxHealth() && level.stats.Temperature() == 37);
    clock.Reset();
}

void TestStreamVillageSurfaceLayout()
{
    SceneGraph graph;
    const ActorId root = graph.Create("village_layout").Id();
    InfiniteWorldManager manager;
    manager.Reset(42);
    manager.EnableVillages();
    constexpr int radius = StreamVillage::ExpandedPavingRadius;
    constexpr int step = StreamVillage::PavingStep;
    constexpr float edge = (radius + .5f) * step;
    bool checked = false;
    for (const Vec3 position : {Vec3{256, 0, 256}, Vec3{-320, 0, 320}, Vec3{-320, 0, -320},
                                Vec3{320, 0, -320}, Vec3{640, 0, 320}, Vec3{-640, 0, -320}})
    {
        Settle(manager, position, graph, root);
        for (const auto& entry : manager.Chunks())
        {
            const auto& chunk = entry.second;
            if (chunk.village.houses.empty() || chunk.lakeRadius > 0.f || chunk.lakeShape >= 0)
            {
                continue;
            }
            checked = true;
            assert(chunk.village.paving.size() == (2 * radius + 1) * (2 * radius + 1));
            const Vec3 center = (chunk.tiles.front() + chunk.tiles.back()) * .5f;
            int fences = 0;
            for (const auto& prop : chunk.village.props)
            {
                if (prop.kind == StreamVillage::Facility::House)
                {
                    assert(prop.scale == StreamVillage::HouseRenderSize);
                }
                if (prop.kind != StreamVillage::Facility::Fence)
                {
                    continue;
                }
                ++fences;
                const Vec3 delta = prop.position - center;
                const float along = prop.yaw == 0.f ? delta.x : delta.z;
                const float across = prop.yaw == 0.f ? delta.z : delta.x;
                assert(std::abs(across) == edge);
                assert(std::abs(along) >= 2 * step && std::abs(along) <= radius * step);
            }
            assert(fences == 4 * (2 * radius - 2));
        }
    }
    assert(checked);
}

void TestResidentFinishesGatheringAfterRouteIsBlocked()
{
    auto& clock = TimeWeatherManager::Instance();
    assert(clock.Restore(clock.Settings(), clock.Settings().secondsPerDay * 10. / 24., 42));
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.intro.stage = level.intro.StageCount();
    level.intro.speaking = false;
    level.baseTutorial.stage = BaseTutorialStage::Complete;
    Input input;
    world.Update(1.f / 60.f, input);
    world.SynchronizeScene(false);

    for (size_t i = 0; i < level.resources.size(); ++i)
    {
        auto& resource = level.resources[i];
        if (resource.Item() != ResourceItem::PlantFiber || !resource.AvailableForLifeForage(true))
        {
            continue;
        }
        const Vec3 approach = Vec3{resource.position.x, 0, resource.position.z} + Vec3{1.45f, 0, 0};
        const Vec3 start = approach + Vec3{4.f, 0, 0};
        if (!level.ClearSegment(start, approach))
        {
            continue;
        }

        HomeFacility fence;
        fence.id = 100;
        fence.kind = FacilityKind::Decoration;
        fence.decoration = ResourceItem::WoodFence;
        fence.position = start + Vec3{-1.f, 0, 0};
        fence.quarterTurns = 1;
        level.home.facilities.push_back(fence);
        world.SynchronizeScene(false);
        auto& animal = level.animals.front();
        auto& resident = level.residents.front();
        animal.species = AnimalSpecies::Bear;
        animal.dailyPhase = ResidentDailyPhase::Work;
        resident.home = resident.position = start;
        world.player = world.camera = start + Vec3{0, 0, 7.f};
        animal.forage.target = static_cast<int>(i);
        animal.forage.approach = approach;
        animal.dailyRoute = {approach};
        assert(!level.ClearSegment(start, approach));

        bool stalled = false;
        bool detoured = false;
        const auto experience = animal.growth.experience;
        for (int frame = 0; frame < 900 && animal.forage.collected == 0.f; ++frame)
        {
            world.Update(1.f / 60.f, input);
            stalled |= animal.moveStall > 0.f;
            detoured |= animal.detouring;
            assert(animal.forage.target == static_cast<int>(i) || animal.forage.collected > 0.f);
        }
        assert(stalled && detoured && animal.forage.item == ResourceItem::PlantFiber);
        assert(animal.growth.experience > experience && resource.Depleted());
        clock.Reset();
        return;
    }
    assert(false && "Expected a fiber patch with space for a blocked approach");
}

int main()
{
    const Vec3 sameTileStart{-1.4f, 0.f, 0.f};
    const Vec3 sameTileGoal{1.4f, 0.f, 0.f};
    const auto clearOfRock = [](Vec3 point) { return Distance(point, {}) > .58f; };
    const Vec3 detour = InfiniteWorldManager::NextStep(sameTileStart, sameTileGoal, clearOfRock);
    assert(std::abs(detour.z) > .5f);
    assert(Distance(InfiniteWorldManager::NextStep(detour, sameTileGoal, clearOfRock), sameTileGoal) < .01f);

    int biomeCounts[3]{};
    for (unsigned roll = 0; roll < 100; ++roll)
        ++biomeCounts[static_cast<int>(BiomeFromRoll(roll))];
    assert(biomeCounts[0] == 20 && biomeCounts[1] == 50 && biomeCounts[2] == 30);
    InfiniteWorldManager biomeWorld;
    biomeWorld.Reset(42);
    SceneGraph biomeGraph;
    const ActorId biomeRoot = biomeGraph.Create("biome_test").Id();
    Settle(biomeWorld, {-100, 0, -100}, biomeGraph, biomeRoot);
    for (const auto& entry : biomeWorld.Chunks())
        assert(entry.second.biome == InfiniteWorldManager::BiomeForChunk(42, entry.first));
    TestStreamingAndPersistence();
    TestCoordinatesAndConnections();
    TestStreamVillageSurfaceLayout();
    TestCraftingInput();
    TestTemperatureLifecycle();
    TestSurvivalGameplay();
    TestResidentFinishesGatheringAfterRouteIsBlocked();
}
