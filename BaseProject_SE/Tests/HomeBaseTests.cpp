#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include "../SimpleGame/WorldDevelopment.h"
#include "../SimpleGame/GameManager.h"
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

void TestResidentLifeSave()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.EnableBaseCamp();
    world.player = world.camera = FirstLevel::BaseCampCenter();
    level.baseTutorial.stage = BaseTutorialStage::Complete;
    world.SynchronizeScene(false);

    auto& clock = TimeWeatherManager::Instance();
    const auto previousSettings = clock.Settings();
    const auto previousSeconds = clock.CalendarSeconds();
    Input input{};
    assert(clock.Restore({24, 3}, 8., level.seed));
    world.Update(1.f / 60.f, input);
    auto& resident = level.animals[1];
    assert(resident.dailyPhase == ResidentDailyPhase::Work);
    assert(clock.Restore({24, 3}, 16., level.seed));
    world.Update(1.f / 60.f, input);
    assert(resident.dailyPhase == ResidentDailyPhase::Errand && resident.lastWorkDay == 0);
    assert(clock.Restore({24, 3}, 20., level.seed));
    Vec3 lantern;
    assert(level.ResidentLantern(lantern));
    resident.lastEncounterDay = 0;
    resident.playerHelped = true;
    resident.recoveryUntil = 12.;
    std::string bytes, error;
    TimeWeatherSettings settings;
    double seconds = 0.;
    assert(SaveSystem::Encode(world, bytes, error));
    auto loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded);
    const auto& restored = loaded->firstLevel->animals[1];
    assert(restored.lastWorkDay == 0 && restored.lastEncounterDay == 0 && restored.playerHelped);
    assert(restored.encounter == ResidentEncounter::Recovering && restored.recoveryUntil == 12.);
    assert(clock.Restore(previousSettings, previousSeconds));
}

void TestResidentsGatherWoodAndStone()
{
    HarvestableObject clay(ResourceItem::Clay, {});
    assert(clay.TakeLifeForage(0.) && clay.Depleted());
    HarvestableObject wood(ResourceItem::Wood, {});
    assert(!wood.TakeLifeForage(0.) && wood.TakeLifeForage(0., true) && wood.Depleted());
    auto& clock = TimeWeatherManager::Instance();
    const auto settings = clock.Settings();
    const auto previousTime = clock.CalendarSeconds();
    assert(clock.Restore(settings, settings.secondsPerDay / 3.));
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.baseTutorial.stage = BaseTutorialStage::Complete;
    const auto worker = std::find_if(level.animals.begin(), level.animals.end(), [](const AnimalNPC& animal)
    {
        return animal.hasHabitat && animal.species == AnimalSpecies::Bear;
    });
    assert(worker != level.animals.end());
    const size_t workerIndex = static_cast<size_t>(worker - level.animals.begin());
    for (size_t i = 0; i < level.animals.size(); ++i)
    {
        level.animals[i].hasHabitat = i == workerIndex;
    }
    for (auto& resource : level.resources)
    {
        while (resource.TakeLifeForage(world.elapsed, true))
        {
        }
    }
    const Vec3 home = level.residents[workerIndex].home;
    level.residents[workerIndex].position = home;
    worker->schedule = ResidentSchedule::Outdoors;
    worker->growth.experience = 24;
    world.player = world.camera = home;
    world.SynchronizeScene(false);
    Vec3 sites[2]{};
    size_t found = 0;
    for (float z = -5.f; z <= 5.f && found < 2; z += 1.f)
    {
        for (float x = -5.f; x <= 5.f && found < 2; x += 1.f)
        {
            const Vec3 point = home + Vec3{x, 0, z};
            if (Distance(point, home) >= 3.f && level.CanWalk(point) &&
                (found == 0 || Distance(point, sites[0]) >= 3.f))
            {
                sites[found++] = point;
            }
        }
    }
    assert(found == 2);
    const int otherBiome = level.CellIndex(sites[1]);
    assert(otherBiome >= 0);
    level.groundBiomes[otherBiome] = Biome::Desert;
    const size_t first = level.resources.size();
    level.resources.emplace_back(ResourceItem::Wood, sites[0]);
    level.resources.emplace_back(ResourceItem::Stone, sites[1]);
    world.SynchronizeScene(false);
    Input idle;
    for (int i = 0; i < 300; ++i)
    {
        world.Update(.025f, idle);
    }
    assert(!level.resources[first].Depleted() && !level.resources[first + 1].Depleted());
    worker->growth.EnsureLevel(WorldDevelopment::ResidentPickaxeLevel);
    for (int i = 0; i < 300; ++i)
    {
        world.Update(.025f, idle);
    }
    assert(!level.resources[first].Depleted() && !level.resources[first + 1].Depleted());
    worker->hasVillageAxe = true;
    bool sawGathering = false;
    for (int i = 0; i < 1100 && !level.resources[first].Depleted(); ++i)
    {
        world.Update(.025f, idle);
        sawGathering = sawGathering || worker->forage.progress > 0.f;
    }
    assert(level.resources[first].Depleted() && !level.resources[first + 1].Depleted());
    worker->hasVillagePickaxe = true;
    for (int i = 0; i < 1100; ++i)
    {
        world.Update(.025f, idle);
        sawGathering = sawGathering || worker->forage.progress > 0.f;
        if (level.resources[first].Depleted() && level.resources[first + 1].Depleted())
        {
            break;
        }
    }
    assert(sawGathering);
    assert(level.resources[first].Depleted() && level.resources[first + 1].Depleted());
    assert(worker->growth.experience >= WorldDevelopment::ActorGrowth::Threshold(WorldDevelopment::ResidentPickaxeLevel) + 12);
    assert(WorldDevelopment::ResidentWeaponBonus(6) == 0);
    assert(WorldDevelopment::ResidentWeaponBonus(7) == 6);
    worker->growth.EnsureLevel(7);
    assert(level.ResidentProfessionAt(workerIndex) == WorldDevelopment::ResidentProfession::WanderingHunter);
    const size_t fallback = level.resources.size();
    level.resources.emplace_back(ResourceItem::Clay, sites[0]);
    world.SynchronizeScene(false);
    for (int i = 0; i < 1100 && !level.resources[fallback].Depleted(); ++i)
    {
        world.Update(.025f, idle);
    }
    assert(level.resources[fallback].Depleted());
    assert(clock.Restore(settings, previousTime));
}

void TestResidentSharedAffection()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    std::vector<size_t> bears;
    for (size_t i = 0; i < level.animals.size(); ++i)
    {
        if (level.animals[i].species == AnimalSpecies::Bear)
        {
            bears.push_back(i);
        }
    }
    assert(bears.size() >= 2);

    const auto talk = [&](size_t resident, int expected)
    {
        level.dialogueResident = static_cast<int>(resident);
        level.dialoguePosition = level.residents[resident].position;
        world.player = level.dialoguePosition;
        level.dialogueLine = 2;
        assert(level.AdvanceResidentDialogue(world));
        for (const auto bear : bears)
        {
            assert(level.animals[bear].affection == expected);
        }
    };
    talk(bears[0], 5);
    talk(bears[0], 5);
    talk(bears[1], 10);
    talk(bears[1], 10);
}

