#include "../SimpleGame/InfiniteWorldManager.h"
#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/TimeWeatherManager.h"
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
                resource.harvest.FruitCount() == 2)
                selected = &resource;
        }
    }
    assert(selected && kinds[0] && kinds[1] && kinds[2]);
    std::string id = selected->id;
    Vec3 position = selected->harvest.position;
    ResourceItem item = selected->harvest.Item();
    Vec3 from = position + Vec3{0, -position.y, -3};
    Vec3 head = selected->harvest.FruitPosition(0);
    Vec3 secondFruit = selected->harvest.FruitPosition(1);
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
    assert(manager.Harvest(id, from, secondFruit, 3, 14, stats, inventory, graph) ==
           HarvestResult::Collected);
    assert(inventory.Count(item) == 2 && stats.totalExperience == 80);
    Settle(manager, {1000, 0, 1000}, graph, root);
    Settle(manager, origin, graph, root);
    assert(graph.IsActive(graph.Find(id)->Id())); // Harvested fruit tree keeps its trunk/collider.
    assert(!manager.CanWalk(position));
    assert(manager.Harvest(id, from, head, 4, 99, stats, inventory, graph) == HarvestResult::Miss);
    assert(inventory.Count(item) == 2);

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
    clickCraftUI(InventoryUILayout::CraftLeft + 20, InventoryUILayout::RecipeTop + 10);
    assert(level.craftingOpen);
    assert(level.selectedRecipe == 0);
    assert(level.inventory.Count(ResourceItem::Pickaxe) == 0);
    clickCraftUI(InventoryUILayout::MakeLeft + 10, InventoryUILayout::MakeTop + 10);
    assert(level.inventory.Count(ResourceItem::Pickaxe) == 1);
    assert(level.inventory.Count(ResourceItem::Wood) == 3);
    input.moveClicked = input.pointerValid = true;
    input.clickUIX = InventoryUILayout::CraftLeft + 20;
    input.clickUIY = InventoryUILayout::RecipeTop + InventoryUILayout::RecipeHeight + 10;
    world.Update(0, input);
    assert(level.selectedRecipe == 1);
    assert(level.inventory.Count(ResourceItem::Axe) == 0);
    clickCraftUI(InventoryUILayout::MakeLeft + 10, InventoryUILayout::MakeTop + 10);
    assert(level.inventory.Count(ResourceItem::Axe) == 1);
    // Failed output/material transaction preserves the remaining inventory.
    const int remainingWood = level.inventory.Count(ResourceItem::Wood);
    clickCraftUI(InventoryUILayout::MakeLeft + 10, InventoryUILayout::MakeTop + 10);
    assert(level.inventory.Count(ResourceItem::Wood) == remainingWood);
    input.moveClicked = input.pointerValid = true;
    input.clickUIX = 700;
    input.clickUIY = 400;
    level.HandleInventoryInput(world, input);
    assert(input.moveClicked); // The uncovered world remains clickable.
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
    input.moveClicked = input.pointerValid = true;
    input.clickUIX = InventoryUILayout::Left + 10;
    input.clickUIY = InventoryUILayout::Top + 10;
    world.Update(0, input);
    assert(level.inventory.Equipped(ResourceItem::Axe));
    input.pressed['b'] = true;
    world.Update(0, input);
    assert(level.inventoryPage == 1);
    input.pressed['\t'] = true;
    world.Update(0, input);
    assert(world.journal && !level.craftingOpen);
    input.moveClicked = input.pointerValid = true;
    input.clickUIX = InventoryUILayout::GridLeft + 2 * InventoryUILayout::GridCell + 10;
    input.clickUIY = InventoryUILayout::GridTop + 10;
    world.Update(0, input);
    assert(level.inventory.SelectedIndex() == 2);
    input.moveClicked = input.pointerValid = true;
    input.clickUIX = InventoryUILayout::GridLeft + 5 * InventoryUILayout::GridCell + 10;
    input.clickUIY = InventoryUILayout::GridTop + 3 * InventoryUILayout::GridCell + 10;
    world.Update(0, input);
    assert(level.inventoryPage == 2);
    assert(level.inventory.SelectedIndex() == -1); // Empty slots now select empty hands for pot retrieval.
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
    input.pressed['e'] = true;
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
    clock.Configure(TimeWeatherSettings{});
    clock.Update(clock.Settings().secondsPerDay * clock.Settings().daysPerSeason); // Summer morning.
    World world;
    world.StartFirstLevel(42);
    world.firstLevel->intro.stage = 8;
    world.firstLevel->intro.speaking = false;
    world.firstLevel->infiniteWorld.SetTutorialGuidance(false);
    auto& level = *world.firstLevel;
    level.stats.UpdateTemperature(20, clock.State(), false, false);
    assert(level.stats.health == 75);
    Input input;
    world.paused = true;
    world.Update(1, input);
    assert(level.stats.health == 75 && level.stats.Temperature() == 41);
    world.paused = false;
    world.journal = true;
    world.Update(1, input);
    assert(level.stats.health == 70); // Inventory is not a pause menu.
    level.stats.health = 1;
    world.Update(1, input);
    assert(level.stats.health == 0 && level.deathTimer > 0);
    world.Update(2, input);
    assert(level.stats.health == level.stats.MaxHealth() && level.stats.Temperature() == 37);
    clock.Reset();
}

int main()
{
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
    TestCraftingInput();
    TestTemperatureLifecycle();
    TestSurvivalGameplay();
}
