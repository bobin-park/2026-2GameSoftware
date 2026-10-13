#include "stdafx.h"
#include "DrawCallCounter.h"
#include "Renderer.h"
#include "FirstLevel.h"
#include "KoreanText.h"
#include "ActorUI.h"
#include "UIRenderQueue.h"
#include "GpuProfiler.h"
#include "TimeWeatherManager.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
void Geometry::Append(const Geometry& model,
                      Vec3 position,
                      float size,
                      float yaw,
                      float phase,
                      int animationKind)
{
    ActorGeometryScope actor(*this, "", position);
    if (instanceQueue && scene)
    {
        if (scene->IsVisible(captureActor))
        {
            Transform source;
            source.position = captureOrigin;
            source.yaw = captureYaw;
            SceneMatrix inverse;
            if (SceneMatrix::FromTransform(source).Inverse(inverse))
            {
                Transform placement;
                placement.position = position;
                placement.scale = {size, size, size};
                placement.yaw = yaw;
                instanceQueue->Submit(model,
                                      scene->WorldMatrix(captureActor) * inverse *
                                          SceneMatrix::FromTransform(placement),
                                      phase,
                                      animationKind,
                                      instanceTint);
            }
        }
        return;
    }
    const float cosine = std::cos(yaw);
    const float sine = std::sin(yaw);
    const float stride = std::sin(phase) * .21f;
    vertices.reserve(vertices.size() + model.vertices.size());

    for (Vertex vertex : model.vertices)
    {
        Vec3 p = vertex.position;
        if (animationKind != 0)
        {
            float legHeight = animationKind == 2 ? .96f : .62f;
            bool leg = p.y < legHeight && std::abs(p.x) < .42f;
            bool arm = std::abs(p.x) > .45f && p.y > .64f && p.y < 1.45f;
            if (leg || arm)
                p.z += (p.x < 0 ? 1.f : -1.f) * stride * (arm ? -1.f : 1.f);
        }

        p = p * size;
        vertex.position = position + Vec3{cosine * p.x + sine * p.z, p.y, -sine * p.x + cosine * p.z};
        const Vec3 normal = vertex.normal;
        vertex.normal = {cosine * normal.x + sine * normal.z, normal.y, -sine * normal.x + cosine * normal.z};
        vertices.push_back(vertex);
    }
}

void Renderer::Animal(Geometry& mesh,
                      Vec3 position,
                      float size,
                      int species,
                      Color coat,
                      Color shirt,
                      float phase,
                      float yaw)
{
    const std::array<float, 7> key = {float(species), coat.r, coat.g, coat.b, shirt.r, shirt.g, shirt.b};
    auto found = animalModels.find(key);
    if (found == animalModels.end())
    {
        Geometry model;
        BuildAnimal(model, {}, 1, species, coat, shirt, 0, 0);
        found = animalModels.emplace(key, std::move(model)).first;
    }

    mesh.Append(found->second, position, size, yaw, phase, 1);
}

void Renderer::Human(Geometry& mesh, const HumanMonster& monster)
{
    if (humanModel.vertices.empty())
    {
        HumanMonster bindPose;
        BuildHuman(humanModel, bindPose);
    }

    mesh.Append(humanModel, monster.position, 1, monster.yaw, monster.animationPhase, 2);
}

void Renderer::Giraffe(const World& world)
{
    auto model = modelCache.Get(ModelKind::BipedGiraffe);
    auto& mesh = dynamic;
    // Retain the player root in Geometry's lifetime tracking even though only parts draw.
    {
        ActorGeometryScope root(mesh, "player", world.player, world.yaw);
    }
    mesh.instanceTint =
        world.firstLevel && world.firstLevel->hurtVisual > 0 ? Color{1, .35f, .3f} : Color{-1, -1, -1};
    auto part = [&](const char* name, const char* parent, const Geometry& geometry)
    {
        ActorGeometryScope actor(mesh, name, {}, 0, parent);
        mesh.Append(geometry, {});
    };
    part("player/giraffe/body", "player", *model->body);
    part("player/giraffe/left_leg", "player", *model->leg);
    part("player/giraffe/right_leg", "player", *model->leg);
    part("player/giraffe/neck", "player", *model->neck);
    part("player/giraffe/head", "player/giraffe/neck", *model->head);
    mesh.instanceTint = {-1, -1, -1};
}

void Renderer::RebuildScenery(World& world)
{
    CpuScope scope(CpuMetric::StaticGeometry);
    world.SynchronizeScene(false);
    scenery.BeginScene(world.scene, "scenery");
    if (world.firstLevel)
        BuildFirstLevel(*world.firstLevel);
    else
        BuildVillage(world);

    scenery.EndScene();
    renderedRevision = world.sceneRevision;
}