void TestStreamResidentSharedAffection()
{
    auto& clock = TimeWeatherManager::Instance();
    const auto settings = clock.Settings();
    const auto previousTime = clock.CalendarSeconds();
    assert(clock.Restore(settings, settings.secondsPerDay * .64));
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    const auto root = world.scene.Create("shared-affection-test-stream").Id();
    const Vec3 center{-160, 0, -160};
    for (int i = 0; i < 32; ++i)
    {
        level.infiniteWorld.Update(center, world.scene, root);
    }
    std::map<AnimalSpecies, const HumanNPC*> firstBySpecies;
    for (const auto& entry : level.infiniteWorld.Chunks())
    {
        for (const auto& npc : entry.second.humans)
        {
            const int peer = level.StreamResidentRelationship(npc.id);
            if (peer < 0 || !world.ActorActive(npc.id) || !world.CanWalk(npc.position))
            {
                continue;
            }
            const auto species = level.animals[peer].species;
            const auto result = firstBySpecies.emplace(species, &npc);
            if (result.second)
            {
                continue;
            }

            const auto talk = [&](const HumanNPC& speaker)
            {
                world.player = speaker.position;
                level.dialogueVisitor = speaker.id;
                level.dialogueLine = 2;
                assert(level.AdvanceResidentDialogue(world));
            };
            const auto checkAffection = [&](int expected)
            {
                for (const auto& animal : level.animals)
                {
                    if (animal.species == species)
                    {
                        assert(animal.affection == expected && animal.lastConversationDay == -1);
                    }
                }
            };
            talk(*result.first->second);
            checkAffection(5);
            talk(*result.first->second);
            checkAffection(5);
            talk(npc);
            checkAffection(10);
            talk(npc);
            checkAffection(10);
            std::string bytes;
            std::string error;
            double restoredTime = 0;
            TimeWeatherSettings restoredSettings;
            assert(SaveSystem::Encode(world, bytes, error));
            auto restored = SaveSystem::Decode(bytes, restoredSettings, restoredTime, error);
            assert(restored);
            auto& restoredLevel = *restored->firstLevel;
            const auto restoredRoot = restored->scene.Create("shared-affection-restored-stream").Id();
            for (int i = 0; i < 32; ++i)
            {
                restoredLevel.infiniteWorld.Update(center, restored->scene, restoredRoot);
            }
            const auto* restoredSpeaker = restoredLevel.infiniteWorld.FindHuman(npc.id);
            assert(restoredSpeaker && restored->ActorActive(npc.id));
            restored->player = restoredSpeaker->position;
            restoredLevel.dialogueVisitor = npc.id;
            restoredLevel.dialogueLine = 2;
            assert(restoredLevel.AdvanceResidentDialogue(*restored));
            const int restoredPeer = restoredLevel.StreamResidentRelationship(npc.id);
            assert(restoredPeer >= 0 && restoredLevel.animals[restoredPeer].affection == 10);

            assert(clock.Restore(settings, settings.secondsPerDay * 1.64));
            talk(npc);
            checkAffection(15);
            assert(clock.Restore(settings, previousTime));
            return;
        }
    }
    assert(false && "The test needs two active streamed residents of the same species");
}

void TestMonsterAttackTargetsResident()
{
    World world;
    world.StartFirstLevel(42);
    auto& manager = world.firstLevel->infiniteWorld;
    const auto root = world.scene.Create("resident-test-stream").Id();
    const Vec3 player{-160, 0, -160};
    for (int i = 0; i < 32; ++i)
    {
        manager.Update(player, world.scene, root);
    }
    for (const auto& entry : manager.Chunks())
    {
        for (const auto& enemy : entry.second.humans)
        {
            if (enemy.role != HumanRole::Hunter || !world.ActorActive(enemy.id))
            {
                continue;
            }
            auto* attacker = manager.FindHuman(enemy.id);
            const Vec3 observer = attacker->position;
            Vec3 direction{};
            for (const Vec3 candidate : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}})
            {
                bool clear = true;
                for (float distance = 0.f; distance <= 7.f; distance += .25f)
                {
                    clear = clear && !world.scene.Blocks(observer + candidate * distance);
                }
                if (clear)
                {
                    direction = candidate;
                    break;
                }
            }
            if (Distance(direction, {}) == 0.f)
            {
                continue;
            }

            for (const auto& chunk : manager.Chunks())
            {
                for (const auto& other : chunk.second.humans)
                {
                    if (other.role == HumanRole::Hunter && other.id != attacker->id)
                    {
                        world.scene.Find(other.id)->SetActive(false);
                    }
                }
            }
            for (const auto species : {MonsterSpecies::Bee, MonsterSpecies::Scorpion})
            {
                attacker->species = species;
                attacker->growth.experience = 22;
                attacker->attackCooldown = 0.f;
                attacker->state = HumanState::Wander;
                attacker->stabsSinceShot = 0;
                std::vector<ResidentCombatTarget> targets{{0, observer + direction}};
                int residentDamage = 0;
                int shots = 0;
                const auto tick = [&]
                {
                    const int damage = manager.UpdateHumans(.02f, observer, false, world.scene, 12.f, {},
                        [&](MonsterSpecies, bool, Vec3) { ++shots; }, {}, targets,
                        [&](size_t index, int amount, const HumanNPC& source)
                        {
                            assert(source.id == attacker->id && index == 0);
                            residentDamage += amount;
                            return source.attackProjectile.remainingRange > 0.f;
                        });
                    assert(damage == 0);
                };
                const float impact = species == MonsterSpecies::Bee
                    ? HumanNPC::BeeImpact : HumanNPC::ScorpionImpact;
                for (unsigned stab = 1; stab <= HumanNPC::StabsBeforeShot; ++stab)
                {
                    attacker->attackCooldown = 0.f;
                    tick();
                    assert(attacker->state == HumanState::Chase && attacker->attackResident == 0);
                    assert(attacker->attackCooldown > impact);
                    attacker->attackCooldown = impact + .01f;
                    const int before = residentDamage;
                    tick();
                    assert(shots == static_cast<int>(stab) && residentDamage > before);
                    assert(attacker->attackProjectile.remainingRange == 0.f && attacker->stabsSinceShot == stab);
                }
                targets.front().position = observer + direction * 4.f;
                residentDamage = 0;
                attacker->attackCooldown = 0.f;
                tick();
                assert(attacker->attackCooldown > impact);
                attacker->attackCooldown = impact + .01f;
                tick();
                assert(shots == 6 && residentDamage == 0 && attacker->attackProjectile.remainingRange > 0.f);
                assert(attacker->stabsSinceShot == 0);
                for (int i = 0; i < 12 && residentDamage == 0; ++i)
                {
                    targets.front().position = targets.front().position + direction * .09f;
                    tick();
                }
                assert(shots == 6 && residentDamage > 0);
                assert(attacker->attackProjectile.remainingRange == 0.f);
                assert(attacker->growth.experience == 30 && attacker->growth.Level() == 2);
            }
            return;
        }
    }
    assert(false && "No loaded hunter at the test site");
}

