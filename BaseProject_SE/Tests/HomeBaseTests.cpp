#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include <cassert>

using namespace tutorial;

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

Vec3 PlacementSite(World& world)
{
    auto& level = *world.firstLevel;
    for (int i = 0; i < FirstLevel::CellCount; ++i)
    {
        const Vec3 site = level.CellCenter(i);
        for (Vec3 offset : {Vec3{4, 0, 0}, Vec3{-4, 0, 0}, Vec3{0, 0, 4}, Vec3{0, 0, -4}})
        {
            const Vec3 approach = site + offset;
            if (level.CanWalk(approach) && level.CanPlaceFacility(site, approach))
            {
                world.player = world.camera = approach;
                return site;
            }
        }
    }
    assert(false && "No valid facility site in the test seed");
    return {};
}

void TestStorageTransaction()
{
    Inventory bag, storage;
    assert(bag.Add(ResourceItem::Axe, 1));
    assert(bag.DamageSlot(0, 17));
    assert(bag.TransferSlotTo(0, storage, HomeFacility::StorageCapacity));
    assert(bag.Count(ResourceItem::Axe) == 0 && storage.At(0).durability == 47);
    assert(storage.TransferSlotTo(0, bag) && bag.At(0).durability == 47);
    assert(bag.Add(ResourceItem::WinterCoat, 1));
    assert(bag.Select(0, 1));
    assert(!bag.TransferSlotTo(1, storage, HomeFacility::StorageCapacity)); // Worn clothing stays equipped.
    assert(storage.Add(ResourceItem::Pickaxe, 12));
    assert(!bag.TransferSlotTo(0, storage, HomeFacility::StorageCapacity));
    assert(bag.At(0).durability == 47 && storage.Count(ResourceItem::Pickaxe) == 12);
    assert(!bag.TransferSlotTo(0, bag));
    assert(!bag.TransferSlotTo(-1, storage));
    assert(!bag.TransferSlotTo(0, storage, 25));
}