void Renderer::BuildFirstLevel(const FirstLevel& level)
{
    if (rockModel.vertices.empty())
    {
        rockModel.Box({0, .7f, 0}, {3.95f, 1.4f, 3.95f}, {.48f, .51f, .43f}, 5);
        rockModel.Ellipsoid({0, 1.35f, 0}, {1.9f, .7f, 1.9f}, {.44f, .52f, .34f}, 10, 6, 4);

        treeModel.Box({0, 1.7f, 0}, {.5f, 3.4f, .5f}, {.37f, .27f, .17f}, 7);
        treeModel.Ellipsoid({0, 3.7f, 0}, {1.6f, 1.8f, 1.6f}, {.29f, .48f, .31f}, 12, 8, 2);

        for (int z = 0; z < 8; ++z)
        {
            for (int x = 0; x < 8; ++x)
            {
                Vec3 p{-2.f + x * .5f, .16f, -2.f + z * .5f};
                waterModel.Triangle(p, p + Vec3{0, 0, .5f}, p + Vec3{.5f, 0, .5f}, {.15f, .5f, .6f}, 11);
                waterModel.Triangle(p, p + Vec3{.5f, 0, .5f}, p + Vec3{.5f, 0, 0}, {.15f, .5f, .6f}, 11);
            }
        }

        campModel.Disc({0, .04f, 0}, 1, 1, {.43f, .4f, .34f}, 5);
        campModel.Box({0, .2f, 0}, {1.3f, .3f, .3f}, {.35f, .2f, .1f}, 7);
        campModel.Box({0, .25f, 0}, {.3f, .3f, 1.3f}, {.35f, .2f, .1f}, 7);
        campModel.Ellipsoid({0, .9f, 0}, {.45f, .85f, .45f}, {1, .52f, .12f}, 12, 10, 12);
    }

    if (villageHouseModel.vertices.empty())
    {
        villageHouseModel.Box({0, 1.6f, 0}, {3.8f, 3.2f, 3.8f}, {.88f, .77f, .55f}, 6);
        villageHouseModel.Roof({0, 3.2f, 0}, 4.4f, 4.4f, 1.4f, {.65f, .38f, .26f});
        villageHouseModel.Box({0, .95f, 1.93f}, {.9f, 1.9f, .12f}, {.38f, .24f, .15f}, 7);
        for (float x : {-1.2f, 1.2f})
        {
            villageHouseModel.Box({x, 1.9f, 1.93f}, {.75f, .85f, .12f}, {1, .79f, .35f}, 10);
            villageHouseModel.Box({x, 1.43f, 2}, {1, .12f, .3f}, {.38f, .24f, .15f}, 7);
        }
    }

    scenery.vertices.clear();
    scenery.Box({0, -.6f, 0}, {120, 1, 120}, {.35f, .5f, .28f}, 4);
    for (int i = 0; i < FirstLevel::CellCount; ++i)
    {
        if (level.cells[i] == 3)
            continue;
        Vec3 center = level.CellCenter(i);
        ActorGeometryScope actor(scenery, "cell/" + std::to_string(i), center);
        if (level.cells[i] == 0)
        {
            Color ground = level.layers[i] == WorldLayer::Village     ? Color{.52f, .57f, .34f}
                           : level.layers[i] == WorldLayer::Riverside ? Color{.61f, .58f, .40f}
                                                                      : Color{.29f, .42f, .27f};
            scenery.Box(center + Vec3{0, -.04f, 0}, {4, .04f, 4}, ground, 4);
        }
        else if (level.cells[i] == 1)
        {
            scenery.Append(rockModel, center);
            if (i % 3 == 0)
                scenery.Append(treeModel, center + Vec3{0, 1.5f, 0});
        }
        else if (level.cells[i] == 2)
        {
            scenery.Append(waterModel, center);
        }
    }

    scenery.Disc({0, .025f, 0}, 23, 23, {.6f, .61f, .38f}, 4);
    scenery.Box({0, .035f, 0}, {3, .02f, 44}, {.68f, .59f, .42f}, 9);
    for (float z : {-4.f, 4.f, 12.f})
        scenery.Box({0, .035f, z}, {36, .02f, 2.5f}, {.68f, .59f, .42f}, 9);
    scenery.Disc({0, .06f, 0}, 6, 6, {.65f, .63f, .52f}, 5);
    size_t houseIndex = 0;
    for (const auto& house : level.houses)
    {
        ActorGeometryScope actor(scenery, "house/" + std::to_string(houseIndex++), house.position);
        scenery.Append(villageHouseModel, house.position);
    }
    scenery.Append(campModel, {-4, 0, 0});
    for (size_t i = 0; i < level.resources.size(); ++i)
    {
        if (level.resources[i].Item() != ResourceItem::Banana &&
            level.resources[i].Item() != ResourceItem::Coconut)
            continue;
        Vec3 base = level.resources[i].position;
        base.y = 0;
        ActorGeometryScope tree(scenery, "resource_tree/" + std::to_string(i), base);
        scenery.Append(treeModel, base);
    }
}