void TestResidentProfessions()
{
    using namespace WorldDevelopment;
    assert(ProfessionForResident(6, -1) == ResidentProfession::None);
    assert(ProfessionForResident(7, -1) == ResidentProfession::WanderingHunter);
    assert(ProfessionPrefers(ProfessionForResident(7, 0), ResourceItem::Wood));
    assert(ProfessionForResident(7, 1) == ResidentProfession::Blacksmith);
    assert(ProfessionPrefers(ProfessionForResident(7, 1), ResourceItem::Wood));
    assert(ProfessionPrefers(ProfessionForResident(7, 2), ResourceItem::Mushroom));
    assert(ProfessionForResident(100, 2) == ResidentProfession::Cook);
    assert(ProfessionForResident(6, ResidentHerbalistSlot) == ResidentProfession::None);
    assert(ProfessionForResident(7, ResidentHerbalistSlot) == ResidentProfession::Herbalist);
    assert(ProfessionPrefers(ProfessionForResident(7, ResidentHerbalistSlot), ResourceItem::NightFlower));
    assert(ProfessionForResident(6, 3) == ResidentProfession::None);
    assert(ProfessionForResident(7, 3) == ResidentProfession::PatrolGuard);
    constexpr ResidentProfession core[] = {
        ResidentProfession::PatrolGuard, ResidentProfession::Carpenter, ResidentProfession::Mason,
        ResidentProfession::Cook, ResidentProfession::Herbalist, ResidentProfession::Blacksmith
    };
    VillageJobs occupied{};
    for (size_t rank = 0; rank < 6; ++rank)
    {
        assert(BalancedVillageProfession(6, rank) == ResidentProfession::None);
        assert(BalancedVillageProfession(7, rank) == core[rank]);
        assert(BalancedVillageProfession(7, VillageRecruitRank(7, occupied)) == core[rank]);
        occupied[static_cast<size_t>(core[rank])] = 1;
    }
    assert(BalancedVillageProfession(7, VillageRecruitRank(7, occupied)) == ResidentProfession::Mason);
    assert(ResidentArmorBonus(false) == 0);
    assert(ResidentArmorBonus(true) == 3);
    assert(ResidentEquipmentUpgrade(7, 8) == nullptr);

    auto& clock = TimeWeatherManager::Instance();
    const auto settings = clock.Settings();
    const auto savedTime = clock.CalendarSeconds();
    assert(clock.Restore(settings, settings.secondsPerDay * .68));
    World world;
    world.StartFirstLevel(42);
    auto& manager = world.firstLevel->infiniteWorld;
    const auto root = world.scene.Create("profession-test").Id();
    for (int i = 0; i < 32; ++i)
    {
        manager.Update({-160, 0, -160}, world.scene, root);
    }
    for (const auto& entry : manager.Chunks())
    {
        if (entry.second.humans.size() < 2)
        {
            continue;
        }
        auto* resident = manager.FindHuman(entry.second.humans[1].id);
        auto* monster = manager.FindHuman(entry.second.humans[0].id);
        if (resident->role != HumanRole::Civilian || !world.ActorActive(monster->id) ||
            world.scene.Blocks(resident->position))
        {
            continue;
        }
        const Vec3 observer = resident->position;
        monster->position = observer;
        monster->hitFlash = 2.f;
        const int health = monster->health;
        resident->growth.experience = WorldDevelopment::ActorGrowth::Threshold(6);
        manager.UpdateHumans(.02f, observer, false, world.scene);
        assert(monster->health == health);
        resident->growth.experience = WorldDevelopment::ActorGrowth::Threshold(7);
        manager.UpdateHumans(.02f, observer, false, world.scene);
        assert(monster->health < health && resident->retaliateAgainst == monster->id);
        assert(clock.Restore(settings, savedTime));
        return;
    }
    assert(false && "A streamed resident and monster are required for the profession test");
}

void TestBossArrivalKills()
{
    World world;
    world.StartFirstLevel(42);
    auto& manager = world.firstLevel->infiniteWorld;
    const auto root = world.scene.Create("boss-kill-test").Id();
    unsigned kills = 0;
    bool appeared = false, poisoned = false;
    for (int x = -336; x <= 336 && !appeared; x += 96)
        for (int z = -336; z <= 336 && !appeared; z += 96)
        {
            const Vec3 observer{float(x),0,float(z)};
            for (int i = 0; i < 32; ++i) manager.Update(observer, world.scene, root);
            std::vector<std::string> targets;
            for (const auto& chunk : manager.Chunks())
                for (const auto& npc : chunk.second.humans)
                    if (npc.role == HumanRole::Hunter && npc.species == MonsterSpecies::Bee &&
                        !npc.seasonalBoss && !npc.bossMinion && npc.health > 0)
                        targets.push_back(npc.id);
            for (const auto& id : targets)
            {
                if (kills == 10) break;
                assert(manager.DamageMonster(id, manager.FindHuman(id)->health, world.scene));
                ++kills;
                if (kills == 9)
                {
                    const auto progress = manager.BossArrivals()[0];
                    assert(progress.kills == 9 && progress.hoursUntilEligible > 0. && !progress.inProgress);
                    std::string bytes,error;
                    assert(SaveSystem::Encode(world,bytes,error));
                    TimeWeatherSettings settings; double elapsed;
                    auto restored = SaveSystem::Decode(bytes,settings,elapsed,error);
                    assert(restored);
                    assert(restored->firstLevel->infiniteWorld.BossArrivals()[0].kills == 9);
                    std::string again;
                    assert(SaveSystem::Encode(*restored,again,error));
                    assert(again.find("boss_arrivals 9 ") != std::string::npos);
                }
            }
            manager.UpdateHumans(.3f,observer,true,world.scene,12.f,{}, {}, {}, {}, {}, {}, &poisoned);
            for (const auto& chunk : manager.Chunks())
                for (const auto& npc : chunk.second.humans)
                    if (npc.seasonalBoss && npc.species == MonsterSpecies::Bee)
                    { assert(kills == 10); appeared = true; }
        }
    assert(kills == 10 && appeared);
    assert(manager.BossArrivals()[0].inProgress);
    assert(manager.BossEntrances()[0].remaining > 0.f);
    assert(manager.ConsumeBossAppearance());
    assert(manager.BossEntrances()[0].remaining > 0.f);
    manager.AdvanceBossEntrances(InfiniteWorldManager::BossEntrance::Duration);
    assert(manager.BossEntrances()[0].remaining == 0.f);
}