void TestPlacementAndSave()
{
    World world;
    world.StartFirstLevel(42, true);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    world.SynchronizeScene(false);
    assert(level.inventory.Add(ResourceItem::StorageKit, 1));
    const int kit = FindItem(level.inventory, ResourceItem::StorageKit);
    assert(level.inventory.Select(kit / 8, kit % 8));
    level.pendingPlacement = ResourceItem::StorageKit;
    assert(!level.PlaceFacility(world, world.player)); // The facility cannot overlap the player.
    assert(level.inventory.Count(ResourceItem::StorageKit) == 1 && level.home.facilities.empty());
    const Vec3 tile = PlacementSite(world);
    const Vec3 approach = world.player;
    const Vec3 offGrid = tile + Vec3{.15f, 0, .15f};
    assert(level.CanPlaceFacility(offGrid, approach + Vec3{20, 0, 0}));
    const Vec3 site = offGrid;
    world.player = site;
    assert(!level.PlaceFacility(world, site));
    assert(level.inventory.Count(ResourceItem::StorageKit) == 1);
    const auto& failure = level.MonitorEvents().back();
    assert(std::string(failure.category) == "placement-event");
    assert(failure.label.find(HarvestableObject::Name(ResourceItem::StorageKit)) != std::string::npos);
    assert(failure.detail.find("X ") != std::string::npos && failure.detail.find(" / Z ") != std::string::npos);
    assert(failure.detail.find(FirstLevel::PlacementFailureText(PlacementFailure::Player)) != std::string::npos);
    world.player = approach;
    assert(!world.scene.Blocks(site)); // Warm the collision snapshot before adding the facility.
    assert(level.PlaceFacility(world, site));
    assert(level.home.facilities.size() == 1 && level.inventory.Count(ResourceItem::StorageKit) == 0);
    assert(!level.CanWalk(site) && !level.CanPlaceFacility(site, approach));
    world.SynchronizeScene(false);
    assert(world.scene.Find(level.home.facilities[0].ActorName(level.seed)));
    assert(world.scene.Blocks(site)); // SetCollider/Create invalidates the cached snapshot.
    world.player = site + (approach - site) * .6f;
    assert(level.InteractFacility(world) && level.openStorage == 1);
    assert(
        level.inventory.TransferSlotTo(0, level.home.facilities[0].storage, HomeFacility::StorageCapacity));
    const int storedWood = level.home.facilities[0].storage.Count(ResourceItem::Wood);
    assert(storedWood == 5);
    level.inventory.SetFreshnessContext(0, 120);
    assert(level.inventory.Add(ResourceItem::Banana, 1));
    const int food = FindItem(level.inventory, ResourceItem::Banana);
    const double expiry = level.inventory.At(food).freshUntil;
    world.elapsed = 240;
    level.inventory.SetFreshnessContext(world.elapsed, 120);
    level.home.facilities[0].storage.SetFreshnessContext(world.elapsed, 120, true);
    assert(level.inventory.TransferSlotTo(food,
                                          level.home.facilities[0].storage,
                                          HomeFacility::StorageCapacity));
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded && loaded->firstLevel->home.facilities.size() == 1);
    auto& copy = *loaded->firstLevel;
    assert(copy.home.facilities[0].id == 1 && copy.home.nextId == 2);
    assert(copy.home.facilities[0].storage.Count(ResourceItem::Wood) == storedWood);
    assert(copy.home.facilities[0].storage.At(1).freshUntil == world.elapsed + (expiry - world.elapsed) * 2);
    assert(copy.home.facilities[0].storage.Freshness(1) == .5f);
    const double protectedExpiry = copy.home.facilities[0].storage.At(1).freshUntil;
    copy.home.facilities[0].storage.SetFreshnessContext(360, 120, true);
    assert(copy.home.facilities[0].storage.Freshness(1) == .375f);
    assert(copy.home.facilities[0].storage.At(1).freshUntil == protectedExpiry);
    std::string legacy = bytes.substr(bytes.find('\n') + 1);
    const auto bossRecord = legacy.find("grizzly ");
    legacy.erase(bossRecord, legacy.find('\n', bossRecord) - bossRecord + 1);
    const auto explorationRecord = legacy.find("exploration ");
    legacy.erase(explorationRecord, legacy.find('\n', explorationRecord) - explorationRecord + 1);
    const auto torchClock = legacy.find("torch_clock ");
    legacy.erase(torchClock, legacy.find('\n', torchClock) - torchClock + 1);
    const auto tutorial = legacy.find("tutorial ");
    legacy.erase(tutorial + 9, 2); // v6 has neither the v8 survival flag nor v9 torch clock/recipes.
    const std::string recipeHeader = "recipes " + std::to_string(CraftingSystem::Recipes().size()) + "\n";
    legacy.replace(legacy.find(recipeHeader), recipeHeader.size(), "recipes 14\n");
    for (std::size_t i = 14; i < CraftingSystem::Recipes().size(); ++i)
    {
        const std::string line = std::string(CraftingSystem::Recipes()[i].id) + "\n";
        legacy.erase(legacy.find(line), line.size());
    }
    const auto foodLine = legacy.find("\nbanana 1 0 ");
    assert(foodLine != std::string::npos);
    const auto start = foodLine + 1;
    legacy.replace(start, legacy.find('\n', start) - start, "banana 1 0 480 480");
    std::uint64_t checksum = 14695981039346656037ull;
    for (unsigned char byte : legacy)
    {
        checksum = (checksum ^ byte) * 1099511628211ull;
    }
    const std::string oldBytes = "ANIMAL_VILLAGE_SAVE 6 " + std::to_string(legacy.size()) + " " +
                                 std::to_string(checksum) + "\n" + legacy;
    auto oldCopy = SaveSystem::Decode(oldBytes, settings, seconds, error);
    assert(oldCopy && oldCopy->firstLevel->home.facilities[0].storage.Freshness(1) == .5f);
    assert(oldCopy->firstLevel->home.facilities[0].storage.At(1).freshSpan == 960);
    assert(!copy.CanWalk(site) && copy.openStorage == 0);
}

