#include "FirstLevel.h"
#include <cassert>

using namespace tutorial;

namespace
{
void Press(World& world, Input& input, unsigned char key)
{
    input.Key(key, true);
    world.Update(1.f / 60, input);
    input.Key(key, false);
}

void ClickUI(World& world, Input& input, int x, int y)
{
    input.pointerValid = true;
    input.clickUIX = float(x);
    input.clickUIY = float(y);
    input.moveClicked = true;
    world.Update(1.f / 60, input);
    input.pointerValid = false;
}
} // namespace

int main()
{
    World world;
    world.StartFirstLevel(123);
    auto& level = *world.firstLevel;
    level.intro.survivalMode = false;
    Input input;
    assert(level.Connected());
    assert(level.intro.stage == 0 && level.intro.speaking);
    const float initialIdleTime = world.idleTime;
    const float initialGameTime = world.time;
    Input idleInput;
    world.Update(1.f / 60, idleInput);
    assert(world.idleTime > initialIdleTime);
    assert(world.time == initialGameTime);
    world.paused = true;
    const float pausedIdleTime = world.idleTime;
    world.Update(1.f / 60, idleInput);
    assert(world.idleTime == pausedIdleTime);
    world.paused = false;
    const Vec3 initialPosition = world.player;
    input.Key('d', true);
    world.Update(1.f / 60, input);
    input.Key('d', false);
    assert(Distance(world.player, initialPosition) > .01f);
    assert(Distance(world.camera, initialPosition) > 0);
    assert(level.intro.stage == 0 && level.intro.speaking);
    input.pointerValid = true;
    input.moveTarget = {1, 0, 0};
    input.clickUIY = 100;
    input.moveClicked = true;
    world.Update(1.f / 60, input);
    const float distanceToClick = Distance(world.player, input.moveTarget);
    world.Update(1.f / 60, input);
    assert(Distance(world.player, input.moveTarget) < distanceToClick);
    assert(level.intro.speaking);
    Press(world, input, 'e');
    assert(level.intro.stage == 1 && level.intro.speaking);
    Press(world, input, 'e');
    assert(!level.intro.speaking && level.intro.stage == 1);

    level.intro.Gathered(ResourceItem::Banana, 1);
    assert(level.intro.bananas == 1);
    level.intro.Gathered(ResourceItem::Banana, 1);
    level.intro.Gathered(ResourceItem::Seaweed);
    world.Update(1.f / 60, input);
    assert(level.intro.stage == 1);
    level.intro.Gathered(ResourceItem::Seaweed);
    world.Update(1.f / 60, input);
    assert(level.intro.stage == 2 && level.intro.speaking);
    Press(world, input, 'e');
    Press(world, input, 'c');
    ClickUI(world, input, InventoryUILayout::CatalogButtonLeft + 20, InventoryUILayout::CraftPageTop + 20);
    ClickUI(world, input, InventoryUILayout::CatalogGridLeft + 20, InventoryUILayout::CatalogGridTop + 20);
    ClickUI(world, input, InventoryUILayout::CatalogMakeLeft + 20, InventoryUILayout::CatalogMakeTop + 10);
    assert(level.intro.pickaxe && !level.intro.axe);
    const int wood = level.inventory.Count(ResourceItem::Wood);
    ClickUI(world, input, InventoryUILayout::CatalogMakeLeft + 20, InventoryUILayout::CatalogMakeTop + 10);
    assert(level.inventory.Count(ResourceItem::Wood) == wood);
    ClickUI(world,
            input,
            InventoryUILayout::CatalogGridLeft + InventoryUILayout::CatalogCell + 20,
            InventoryUILayout::CatalogGridTop + 20);
    ClickUI(world, input, InventoryUILayout::CatalogMakeLeft + 20, InventoryUILayout::CatalogMakeTop + 10);
    assert(level.intro.stage == 3 && level.intro.speaking);
    assert(!level.craftingOpen);

    // Acknowledging a mission explanation does not itself complete that mission.
    Press(world, input, 'e');
    Press(world, input, 'e');
    assert(level.intro.stage == 3);
    level.intro.Gathered(ResourceItem::Wood);
    level.intro.Gathered(ResourceItem::Wood);
    level.intro.Gathered(ResourceItem::Stone);
    world.Update(1.f / 60, input);
    assert(level.intro.stage == 4 && level.intro.speaking);

    // Mission state survives map-only regeneration; growth reset recreates onboarding.
    Press(world, input, 27);
    Press(world, input, 'n');
    assert(level.intro.stage == 4);
    Press(world, input, 27);
    Press(world, input, 'r');
    assert(level.intro.stage == 0 && level.intro.speaking);
    assert(level.inventory.Count(ResourceItem::Wood) == 5);

    // R starts the new survival route. Explicitly resume the legacy route for this compatibility test.
    assert(level.intro.survivalMode);
    level.intro.survivalMode = false;

    world.player = {60, 0, 0};
    world.SynchronizeScene(false);
    for (int i = 0; i < 20; ++i)
    {
        world.Update(1.f / 60, input);
    }
    const std::string id = "stream/" + std::to_string(level.seed) + "/3/1/human/0";
    const auto* human = level.infiniteWorld.FindHuman(id);
    assert(human && human->role == HumanRole::Civilian);
    assert(InfiniteWorldManager::OutsideVillageMap(human->position));
    level.intro.stage = 7;
    level.intro.speaking = true;
    const int savedWood = level.inventory.Count(ResourceItem::Wood);
    const auto savedCells = level.cells;
    const auto savedSeed = level.seed;
    const auto savedRevision = world.sceneRevision;
    const auto savedPosition = world.player;
    Press(world, input, 'e');
    assert(world.firstLevel.get() == &level);
    assert(level.seed == savedSeed && level.cells == savedCells && world.sceneRevision == savedRevision);
    assert(Distance(world.player, savedPosition) < .001f);
    assert(level.welcomeActive && !level.welcomeComplete);
    assert(level.intro.stage == 8 && level.inventory.Count(ResourceItem::Wood) == savedWood);
    assert(level.CanWalk(level.welcomeResinPosition) && level.CanWalk(level.welcomeStonePosition));
    assert(world.scene.Find("lantern") && world.scene.Find("resin") && world.scene.Find("stone"));
    level.welcomeResin = level.welcomeStone = true;
    world.player = level.residents[1].position;
    world.SynchronizeScene(false);
    Press(world, input, 'e');
    assert(level.welcomeRepaired && !level.welcomeComplete);
    world.player = {1, 0, 0};
    world.SynchronizeScene(false);
    Press(world, input, 'e');
    assert(level.welcomeComplete && world.complete);
    assert(level.inventory.Count(ResourceItem::Wood) == savedWood);
}