void TestSeasonalBossEncounters()
{
    auto& clock = TimeWeatherManager::Instance();
    const auto settings = clock.Settings();
    const auto savedTime = clock.CalendarSeconds();
    const double nightLengths[] = {9., 8., 10., 11.};
    for (unsigned season = 0; season < 4; ++season)
    {
        assert(clock.Restore(settings, settings.secondsPerDay * (season * settings.daysPerSeason + .5)));
        const auto& day = clock.State();
        assert(!day.isNight && day.sunset - day.sunrise == 24. - nightLengths[season]);
    }
    float hottest = -100.f;
    for (unsigned summerDay = 0; summerDay < settings.daysPerSeason; ++summerDay)
    {
        assert(clock.Restore(settings, settings.secondsPerDay * (settings.daysPerSeason + summerDay + .5)));
        if (summerDay + 1 == settings.daysPerSeason)
        {
            assert(clock.State().weather == SeasonalWeather::HeatWave && clock.State().temperatureCelsius > hottest);
        }
        hottest = std::max(hottest, clock.State().temperatureCelsius);
    }
    for (const auto species : {MonsterSpecies::Bee, MonsterSpecies::Scorpion})
    {
        const bool queen = species == MonsterSpecies::Bee;
        const double time = settings.secondsPerDay * 3.5;
        assert(clock.Restore(settings, time));
        World world;
        world.StartFirstLevel(42);
        auto& manager = world.firstLevel->infiniteWorld;
        const auto root = world.scene.Create("seasonal-boss-test-stream").Id();
        Vec3 observer;
        std::string bossId;
        bool poisoned = false;
        const auto tick = [&](float dt, Vec3 player)
        {
            return manager.UpdateHumans(dt, player, true, world.scene, 12.f, {}, {}, {}, {}, {}, {}, &poisoned);
        };
        for (const int x : {-208, -144, 144, 208})
        {
            for (const int z : {-208, -144, 144, 208})
            {
                observer = {float(x), 0, float(z)};
                for (int i = 0; i < 20; ++i)
                {
                    manager.Update(observer, world.scene, root, clock.State().season, time);
                }
                tick(.3f, observer);
                for (const auto& entry : manager.Chunks())
                {
                    for (const auto& monster : entry.second.humans)
                    {
                        if (monster.seasonalBoss && monster.species == species)
                        {
                            assert(monster.species == species && monster.health == monster.MaxHealth());
                            bossId = monster.id;
                        }
                    }
                }
                if (!bossId.empty())
                {
                    break;
                }
            }
            if (!bossId.empty())
            {
                break;
            }
        }
        assert(!bossId.empty());
        auto* boss = manager.FindHuman(bossId);
        assert(boss && boss->health > 0);
        const Vec3 arena = boss->position;
        assert(!manager.DamageMonster(bossId, boss->MaxHealth() / 2, world.scene));
        assert(boss->Enraged());
        tick(.02f, arena);
        assert(boss->bossMove == HumanNPC::BossMove::Summon);
        tick(.9f, arena);
        tick(.02f, arena);

        int minions = 0;
        for (const auto& entry : manager.Chunks())
        {
            for (const auto& monster : entry.second.humans)
            {
                if (monster.bossMinion && monster.species == species)
                {
                    assert(monster.species == species);
                    ++minions;
                }
                if (!monster.seasonalBoss)
                {
                    world.scene.Find(monster.id)->SetActive(false);
                }
            }
        }
        assert(minions == 5);
        bool ranged = false;
        for (int i = 0; i < 240 && !ranged; ++i)
        {
            tick(.025f, manager.FindHuman(bossId)->position);
            boss = manager.FindHuman(bossId);
            ranged = queen ? boss->shotTime > 0.f : boss->poisonPoolTime > 0.f;
        }
        assert(ranged);
        if (!queen)
        {
            tick(.025f, boss->poisonPool);
            assert(poisoned);
        }
        assert(manager.DamageMonster(bossId, boss->MaxHealth(), world.scene));
        tick(.3f, arena);
        assert(!world.ActorActive(bossId));
        for (const auto& entry : manager.Chunks())
        {
            for (const auto& monster : entry.second.humans)
            {
                assert(!monster.bossMinion);
            }
        }

        auto& level = *world.firstLevel;
        level.playerVenom.Apply();
        const auto reward = queen ? ResourceItem::QueenWax : ResourceItem::Antidote;
        assert(level.inventory.Add(reward, 1));
        std::string bytes, error;
        assert(SaveSystem::Encode(world, bytes, error));
        TimeWeatherSettings restoredSettings;
        double restoredTime = 0.;
        auto loaded = SaveSystem::Decode(bytes, restoredSettings, restoredTime, error);
        assert(loaded && loaded->firstLevel->inventory.Count(reward) == 1);
        assert(loaded->firstLevel->playerVenom.remaining == 3.f);
        auto& restored = loaded->firstLevel->infiniteWorld;
        const auto restoredRoot = loaded->scene.Create("restored-seasonal-boss-test-stream").Id();
        for (int i = 0; i < 20; ++i)
        {
            restored.Update(observer, loaded->scene, restoredRoot, clock.State().season);
        }
        restored.UpdateHumans(.3f, observer, true, loaded->scene, 12.f, {}, {}, {}, {}, {}, {}, &poisoned);
        assert(!restored.FindHuman(bossId));
    }
    assert(clock.Restore(settings, savedTime));
}

void TestAutonomousMonsterForage()
{
    World world;
    world.StartFirstLevel(42);
    auto& manager = world.firstLevel->infiniteWorld;
    manager.SetTutorialGuidance(false);
    const auto root = world.scene.Create("forage-test-stream").Id();
    const Vec3 center{-160, 0, -160};
    for (int i = 0; i < 32; ++i)
    {
        manager.Update(center, world.scene, root);
    }
    for (const auto& entry : manager.Chunks())
    {
        for (const auto& monster : entry.second.humans)
        {
            if (monster.role != HumanRole::Hunter || !world.ActorActive(monster.id))
            {
                continue;
            }
            for (const auto& source : entry.second.resources)
            {
                const Vec3 ground{source.harvest.position.x, 0, source.harvest.position.z};
                const Vec3 start = ground + Vec3{0, 0, 5.f};
                if (!source.harvest.AvailableForLifeForage() || !manager.Loaded(start) ||
                    Distance(start, monster.home) > 18.f || world.scene.Blocks(start) ||
                    world.scene.Blocks(ground + Vec3{0, 0, 2.f}))
                {
                    continue;
                }
                auto& forager = *manager.FindHuman(monster.id);
                for (const auto& otherChunk : manager.Chunks())
                {
                    for (const auto& other : otherChunk.second.humans)
                    {
                        if (other.id != forager.id)
                        {
                            world.scene.Find(other.id)->SetActive(false);
                        }
                    }
                }
                forager.growth.experience = 20;
                forager.position = forager.goal = forager.waypoint = start;
                world.scene.SetWorldPosition(world.scene.Find(forager.id)->Id(), start);
                const auto observer = start + Vec3{16, 0, 0};
                for (int i = 0; i < 400 && forager.lastForageDay < 0; ++i)
                {
                    manager.UpdateHumans(.025f, observer, false, world.scene);
                }
                assert(Distance(start, forager.position) > .5f && forager.growth.Level() == 2);
                assert(forager.growth.experience == 30);
                bool choseNextTarget = false;
                for (int i = 0; i < 100; ++i)
                {
                    manager.UpdateHumans(.025f, observer, false, world.scene);
                    choseNextTarget |= forager.forage.target >= 0;
                }
                assert(choseNextTarget && forager.growth.experience == 30);
                for (int i = 0; i < 1600 && forager.growth.experience == 30; ++i)
                {
                    manager.UpdateHumans(.025f, start, false, world.scene);
                }
                assert(forager.growth.experience == 40);
                return;
            }
        }
    }
    assert(false && "A monster needs a reachable foraging site");
}

void TestMonsterRivalry()
{
    World world;
    world.StartFirstLevel(42);
    auto& manager = world.firstLevel->infiniteWorld;
    const auto root = world.scene.Create("rivalry-test-stream").Id();
    const Vec3 streamCenter{-160, 0, -160};
    for (int i = 0; i < 32; ++i)
    {
        manager.Update(streamCenter, world.scene, root);
    }
    std::vector<HumanNPC*> fighters;
    for (const auto& chunk : manager.Chunks())
    {
        for (const auto& monster : chunk.second.humans)
        {
            auto* actor = world.scene.Find(monster.id);
            if (monster.role != HumanRole::Hunter || !actor || !world.scene.IsActive(actor->Id()) ||
                world.scene.Blocks(monster.position))
            {
                continue;
            }
            if (fighters.size() < 2)
            {
                fighters.push_back(manager.FindHuman(monster.id));
            }
            else
            {
                actor->SetActive(false);
            }
        }
    }
    assert(fighters.size() == 2);
    auto& bee = *fighters[0];
    auto& rival = *fighters[1];
    bee.species = rival.species = MonsterSpecies::Bee;
    bee.health = rival.health = 26;
    bee.growth.experience = 22;
    rival.position = rival.goal = rival.waypoint = rival.home = bee.position;
    world.scene.SetWorldPosition(world.scene.Find(rival.id)->Id(), rival.position);
    const Vec3 observer = bee.position + Vec3{15, 0, 0};
    const auto tick = [&]
    {
        assert(manager.UpdateHumans(.02f, observer, false, world.scene) == 0);
    };
    tick();
    assert(bee.attackMonster.empty() && rival.attackMonster.empty());

    rival.species = MonsterSpecies::Scorpion;
    rival.health = 44;
    bee.position = bee.goal = bee.waypoint = bee.home;
    rival.position = rival.goal = rival.waypoint = rival.home = bee.position;
    world.scene.SetWorldPosition(world.scene.Find(bee.id)->Id(), bee.position);
    world.scene.SetWorldPosition(world.scene.Find(rival.id)->Id(), rival.position);
    manager.SetTutorialGuidance(false);
    for (int i = 0; i < 160 && (bee.health == 26 || rival.health == 44); ++i)
    {
        tick();
    }
    assert(bee.health > 0 && bee.health < 26 && rival.health > 0 && rival.health < 44);
    assert(bee.growth.experience == 22 && rival.growth.experience == 0);

    rival.health = 1;
    for (int i = 0; i < 160 && rival.health > 0 && bee.health > 0; ++i)
    {
        tick();
    }
    assert(rival.health == 0 && rival.respawnAt > 0 && !world.ActorActive(rival.id));
    assert(bee.growth.experience == 30 && bee.growth.Level() == 2);
    tick();
    assert(bee.growth.experience == 30);
}