void TestResidentSpawnBiomes()
{
    const AnimalSpecies expected[] = {AnimalSpecies::Bear, AnimalSpecies::Rabbit,
                                      AnimalSpecies::Meerkat, AnimalSpecies::Owl};
    for (const unsigned seed : {1u, 3u, 26u, 33u, 41u, 67u, 79u, 124u})
    {
        World world;
        world.StartFirstLevel(seed);
        const auto& level = *world.firstLevel;
        for (const auto species : expected)
        {
            bool found = false;
            for (size_t i = 0; i < level.animals.size(); ++i)
            {
                const auto& animal = level.animals[i];
                if (animal.species != species || !animal.hasHabitat)
                {
                    continue;
                }
                Biome habitat{};
                const int cell = level.CellIndex(level.residents[i].home);
                assert(animal.PreferredBiome(habitat));
                assert(cell >= 0 && level.groundBiomes[cell] == habitat);
                assert(level.CanWalk(level.residents[i].home));
                found = true;
            }
            assert(found);
        }
    }
}

void TestCookingStation()
{
    World world;
    world.StartFirstLevel(42, true);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    world.SynchronizeScene(false);
    assert(level.inventory.Add(ResourceItem::CookingKit, 1));
    const int kit = FindItem(level.inventory, ResourceItem::CookingKit);
    assert(level.inventory.Select(kit / 8, kit % 8));
    level.pendingPlacement = ResourceItem::CookingKit;
    const Vec3 site = PlacementSite(world);
    const Vec3 approach = world.player;
    assert(level.PlaceFacility(world, site));
    world.SynchronizeScene(false);
    world.player = site + (approach - site) * .6f;
    assert(level.NearFacility(world.player, FacilityKind::Cooking));
    assert(level.inventory.Add(ResourceItem::Seaweed, 2));
    assert(level.inventory.Add(ResourceItem::Banana, 1));
    assert(level.inventory.Add(ResourceItem::Coconut, 1));
    assert(level.RecipeAvailability(10, {1000, 0, 1000}).status == CraftStatus::StationRequired);
    assert(level.RecipeAvailability(10, world.player).Ready());
    assert(!CraftingSystem::Craft(level.inventory, 10));
    assert(
        CraftingSystem::Craft(level.inventory, 10, level.NearFacility(world.player, FacilityKind::Cooking)));
    assert(level.inventory.Count(ResourceItem::WarmMeal) == 1);
}

void TestSeasonalHarvest()
{
    for (Season season : {Season::Spring, Season::Summer, Season::Autumn, Season::Winter})
    {
        for (ResourceItem crop : {ResourceItem::Banana, ResourceItem::Coconut})
        {
            HomeFacility plot;
            plot.kind = FacilityKind::Garden;
            Inventory bag;
            assert(bag.Add(crop, 1) && bag.Select(0, 0));
            assert(plot.Plant(bag, 0, 120));
            const int expected = crop == ResourceItem::Banana ? 3 + (season == Season::Summer ? 1 : 0)
                                                              : 4 + (season == Season::Autumn ? 1 : 0);
            assert(plot.HarvestCount(season) == expected);
            assert(!plot.Harvest(bag, plot.readyAt - .01, season));
            assert(plot.Harvest(bag, plot.readyAt, season));
            assert(bag.Count(crop) == expected && plot.HarvestCount(season) == 0);
            assert(!plot.Harvest(bag, 1000, season));
        }
    }
    HomeFacility mature;
    mature.kind = FacilityKind::Garden;
    mature.crop = ResourceItem::Banana;
    mature.readyAt = 10;
    Inventory packed;
    assert(packed.Add(ResourceItem::Banana, 61));
    assert(packed.Add(ResourceItem::Axe, 23));
    assert(!mature.Harvest(packed, 10, Season::Summer));
    assert(packed.Count(ResourceItem::Banana) == 61 && mature.crop == ResourceItem::Banana);
    assert(mature.readyAt == 10);
    assert(packed.Remove(ResourceItem::Banana, 1));
    assert(mature.Harvest(packed, 10, Season::Summer));
    assert(packed.Count(ResourceItem::Banana) == 64);
    assert(HomeFacility::SeasonalCrop(Season::Spring) == ResourceItem::Count);
    assert(HomeFacility::SeasonalCrop(Season::Winter) == ResourceItem::Count);
}

