#pragma once
#include "SceneGraph.h"
#include "LakeGeometry.h"
#include "EnvironmentMesh.h"
#include "SkeletalAnimation.h"
#include "HarvestableObject.h"
#include "Dependencies/glew.h"
#include <array>
#include <vector>

namespace tutorial
{
enum class EnvironmentModel
{
    House,
    Tree,
    Rock,
    Chest,
    Cooking,
    Garden,
    Lantern,
    BananaTree,
    PalmTree,
    Campfire,
    Torch,
    Axe,
    Pickaxe,
    FiberPlant,
    FallenTwig,
    ClayDeposit,
    MushroomPatch,
    ResinTree,
    DryingRack,
    ResinDrop,
    TwigDrop,
    RackBanana,
    RackMushroom,
    RackSeaweed,
    BagWorn,
    CoverBody,
    CoverHood,
    BananaFruit,
    Seaweed,
    ClayPot,
    FoodSoup,
    FoodSkewer,
    HeldCoconut,
    HeldSnail,
    HeldParcel,
    HeldNotebook,
    WoodDrop,
    RopeDrop,
    BagDrop,
    CoverDrop,
    CoatDrop,
    UmbrellaDrop,
    IceBagDrop,
    FurDrop,
    CoatBody,
    CoatUpperL,
    CoatUpperR,
    CoatForeL,
    CoatForeR,
    UmbrellaWorn,
    IceBagWorn,
    UmbrellaGrip,
    UmbrellaShaft,
    StreamLake,
    StreamLakeWide,
    StreamLakeLong,
    StreamLakeBent,
    StreamLakeRound,
    StreamLakeLarge,
    TrailRation,
    FruitMeal,
    WarmMeal,
    PicnicWrap,
    CoconutTreat,
    BeeWingUp,
    BeeWingDown,
    BeeSting,
    ScorpionIdle,
    ScorpionWalkA,
    ScorpionWalkB,
    ScorpionSting,
    PillbugIdle,
    PillbugWalkA,
    PillbugWalkB,
    PillbugCurlA,
    PillbugCurlB,
    PillbugBall,
    BeeWindup,
    BeeRecover,
    BeeDead,
    ScorpionWindup,
    ScorpionRecover,
    BeeWingMid,
    BeeStingReach,
    ScorpionStraighten,
    ScorpionThrust,
    HoneyDrop,
    VenomSac,
    PillbugShell,
    HoneySkewer,
    VenomSpear,
    ShellVest,
    LowTree,
    LowRock,
    ResidentBear,
    ResidentRabbit,
    ResidentMeerkat,
    Count
};

enum class EnvironmentLod
{
    High,
    Low,
    Culled
};

inline bool UsesEnvironmentLod(EnvironmentModel model)
{
    return model == EnvironmentModel::Tree || model == EnvironmentModel::BananaTree ||
           model == EnvironmentModel::PalmTree || model == EnvironmentModel::ResinTree ||
           model == EnvironmentModel::Rock;
}

inline EnvironmentModel LowEnvironmentModel(EnvironmentModel model)
{
    return model == EnvironmentModel::Rock ? EnvironmentModel::LowRock : EnvironmentModel::LowTree;
}

inline EnvironmentLod EnvironmentLodForDistance(EnvironmentModel model,
                                                float distance,
                                                float viewZoom,
                                                bool preview = false)
{
    if (preview || !UsesEnvironmentLod(model))
        return EnvironmentLod::High;
    if (distance <= viewZoom * .8f)
        return EnvironmentLod::High;
    if (distance <= viewZoom * 1.55f)
        return EnvironmentLod::Low;
    return EnvironmentLod::Culled;
}

inline bool HeldItemUsesLeftHand(ResourceItem item)
{
    return item == ResourceItem::Seaweed || item == ResourceItem::Mushroom ||
           ItemNutrition(item).fullness > 0;
}

inline EnvironmentModel EnvironmentModelForHeldItem(ResourceItem item)
{
    switch (item)
    {
    case ResourceItem::Banana:
    case ResourceItem::RoastedBanana:
        return EnvironmentModel::BananaFruit;
    case ResourceItem::Seaweed:
        return EnvironmentModel::Seaweed;
    case ResourceItem::Mushroom:
        return EnvironmentModel::MushroomPatch;
    case ResourceItem::MushroomSoup:
        return EnvironmentModel::FoodSoup;
    case ResourceItem::WarmMeal:
        return EnvironmentModel::WarmMeal;
    case ResourceItem::BananaSkewer:
        return EnvironmentModel::FoodSkewer;
    case ResourceItem::HoneyDrop:
        return EnvironmentModel::HoneyDrop;
    case ResourceItem::HoneySkewer:
        return EnvironmentModel::HoneySkewer;
    case ResourceItem::VenomSpear:
        return EnvironmentModel::VenomSpear;
    case ResourceItem::ClayPot:
        return EnvironmentModel::ClayPot;
    case ResourceItem::Coconut:
    case ResourceItem::RoastedCoconut:
        return EnvironmentModel::HeldCoconut;
    case ResourceItem::CoconutTreat:
        return EnvironmentModel::CoconutTreat;
    case ResourceItem::Snail:
        return EnvironmentModel::HeldSnail;
    case ResourceItem::TrailRation:
        return EnvironmentModel::TrailRation;
    case ResourceItem::FruitMeal:
        return EnvironmentModel::FruitMeal;
    case ResourceItem::PicnicWrap:
        return EnvironmentModel::PicnicWrap;
    case ResourceItem::FieldNotebook:
        return EnvironmentModel::HeldNotebook;
    default:
        return EnvironmentModel::Count;
    }
}

// Ground drops use item identity, never the legacy loot sprite cell.
inline EnvironmentModel EnvironmentModelForDrop(ResourceItem item)
{
    switch (item)
    {
    case ResourceItem::Wood:
        return EnvironmentModel::WoodDrop;
    case ResourceItem::VenomSac:
        return EnvironmentModel::VenomSac;
    case ResourceItem::PillbugShell:
        return EnvironmentModel::PillbugShell;
    case ResourceItem::ShellVest:
        return EnvironmentModel::ShellVest;
    case ResourceItem::Stone:
        return EnvironmentModel::Rock;
    case ResourceItem::Axe:
        return EnvironmentModel::Axe;
    case ResourceItem::Pickaxe:
        return EnvironmentModel::Pickaxe;
    case ResourceItem::Torch:
        return EnvironmentModel::Torch;
    case ResourceItem::PlantFiber:
    case ResourceItem::ClimateHerb:
        return EnvironmentModel::FiberPlant;
    case ResourceItem::Twig:
        return EnvironmentModel::TwigDrop;
    case ResourceItem::Clay:
        return EnvironmentModel::ClayDeposit;
    case ResourceItem::Resin:
        return EnvironmentModel::ResinDrop;
    case ResourceItem::Rope:
        return EnvironmentModel::RopeDrop;
    case ResourceItem::FiberBag:
        return EnvironmentModel::BagDrop;
    case ResourceItem::RainCover:
        return EnvironmentModel::CoverDrop;
    case ResourceItem::WinterCoat:
        return EnvironmentModel::CoatDrop;
    case ResourceItem::Umbrella:
        return EnvironmentModel::UmbrellaDrop;
    case ResourceItem::IceBag:
        return EnvironmentModel::IceBagDrop;
    case ResourceItem::WinterFur:
        return EnvironmentModel::FurDrop;
    case ResourceItem::StorageKit:
        return EnvironmentModel::Chest;
    case ResourceItem::CookingKit:
        return EnvironmentModel::Cooking;
    case ResourceItem::GardenKit:
        return EnvironmentModel::Garden;
    case ResourceItem::CampfireKit:
        return EnvironmentModel::Campfire;
    case ResourceItem::DryingRackKit:
        return EnvironmentModel::DryingRack;
    case ResourceItem::HerbalPoultice:
        return EnvironmentModel::HeldParcel;
    default:
        return EnvironmentModelForHeldItem(item);
    }
}

inline EnvironmentModel EnvironmentModelForHarvest(ResourceItem item)
{
    if (item == ResourceItem::Snail)
    {
        return EnvironmentModel::HeldSnail;
    }
    if (item == ResourceItem::Seaweed)
    {
        return EnvironmentModel::Seaweed;
    }
    if (item == ResourceItem::Stone)
    {
        return EnvironmentModel::Rock;
    }
    if (item >= ResourceItem::PlantFiber && item <= ResourceItem::Resin)
    {
        return static_cast<EnvironmentModel>(int(EnvironmentModel::FiberPlant) + int(item) -
                                             int(ResourceItem::PlantFiber));
    }
    return item == ResourceItem::Banana    ? EnvironmentModel::BananaTree
           : item == ResourceItem::Coconut ? EnvironmentModel::PalmTree
                                           : EnvironmentModel::Tree;
}

inline EnvironmentModel EnvironmentModelForSprite(const std::string& name, int cell)
{
    if (cell == 12)
        return EnvironmentModel::House;
    if (cell == 13)
        return EnvironmentModel::Lantern;
    if (cell == 10)
        return EnvironmentModel::Tree;
    if (cell == 11 && (name.find("cell/") == 0 || name.find("resource/") == 0 || name.find("stream/") == 0 ||
                       name == "stone"))
        return EnvironmentModel::Rock;
    return EnvironmentModel::Count;
}

// Shared, bounded, low-poly volume meshes. No per-Actor or per-chunk GPU cache.
class Environment3D
{
public:
    bool HasModel(EnvironmentModel kind) const
    {
        return size_t(kind) < ModelCount && count[size_t(kind)] > 0;
    }