void TestWorldSpawnRoundTrip()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.EnableBaseCamp();
    world.player = world.camera = {-160, 0, -160};
    world.elapsed = 15.f;
    assert(level.stats.AddExperience(25000));
    assert(level.stats.level > 30);
    auto& resident = level.animals[1];
    resident.hasAppeared = true;
    resident.schedule = ResidentSchedule::Indoors;
    resident.returnHouse = 0;
    resident.growth.experience = 1018;
    resident.growth.Earn(WorldDevelopment::LifeEvent::OpponentDefeated, resident.vitality);
    resident.vitality = resident.MaxVitality();
    level.animals[0].successorAt = world.elapsed + 64.;
    level.animals[0].vitality = 0;
    world.SynchronizeScene(false);
    const auto root = world.scene.Find("actors")->Id();
    auto& stream = level.infiniteWorld;
    for (int i = 0; i < 32; ++i)
    {
        stream.Update(world.player, world.scene, root, Season::Spring, world.elapsed);
    }
    std::string id;
    for (const auto& chunk : stream.Chunks())
    {
        for (const auto& npc : chunk.second.humans)
        {
            if (npc.role == HumanRole::Hunter && world.ActorActive(npc.id) &&
                Distance(world.player, npc.home) < 40.f)
            {
                id = npc.id;
                break;
            }
        }
        if (!id.empty())
        {
            break;
        }
    }
    assert(!id.empty());
    auto* grownEnemy = stream.FindHuman(id);
    grownEnemy->growth.experience = 1020;
    grownEnemy->health = grownEnemy->MaxHealth();
    assert(stream.DamageMonster(id, grownEnemy->health, world.scene));
    const double readyAt = stream.FindHuman(id)->respawnAt;
    assert(readyAt > world.elapsed);

    std::string bytes, error;
    TimeWeatherSettings settings;
    double seconds = 0.;
    assert(SaveSystem::Encode(world, bytes, error));
    auto loaded = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(loaded);
    const auto& restored = loaded->firstLevel->animals[1];
    assert(restored.hasAppeared && restored.schedule == ResidentSchedule::Indoors && restored.returnHouse == 0);
    assert(restored.growth.Level() == 13 && restored.vitality == restored.MaxVitality());
    assert(loaded->firstLevel->stats.level == level.stats.level);
    assert(loaded->firstLevel->stats.experience == level.stats.experience);
    assert(loaded->firstLevel->stats.health == level.stats.health);
    assert(loaded->firstLevel->animals[0].successorAt == world.elapsed + 64.);
    auto& restoredStream = loaded->firstLevel->infiniteWorld;
    const auto loadedRoot = loaded->scene.Find("actors")->Id();
    for (int i = 0; i < 32; ++i)
    {
        restoredStream.Update(loaded->player, loaded->scene, loadedRoot, Season::Spring, readyAt - 1.);
    }
    const auto* enemy = restoredStream.FindHuman(id);
    assert(enemy && enemy->health == 0 && std::abs(enemy->respawnAt - readyAt) < .001);
    assert(enemy->growth.Level() == 13);
    const auto spawn = enemy->home;
    restoredStream.Update(spawn, loaded->scene, loadedRoot, Season::Spring, readyAt);
    assert(!loaded->ActorActive(id));
    restoredStream.Update(loaded->player, loaded->scene, loadedRoot, Season::Spring, readyAt + 1.);
    assert(loaded->ActorActive(id) && restoredStream.FindHuman(id)->spawnGeneration == 1);
    assert(restoredStream.FindHuman(id)->growth.Level() == 1);
}

void TestVillageSurvivalBalance()
{
    WorldDevelopment::VillageDefense defense;
    assert(defense.Allows("bee", 0.));
    defense.Claim("bee", 0.);
    assert(defense.Allows("bee", 1.) && !defense.Allows("scorpion", 1.));
    assert(defense.Allows("scorpion", 2.5));

    int health = 14;
    defense.UpdateRetreat(health, 40, 10.);
    assert(defense.retreating && defense.Withdrawing(14.9) && !defense.Withdrawing(15.));
    for (int tick = 0; tick < 4; ++tick)
    {
        defense.Recover(health, 40, 2.f);
    }
    assert(health == 30 && !defense.retreating);

    VillageEconomy village;
    assert(!village.EmergencyRecruitDue(2, 100., 480.));
    assert(!village.EmergencyRecruitDue(2, 579., 480.));
    assert(village.EmergencyRecruitDue(2, 580., 480.));
    assert(!village.EmergencyRecruitDue(3, 581., 480.) && village.lowPopulationSince < 0.);
    for (const int cost : {48, 60, 60})
    {
        assert(village.funds.NextProjectCost() == cost);
        assert(village.funds.Deposit(cost) && village.funds.FundNextProject());
    }
    assert(village.funds.Level() == 15 && village.funds.fundedProjects == 3);
}

void TestNavigationDetoursAroundWall()
{
    const auto walkable = [](Vec3 point)
    {
        return std::abs(point.x - 2.f) > .25f || std::abs(point.z) > 1.5f;
    };
    const Vec3 start{0, 0, 0};
    const Vec3 goal{4, 0, 0};
    const Vec3 local = InfiniteWorldManager::LocalDetour(start, goal, walkable, true);
    assert(std::abs(local.z) > 1.5f);
    const Vec3 embedded{2, 0, 0};
    const Vec3 exit = InfiniteWorldManager::CollisionEscape(embedded, walkable);
    assert(walkable(exit) && Distance(embedded, exit) <= .5f);
    assert(Distance(start, InfiniteWorldManager::CollisionEscape(start, walkable)) == 0.f);

    Vec3 position = start;
    for (int hop = 0; hop < 8 && Distance(position, goal) > .15f; ++hop)
    {
        const Vec3 next = InfiniteWorldManager::NextStep(position, goal, walkable);
        assert(Distance(position, next) > .15f);
        for (int sample = 0; sample <= 40; ++sample)
        {
            assert(walkable(position + (next - position) * (sample / 40.f)));
        }
        position = next;
    }
    assert(Distance(position, goal) <= .15f);
}