void TestFurnitureFootprintSave()
{
    World world;
    world.StartFirstLevel(42, false, WorldTerrain::CampsiteOnly);
    auto& level = *world.firstLevel;
    level.EnableBaseCamp();
    const Vec3 center = FirstLevel::BaseCampCenter();
    HomeFacility tent;
    tent.kind = FacilityKind::Decoration;
    tent.decoration = ResourceItem::Tent;
    tent.position = center + Vec3{0.f, 0.f, 6.f};
    tent.id = level.home.nextId++;
    assert(level.CanPlaceFacility(tent.position, center, true, tent.decoration));
    level.home.facilities.push_back(tent);
    world.player = tent.position + Vec3{1.70f, 0.f, 0.f};
    level.UseScene(nullptr);
    assert(level.CanWalk(world.player, true));
    assert(!level.CanWalk(world.player));

    std::string bytes;
    std::string error;
    TimeWeatherSettings settings;
    double seconds = 0;
    assert(SaveSystem::Encode(world, bytes, error));
    auto loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded && loaded->firstLevel->home.Find(tent.id));
    assert(loaded->firstLevel->CanWalk(loaded->player));
    assert(Distance(world.player, loaded->player) <= .5f);
}

void TestInteractionKey()
{
    World world;
    world.StartFirstLevel(42, true);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    level.stats.health = 50;
    const int before = level.inventory.Count(ResourceItem::Banana);
    assert(level.inventory.Add(ResourceItem::Banana, 1));
    const int slot = FindItem(level.inventory, ResourceItem::Banana);
    assert(slot >= 0 && level.inventory.Select(slot / 8, slot % 8));

    Input input;
    input.pressed['e'] = true;
    world.Update(1.f / 60, input);
    assert(level.inventory.Count(ResourceItem::Banana) == before + 1);
    input.pressed['r'] = true;
    world.Update(1.f / 60, input);
    assert(level.inventory.Count(ResourceItem::Banana) == before);
}

