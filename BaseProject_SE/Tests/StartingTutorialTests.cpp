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
} // namespace

int main()
{
    World world;
    world.StartFirstLevel(123);
    auto& level = *world.firstLevel;
    Input input;
    assert(level.Connected());
    assert(level.intro.stage == 0 && level.intro.speaking);
    Press(world, input, 'e');
    assert(level.intro.stage == 1 && level.intro.speaking);
    Press(world, input, 'e');
    assert(!level.intro.speaking && level.intro.stage == 1);

    level.intro.Gathered(ResourceItem::Banana);
    level.intro.Gathered(ResourceItem::Seaweed);
    world.Update(1.f / 60, input);
    assert(level.intro.stage == 1);
    level.intro.Gathered(ResourceItem::Seaweed);
    world.Update(1.f / 60, input);
    assert(level.intro.stage == 2 && level.intro.speaking);
    Press(world, input, 'e');
    Press(world, input, 'c');
    Press(world, input, '1');
    assert(level.intro.pickaxe && !level.intro.axe);
    const int wood = level.inventory.Count(ResourceItem::Wood);
    Press(world, input, '1'); // Cannot waste required materials on duplicate tutorial tools.
    assert(level.inventory.Count(ResourceItem::Wood) == wood);
    Press(world, input, '2');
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
    Press(world, input, 'e');
    assert(!world.firstLevel && world.trainingProgress);
    assert(world.accepted && !world.complete && !world.dialogue.empty());
    assert(world.trainingProgress->inventory.Count(ResourceItem::Wood) == savedWood);
    assert(world.trainingProgress->intro.stage == 8);
    Press(world, input, '1');
    assert(world.firstLevel && !world.trainingProgress);
    assert(!world.firstLevel->intro.Active() && !world.firstLevel->leaveRequested);
    assert(world.firstLevel->inventory.Count(ResourceItem::Wood) == savedWood);
}