void Renderer::RenderFirstLevelActors(const World& world)
{
    const FirstLevel& level = *world.firstLevel;
    Profiler::Set(PerfCounter::WorldSeed, level.seed);
    Profiler::Set(PerfCounter::Residents, level.residents.size());
    Profiler::Set(PerfCounter::Enemies, level.enemies.size());
    Profiler::Set(PerfCounter::Loot, level.loot.size());
    auto& mesh = dynamic;
    if (streamGroundModel.vertices.empty())
        streamGroundModel.Box({0, -.04f, 0}, {4, .04f, 4}, {.31f, .43f, .28f}, 4);
    if (resourceModels[0].vertices.empty())
    {
        resourceModels[0].Ellipsoid({}, {.65f, .2f, .25f}, {1, .85f, .12f}, 10, 6);
        resourceModels[1].Ellipsoid({}, {.42f, .42f, .42f}, {.65f, .39f, .17f}, 10, 6);
        resourceModels[2].Ellipsoid({0, .45f, 0}, {.25f, .7f, .25f}, {.18f, .65f, .35f}, 10, 6);
        resourceModels[3].Ellipsoid({0, .4f, 0}, {.4f, .6f, .4f}, {.38f, .3f, .16f}, 10, 6);
    }
    for (const auto& entry : level.infiniteWorld.Chunks())
    {
        const auto& chunk = entry.second;
        {
            ActorGeometryScope ground(mesh, chunk.id, {});
            mesh.instanceTint = chunk.groundColor;
            for (Vec3 tile : chunk.tiles)
                mesh.Append(streamGroundModel, tile);
            mesh.instanceTint = {-1, -1, -1};
        }
        for (const auto& npc : chunk.humans)
        {
            ActorGeometryScope actor(mesh, npc.id, npc.position, npc.yaw, chunk.id);
            if (npc.health <= 0)
                continue;
            HumanMonster appearance;
            appearance.position = npc.position;
            appearance.yaw = npc.yaw;
            appearance.animationPhase = npc.animationPhase;
            mesh.instanceTint = npc.state == HumanState::Flee   ? Color{1, .8f, .25f}
                                : npc.role == HumanRole::Hunter ? Color{.9f, .45f, .35f}
                                                                : Color{.4f, .8f, .65f};
            Human(mesh, appearance);
            mesh.instanceTint = {-1, -1, -1};
        }
        for (const auto& resource : chunk.resources)
        {
            ActorGeometryScope actor(mesh, resource.id, resource.harvest.position, 0, chunk.id);
            if (resource.harvest.Depleted())
                continue;
            Vec3 base = resource.harvest.position;
            base.y = 0;
            if (resource.kind == BasicResourceKind::Rock)
                mesh.Append(rockModel, base, .35f);
            else
            {
                mesh.Append(treeModel, base, .65f);
                if (resource.kind == BasicResourceKind::FruitTree)
                    mesh.Append(resourceModels[0], resource.harvest.position);
            }
        }
    }
    for (size_t i = 0; i < level.resources.size(); ++i)
    {
        const auto& resource = level.resources[i];
        ActorGeometryScope actor(mesh, "resource/" + std::to_string(i), resource.position);
        if (!resource.Depleted())
        {
            if (resource.Item() == ResourceItem::Stone)
            {
                mesh.Append(rockModel, resource.position - Vec3{0, resource.position.y, 0}, .35f);
            }
            else if (resource.Item() == ResourceItem::Wood)
            {
                mesh.Append(treeModel, resource.position - Vec3{0, resource.position.y, 0}, .5f);
            }
            else
            {
                mesh.Append(resourceModels[static_cast<size_t>(resource.Item())], resource.position);
            }
        }
    }
    size_t residentIndex = 0;
    for (const auto& resident : level.residents)
    {
        ActorGeometryScope actor(mesh, "resident/" + std::to_string(residentIndex++), resident.position);
        Animal(mesh,
               resident.position,
               resident.size,
               resident.species,
               resident.coat,
               resident.shirt,
               resident.wander ? world.time * 2.f : 0,
               0);
    }
    {
        ActorGeometryScope actor(mesh, "resident/0/marker", level.GuidePosition(), 0, "resident/0");
        mesh.Ellipsoid(level.GuidePosition() + Vec3{0, 4, 0}, {.18f, .3f, .18f}, {1, .85f, .25f}, 6, 4, 3);
    }
    if (level.errandActive)
    {
        for (size_t i = 0; i < level.herbSites.size(); ++i)
        {
            if (!level.herbsCollected[i])
            {
                ActorGeometryScope actor(mesh, "herb/" + std::to_string(i), level.herbSites[i]);
                mesh.Append(treeModel, level.herbSites[i], .22f);
                mesh.Ellipsoid(level.herbSites[i] + Vec3{0, 1.3f, 0},
                               {.15f, .2f, .15f},
                               {1, .85f, .25f},
                               6,
                               4,
                               3);
            }
        }
    }

    if (welcomeModels[0].vertices.empty())
    {
        welcomeModels[0].Ellipsoid({0, .7f, 0}, {.4f, .5f, .35f}, {1, .68f, .16f}, 10, 6);
        welcomeModels[1].Ellipsoid({0, .4f, 0}, {.5f, .35f, .45f}, {.72f, .82f, .9f}, 10, 6);
        welcomeModels[2].Disc({0, .1f, 0}, 1.2f, 1.2f, {.52f, .51f, .43f});
        welcomeModels[2].Box({0, 1.7f, 0}, {.32f, 3.4f, .32f}, {.33f, .29f, .22f});
        welcomeModels[2].Box({0, 3.2f, 0}, {1.2f, .12f, 1.2f}, {.32f, .3f, .22f});
        welcomeModels[2].Roof({0, 4.35f, 0}, 1.5f, 1.5f, .65f, {.35f, .42f, .34f});
    }
    {
        ActorGeometryScope actor(mesh, "lantern", {});
        mesh.Append(welcomeModels[2], {});
    }
    if (level.welcomeActive && !level.welcomeResin)
    {
        ActorGeometryScope actor(mesh, "resin", level.welcomeResinPosition);
        mesh.Append(welcomeModels[0], level.welcomeResinPosition);
    }
    if (level.welcomeActive && !level.welcomeStone)
    {
        ActorGeometryScope actor(mesh, "stone", level.welcomeStonePosition);
        mesh.Append(welcomeModels[1], level.welcomeStonePosition);
    }
    Giraffe(world);

    size_t enemyIndex = 0;
    for (const auto& enemy : level.enemies)
    {
        std::string enemyName = "monster/" + std::to_string(enemyIndex++);
        if (enemy.health <= 0)
            continue;
        ActorGeometryScope actor(mesh, enemyName, enemy.actor.position, enemy.actor.yaw);

        size_t start = mesh.vertices.size();
        mesh.instanceTint = enemy.hitFlash > 0 ? Color{1, .78f, .56f} : Color{-1, -1, -1};
        Human(mesh, enemy.actor);
        mesh.instanceTint = {-1, -1, -1};
        if (enemy.hitFlash > 0)
        {
            for (size_t i = start; i < mesh.vertices.size(); ++i)
                mesh.vertices[i].color = {1, .78f, .56f};
        }

        float ratio = float(enemy.health) / enemy.maxHealth;
        mesh.Box(enemy.actor.position + Vec3{0, 3.4f, 0}, {1.4f, .12f, .16f}, {.17f, .12f, .12f});
        mesh.Box(enemy.actor.position + Vec3{(ratio - 1) * .7f, 3.43f, .025f},
                 {1.4f * ratio, .13f, .17f},
                 {.8f, .23f, .17f},
                 3);
    }

    if (lootModel.vertices.empty())
    {
        lootModel.Ellipsoid({0, .35f, 0}, {.36f, .35f, .32f}, {.78f, .58f, .22f});
        lootModel.Box({0, .64f, 0}, {.25f, .15f, .22f}, {.48f, .29f, .12f}, 7);
        lootModel.Ellipsoid({0, .9f, 0}, {.09f, .13f, .09f}, {1, .83f, .25f}, 6, 4, 3);
    }
    for (const auto& bag : level.loot)
    {
        ActorGeometryScope actor(mesh, "loot/" + std::to_string(bag.instance), bag.position);
        mesh.Append(lootModel, bag.position);
    }

    if (level.attackVisual > 0)
    {
        if (attackModel.vertices.empty())
        {
            for (int i = 0; i < 12; ++i)
            {
                float a = -1.4f + i * 2.8f / 12, b = -1.4f + (i + 1) * 2.8f / 12;
                Vec3 p{std::sin(a) * 2.7f, .8f, std::cos(a) * 2.7f};
                Vec3 q{std::sin(b) * 2.7f, .8f, std::cos(b) * 2.7f};
                attackModel.Triangle(p, q, {q.x * .7f, .8f, q.z * .7f}, {1, .84f, .48f}, 3);
                attackModel.Triangle(p,
                                     {q.x * .7f, .8f, q.z * .7f},
                                     {p.x * .7f, .8f, p.z * .7f},
                                     {1, .84f, .48f},
                                     3);
            }
        }
        ActorGeometryScope actor(mesh, "player/attack", world.player, world.yaw, "player");
        mesh.Append(attackModel, world.player, 1, world.yaw);
    }
}