void TestVillagePresenceOutsideResidentHours()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.EnableBaseCamp();
    level.EnableSettlements();
    level.baseTutorial.stage = BaseTutorialStage::Complete;
    world.SynchronizeScene(false);
    assert(!level.settlements.empty());

    auto& clock = TimeWeatherManager::Instance();
    const auto settings = clock.Settings();
    const double savedTime = clock.CalendarSeconds();
    Input idle{};
    bool centralMoved = false;
    for (double hour : {8., 23.})
    {
        assert(clock.Restore(settings, settings.secondsPerDay * hour / 24., level.seed));
        for (int tick = 0; tick < 40; ++tick)
        {
            world.Update(1.f / 60.f, idle);
            for (size_t i = 0; i < level.animals.size(); ++i)
            {
                centralMoved |= level.ResidentSettlement(i) && level.animals[i].walking;
            }
        }
        for (const auto& village : level.settlements)
        {
            assert(village.mayor >= 0);
            assert(world.ActorActive("resident/" + std::to_string(village.mayor)));
            int activeNeighbors = 0;
            for (size_t i = 0; i < level.animals.size(); ++i)
            {
                activeNeighbors += static_cast<int>(i) != village.mayor &&
                    level.ResidentSettlement(i) == &village && world.ActorActive("resident/" + std::to_string(i));
            }
            assert(activeNeighbors >= WorldDevelopment::VillageDutyResidents);
        }
    }

    assert(centralMoved);

    auto& stream = level.infiniteWorld;
    const auto root = world.scene.Create("village-presence-test").Id();
    const Vec3 observer{-160, 0, -160};
    for (int tick = 0; tick < 32; ++tick)
    {
        stream.Update(observer, world.scene, root);
    }
    size_t villages = 0;
    size_t restingResidents = 0;
    bool streamedMoved = false;
    for (double hour : {8., 23.})
    {
        assert(clock.Restore(settings, settings.secondsPerDay * hour / 24., level.seed));
        for (int tick = 0; tick < 30; ++tick)
        {
            stream.UpdateHumans(1.f / 60.f, observer, false, world.scene);
            for (const auto& entry : stream.Chunks())
            {
                for (const auto& npc : entry.second.humans)
                {
                    streamedMoved |= npc.villageSlot >= 0 && npc.moving;
                }
            }
        }
        for (const auto& entry : stream.Chunks())
        {
            const auto& chunk = entry.second;
            if (chunk.village.houses.empty())
            {
                continue;
            }
            ++villages;
            AnimalNPC local;
            local.species = StreamResidentSpecies(chunk.biome);
            int activeNeighbors = 0;
            for (const auto& npc : chunk.humans)
            {
                if (npc.villageSlot == static_cast<int>(StreamVillage::MayorSlot))
                {
                    assert(world.ActorActive(npc.id));
                }
                else if (npc.villageSlot >= 0 && !local.Active(clock.State()))
                {
                    if (world.ActorActive(npc.id))
                    {
                        ++activeNeighbors;
                    }
                    else
                    {
                        ++restingResidents;
                    }
                }
            }
            if (!local.Active(clock.State()))
            {
                assert(activeNeighbors == WorldDevelopment::VillageDutyResidents);
            }
        }
    }
    assert(villages > 0 && restingResidents > 0 && streamedMoved);
    assert(clock.Restore(settings, savedTime, level.seed));
}

void TestSettlementDevelopment()
{
    assert(ResidentStrikeInterval(1) == ResidentStrikeCooldown);
    assert(ResidentStrikeInterval(10) < ResidentStrikeInterval(1));
    assert(ResidentStrikeInterval(21) == ResidentStrikeCooldown * .5f);
    assert(ResidentStrikeInterval(100) == ResidentStrikeInterval(21));

    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.EnableBaseCamp();
    level.EnableSettlements();
    assert(!level.settlements.empty() && level.Connected());
    auto& village = level.settlements.front();
    assert(village.houseCount == 4 && village.mayor >= 0);
    const Vec3 low = level.CellCenter(village.footprintMinCell);
    const Vec3 high = level.CellCenter(village.footprintMaxCell);
    for (int house = village.firstHouse; house < village.firstHouse + village.houseCount; ++house)
    {
        const Vec3 point = level.houses[house].position;
        const Vec3 door = point + Vec3{0, 0, 2.65f};
        assert(point.x >= low.x && point.x <= high.x && point.z >= low.z && point.z <= high.z);
        assert(door.z < high.z + FirstLevel::CellSize * .5f);
    }
    const auto guard = std::find_if(level.animals.begin(), level.animals.end(), [&](const auto& animal)
    {
        return animal.house == village.firstHouse + 3;
    });
    assert(guard != level.animals.end());
    const auto guardIndex = static_cast<size_t>(guard - level.animals.begin());
    guard->growth.EnsureLevel(6);
    assert(level.ResidentProfessionAt(guardIndex) == WorldDevelopment::ResidentProfession::None);
    guard->growth.EnsureLevel(7);
    assert(level.ResidentProfessionAt(guardIndex) == WorldDevelopment::ResidentProfession::PatrolGuard);
    const auto resident = static_cast<size_t>(village.mayor);
    const auto arrived = [&]()
    {
        size_t count = 0;
        for (size_t i = 0; i < level.animals.size(); ++i)
        {
            const auto& animal = level.animals[i];
            count += animal.settlementArrivalStage > 0 && animal.hasHabitat &&
                     level.ResidentSettlement(i) == &village ? 1 : 0;
        }
        return count;
    };
    assert(arrived() == 0);
    assert(level.ResidentSettlement(resident) == &village);
    assert(level.animals[resident].growth.Level() == 1);
    assert(level.ResidentProfessionAt(resident) == WorldDevelopment::ResidentProfession::Mayor);
    world.SynchronizeScene(false);
    const std::string id = village.Id(level.seed);
    assert(world.scene.Find(id + "/treasury") && !world.ActorActive(id + "/floor"));

    auto& clock = TimeWeatherManager::Instance();
    const auto settings = clock.Settings();
    const auto originalTime = clock.CalendarSeconds();
    const auto species = level.animals[resident].species;
    const double hour = species == AnimalSpecies::Owl ? 23.9 : species == AnimalSpecies::Rabbit ? 17.9 : 15.;
    assert(clock.Restore(settings, settings.secondsPerDay * hour / 24.));
    assert(village.funds.Deposit(48));
    level.animals[resident].growth.experience = 22;
    level.animals[resident].dailyPhase = ResidentDailyPhase::Work;
    level.baseTutorial = {};
    world.player = world.camera = FirstLevel::BaseCampCenter();
    Input input{};
    world.Update(1.f / 60.f, input);
    assert(village.funds.fundedProjects >= 1 && village.funds.savedGold < 60);
    assert(!world.ActorActive(id + "/floor"));
    for (const auto& prop : village.props)
    {
        assert(prop.stage != 1 || prop.kind == FirstLevel::Settlement::PropKind::Campfire);
    }
    assert(arrived() == 1);
    assert(level.animals[resident].growth.experience == 30 && level.animals[resident].growth.Level() == 2);
    assert(level.ResidentProfessionAt(resident) == WorldDevelopment::ResidentProfession::Mayor);
    const auto balance = village.funds.savedGold;
    const int playerGold = level.stats.gold;
    world.Update(1.f / 60.f, input);
    assert(village.funds.savedGold == balance && level.stats.gold == playerGold);
    assert(level.animals[resident].growth.experience == 30);

    for (const int cost : {60, 60})
    {
        assert(village.funds.Deposit(cost));
        assert(village.funds.FundNextProject());
        level.RefreshSettlementArrivals();
        assert(arrived() == static_cast<size_t>(village.funds.fundedProjects));
        assert(village.funds.savedGold == balance);
    }
    world.SynchronizeScene(false);
    assert(world.ActorActive(id + "/floor"));
    assert(Distance(village.workshop, village.garden) >= 4.f);
    assert(!world.scene.Find(id + "/workshop"));
    while (village.funds.fundedProjects < 11)
    {
        village.funds.GrantDebugLevels();
    }
    level.RefreshSettlementArrivals();
    world.SynchronizeScene(false);
    assert(!world.scene.Find(id + "/workshop") && !world.scene.Find(id + "/watch-fire"));
    assert(!level.CanWalk(village.PlazaFire()));
    bool checkedFence = false;
    for (const auto& prop : village.props)
    {
        assert(prop.stage != 8);
        if (prop.kind == FirstLevel::Settlement::PropKind::House)
        {
            assert(prop.stage == WorldDevelopment::VillageExpansionStage);
            const auto& original = level.houses[village.firstHouse];
            assert(std::abs(prop.scale - (original.width + original.depth) * .70710678f * .7f) < .001f);
            assert(!level.CanWalk(prop.position));
        }
        assert(prop.IsPresent(village.funds.fundedProjects));
        assert(prop.kind != FirstLevel::Settlement::PropKind::Gate);
        if (prop.kind == FirstLevel::Settlement::PropKind::RockingChair)
        {
            assert(prop.stage == 5 && !level.CanWalk(prop.position));
        }
        assert(prop.kind != FirstLevel::Settlement::PropKind::Lantern || prop.stage == 6);
        if (prop.kind == FirstLevel::Settlement::PropKind::Fence)
        {
            checkedFence = true;
            assert(prop.stage == WorldDevelopment::VillageFenceStage);
            assert(!prop.IsPresent(WorldDevelopment::VillageExpansionStage));
            assert(!level.CanWalk(prop.position));
        }
        if (prop.kind == FirstLevel::Settlement::PropKind::DryingRack ||
            prop.kind == FirstLevel::Settlement::PropKind::Garden)
        {
            const auto kind = prop.kind == FirstLevel::Settlement::PropKind::DryingRack ? FacilityKind::DryingRack :
                                                                                         FacilityKind::Garden;
            const auto dimensions = SurvivalFacilitySize(kind);
            assert(prop.scale == dimensions.scale && prop.collider.halfX == dimensions.HalfSize().x);
        }
        if (prop.kind == FirstLevel::Settlement::PropKind::Lantern)
        {
            assert(prop.scale * 1.28f > 2.f);
        }
        if (prop.kind == FirstLevel::Settlement::PropKind::Garden ||
            prop.kind == FirstLevel::Settlement::PropKind::WaterBucket)
        {
            assert(prop.stage == 10);
        }
    }
    assert(checkedFence);
    assert(village.funds.FinishStyle(0) > 0);

    std::string bytes, error;
    double seconds = 0.;
    TimeWeatherSettings restoredSettings;
    village.lowPopulationSince = world.elapsed * .5;
    assert(SaveSystem::Encode(world, bytes, error));
    const auto loaded = SaveSystem::Decode(bytes, restoredSettings, seconds, error);
    assert(loaded && loaded->firstLevel->Connected());
    const auto& restored = loaded->firstLevel->settlements.front();
    assert(restored.lowPopulationSince == village.lowPopulationSince);
    assert(restored.Id(level.seed) == id && restored.mayor == village.mayor);
    assert(restored.houseCount == 4);
    size_t restoredArrivals = 0;
    for (size_t i = 0; i < loaded->firstLevel->animals.size(); ++i)
    {
        const auto& animal = loaded->firstLevel->animals[i];
        restoredArrivals += animal.settlementArrivalStage > 0 && animal.hasHabitat &&
                            loaded->firstLevel->ResidentSettlement(i) == &restored ? 1 : 0;
    }
    assert(restoredArrivals == 3);
    assert(loaded->firstLevel->UsesCompactSettlementLayout());
    assert(loaded->firstLevel->ResidentProfessionAt(guardIndex) ==
           WorldDevelopment::ResidentProfession::PatrolGuard);
    assert(restored.funds.fundedProjects == village.funds.fundedProjects && restored.funds.savedGold == balance);
    assert(restored.funds.Level() == village.funds.Level());
    assert(loaded->ActorActive(id + "/floor") && !loaded->scene.Find(id + "/workshop") &&
           !loaded->scene.Find(id + "/watch-fire"));
    assert(clock.Restore(settings, originalTime));
}

