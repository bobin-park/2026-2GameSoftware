#pragma once
#include "SceneGraph.h"
#include "LakeGeometry.h"
#include "EnvironmentMesh.h"
#include "SkeletalAnimation.h"
#include "HarvestableObject.h"
#include "TimeWeatherManager.h"
#include "Dependencies/glew.h"
#include <array>
#include <cmath>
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
    ResidentBearSmile,
    ResidentRabbitSmile,
    ResidentMeerkatSmile,
    ResidentBearCold,
    ResidentRabbitCold,
    ResidentMeerkatCold,
    TorchFlame,
    ResidentOwl,
    TravelHatch,
    NightFlower,
    DecorWoodTile,
    DecorMarbleTile,
    DecorStoneTile,
    DecorWoodFence,
    DecorStoneFence,
    DecorWovenFence,
    DecorBed,
    DecorTent,
    DecorSleepingBag,
    Bucket,
    WaterBucket,
    NightFlowerTea,
    BareBroadleaf,
    DecorMosaicTile,
    DecorFlowerPot,
    DecorShellInlayTile,
    DecorTealGlazedTile,
    DecorWoodenShelf,
    DecorWoodenGate,
    DecorWoodenGateOpen,
    CarrotPlanted,
    CarrotPulled,
    DecorLowCabinet,
    DecorWoodDiningTable,
    DecorMarbleDiningTable,
    DecorPearlDiningTable,
    DecorWoodenChair,
    DecorSingleSofa,
    DecorDoubleSofa,
    DecorRockingChair,
    DecorTeaTable,
    MenuCloudWest,
    MenuCloudEast,
    AutumnLeafLitter,
    BananaBoomerang,
    Staff,
    CoconutBomb,
    WaspCrown,
    WaspNest,
    BossStinger,
    BossPoison,
    QueenWax,
    Antidote,
    QueenWingMid,
    QueenWingUp,
    QueenWingDown,
    QueenWindup,
    QueenStingReach,
    QueenSting,
    QueenRecover,
    QueenDead,
    ScorpionStingerIdle,
    ScorpionStingerWalkA,
    ScorpionStingerWalkB,
    ScorpionStingerWindup,
    ScorpionStingerStraighten,
    ScorpionStingerThrust,
    ScorpionStingerSting,
    ScorpionStingerRecover,
    CarpenterCap,
    MasonCap,
    CookCap,
    HunterCap,
    PatrolCap,
    BlacksmithGoggles,
    HerbalistHat,
    MayorCap,
    VillageCrest,
    WaxTorch,
    VillageThatchHouse,
    VillageTimberHouse,
    BrickHouse,
    Count
};

struct EnvironmentBounds
{
    Vec3 center;
    Vec3 half;
};

// The world camera is orthographic. Project the transformed box onto each clip axis.
inline bool EnvironmentBoundsVisible(const float* view,
                                     const SceneMatrix& actor,
                                     Vec3 position,
                                     float scale,
                                     const EnvironmentBounds& bounds)
{
    const float center[] = {bounds.center.x, bounds.center.y, bounds.center.z};
    const float half[] = {bounds.half.x, bounds.half.y, bounds.half.z};
    for (int axis = 0; axis < 3; ++axis)
    {
        float midpoint = view[axis] * position.x + view[4 + axis] * position.y +
                         view[8 + axis] * position.z + view[12 + axis];
        float extent = 0;
        for (int col = 0; col < 3; ++col)
        {
            const float* basis = actor.m + 4 * col;
            const float projected =
                scale * (view[axis] * basis[0] + view[4 + axis] * basis[1] + view[8 + axis] * basis[2]);
            midpoint += projected * center[col];
            extent += std::abs(projected) * half[col];
        }

        if (std::abs(midpoint) > 1.0001f + extent)
        {
            return false;
        }
    }
    return true;
}

inline bool HeldItemUsesLeftHand(ResourceItem item)
{
    return item == ResourceItem::Seaweed || item == ResourceItem::Mushroom ||
           ItemNutrition(item).fullness > 0;
}