namespace
{
void Card(float x, float y, float width, float height, Color color, float alpha = .95f)
{
    ActorUIScope actor;
    if (actor.Visible())
        ui::Quad(x, y, width, height, color, alpha);
}

void Label(float x, float y, const std::string& value, int size = 19, Color color = {.96f, .91f, .78f})
{
    ActorUIScope actor;
    if (actor.Visible())
        text::Draw(x, y, value, color, size);
}

void ItemIcon(float x, float y, ResourceItem item, bool owned)
{
    ActorUIScope actor;
    if (!actor.Visible() || item == ResourceItem::Count)
        return;
    float alpha = owned ? 1.f : .3f;
    auto rect = [&](float dx, float dy, float w, float h, Color color)
    {
        ui::Quad(x + dx, y + dy, w, h, color, alpha);
    };
    Color metal{.65f, .75f, .78f}, wood{.65f, .4f, .2f};
    switch (item)
    {
    case ResourceItem::Pickaxe:
    case ResourceItem::Axe:
        rect(13, 4, 5, 27, wood);
        rect(item == ResourceItem::Axe ? 15.f : 2.f, 3, item == ResourceItem::Axe ? 15.f : 28.f, 8, metal);
        break;
    case ResourceItem::WinterCoat:
        rect(8, 6, 18, 24, {.65f, .35f, .65f});
        rect(1, 6, 6, 16, {.65f, .35f, .65f});
        rect(27, 6, 6, 16, {.65f, .35f, .65f});
        rect(15, 6, 3, 24, {.95f, .9f, .75f});
        break;
    case ResourceItem::Umbrella:
        rect(14, 10, 3, 21, wood);
        rect(3, 6, 26, 9, {.3f, .7f, .9f});
        rect(9, 2, 14, 5, {.3f, .7f, .9f});
        break;
    case ResourceItem::IceBag:
        rect(5, 7, 24, 24, {.25f, .7f, .85f});
        rect(12, 2, 10, 6, metal);
        rect(10, 12, 6, 6, {.9f, 1, 1});
        rect(19, 20, 6, 6, {.9f, 1, 1});
        break;
    case ResourceItem::Wood:
        rect(4, 8, 26, 9, wood);
        rect(7, 20, 22, 9, wood);
        break;
    case ResourceItem::Stone:
        rect(4, 13, 27, 17, metal);
        rect(10, 6, 16, 8, metal);
        break;
    case ResourceItem::ClimateHerb:
    case ResourceItem::Seaweed:
        for (int i = 0; i < 3; ++i)
            rect(5.f + i * 9, 5.f + i * 3, 5, 23.f - i * 3, {.2f, .75f, .4f});
        break;
    default:
        rect(6, 8, 23, 20, item == ResourceItem::Banana ? Color{1, .8f, .15f} : wood);
        rect(10, 4, 14, 5, item == ResourceItem::Snail ? metal : Color{.3f, .65f, .25f});
        break;
    }
}

void InventorySlotUI(const Inventory& inventory, int index, float x, float y, const std::string& key)
{
    const auto& slot = inventory.At(index);
    Card(x, y, 74, 64, inventory.SelectedIndex() == index ? Color{.7f, .6f, .2f} : Color{.13f, .23f, .2f});
    ItemIcon(x + 20, y + 2, slot.item, slot.count > 0);
    Label(x + 3, y + 14, key, 11);
    if (slot.count == 0)
        return;
    Label(x + 4, y + 55, HarvestableObject::Name(slot.item), 12);
    if (Inventory::StackLimit(slot.item) > 1)
        Label(x + 49, y + 29, std::to_string(slot.count), 12);
    if (inventory.WornIndex() == index)
        Label(x + 39, y + 14, "착용", 11);
    int maximum = Inventory::MaxDurability(slot.item);
    if (maximum > 0)
    {
        float ratio = std::max(0.f, std::min(1.f, float(slot.durability) / maximum));
        Color color = ratio > .5f    ? Color{.25f, .85f, .3f}
                      : ratio > .25f ? Color{1, .8f, .15f}
                                     : Color{.95f, .2f, .15f};
        Card(x + 9, y + 35, 56, 4, {.06f, .07f, .05f}, 1);
        Card(x + 9, y + 35, 56 * ratio, 4, color, 1);
    }
}

void TemperatureBar(const StatComponent& stats, float x, float y, float width)
{
    double temperature = stats.Temperature();
    Color color = temperature <= 10   ? Color{.2f, .55f, 1.f}
                  : temperature >= 40 ? Color{1.f, .2f, .15f}
                                      : Color{1.f, .9f, .1f};
    float ratio = std::max(0.f, std::min(1.f, float(temperature / 45)));
    Label(x, y + 8, "체온", 11, color);
    Card(x + 34, y, width - 34, 8, {.07f, .1f, .08f}, 1);
    Card(x + 34, y, (width - 34) * ratio, 8, color, 1);
}

void GiraffePortrait(float x, float y)
{
    // Original code-native image: a single UI Actor, no extra render target or model creation.
    ActorUIScope actor;
    if (!actor.Visible())
        return;
    auto rect = [&](float dx, float dy, float w, float h, Color color)
    {
        ui::Quad(x + dx, y + dy, w, h, color);
    };
    Color gold{.9f, .67f, .3f}, brown{.42f, .25f, .13f};
    rect(32, 120, 53, 54, gold);
    rect(45, 39, 22, 87, gold);
    rect(33, 20, 52, 29, gold);
    rect(76, 31, 23, 19, {.96f, .79f, .47f});
    rect(28, 16, 14, 9, gold);
    rect(46, 2, 5, 20, brown);
    rect(64, 2, 5, 20, brown);
    rect(71, 26, 5, 5, {.06f, .08f, .07f});
    rect(35, 174, 16, 41, gold);
    rect(67, 174, 16, 41, gold);
    rect(31, 211, 21, 8, brown);
    rect(65, 211, 21, 8, brown);
    rect(21, 124, 11, 40, gold);
    rect(85, 124, 11, 40, gold);
    for (int i = 0; i < 4; ++i)
        rect(47 + (i % 2) * 9.f, 54 + i * 17.f, 9, 9, brown);
    rect(41, 132, 12, 12, brown);
    rect(66, 149, 12, 12, brown);
}
} // namespace