void TestDebugVillageLevels()
{
#ifndef NDEBUG
    auto& game = GameManager::Instance();
    auto& clock = TimeWeatherManager::Instance();
    const auto settings = clock.Settings();
    const auto seconds = clock.CalendarSeconds();
    game.Initialize(42);
    auto& world = game.GetWorld();
    const auto& villages = world.firstLevel->settlements;
    assert(!villages.empty());
    const Vec3 newlyBuiltFire = villages.front().PlazaFire();
    world.player = world.camera = newlyBuiltFire;
    for (int press = 0; press < 12; ++press)
    {
        Input input;
        input.Key(Input::DebugRaiseSettlementLevels, true);
        game.Update(1.f / 60.f, input);
    }
    assert(Distance(world.player, newlyBuiltFire) > .4f && world.firstLevel->CanWalk(world.player));
    for (const auto& village : villages)
    {
        assert(village.funds.Level() == 61);
        assert(village.funds.fundedProjects == 12);
    }
    game.Shutdown();
    assert(clock.Restore(settings, seconds));
#endif
}

void TestCraftedWeapons()
{
    for (const auto item : {ResourceItem::BananaBoomerang, ResourceItem::Staff, ResourceItem::CoconutBomb})
    {
        const auto& recipes = CraftingSystem::Recipes();
        const auto recipe = std::find_if(recipes.begin(), recipes.end(),
                                         [item](const CraftRecipe& entry) { return entry.output == item; });
        assert(recipe != recipes.end() && recipe->category == RecipeCategory::Tools);
        Inventory materials;
        materials.UsePlayerLayout();
        for (const auto& ingredient : recipe->Ingredients())
        {
            if (ingredient.count > 0)
            {
                assert(materials.Add(ingredient.item, ingredient.count));
            }
        }
        assert(CraftingSystem::Craft(materials, static_cast<size_t>(recipe - recipes.begin())));
        const int slot = FindItem(materials, item);
        assert(slot >= 0 && materials.Select(0, slot) && materials.Tool() == item);
        assert(materials.ValidPlayerLayout());
    }

    World world;
    world.StartFirstLevel(42, true);
    auto& level = *world.firstLevel;
    level.intro.stage = level.intro.StageCount();
    level.intro.speaking = false;
    world.player = world.camera = {};
    const Vec3 aim{0, 0, 6};
    for (float z : {2.9f, 5.f, 7.f})
    {
        LevelEnemy enemy;
        enemy.actor.position = enemy.actor.home = {0, 0, z};
        enemy.health = enemy.maxHealth = 120;
        level.enemies.push_back(enemy);
    }
    world.SynchronizeScene(false);
    Input input;
    const auto tick = [&](int frames)
    {
        for (int i = 0; i < frames; ++i)
        {
            world.Update(1.f / 60.f, input);
        }
    };
    const auto equip = [&](ResourceItem item, int count)
    {
        assert(level.inventory.Add(item, count));
        const int slot = FindItem(level.inventory, item);
        assert(slot >= 0 && level.inventory.Select(0, slot));
    };
    equip(ResourceItem::BananaBoomerang, 1);
    input.pointerValid = input.moveClicked = input.sprintHeld = true;
    input.pointerUIX = input.pointerUIY = 400.f;
    input.moveTarget = aim;
    tick(1);
    assert(level.boomerang.active);
    input.sprintHeld = false;
    assert(!level.StartCraftedAttack(world, aim));
    tick(95);
    assert(!level.boomerang.active);
    assert(level.enemies[0].health == 111 && level.enemies[1].health == 111 && level.enemies[2].health == 111);

    equip(ResourceItem::Staff, 1);
    assert(level.StartCraftedAttack(world, aim));
    tick(15);
    assert(level.enemies[0].health < 111 && level.enemies[1].health == 111);
    tick(15);
    assert(!world.neckAction.Busy());

    equip(ResourceItem::CoconutBomb, 2);
    assert(level.StartCraftedAttack(world, aim));
    assert(level.inventory.At(Inventory::EquipmentIndex(0)).count == 1);
    tick(40);
    assert(level.bombFlash > 0.f && level.enemies[1].health < 111 && level.enemies[2].health < 111);

    World saved;
    saved.StartFirstLevel(42, true);
    auto& bag = saved.firstLevel->inventory;
    assert(bag.Add(ResourceItem::CoconutBomb, 3));
    assert(bag.Select(0, FindItem(bag, ResourceItem::CoconutBomb)));
    std::string bytes, error;
    TimeWeatherSettings settings;
    double seconds = 0.;
    assert(SaveSystem::Encode(saved, bytes, error));
    auto restored = SaveSystem::Decode(bytes, settings, seconds, error);
    assert(restored && restored->firstLevel->inventory.Tool() == ResourceItem::CoconutBomb);
    assert(restored->firstLevel->inventory.At(Inventory::EquipmentIndex(0)).count == 3);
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

void TestResidentTradeChoice()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    auto& clock = TimeWeatherManager::Instance();
    const auto settings = clock.Settings();
    const double time = clock.CalendarSeconds();
    assert(clock.Restore(settings, settings.secondsPerDay * 15. / 24.));
    const auto rabbit = std::find_if(level.animals.begin(), level.animals.end(), [](const AnimalNPC& animal)
    {
        return animal.species == AnimalSpecies::Rabbit && animal.hasHabitat;
    });
    assert(rabbit != level.animals.end());
    const auto index = static_cast<size_t>(rabbit - level.animals.begin());
    const auto id = "resident/" + std::to_string(index);
    const auto position = level.residents[index].home;
    world.SynchronizeScene(false);
    Input idle;
    world.Update(1.f / 60.f, idle);
    assert(world.ActorActive(id));
    level.residents[index].position = world.player = position;
    rabbit->schedule = ResidentSchedule::Outdoors;
    world.SynchronizeScene(false);
    for (size_t i = 0; i < level.animals.size(); ++i)
    {
        if (auto* actor = world.scene.Find("resident/" + std::to_string(i)))
        {
            actor->SetActive(i == index);
        }
    }
    assert(world.ActorActive(id) && level.inventory.Add(ResourceItem::Carrot, 3));
    const auto cell = InventoryBarLayout::Cell(FindItem(level.inventory, ResourceItem::Carrot));
    const auto drag = [&]
    {
        Input press;
        press.moveClicked = press.pointerValid = press.leftHeld = true;
        press.clickUIX = press.pointerUIX = cell.x + 3.f;
        press.clickUIY = press.pointerUIY = cell.y + 3.f;
        level.HandleInventoryInput(world, press);
        Input release;
        release.pointerValid = release.leftReleased = true;
        release.pointerUIX = 633.f;
        release.pointerUIY = 435.f;
        release.cursorWorld = position;
        level.HandleInventoryInput(world, release);
        assert(level.residentTrade.actor == id);
    };
    const int gold = level.stats.gold;
    drag();
    assert(level.inventory.Count(ResourceItem::Carrot) == 3 && level.residentTrade.Price() == 4);
    Input sale;
    sale.pressed['1'] = true;
    level.HandleInventoryInput(world, sale);
    assert(level.inventory.Count(ResourceItem::Carrot) == 2 && level.stats.gold == gold + 4);
    drag();
    Input gift;
    gift.pressed['2'] = true;
    level.HandleInventoryInput(world, gift);
    assert(level.inventory.Count(ResourceItem::Carrot) == 1 && level.stats.gold == gold + 4 && level.giftExchange.remaining > 0.f);
    drag();
    Input cancel;
    cancel.pressed[27] = true;
    level.HandleInventoryInput(world, cancel);
    assert(level.residentTrade.actor.empty() && level.inventory.Count(ResourceItem::Carrot) == 1);
    assert(clock.Restore(settings, time));
}