inline EnvironmentModel EnvironmentModelForHeldItem(ResourceItem item)
{
    if (item >= ResourceItem::WoodTile && item <= ResourceItem::SleepingBag)
    {
        return static_cast<EnvironmentModel>(int(EnvironmentModel::DecorWoodTile) +
                                             int(item) - int(ResourceItem::WoodTile));
    }
    switch (item)
    {
    case ResourceItem::BananaBoomerang:
        return EnvironmentModel::BananaBoomerang;
    case ResourceItem::Staff:
        return EnvironmentModel::Staff;
    case ResourceItem::CoconutBomb:
        return EnvironmentModel::CoconutBomb;
    case ResourceItem::MosaicTile:
        return EnvironmentModel::DecorMosaicTile;
    case ResourceItem::FlowerPot:
        return EnvironmentModel::DecorFlowerPot;
    case ResourceItem::ShellInlayTile:
        return EnvironmentModel::DecorShellInlayTile;
    case ResourceItem::TealGlazedTile:
        return EnvironmentModel::DecorTealGlazedTile;
    case ResourceItem::WoodenShelf:
        return EnvironmentModel::DecorWoodenShelf;
    case ResourceItem::LowCabinet:
        return EnvironmentModel::DecorLowCabinet;
    case ResourceItem::WoodDiningTable:
        return EnvironmentModel::DecorWoodDiningTable;
    case ResourceItem::MarbleDiningTable:
        return EnvironmentModel::DecorMarbleDiningTable;
    case ResourceItem::PearlDiningTable:
        return EnvironmentModel::DecorPearlDiningTable;
    case ResourceItem::WoodenChair:
        return EnvironmentModel::DecorWoodenChair;
    case ResourceItem::SingleSofa:
        return EnvironmentModel::DecorSingleSofa;
    case ResourceItem::DoubleSofa:
        return EnvironmentModel::DecorDoubleSofa;
    case ResourceItem::RockingChair:
        return EnvironmentModel::DecorRockingChair;
    case ResourceItem::TeaTable:
        return EnvironmentModel::DecorTeaTable;
    case ResourceItem::WoodenGate:
        return EnvironmentModel::DecorWoodenGate;
    case ResourceItem::Carrot:
        return EnvironmentModel::CarrotPulled;
    case ResourceItem::Bucket:
        return EnvironmentModel::Bucket;
    case ResourceItem::WaterBucket:
        return EnvironmentModel::WaterBucket;
    case ResourceItem::NightFlower:
        return EnvironmentModel::NightFlower;
    case ResourceItem::NightFlowerTea:
    case ResourceItem::HoneyNightFlowerTea:
        return EnvironmentModel::NightFlowerTea;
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
    case ResourceItem::QueenWax:
        return EnvironmentModel::QueenWax;
    case ResourceItem::Antidote:
        return EnvironmentModel::Antidote;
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
    if (IsCraftedWeapon(item) || item == ResourceItem::QueenWax || item == ResourceItem::Antidote ||
        item == ResourceItem::Bucket || item == ResourceItem::WaterBucket ||
        item == ResourceItem::NightFlowerTea || item == ResourceItem::HoneyNightFlowerTea ||
        item == ResourceItem::MosaicTile || item == ResourceItem::FlowerPot ||
        item == ResourceItem::ShellInlayTile || item == ResourceItem::TealGlazedTile ||
        item == ResourceItem::WoodenShelf || item == ResourceItem::WoodenGate || item == ResourceItem::LowCabinet ||
        (item >= ResourceItem::WoodDiningTable && item <= ResourceItem::TeaTable))
    {
        return EnvironmentModelForHeldItem(item);
    }
    if (item >= ResourceItem::WoodTile && item <= ResourceItem::SleepingBag)
    {
        return EnvironmentModelForHeldItem(item);
    }
    switch (item)
    {
    case ResourceItem::Wood:
        return EnvironmentModel::WoodDrop;
    case ResourceItem::VenomSac:
        return EnvironmentModel::VenomSac;
    case ResourceItem::PillbugShell:
        return EnvironmentModel::PillbugShell;
    case ResourceItem::OwlCloak:
    case ResourceItem::ShellVest:
        return EnvironmentModel::ShellVest;
    case ResourceItem::Stone:
        return EnvironmentModel::Rock;
    case ResourceItem::Axe:
        return EnvironmentModel::Axe;
    case ResourceItem::Pickaxe:
        return EnvironmentModel::Pickaxe;
    case ResourceItem::NightLantern:
    case ResourceItem::Torch:
    case ResourceItem::ResinTorch:
        return EnvironmentModel::Torch;
    case ResourceItem::WaxTorch:
        return EnvironmentModel::WaxTorch;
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
    if (item == ResourceItem::Carrot)
    {
        return EnvironmentModel::CarrotPlanted;
    }
    if (item == ResourceItem::NightFlower)
    {
        return EnvironmentModel::NightFlower;
    }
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
    struct LakeWeather
    {
        float drawdown;
        bool frozen;
        bool raining;
    };

    bool HasModel(EnvironmentModel kind) const
    {
        return size_t(kind) < ModelCount && count[size_t(kind)] > 0;
    }

    const EnvironmentBounds& Bounds(EnvironmentModel kind) const
    {
        return modelBounds[size_t(kind)];
    }

    Environment3D() = default;
    ~Environment3D();
    Environment3D(const Environment3D&) = delete;
    Environment3D& operator=(const Environment3D&) = delete;
    bool Initialize();
    void Shutdown();
    void Clear();
    void BeginFrame(const float* viewProjection, Season season);
    void Queue(EnvironmentModel kind,
               const SceneMatrix& actor,
               Vec3 position,
               float scale,
               Color tint = {1, 1, 1},
               bool preview = false, float walkPhase = 0.f, float walkHip = 0.f, float motionWeight = 0.f,
               bool bossScorpionShell = false);
    void Render(const float* viewProjection, Vec3 light, float daylight, float seconds, Vec3 nightObserver = {},
                float snowCover = 0.f, LakeWeather lakeWeather = {0.f, false, false});
    void QueueShelfItem(EnvironmentModel kind, const SceneMatrix& matrix, float height, bool preview = false,
                        float lateral = 0.f, float size = .36f, float forward = .055f);
    void SetLake(const LakeGeometry::Cells& cells, std::uint32_t seed, const SceneMatrix& transform);
    void SetFireLights(const std::array<std::array<float, 4>, 17>& lights, int count);

private:
    using Vertex = EnvironmentVertex;

    struct Instance
    {
        float matrix[16];
        float tint[4];
        float gait[3];
    };

    static constexpr size_t ModelCount = size_t(EnvironmentModel::Count);
    std::array<std::vector<Instance>, ModelCount * 2> batches;
    std::array<GLint, ModelCount> first{};
    std::array<GLsizei, ModelCount> count{};
    std::array<EnvironmentBounds, ModelCount> modelBounds{};
    std::vector<Vertex> vertices;
    bool Import(EnvironmentModel kind);
    void ApplyDecorFinishes(EnvironmentModel kind, int begin, int end);
    bool LoadMaterials();
    void Triangle(Vec3 a, Vec3 b, Vec3 c, Color color);
    void Box(Vec3 center, Vec3 size, Color color);
    void Crown(Vec3 center, Vec3 size, Color color);
    GLuint program = 0, vao = 0, mesh = 0, instances = 0;
    GLuint skinBuffer = 0, boneBuffer = 0;
    std::array<SkeletalClipData, ModelCount> windClips;
    GLint skinLocation = -1;
    GLint seasonalLeavesLocation = -1;
    GLint surfaceSnowLocation = -1;
    GLint lakeWeatherLocation = -1;
    Season treeSeason = Season::Spring;
    GLint fireLightsLocation = -1, fireCountLocation = -1;
    std::array<std::array<float, 4>, 17> fireLights{};
    int fireCount = 0;
    GLint matrixLocation = -1, lightLocation = -1, daylightLocation = -1;
    GLint windLocation = -1;
    GLint viewDirectionLocation = -1, materialsReadyLocation = -1, materialParamsLocation = -1;
    GLint nightObserverLocation = -1;
    GLuint materialTextures[2]{};
    std::uint64_t materialTextureBytes = 0;
    std::uint32_t materialLayers = 0;
    std::size_t importedModels = 0, importedVertices = 0;
    size_t queued = 0;
    std::array<float, 16> viewProjection{};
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