void Renderer::FirstLevelHUD(const World& world)
{
    const FirstLevel& level = *world.firstLevel;
    const PlayerStats& stats = level.stats;
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, 1280, 800, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    Card(24, 24, 630, 175, {.12f, .2f, .18f});
    Label(44, 57, "첫 레벨 — 이웃과 함께", 26);
    Label(44, 87, level.Objective(), 18);
    Label(44,
          117,
          "레벨 " + std::to_string(stats.level) + "   체력 " + std::to_string(stats.health) + "/" +
              std::to_string(stats.MaxHealth()));
    Card(44, 124, 280, 10, {.2f, .14f, .12f});
    Card(44, 124, 280.f * stats.health / stats.MaxHealth(), 10, {.66f, .3f, .22f});
    Label(44,
          155,
          "경험치 " + std::to_string(stats.experience) + "/" + std::to_string(stats.RequiredExperience()) +
              "   생활 의뢰 " + std::to_string(level.errandsCompleted),
          17);
    float experienceRatio =
        stats.RequiredExperience() > 0
            ? std::max(0.f, std::min(1.f, float(stats.experience) / stats.RequiredExperience()))
            : 1.f;
    Card(44, 162, 280, 8, {.07f, .1f, .08f}, 1);
    Card(44, 162, 280 * experienceRatio, 8, {.35f, .85f, .3f}, 1);
    TemperatureBar(stats, 44, 181, 280);
    Label(360, 132, "공격 " + std::to_string(stats.Attack()) + " / 방어 " + std::to_string(stats.Defense()));
    Label(360, 166, "회복약 " + std::to_string(stats.potions) + " / 금화 " + std::to_string(stats.gold), 17);

    Card(1020, 24, 236, 262, {.12f, .2f, .18f});
    Label(1032, 48, "주변 지도 · 플레이어 중심", 15);
    constexpr float mapX = 1038, mapY = 60, mapSize = 200, mapScale = 2;
    const float left = world.player.x - mapSize / (2 * mapScale);
    const float top = world.player.z - mapSize / (2 * mapScale);

    // Clip in logical UI coordinates before batching; no extra GL scissor/draw passes.
    auto mapQuad = [&](float x, float y, float width, float height, Color color)
    {
        float x0 = std::max(mapX, x);
        float y0 = std::max(mapY, y);
        float x1 = std::min(mapX + mapSize, x + width);
        float y1 = std::min(mapY + mapSize, y + height);
        ui::Quad(x0, y0, x1 - x0, y1 - y0, color);
    };
    {
        ActorUIScope actor;
        if (actor.Visible())
        {
            const Color colors[] = {{.4f, .52f, .32f},
                                    {.24f, .28f, .23f},
                                    {.2f, .48f, .6f},
                                    {.7f, .4f, .25f}};
            int firstX = int(std::floor((left + FirstLevel::HalfSize) / FirstLevel::CellSize));
            int firstZ = int(std::floor((top + FirstLevel::HalfSize) / FirstLevel::CellSize));
            // At most 26x26 visible cells regardless of the explored world size.
            constexpr int visibleSide = 26;
            for (int z = 0; z < visibleSide; ++z)
            {
                for (int x = 0; x < visibleSide; ++x)
                {
                    Vec3 center{-FirstLevel::HalfSize + (firstX + x + .5f) * FirstLevel::CellSize,
                                0,
                                -FirstLevel::HalfSize + (firstZ + z + .5f) * FirstLevel::CellSize};
                    Color color{.09f, .13f, .12f}; // Unloaded terrain stays unknown.
                    int index = level.CellIndex(center);
                    if (index >= 0)
                        color = colors[std::min<int>(3, level.cells[index])];
                    else
                    {
                        const auto& chunks = level.infiniteWorld.Chunks();
                        auto chunk = chunks.find(InfiniteWorldManager::Coordinate(center));
                        if (chunk != chunks.end())
                            color = chunk->second.groundColor;
                    }
                    mapQuad(mapX + (center.x - FirstLevel::CellSize * .5f - left) * mapScale,
                            mapY + (center.z - FirstLevel::CellSize * .5f - top) * mapScale,
                            FirstLevel::CellSize * mapScale,
                            FirstLevel::CellSize * mapScale,
                            color);
                }
            }
        }
    }

    auto marker = [&](Vec3 p, Color color, float size)
    {
        ActorUIScope actor;
        if (actor.Visible())
            mapQuad(mapX + (p.x - left) * mapScale - size * .5f,
                    mapY + (p.z - top) * mapScale - size * .5f,
                    size,
                    size,
                    color);
    };
    for (const auto& resident : level.residents)
        marker(resident.position, {.9f, .8f, .65f}, 3);
    marker(level.intro.Active() || (level.welcomeActive && !level.welcomeComplete)
               ? level.TutorialGoal(world.player)
               : level.GuidePosition(),
           {.65f, .85f, .95f},
           7);
    if (level.errandActive)
        for (size_t i = 0; i < level.herbSites.size(); ++i)
            if (!level.herbsCollected[i])
                marker(level.herbSites[i], {1, .85f, .15f}, 5);
    for (const auto& enemy : level.enemies)
        if (enemy.health > 0)
            marker(enemy.actor.position, {1, .3f, .2f}, 4);
    for (const auto& bag : level.loot)
        marker(bag.position, {1, .8f, .15f}, 3);
    for (const auto& resource : level.resources)
        if (!resource.Depleted())
            marker(resource.position, {.4f, 1, .5f}, 5);
    for (const auto& chunk : level.infiniteWorld.Chunks())
        for (const auto& resource : chunk.second.resources)
            if (!resource.harvest.Depleted())
                marker(resource.harvest.position, {.4f, 1, .5f}, 4);
    marker(world.player, {1, 1, 1}, 5);
    for (const auto& chunk : level.infiniteWorld.Chunks())
        for (const auto& npc : chunk.second.humans)
            if (npc.health > 0)
                marker(npc.position,
                       npc.role == HumanRole::Hunter ? Color{1, .3f, .2f} : Color{.3f, .85f, 1},
                       4);
    Label(1032, 278, "씨앗 " + std::to_string(level.seed), 14);
    const auto& weather = TimeWeatherManager::Instance().State();
    Card(665, 24, 343, 106, {.12f, .2f, .18f});
    Label(679, 50, world.Region(), 17);
    Label(679,
          78,
          std::string(TimeWeatherManager::SeasonName(weather.season)) + " · " +
              TimeWeatherManager::WeatherName(weather.weather) + " · " +
              std::to_string(static_cast<int>(weather.temperatureCelsius)) + "°C",
          17);
    int hour = static_cast<int>(weather.hour);
    int minute = static_cast<int>((weather.hour - hour) * 60);
    Label(679,
          106,
          std::to_string(weather.dayOfYear + 1) + "일 " + std::to_string(hour) + ":" +
              (minute < 10 ? "0" : "") + std::to_string(minute) + (weather.isNight ? " 밤" : " 낮"),
          17);

    if (world.journal)
    {
        Card(170, 195, 1010, 367, {.08f, .16f, .14f}, 1);
        Label(194, 229, "플레이어 정보", 23);
        Card(195, 244, 300, 232, {.15f, .24f, .22f}, 1);
        GiraffePortrait(290, 250);
        Label(205,
              499,
              "레벨 " + std::to_string(stats.level) + " / HP " + std::to_string(stats.health) + "/" +
                  std::to_string(stats.MaxHealth()),
              17);
        Card(205, 507, 278, 8, {.07f, .1f, .08f}, 1);
        int requiredExperience = stats.RequiredExperience();
        float xp = requiredExperience > 0
                       ? std::max(0.f, std::min(1.f, float(stats.experience) / requiredExperience))
                       : 1.f;
        Card(205, 507, 278 * xp, 8, {.35f, .85f, .3f}, 1);
        Label(205,
              534,
              requiredExperience > 0
                  ? "EXP " + std::to_string(stats.experience) + "/" + std::to_string(requiredExperience)
                  : "최대 레벨 달성",
              16);
        TemperatureBar(stats, 205, 546, 278);
        Label(540, 229, "인벤토리 24칸 / 클릭 선택·사용 / Tab·ESC 닫기", 19);
        Label(540, 252, "음식·재료 최대 64개 / 장비 1개 1칸 / 내구도 0이면 파손", 15);
        for (int i = 0; i < Inventory::Capacity; ++i)
            InventorySlotUI(level.inventory,
                            i,
                            float(InventoryUILayout::GridLeft + (i % 8) * InventoryUILayout::GridCell),
                            float(InventoryUILayout::GridTop + (i / 8) * InventoryUILayout::GridCell),
                            std::to_string(i + 1));
        int selectedIndex = level.inventory.SelectedIndex();
        const auto& selectedSlot = level.inventory.At(selectedIndex);
        if (selectedSlot.count > 0)
            Label(540,
                  531,
                  std::string("선택: ") + HarvestableObject::Name(selectedSlot.item) + " / 수량 " +
                      std::to_string(selectedSlot.count) + " / 내구도 " +
                      std::to_string(selectedSlot.durability) + "/" +
                      std::to_string(Inventory::MaxDurability(selectedSlot.item)),
                  15);
        Label(540, 552, "시간은 계속 흐릅니다 / B: 하단 8칸 페이지 전환 / C: 제작", 14);
    }

    if (!world.journal)
    {
        Card(24, 205, 720, 65, {.12f, .2f, .18f});
        Label(44,
              231,
              level.intro.Active() ? "박박사 안내: E 확인 / H 다시 보기 / 파란 표식 목표 / G 선물"
                                   : "E 생활 의뢰 / F 숲길 의뢰 / G 주민 선물 확인·전달",
              17);
        Label(44, 255, "초록 지도 표식: 나무·수중 자원 / 가까이서 자원 클릭 → 목 채집·경험치", 16);
    }
    Card(665, 137, 343, 48, {.12f, .2f, .18f});
    Label(679,
          167,
          "좌표 " + std::to_string(int(world.player.x)) + ", " + std::to_string(int(world.player.z)) +
              " / 청크 " + std::to_string(level.infiniteWorld.Chunks().size()),
          15);

    if (level.noticeTimer > 0)
    {
        Card(24, 572, 1232, 40, {.12f, .2f, .18f});
        Label(44, 598, level.notice, 17);
    }
    Label(328,
          640,
          "1~8 선택·사용 / B 가방 " + std::to_string(level.inventoryPage + 1) +
              "/3쪽 / C 제작 / 생존용품 1개 착용",
          15);
    for (int slot = 0; slot < 8; ++slot)
        InventorySlotUI(level.inventory,
                        level.inventoryPage * 8 + slot,
                        float(InventoryUILayout::Left + slot * InventoryUILayout::SlotWidth),
                        float(InventoryUILayout::Top),
                        std::to_string(slot + 1));
    const char* protection = level.inventory.ProtectsFromCold(weather.temperatureCelsius) ? "방한 적용"
                             : level.inventory.ProtectsFromHeat(weather.temperatureCelsius, !weather.isNight)
                                 ? "더위 보호 적용"
                             : level.inventory.ProtectsFromRain() ? "우산 착용"
                                                                  : "환경 보호 대기";
    Label(1000, 695, protection, 15);
    if (level.inventory.ClimateProtectionRemaining() > 0)
        Label(1000,
              668,
              "기후 약초 " + std::to_string(int(level.inventory.ClimateProtectionRemaining())) + "초",
              15);
    Profiler::Set(PerfCounter::BodyTemperature, static_cast<std::uint64_t>(level.stats.Temperature() * 1000));

    if (!level.humanInteractionTarget.empty())
    {
        const HumanNPC* npc = level.infiniteWorld.FindHuman(level.humanInteractionTarget);
        if (npc)
        {
            Card(365, 285, 550, 195, {.08f, .18f, .17f}, 1);
            Label(390, 321, "탐험지 인간 주민 — 교감", 24);
            Label(390,
                  351,
                  "친밀도 " + std::to_string(npc->amity) + "/30" +
                      (npc->rewarded ? " / 보상 수령 완료" : " / 보상: 기후 약초 2개"),
                  18);
            Label(390,
                  382,
                  npc->fear > 0             ? "공포 상태: 잠시 거리를 두어 주세요."
                  : npc->socialCooldown > 0 ? "다음 교감까지 잠시 기다려 주세요."
                                            : "1  교감하기 (친밀도 +10)",
                  17);
            Label(390, 414, "2 / E / ESC  닫기 · 클릭 공격은 친밀도 감소", 16);
            Label(390, 450, "교감 중에도 시간과 사냥꾼은 멈추지 않습니다.", 16);
        }
    }
    if (level.craftingOpen)
    {
        Card(InventoryUILayout::CraftLeft,
             InventoryUILayout::CraftTop,
             InventoryUILayout::CraftWidth,
             InventoryUILayout::CraftHeight,
             {.08f, .16f, .14f},
             1);
        Label(310, 231, "제작 — 숫자 1~5 또는 행 클릭 / C·ESC 닫기", 21);
        for (size_t i = 0; i < CraftingSystem::Recipes().size(); ++i)
        {
            const auto& recipe = CraftingSystem::Recipes()[i];
            float y = float(InventoryUILayout::RecipeTop + i * InventoryUILayout::RecipeHeight);
            bool available = CraftingSystem::CanCraft(level.inventory, recipe);
            Card(302, y, 676, 48, available ? Color{.22f, .38f, .26f} : Color{.25f, .22f, .2f});
            ItemIcon(340, y + 5, recipe.output, true);
            Label(310, y + 28, std::to_string(i + 1), 17);
            Label(380,
                  y + 19,
                  std::string(HarvestableObject::Name(recipe.output)) + " / " + recipe.description,
                  15);
            Label(380,
                  y + 40,
                  "목재 " + std::to_string(level.inventory.Count(ResourceItem::Wood)) + "/" +
                      std::to_string(recipe.wood) + "  돌 " +
                      std::to_string(level.inventory.Count(ResourceItem::Stone)) + "/" +
                      std::to_string(recipe.stone) + "  미역 " +
                      std::to_string(level.inventory.Count(ResourceItem::Seaweed)) + "/" +
                      std::to_string(recipe.seaweed) + (available ? "  [제작 가능]" : "  [제작 불가]"),
                  14);
        }
        Label(310, 535, "시간은 계속 흐릅니다. 안전한 마을에서 제작하세요. 시작 재료: 목재·돌 각 5개", 14);
    }

    Card(24, 728, 1232, 65, {.12f, .2f, .18f});
    Label(
        44,
        751,
        "땅 클릭: 이동 / 대상 클릭: 공격·채집 / WASD 이동 / Shift 달리기 / E 대화·교감·줍기 / F 의뢰 / Q 회복",
        17);
    Label(44,
          779,
          "Tab 능력치·가방 / 휠 확대·축소 / ESC 메뉴 / 파랑: 피프 · 빨강: 적 · 노랑: 약초·전리품",
          15);

    if (level.intro.Active() && level.intro.speaking && !world.paused)
    {
        Card(24, 450, 1232, 178, {.08f, .16f, .23f}, .98f);
        Label(44, 482, std::string("박박사 · ") + level.intro.Title(), 23, {.95f, .83f, .42f});
        const std::string explanation = level.intro.Explanation();
        size_t split = explanation.size();
        int characters = 0;
        for (size_t i = 0; i < explanation.size(); ++i)
        {
            if ((static_cast<unsigned char>(explanation[i]) & 0xc0) != 0x80 && ++characters > 64)
            {
                split = i;
                break;
            }
        }
        Label(44, 517, explanation.substr(0, split), 17);
        Label(44, 544, explanation.substr(split), 17);
        Label(44, 575, "E / Space / Enter  확인하고 계속 · H  현재 설명 다시 듣기", 17);
        Label(44,
              603,
              "안내 중에도 WASD·땅 클릭·Shift로 이동할 수 있습니다. E로 확인하면 학습을 계속합니다.",
              15);
    }
    if (world.paused)
    {
        Card(0, 0, 1280, 800, {.04f, .08f, .06f}, .75f);
        Card(350, 240, 580, 310, {.12f, .2f, .18f});
        Label(382, 282, "첫 레벨 — 휴식", 26);
        Label(382, 327, "ESC  계속하기");
        Label(382, 368, "N  새 지도 생성 (경험치·아이템 유지)");
        Label(382, 409, "R  성장 초기화 및 새 지도 생성");
        Label(382, 450, "T  첫 불빛 의뢰 재시작 (학습 완료 후 / 지도·성장 유지)", 17);
        Label(382, 491, "Q  게임 종료 (저장되지 않음)");
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
}
} // namespace tutorial