int main()
{
    TestSeasonalHarvest();
    TestFurnitureFootprintSave();
    TestInteractionKey();
    HomeFacility plot;
    plot.kind = FacilityKind::Garden;
    Inventory seeds;
    assert(seeds.Add(ResourceItem::Banana, 1));
    assert(seeds.Select(0, 0));
    assert(plot.Plant(seeds, 100, 120));
    assert(plot.readyAt == 340 && seeds.Count(ResourceItem::Banana) == 0);
    assert(!plot.Plant(seeds, 100, 120));
    assert(!plot.Harvest(seeds, 339));
    Inventory fullBag;
    assert(fullBag.Add(ResourceItem::Axe, Inventory::Capacity));
    assert(!plot.Harvest(fullBag, 340));
    assert(plot.Ready(340));
    assert(plot.Harvest(seeds, 340));
    assert(seeds.Count(ResourceItem::Banana) == 3);
    assert(!plot.Harvest(seeds, 341));
    assert(seeds.Add(ResourceItem::Coconut, 1));
    const int coconut = FindItem(seeds, ResourceItem::Coconut);
    assert(seeds.Select(coconut / 8, coconut % 8));
    assert(plot.Plant(seeds, 340, 120));
    assert(!plot.Ready(699) && plot.Ready(700));
    assert(plot.Harvest(seeds, 700));
    assert(seeds.Count(ResourceItem::Coconut) == 4);

    World gardenWorld;
    gardenWorld.StartFirstLevel(42, true);
    auto& gardenLevel = *gardenWorld.firstLevel;
    gardenLevel.intro.stage = 8;
    gardenLevel.intro.speaking = false;
    gardenWorld.SynchronizeScene(false);
    assert(gardenLevel.inventory.Add(ResourceItem::GardenKit, 1));
    const int kit = FindItem(gardenLevel.inventory, ResourceItem::GardenKit);
    assert(gardenLevel.inventory.Select(kit / 8, kit % 8));
    gardenLevel.pendingPlacement = ResourceItem::GardenKit;
    const Vec3 site = PlacementSite(gardenWorld);
    assert(!gardenWorld.scene.Blocks(site));
    assert(gardenLevel.PlaceFacility(gardenWorld, site));
    gardenWorld.SynchronizeScene(false);
    assert(gardenWorld.scene.Blocks(site));
    auto& planted = gardenLevel.home.facilities.front();
    assert(planted.kind == FacilityKind::Garden);
    assert(gardenLevel.inventory.Add(ResourceItem::Banana, 1));
    const int banana = FindItem(gardenLevel.inventory, ResourceItem::Banana);
    assert(gardenLevel.inventory.Select(banana / 8, banana % 8));
    assert(planted.Plant(gardenLevel.inventory, gardenWorld.elapsed, 120));
    std::string bytes, error;
    assert(SaveSystem::Encode(gardenWorld, bytes, error));
    TimeWeatherSettings settings;
    double seconds = 0;
    auto loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded && loaded->firstLevel->home.facilities.size() == 1);
    auto& restored = loaded->firstLevel->home.facilities.front();
    assert(restored.crop == ResourceItem::Banana && restored.readyAt == planted.readyAt);
    assert(restored.HarvestCount(Season::Summer) == 4);
    assert(restored.HarvestCount(Season::Winter) == 3);
    assert(!restored.Ready(loaded->elapsed));
    assert(restored.Harvest(loaded->firstLevel->inventory, restored.readyAt));
    assert(!restored.Harvest(loaded->firstLevel->inventory, restored.readyAt));
    assert(SaveSystem::Encode(*loaded, bytes, error));
    auto harvested = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(harvested && harvested->firstLevel->home.facilities.front().crop == ResourceItem::Count);
    assert(harvested->firstLevel->inventory.Count(ResourceItem::Banana) == 3);
    assert(gardenLevel.inventory.Add(ResourceItem::GardenKit, 2));
    const int nextKit = FindItem(gardenLevel.inventory, ResourceItem::GardenKit);
    assert(gardenLevel.inventory.Select(nextKit / 8, nextKit % 8));
    gardenLevel.pendingPlacement = ResourceItem::GardenKit;
    const Vec3 secondSite = PlacementSite(gardenWorld);
    assert(gardenLevel.PlaceFacility(gardenWorld, secondSite));
    assert(gardenLevel.home.facilities.size() == 2);
    const int lastKit = FindItem(gardenLevel.inventory, ResourceItem::GardenKit);
    assert(gardenLevel.inventory.Select(lastKit / 8, lastKit % 8));
    gardenLevel.pendingPlacement = ResourceItem::GardenKit;
    assert(!gardenLevel.PlaceFacility(gardenWorld, {}));
    assert(gardenLevel.inventory.Count(ResourceItem::GardenKit) == 1);
    TestStorageTransaction();
    TestPlacementAndSave();
    TestResidentSpawnBiomes();
    World expedition;
    expedition.StartFirstLevel(42);
    auto& level = *expedition.firstLevel;
    const ActorId root = expedition.scene.Create("facility-test-stream").Id();
    for (int i = 0; i < 32; ++i)
    {
        level.infiniteWorld.Update({-160, 0, -160}, expedition.scene, root);
    }
    bool found = false;
    for (const auto& entry : level.infiniteWorld.Chunks())
    {
        for (Vec3 site : entry.second.tiles)
        {
            const Vec3 approach = site + Vec3{4, 0, 0};
            if (level.CanWalk(approach) && level.CanPlaceFacility(site, approach))
            {
                assert(level.CanPlaceFacility(site, {}, true));
                found = true;
                break;
            }
        }
        if (found)
        {
            break;
        }
    }
    assert(found);
    TestCookingStation();
}
