#include "stdafx.h"
#include "TutorialWorld.h"
#include "FirstLevel.h"
#include "Profiler.h"
#include "TimeWeatherManager.h"
#include "CameraView.h"
#include <algorithm>

namespace tutorial
{
constexpr float World::MinimumViewZoom;
constexpr float World::MaximumViewZoom;

float World::ViewZoom() const
{
    const bool enhanced =
        firstLevel && firstLevel->stats.HasAnimalTrait(3) && TimeWeatherManager::Instance().State().isNight;
    const float baseZoom = std::max(MinimumViewZoom, std::min(MaximumViewZoom, zoom));
    return baseZoom * (enhanced ? 1.2f : 1.f);
}

void World::ResetScene()
{
    hoveredTarget = {};
    travelHatchHovered = false;
    hoverUpdateDelay = 0;
    scene.Clear();
    scenePositions.clear();
    sceneYaws.clear();
    sceneLoot.clear();
    ActorId root = scene.Create("world").Id();
    scene.Create("scenery", root);
    scene.Create("actors", root);
    scene.Create("effects", root);
    scene.Create("ui", 0, SceneSpace::Screen);
    graphRevision = sceneRevision;
}

bool World::ActorActive(const std::string& name) const
{
    const Actor* actor = scene.Find(name);
    return !scene.WasDestroyed(name) && (!actor || scene.IsActive(actor->Id()));
}

void World::SynchronizeScene(bool readBack)
{
    CpuScope scope(CpuMetric::SceneSync);
    if (graphRevision != sceneRevision)
        ResetScene();
    if (!scene.Find("world") || !scene.Find("actors") || !scene.Find("scenery"))
        return;
    const ActorId actors = scene.Find("actors")->Id();
    const ActorId scenery = scene.Find("scenery")->Id();
    auto bind = [&](const std::string& name, Vec3& position, ActorId parent, Vec3* home = nullptr)
    {
        if (scene.WasDestroyed(name))
            return;
        Actor* actor = scene.Find(name);
        if (!actor)
        {
            actor = &scene.Ensure(name, parent);
            scene.SetWorldPosition(actor->Id(), position);
            scenePositions[name] = position;
            return;
        }
        if (readBack)
        {
            Vec3 previous = scenePositions[name];
            if (position.x != previous.x || position.y != previous.y || position.z != previous.z)
            {
                scene.SetWorldPosition(actor->Id(), position);
                scenePositions[name] = position;
                return;
            }
            Vec3 next = scene.WorldPosition(actor->Id());
            if (home)
                *home = *home + (next - position);
            position = next;
        }
        else
        {
            Vec3 previous = scenePositions[name];
            if (position.x != previous.x || position.y != previous.y || position.z != previous.z)
                scene.SetWorldPosition(actor->Id(), position);
        }
        scenePositions[name] = position;
    };
    auto heading = [&](const std::string& name, float& value)
    {
        Actor* actor = scene.Find(name);
        if (!actor)
            return;
        auto previous = sceneYaws.find(name);
        if (previous == sceneYaws.end() || value != previous->second)
            scene.SetWorldYaw(actor->Id(), value);
        else if (readBack)
            value = scene.WorldYaw(actor->Id());
        sceneYaws[name] = value;
    };
    bind("player", player, actors);
    heading("player", yaw);
    if (Actor* actor = scene.Find("player"))
    {
        neckAction.ApplyPose(scene, actor->Id());
        for (int side : {-1, 1})
        {
            std::string name = side < 0 ? "player/monkey/left_leg" : "player/monkey/right_leg";
            if (scene.WasDestroyed(name))
                continue;
            Actor& leg = scene.Ensure(name, actor->Id());
            Transform pose;
            pose.position = {side * .24f, 0, moving ? std::sin(movementPhase) * .19f * side : 0};
            leg.SetLocalTransform(pose);
        }
    }
    auto& people = firstLevel ? firstLevel->residents : residents;
    for (size_t i = 0; i < people.size(); ++i)
    {
        const auto name = "resident/" + std::to_string(i);
        const auto species = static_cast<AnimalSpecies>(people[i].species);
        if (species != AnimalSpecies::Bear && species != AnimalSpecies::Rabbit &&
            species != AnimalSpecies::Meerkat && species != AnimalSpecies::Owl)
        {
            // Keep save indices stable and make retired residents unavailable to interactions.
            if (!scene.WasDestroyed(name))
            {
                const ActorId id = scene.Ensure(name, actors).Id();
                scene.Destroy(id);
            }
            continue;
        }
        bind(name, people[i].position, actors, &people[i].home);
        if (firstLevel && people[i].wander && i < firstLevel->animals.size())
        {
            heading(name, firstLevel->animals[i].heading);
        }
        if (firstLevel && i < firstLevel->animals.size())
        {
            auto& animal = firstLevel->animals[i];
            if (Actor* actor = scene.Find(name))
            {
                const bool active = animal.visitingBase || (animal.hasHabitat &&
                    (firstLevel->Terrain() != WorldTerrain::CampsiteOnly ||
                     animal.schedule == ResidentSchedule::Outdoors ||
                     animal.schedule == ResidentSchedule::Returning ||
                     (animal.schedule == ResidentSchedule::Uninitialized && animal.hasAppeared &&
                      species != AnimalSpecies::Owl &&
                      firstLevel->ResidentOnSchedule(animal, TimeWeatherManager::Instance().State())) ||
                     firstLevel->dialogueResident == static_cast<int>(i)));
                actor->SetActive(active && animal.successorAt < 0.);
            }
        }
    }
    if (const auto* tail = scene.Find("player/tail"))
    {
        const ActorId tailId = tail->Id();
        auto& torch = scene.Ensure("player/tail/torch", tailId);
        torch.SetActive(firstLevel && firstLevel->stats.health > 0 &&
                        firstLevel->inventory.HasTailLight());
    }
    if (firstLevel)
    {
        firstLevel->SyncWelcome(*this);
        bind("resin", resin, actors);
        bind("stone", stone, actors);
        bind("lantern", lantern, scenery);
        if (auto* actor = scene.Find("lantern"))
            actor->SetActive(firstLevel->UsesLegacyStart() || firstLevel->welcomeActive);
        if (auto* actor = scene.Find("resin"))
            actor->SetActive(firstLevel->welcomeActive && !firstLevel->welcomeResin);
        if (auto* actor = scene.Find("stone"))
            actor->SetActive(firstLevel->welcomeActive && !firstLevel->welcomeStone);
        for (size_t i = 0; i < firstLevel->enemies.size(); ++i)
        {
            auto& monster = firstLevel->enemies[i].actor;
            bind("monster/" + std::to_string(i), monster.position, actors, &monster.home);
            heading("monster/" + std::to_string(i), monster.yaw);
        }
        for (size_t i = 0; i < firstLevel->herbSites.size(); ++i)
            bind("herb/" + std::to_string(i), firstLevel->herbSites[i], actors);
        // Persistent drop data outlives streamed Actors, not the other way around.
        std::set<std::string> liveLoot;
        for (auto& bag : firstLevel->loot)
        {
            if (!firstLevel->InBaseCamp(bag.position) &&
                InfiniteWorldManager::OutsideVillageMap(bag.position) &&
                !firstLevel->infiniteWorld.Loaded(bag.position))
            {
                continue;
            }
            const auto name = "loot/" + std::to_string(bag.instance);
            liveLoot.insert(name);
            bind(name, bag.position, actors);
        }
        for (const auto& name : sceneLoot)
        {
            if (!liveLoot.count(name))
            {
                if (const auto* actor = scene.Find(name))
                {
                    scene.Destroy(actor->Id(), false);
                }
                scenePositions.erase(name);
                sceneYaws.erase(name);
            }
        }
        sceneLoot = std::move(liveLoot);
        if (firstLevel->HasBaseCamp())
        {
            const Vec3 position = firstLevel->TravelHatch(player);
            const Actor& hatch = scene.Ensure("travel/hatch", scenery, position);
            scene.SetWorldPosition(hatch.Id(), position);
        }
        std::array<bool, FirstLevel::CellCount> fruitTreeCells{};
        for (size_t i = 0; i < firstLevel->resources.size(); ++i)
        {
            auto& resource = firstLevel->resources[i];
            const auto name = "resource/" + std::to_string(i);
            bind(name, resource.position, actors);
            const int tile = firstLevel->CellIndex(resource.position);
            if (resource.ReplacesScenery() && tile >= 0)
            {
                fruitTreeCells[tile] = true;
            }
            auto* actor = scene.Find(name);
            if (actor && resource.BlocksMovement())
            {
                scene.SetCollider(actor->Id(), {.65f, .65f, true});
            }
            if (actor && resource.Depleted() && !resource.KeepsTree() && !resource.Nocturnal())
            {
                actor->SetActive(false);
            }
        }
        for (auto& facility : firstLevel->home.facilities)
        {
            const auto name = facility.ActorName(firstLevel->seed);
            bind(name, facility.position, scenery);
            auto* actor = scene.Find(name);
            if (actor && !IsFloorDecor(facility.decoration))
            {
                scene.SetWorldYaw(actor->Id(), DecorYaw(facility.quarterTurns));
                if (facility.decoration == ResourceItem::WoodenGate)
                {
                    continue; // The hinged footprint is tested by FirstLevel::CanWalk.
                }
                const auto furniture = FurnitureSize(facility.decoration);
                const Vec3 size = furniture.HalfSize();
                const float halfWidth = furniture.scale != 1.f ? size.x : 1.1f;
                const float halfDepth = IsFenceDecor(facility.decoration) ? .18f
                                      : furniture.scale != 1.f ? size.z : halfWidth;
                scene.SetCollider(actor->Id(), {halfWidth, halfDepth, true});
            }
        }
        if (const auto* effects = scene.Find("effects"))
        {
            Actor& preview = scene.Ensure("home/preview", effects->Id());
            preview.SetActive(IsFacilityKit(firstLevel->PlacementItem()) && firstLevel->placementPreviewVisible);
            scene.SetWorldPosition(preview.Id(), firstLevel->placementPosition);
            scene.SetWorldYaw(preview.Id(), DecorYaw(firstLevel->placementQuarterTurns));
        }
        for (int i = 0; i < FirstLevel::CellCount; ++i)
        {
            if (firstLevel->cells[i] != 1 && firstLevel->cells[i] != 2)
                continue;
            if (firstLevel->cells[i] == 1 && fruitTreeCells[i])
                continue;
            if (scene.WasDestroyed("cell/" + std::to_string(i)))
                continue;
            const bool solid = firstLevel->cells[i] == 1;
            const Vec3 position = solid ? firstLevel->ObstaclePosition(i) : firstLevel->CellCenter(i);
            Actor& cell = scene.Ensure("cell/" + std::to_string(i), scenery, position);
            scene.SetCollider(cell.Id(),
                              solid ? ActorCollider{.65f, .65f, true} : ActorCollider{2, 2, false});
        }
        bool settlementCollisionChanged = false;
        for (const auto& village : firstLevel->settlements)
        {
            const auto id = village.Id(firstLevel->seed);
            auto& treasury = scene.Ensure(id + "/treasury", scenery, village.plaza);
            const Vec3 treasuryHalf = SurvivalFacilitySize(FacilityKind::Storage).HalfSize();
            scene.SetCollider(treasury.Id(), {treasuryHalf.x, treasuryHalf.z, true});
            scene.Ensure(id + "/floor", scenery, village.plaza)
                .SetActive(village.funds.fundedProjects >= WorldDevelopment::VillagePavingStage);
            const auto stage = std::min<std::int64_t>(10, village.funds.fundedProjects);
            const auto revision = id + "/solid-layout/" + std::to_string(stage);
            if (!scene.Find(revision))
            {
                scene.Ensure(revision, scenery);
                settlementCollisionChanged |= stage > 0;
                for (size_t i = 0; i < village.props.size(); ++i)
                {
                    const auto& prop = village.props[i];
                    const auto name = id + "/solid/" + std::to_string(i);
                    if (!prop.IsPresent(stage))
                    {
                        if (auto* actor = scene.Find(name))
                        {
                            actor->SetActive(false);
                        }
                        continue;
                    }
                    if (prop.kind == FirstLevel::Settlement::PropKind::Gate)
                    {
                        Transform pose;
                        pose.position = prop.position;
                        pose.yaw = prop.yaw;
                        const auto transform = SceneMatrix::FromTransform(pose);
                        auto& leaf = scene.Ensure(name, scenery,
                                                 transform.Point(Vec3{-.76f, 0, .76f} * prop.scale));
                        scene.SetWorldYaw(leaf.Id(), prop.yaw);
                        scene.SetCollider(leaf.Id(), {.08f * prop.scale, .76f * prop.scale, false});
                        continue;
                    }
                    auto& actor = scene.Ensure(name, scenery, prop.position);
                    scene.SetWorldYaw(actor.Id(), prop.yaw);
                    scene.SetCollider(actor.Id(), prop.collider);
                }
            }
        }
        firstLevel->UseScene(&scene);
        if (settlementCollisionChanged)
        {
            const auto leaveNewObstacle = [&](Vec3& position)
            {
                if (!scene.Blocks(position))
                {
                    return false;
                }
                for (float radius = .25f; radius <= 4.f; radius += .25f)
                {
                    for (int direction = 0; direction < 16; ++direction)
                    {
                        const float angle = direction * (6.2831853f / 16.f);
                        const Vec3 candidate = position + Vec3{std::cos(angle) * radius, 0, std::sin(angle) * radius};
                        if (firstLevel->CanWalk(candidate))
                        {
                            position = candidate;
                            return true;
                        }
                    }
                }
                return false;
            };
            const Vec3 oldPlayer = player;
            if (leaveNewObstacle(player))
            {
                camera = camera + (player - oldPlayer);
                bind("player", player, actors);
            }
            for (size_t i = 0; i < people.size(); ++i)
            {
                const auto name = "resident/" + std::to_string(i);
                if (scene.Find(name) && ActorActive(name) && leaveNewObstacle(people[i].position))
                {
                    bind(name, people[i].position, actors);
                }
            }
        }
        firstLevel->SyncBoss(*this);
    }
    else
    {
        for (size_t i = 0; i < monsters.size(); ++i)
        {
            bind("monster/" + std::to_string(i), monsters[i].position, actors, &monsters[i].home);
            heading("monster/" + std::to_string(i), monsters[i].yaw);
        }
    }
    // Static mesh placement remains authored data; the graph is its runtime transform authority.
    auto& buildings = firstLevel ? firstLevel->houses : houses;
    for (size_t i = 0; i < buildings.size(); ++i)
    {
        const auto& house = buildings[i];
        if (scene.WasDestroyed("house/" + std::to_string(i)))
            continue;
        Actor& actor = scene.Ensure("house/" + std::to_string(i), scenery, house.position);
        scene.SetCollider(
            actor.Id(),
            {firstLevel ? 2.f : house.width * .5f + .3f, firstLevel ? 2.f : house.depth * .5f + .3f, false});
    }
    if (!firstLevel)
    {
        for (size_t i = 0; i < trees.size(); ++i)
        {
            if (scene.WasDestroyed("tree/" + std::to_string(i)))
                continue;
            Actor& actor = scene.Ensure("tree/" + std::to_string(i), scenery, trees[i].position);
            const auto& obstacle = obstacles[houses.size() + i];
            scene.SetCollider(actor.Id(), {obstacle.x, obstacle.z, true});
        }
        bind("resin", resin, actors);
        bind("stone", stone, actors);
        bind("lantern", lantern, scenery);
        if (auto actor = scene.Find("lantern"))
            scene.SetCollider(actor->Id(), {.85f, .85f, true});
        if (!scene.WasDestroyed("lake"))
        {
            Actor& lake = scene.Ensure("lake", scenery, {29, 0, -13});
            scene.SetCollider(lake.Id(), {10.7f, 15.7f, true});
        }
    }
}

World::ClickTarget World::PickClickTarget(Vec3 cursor, bool hovering, bool residentsOnly) const
{
    CpuScope targeting(CpuMetric::Interaction);
    ClickTarget picked;
    float best = 1.f;
    const Vec3 forward = CameraView::AtTurn(cameraTurn).forward;
    const Vec3 groundRay{forward.x / -forward.y, 0.f, forward.z / -forward.y};
    const float rayLengthSquared = groundRay.x * groundRay.x + groundRay.z * groundRay.z;
    auto consider = [&](const std::string& name, Vec3 position, float height, NeckAction action,
                        bool floor = false, ResourceItem item = ResourceItem::Count, Vec3 footprint = {},
                        const char* character = nullptr, std::int64_t level = 0, float labelHeight = 0.f,
                        const char* profession = nullptr)
    {
        const Actor* actor = scene.Find(name);
        if (!actor || !scene.IsVisible(actor->Id()))
            return;
        // Project the target's vertical body along the active camera ray onto Y=0.
        Vec3 base = position + groundRay * position.y;
        base.y = 0.f;
        Vec3 delta = cursor - base;
        const float projectedHeight = (delta.x * groundRay.x + delta.z * groundRay.z) / rayLengthSquared;
        const float along = std::max(0.f, std::min(height, projectedHeight));
        const Vec3 relative = delta - groundRay * along;
        const float distance = floor ? std::max(std::abs(delta.x), std::abs(delta.z))
                                     : std::hypot(std::max(0.f, std::abs(relative.x) - footprint.x),
                                                  std::max(0.f, std::abs(relative.z) - footprint.z));
        if (distance >= best)
            return;
        best = distance;
        picked.name = name;
        picked.position = position;
        picked.marker = position + Vec3{0, along, 0};
        picked.action = action;
        picked.characterInfo = hovering && character;
        picked.hint = action == NeckAction::Attack ? "왼쪽 클릭 · 공격" : "왼쪽 클릭 · 채집";
        if (name.compare(0, 5, "home/") == 0)
        {
            picked.hint = floor ? "왼쪽 클릭 · 곡괭이로 철거" : "왼쪽 클릭 · 도끼로 철거";
        }
        else if (firstLevel && !firstLevel->inventory.CanHarvest(item))
        {
            picked.hint = item == ResourceItem::Stone ? "곡괭이 필요" : "도끼 필요";
        }
        if (picked.characterInfo)
        {
            picked.hint = character;
            if (profession)
            {
                picked.hint += std::string(" · ") + profession;
            }
            picked.hint += level > 0 ? " · 레벨 " + std::to_string(level) : " · 보스";
            picked.marker = position + Vec3{0, labelHeight > 0.f ? labelHeight : height, 0};
        }
    };
    const auto considerResidents = [&]
    {
        if (!firstLevel)
        {
            return;
        }
        for (size_t i = 0; i < firstLevel->residents.size(); ++i)
        {
            const auto id = "resident/" + std::to_string(i);
            const auto& resident = firstLevel->residents[i];
            const auto& animal = firstLevel->animals[i];
            const auto* village = firstLevel->ResidentSettlement(i);
            const float mayorScale = village && village->mayor == static_cast<int>(i)
                                        ? WorldDevelopment::MayorScale : 1.f;
            if (animal.vitality > 0 && ActorActive(id))
            {
                const auto job = firstLevel->ResidentProfessionAt(i);
                consider(id, resident.position, 2.4f * animal.appearance.size * mayorScale, NeckAction::Gather, false,
                         ResourceItem::Count, {.28f, 0, .28f}, SpeciesName(animal.species), animal.growth.Level(),
                         3.85f * animal.appearance.size * mayorScale,
                         job == WorldDevelopment::ResidentProfession::None ? nullptr : WorldDevelopment::ProfessionName(job));
            }
        }
        for (const auto& entry : firstLevel->infiniteWorld.Chunks())
        {
            for (const auto& resident : entry.second.humans)
            {
                if (resident.role == HumanRole::Civilian && resident.health > 0 && ActorActive(resident.id))
                {
                    const auto job = InfiniteWorldManager::VillageProfession(resident);
                    consider(resident.id, resident.position, 2.7f, NeckAction::Gather, false,
                             ResourceItem::Count, {.28f, 0, .28f},
                             SpeciesName(StreamResidentSpecies(entry.second.biome)), resident.growth.Level(), 3.85f,
                             job == WorldDevelopment::ResidentProfession::None ? nullptr : WorldDevelopment::ProfessionName(job));
                }
            }
        }
    };
    if (residentsOnly)
    {
        considerResidents();
        return picked;
    }
    if (firstLevel)
    {
        const auto tool = firstLevel->inventory.Tool();
        if (tool == ResourceItem::Axe || tool == ResourceItem::Pickaxe)
        {
            for (const auto& facility : firstLevel->home.facilities)
            {
                if (firstLevel->CanDismantleFacility(facility, player))
                {
                    const bool floor = IsFloorDecor(facility.decoration);
                    const auto furniture = FurnitureSize(facility.decoration);
                    const float height = floor ? 0.f : furniture.scale != 1.f ? furniture.Height() : 2.4f;
                    consider(facility.ActorName(firstLevel->seed), facility.position, height, NeckAction::Gather,
                             floor, ResourceItem::Count, furniture.HalfSize(facility.quarterTurns));
                }
            }
        }
        if (firstLevel->grizzly.Active())
        {
            consider(GrizzlyBoss::Id(firstLevel->seed),
                     firstLevel->grizzly.position,
                     4.4f,
                     NeckAction::Attack, false, ResourceItem::Count, {}, "거대 그리즐리",
                     firstLevel->grizzly.level > 1 ? firstLevel->grizzly.level : 0);
        }
        if (firstLevel->welcomeActive && !firstLevel->welcomeComplete)
        {
            if (!firstLevel->welcomeResin)
                consider("resin", resin, .7f, NeckAction::Gather);
            if (!firstLevel->welcomeStone)
                consider("stone", stone, .7f, NeckAction::Gather);
        }
        for (const auto& chunk : firstLevel->infiniteWorld.Chunks())
            for (const auto& npc : chunk.second.humans)
                if (npc.role == HumanRole::Hunter && npc.health > 0)
                    consider(npc.id,
                             npc.position,
                             npc.species == MonsterSpecies::Bee ? 4.4f : 1.55f,
                             NeckAction::Attack, false, ResourceItem::Count, {}, npc.DisplayName(),
                             npc.growth.Level(), npc.species == MonsterSpecies::Bee ? 2.1f : 1.55f);
        for (const auto& chunk : firstLevel->infiniteWorld.Chunks())
            for (const auto& resource : chunk.second.resources)
                if (!resource.loose && resource.harvest.AvailableToHarvest())
                {
                    if (resource.harvest.KeepsTree())
                    {
                        for (unsigned fruit = 0; fruit < resource.harvest.FruitCount(); ++fruit)
                            if (resource.harvest.FruitAvailable(fruit))
                                consider(resource.id,
                                         resource.harvest.FruitPosition(fruit),
                                         .8f,
                                         NeckAction::Gather);
                    }
                    else
                        consider(resource.id, resource.harvest.position, 1.8f, NeckAction::Gather, false, resource.harvest.Item());
                }
        for (size_t i = 0; i < firstLevel->resources.size(); ++i)
            if (firstLevel->resources[i].AvailableToHarvest())
            {
                const auto& resource = firstLevel->resources[i];
                if (resource.KeepsTree())
                {
                    for (unsigned fruit = 0; fruit < resource.FruitCount(); ++fruit)
                        if (resource.FruitAvailable(fruit))
                            consider("resource/" + std::to_string(i),
                                     resource.FruitPosition(fruit),
                                     .8f,
                                     NeckAction::Gather);
                }
                else
                    consider("resource/" + std::to_string(i),
                             resource.position, 1.8f, NeckAction::Gather, false, resource.Item());
            }
        if (firstLevel->guardActive)
            for (size_t i = 0; i < firstLevel->enemies.size(); ++i)
                if (firstLevel->enemies[i].health > 0)
                    consider("monster/" + std::to_string(i),
                             firstLevel->enemies[i].actor.position,
                             4.4f,
                             NeckAction::Attack, false, ResourceItem::Count, {}, "몬스터",
                             firstLevel->enemies[i].level, 2.1f);
        if (hovering)
        {
            considerResidents();
        }
        if (firstLevel->errandActive)
            for (size_t i = 0; i < firstLevel->herbSites.size(); ++i)
                if (!firstLevel->herbsCollected[i])
                    consider("herb/" + std::to_string(i),
                             firstLevel->herbSites[i],
                             .7f,
                             NeckAction::Gather);
    }
    else
    {
        if (!hasResin)
            consider("resin", resin, .7f, NeckAction::Gather);
        if (!hasStone)
            consider("stone", stone, .7f, NeckAction::Gather);
    }
    return picked;
}

void World::Update(float dt, Input& input)
{
    CpuScope scope(CpuMetric::Update);
    Profiler::Add(PerfCounter::Updates);
    SynchronizeScene(true);
    if (firstLevel && !firstLevel->InBaseCamp(player) && scene.Find("actors"))
        firstLevel->infiniteWorld.Update(player, scene, scene.Find("actors")->Id(),
                                         TimeWeatherManager::Instance().State().season, elapsed);
    if (!scene.Find("world") || !scene.Find("actors") || !scene.Find("scenery"))
    {
        input.Consume();
        return;
    }
    if (firstLevel && !paused)
    {
        firstLevel->UpdateSeating(*this, input, dt);
    }
    if (firstLevel && !firstLevel->seat.facility && ActorActive("player") && !paused && dialogue.empty() && firstLevel->deathTimer <= 0 &&
        firstLevel->stats.health > 0)
        firstLevel->HandleInventoryInput(*this, input);
    else if (firstLevel)
        firstLevel->dragSlot = -1;
    bool canAct =
        ActorActive("player") && !paused && dialogue.empty() && (!firstLevel || firstLevel->deathTimer <= 0);
    canAct = canAct && (!firstLevel || (!firstLevel->intro.speaking && !journal &&
                                        firstLevel->humanInteractionTarget.empty() && !firstLevel->seat.facility &&
                                        firstLevel->openVillageChest.empty()));
    const bool narrationMovement = firstLevel && firstLevel->intro.speaking && !paused &&
                                   ActorActive("player") && firstLevel->deathTimer <= 0;
    if (!canAct && !narrationMovement)
        giraffe.Cancel();
    if (input.pointerCancelled || input.pressed[27] || paused || !ActorActive("player") ||
        (firstLevel && firstLevel->deathTimer > 0))
    {
        giraffe.Cancel();
        neckAction.Reset();
    }
    const bool hoverWorld = canAct && firstLevel && input.pointerValid && !input.pointerCancelled &&
                            !input.pressed[27] && firstLevel->CanShowWorldHover(input);
    travelHatchHovered = false;
    if (hoverWorld && firstLevel->HasBaseCamp())
    {
        const Vec3 offset = input.cursorWorld - firstLevel->TravelHatch(player);
        travelHatchHovered = std::abs(offset.x) <= 1.35f && std::abs(offset.z) <= 1.45f;
    }

    if (!hoverWorld)
    {
        hoveredTarget = {};
        hoverUpdateDelay = 0.f;
    }
    else
    {
        hoverUpdateDelay -= dt;
        if (hoverUpdateDelay <= 0.f)
        {
            hoveredTarget = PickClickTarget(input.cursorWorld, true);
            if (hoveredTarget.name.empty())
            {
                for (const auto& village : firstLevel->settlements)
                {
                    const auto id = village.Id(firstLevel->seed);
                    if (Distance(input.cursorWorld, village.plaza) < 1.3f)
                    {
                        hoveredTarget = {id + "/treasury", village.plaza, village.plaza + Vec3{0, .7f, 0},
                                         NeckAction::Gather, "R · 마을 금고 확인"};
                        break;
                    }
                }
            }
            hoverUpdateDelay = .08f;
        }
    }
    if (canAct && !input.pressed[27] && input.moveClicked && input.pointerValid)
    {
        const auto picked = PickClickTarget(input.moveTarget);
        const auto& selected = picked.name;
        const auto target = picked.position;
        const auto kind = picked.action;
        const bool weaponRequested = firstLevel && IsCraftedWeapon(firstLevel->inventory.Tool()) &&
                                     firstLevel->CanShowWorldHover(input) &&
                                     ((!selected.empty() && kind == NeckAction::Attack) || input.sprintHeld);
        if (weaponRequested)
        {
            input.moveClicked = false;
            giraffe.Cancel();
            firstLevel->StartCraftedAttack(*this,
                !selected.empty() && kind == NeckAction::Attack ? target : input.moveTarget);
        }
        else if (!selected.empty())
        {
            input.moveClicked = false;
            giraffe.Cancel();
            Vec3 aim = target - player;
            float facing = Distance(aim, {}) > .001f ? std::atan2(aim.x, aim.z) : yaw;
            Transform predicted;
            predicted.position = player;
            predicted.yaw = facing;
            Vec3 head = SceneMatrix::FromTransform(predicted).Point(NeckActionComponent::PeakOffset());
            const bool tailGather = kind == NeckAction::Gather;
            bool tailInReach = true;
            if (tailGather)
            {
                // The gathering pose keeps the tail in place when it carries a light.
                const Vec3 delta = target - player;
                tailInReach = ActorActive("player/tail") &&
                              std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z) <= 5.f;
                head = target;
            }
            bool resourceSelected = false;
            bool resourceReachable = false;
            ResourceItem harvestedItem = ResourceItem::Count;
            if (firstLevel)
                for (const auto& chunk : firstLevel->infiniteWorld.Chunks())
                    for (const auto& resource : chunk.second.resources)
                        if (selected == resource.id)
                        {
                            resourceSelected = true;
                            harvestedItem = resource.harvest.Item();
                            resourceReachable =
                                firstLevel->infiniteWorld.CanHarvest(resource, player, head, scene);
                        }
            if (firstLevel)
                for (size_t i = 0; i < firstLevel->resources.size(); ++i)
                    if (selected == "resource/" + std::to_string(i))
                    {
                        resourceSelected = true;
                        harvestedItem = firstLevel->resources[i].Item();
                        resourceReachable = firstLevel->CanHarvest(firstLevel->resources[i], player, head);
                        break;
                    }
            const bool dismantling = selected.compare(0, 5, "home/") == 0;
            const bool rightHandTool =
                firstLevel &&
                (dismantling ||
                 (harvestedItem == ResourceItem::Wood && firstLevel->inventory.Equipped(ResourceItem::Axe)) ||
                 (harvestedItem == ResourceItem::Stone &&
                  firstLevel->inventory.Equipped(ResourceItem::Pickaxe)));
            if (rightHandTool)
            {
                const auto delta = target - player;
                tailInReach = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z) <= 5.f;
            }
            if (tailInReach &&
                (dismantling || (resourceSelected ? resourceReachable
                                  : (NeckActionComponent::Overlaps(
                                         head,
                                         target + Vec3{0, kind == NeckAction::Attack ? 1.3f : .7f, 0}) &&
                                     GiraffeController::ClearPath(*this, player, target)))) &&
                (tailGather ? neckAction.StartTailGather(facing, selected, head, rightHandTool)
                            : neckAction.Start(kind, facing, selected)))
                yaw = facing;
        }
    }
    if (ActorActive("player"))
        UpdateGameplay(dt, input);
    else
        input.Consume();
    bool enabled = ActorActive("player") && !paused &&
                   (!firstLevel || (firstLevel->deathTimer <= 0 && !firstLevel->intro.speaking && !journal &&
                                    firstLevel->humanInteractionTarget.empty() && !firstLevel->seat.facility));
    if (!enabled)
    {
        if (!firstLevel || !firstLevel->intro.speaking || paused || firstLevel->deathTimer > 0)
        {
            giraffe.Cancel();
        }
        neckAction.Reset();
    }
    bool strike = enabled && neckAction.Update(dt);
    SynchronizeScene(false);
    const Actor* headActor = scene.Find("player/action/contact");
    if (strike && dialogue.empty() && headActor && scene.IsActive(headActor->Id()) &&
        (!neckAction.TailGathering() || ActorActive("player/tail")))
    {
        Vec3 head = neckAction.HeadPosition(scene);
        if (firstLevel)
            firstLevel->ResolveNeckHit(*this, head, neckAction.Action());
        else if (neckAction.Action() == NeckAction::Gather)
        {
            if (neckAction.Target() == "resin" && !hasResin && ActorActive("resin") &&
                NeckActionComponent::Overlaps(head, resin) &&
                GiraffeController::ClearPath(*this, player, resin))
            {
                Interact(100);
                Profiler::Add(PerfCounter::NeckHits);
            }
            else if (neckAction.Target() == "stone" && !hasStone && ActorActive("stone") &&
                     NeckActionComponent::Overlaps(head, stone) &&
                     GiraffeController::ClearPath(*this, player, stone))
            {
                Interact(101);
                Profiler::Add(PerfCounter::NeckHits);
            }
        }
    }
}
} // namespace tutorial