int main()
{
#ifndef NDEBUG
    {
        auto& game = GameManager::Instance();
        game.Initialize(42);
        auto& world = game.GetWorld();
        auto& manager = world.firstLevel->infiniteWorld;
        Input input;
        input.pressed[Input::DebugSpawnBoss] = true;
        game.Update(1.f / 60.f, input);
        const auto* arena = manager.DebugBossChunk();
        assert(arena && arena->humans.size() == 1);
        const auto original = arena->humans.front().species;
        assert(Distance(arena->humans.front().position, world.player) == 0.f);
        input.pressed[Input::DebugSpawnBoss] = true;
        game.Update(1.f / 60.f, input);
        assert(arena->humans.size() == 1 && arena->humans.front().species != original);
        assert(world.ActorActive(arena->humans.front().id));
        game.Shutdown();
    }
#endif
    TestResidentTradeChoice();
    {
        using namespace WorldDevelopment;
        Inventory bag;
        int gold = 0;
        assert(bag.Add(ResourceItem::Wood, 2));
        assert(SellOne(bag, 0, gold) && gold == 2 && bag.Count(ResourceItem::Wood) == 1);
        assert(!BuyDecor(bag, ResourceItem::WoodTile, 4, gold) && gold == 2);
        assert(BuyDecor(bag, ResourceItem::WoodTile, 2, gold) && gold == 0);
        assert(bag.Count(ResourceItem::WoodTile) == 1);
        ActorGrowth growth;
        int residentHealth = 30;
        for (int i = 0; i < 4; ++i)
        {
            growth.Earn(LifeEvent::OpponentDefeated, residentHealth);
        }
        assert(growth.Level() == 2 && growth.HealthBonus() == 4);
        SpawnSchedule spawn;
        spawn.StartCooldown(12, true);
        assert(!spawn.Ready(13) && spawn.Ready(14));
        VillageFunds funds;
        assert(funds.Deposit(49) && funds.FundNextProject());
        assert(funds.fundedProjects == 1 && funds.savedGold == 1 && !funds.FundNextProject());
        const auto level = funds.Level();
        funds.GrantDebugLevels();
        assert(funds.Level() == level + 5 && funds.savedGold == 1);
    }
    {
        World trade;
        trade.StartFirstLevel(42);
        auto& level = *trade.firstLevel;
        level.EnableBaseCamp();
        trade.player = FirstLevel::BaseCampCenter();
        level.baseShopOpen = true;
        const int wood = FindItem(level.inventory, ResourceItem::Wood);
        assert(wood >= 0 && level.inventory.Select(0, wood));
        const int before = level.inventory.Count(ResourceItem::Wood);
        const auto click = [&](int top, bool shift)
        {
            Input input;
            input.moveClicked = input.pointerValid = true;
            input.sprintHeld = shift;
            input.clickUIX = InventoryUILayout::ShopBuyLeft + 10;
            input.clickUIY = float(top + 10);
            level.HandleInventoryInput(trade, input);
        };
        const auto& offer = FirstLevel::BaseShopItems(0)[0];
        level.stats.gold = 0;
        click(InventoryUILayout::ShopItemTop, false);
        assert(level.inventory.Count(offer.kit) == 0 && level.inventory.Count(ResourceItem::Wood) == before);
        level.stats.gold = offer.price;
        click(InventoryUILayout::ShopItemTop, false);
        assert(level.stats.gold == 0 && level.inventory.Count(offer.kit) == 1);
        const int expansion = level.BaseExpansionPrice();
        level.stats.gold = expansion - 1;
        const float initialHalfSize = level.CurrentBaseCampHalfSize();
        click(InventoryUILayout::ShopExpandTop, false);
        assert(level.CurrentBaseCampHalfSize() == initialHalfSize && level.stats.gold == expansion - 1);
        level.stats.gold = expansion;
        click(InventoryUILayout::ShopExpandTop, false);
        assert(level.CurrentBaseCampHalfSize() == initialHalfSize + 4.f &&
               level.stats.gold == 0 && level.BaseExpansionPrice() > expansion);
        assert(level.inventory.Count(ResourceItem::Wood) == before);
    }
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
    TestResidentLifeSave();
    TestResidentsGatherWoodAndStone();
    TestResidentSharedAffection();
    TestStreamResidentSharedAffection();
    TestMonsterAttackTargetsResident();
    TestResidentProfessions();
    TestBossArrivalKills();
    TestSeasonalBossEncounters();
    TestWorldSpawnRoundTrip();
    TestMonsterRivalry();
    TestAutonomousMonsterForage();
    TestVillageSurvivalBalance();
    TestNavigationDetoursAroundWall();
    TestVillagePresenceOutsideResidentHours();
    TestSettlementDevelopment();
    TestDebugVillageLevels();
    TestCraftedWeapons();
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