    Environment3D() = default;
    ~Environment3D();
    Environment3D(const Environment3D&) = delete;
    Environment3D& operator=(const Environment3D&) = delete;
    bool Initialize();
    void Shutdown();
    void Clear();
    void BeginFrame(const float* viewProjection, Vec3 camera, float viewZoom);
    void Queue(EnvironmentModel kind,
               const SceneMatrix& actor,
               Vec3 position,
               float scale,
               Color tint = {1, 1, 1},
               bool preview = false);
    void Render(const float* viewProjection, Vec3 light, float daylight, float seconds);
    void SetLake(const LakeGeometry::Cells& cells, std::uint32_t seed, const SceneMatrix& transform);
    void SetFireLights(const std::array<std::array<float, 4>, 17>& lights, int count);

private:
    using Vertex = EnvironmentVertex;

    struct Instance
    {
        float matrix[16];
        float tint[4];
    };

    static constexpr size_t ModelCount = size_t(EnvironmentModel::Count);
    std::array<std::vector<Instance>, ModelCount * 2> batches;
    std::array<GLint, ModelCount> first{};
    std::array<GLsizei, ModelCount> count{};
    std::vector<Vertex> vertices;
    bool Import(EnvironmentModel kind);
    bool LoadMaterials();
    void Triangle(Vec3 a, Vec3 b, Vec3 c, Color color);
    void Box(Vec3 center, Vec3 size, Color color);
    void Crown(Vec3 center, Vec3 size, Color color);
    GLuint program = 0, vao = 0, mesh = 0, instances = 0;
    GLuint skinBuffer = 0, boneBuffer = 0;
    std::array<SkeletalClipData, ModelCount> windClips;
    GLint skinLocation = -1;
    GLint fireLightsLocation = -1, fireCountLocation = -1;
    std::array<std::array<float, 4>, 17> fireLights{};
    int fireCount = 0;
    GLint matrixLocation = -1, lightLocation = -1, daylightLocation = -1;
    GLint windLocation = -1;
    GLint viewDirectionLocation = -1, materialsReadyLocation = -1, materialParamsLocation = -1;
    GLuint materialTextures[2]{};
    std::uint64_t materialTextureBytes = 0;
    std::uint32_t materialLayers = 0;
    std::size_t importedModels = 0, importedVertices = 0;
    size_t queued = 0;
    std::array<float, 16> viewProjection{};
    Vec3 camera;
    float viewZoom = 1;
    bool viewReady = false;
    GLuint lakeVao = 0, lakeBuffer = 0;
    GLsizei lakeVertexCount = 0;
    bool lakeReady = false;
    bool lakeVisible = false;
    std::uint32_t lakeSeed = 0;
    LakeGeometry::Cells lakeCells{};
    SceneMatrix lakeTransform;
};
} // namespace tutorial
