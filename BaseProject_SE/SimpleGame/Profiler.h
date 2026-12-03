#pragma once
#include <chrono>
#include <cstdint>
#include <string>

namespace tutorial
{
enum class CpuMetric
{
    Render,
    Update,
    SceneSync,
    SceneTransform,
    Collision,
    Navigation,
    Residents,
    Enemies,
    Combat,
    Interaction,
    StaticGeometry,
    DynamicGeometry,
    GeometryResolve,
    BufferUpload,
    UICollect,
    UISubmit,
    GlyphRaster,
    RenderTargets,
    ShadowSubmit,
    WorldSubmit,
    ParticleSubmit,
    BloomSubmit,
    CompositeSubmit,
    Present,
    LogEnqueue,
    WorldGenerate,
    GPUReadback,
    Culling,
    ShaderCompile,
    ModelFactory,
    GiraffeMovement,
    NeckAction,
    CollisionCache,
    TimeWeather,
    ConnectivityRepair,
    StatProgression,
    Harvest,
    DayNightShadow,
    StreamUpdate,
    StreamGenerate,
    Crafting,
    InventoryMutation,
    Temperature,
    HumanAI,
    MonitorCollect,
    MonitorPublish,
    StartingTutorial,
    SpriteCollect,
    Survival,
    SaveGame,
    LoadGame,
    HomeBase,
    EnvironmentImport,
    EnvironmentMaterials,
    SkeletonImport,
    AnimationSample,
    BossUpdate,
    AudioEffects,
    Count
};

enum class PerfCounter
{
    DrawCalls,
    ArrayDraws,
    InstanceDraws,
    ImmediateDraws,
    SubmittedVertices,
    UploadBytes,
    Actors,
    TransformHits,
    TransformMisses,
    CollisionQueries,
    ColliderTests,
    NavigationNodes,
    Updates,
    UIQuads,
    UIBatches,
    GlyphMisses,
    AtlasPages,
    AtlasFull,
    ModelCacheHits,
    ModelCacheMisses,
    InstancesVisible,
    InstancesCulled,
    ChunksVisible,
    ChunksCulled,
    GPUQueryDropped,
    FrameWidth,
    FrameHeight,
    Paused,
    FirstLevel,
    WorldSeed,
    StaticVertices,
    DynamicVertices,
    ParticleVertices,
    ModelCount,
    ModelBytes,
    ChunkCount,
    ChunkBytes,
    MultiDraws,
    MultiSubdraws,
    Residents,
    Enemies,
    Loot,
    AtlasBytes,
    RenderTargetBytes,
    GPUTiming,
    FactoryHits,
    FactoryMisses,
    NeckTriggers,
    NeckHits,
    CollisionCacheRebuilds,
    CollisionCacheEntries,
    GenerationAttempts,
    GenerationNodes,
    GenerationCarved,
    LevelUps,
    HarvestHits,
    HarvestRewards,
    SunShadowsEnabled,
    StreamLoaded,
    StreamUnloaded,
    StreamChunks,
    StreamOverrides,
    CraftAttempts,
    CraftSuccess,
    HarvestToolBlocked,
    ItemWear,
    ItemBroken,
    ThermalDamage,
    BodyTemperature,
    HumanActive,
    HumanSimulated,
    HumanRoutes,
    HumanAttacks,
    HumanRewards,
    HumanRecords,
    MonitorEntities,
    MonitorPublications,
    MonitorFailures,
    TutorialTransitions,
    SpriteInstances,
    SpriteGround,
    SpriteShadows,
    SpriteAtlasBytes,
    SpriteBearWalkers,
    SpriteFoxWalkers,
    SpriteHunterWalkers,
    SpriteNpcFrameChanges,
    UITextureBytes,
    UITriangles,
    TailSegments,
    TailGatherActive,
    HungerDamage,
    Fullness,
    SaveBytes,
    LoadBytes,
    EnvironmentImportedModels,
    EnvironmentImportedVertices,
    EnvironmentMaterialLayers,
    EnvironmentTextureBytes,
    SkeletonBones,
    SkeletonVertices,
    AnimationPalettes,
    AnimationUniformBytes,
    FireLightSources,
    TailTorchActive,
    BossActive,
    BossImpacts,
    PlayerModelVertices,
    PlayerModelTextureBytes,
    EnvironmentLodHigh,
    EnvironmentLodLow,
    EnvironmentLodCulled,
    Count
};

enum class RenderPass
{
    None,
    Shadow,
    World,
    Particles,
    Bloom,
    Composite,
    UI,
    InventoryPortrait,
    Count
};

class Profiler
{
public:
    static void Initialize(const std::string& graphics);
    static void Shutdown();
    static bool Enabled();
    static bool Detailed();
    static bool Uncapped();
    static bool GPUTimingRequested();
    static void BeginFrame();
    static void EndFrame();
    static std::uint64_t Frame();
    static void Add(PerfCounter counter, std::uint64_t value = 1);
    static void Set(PerfCounter counter, std::uint64_t value);
    static void CPU(CpuMetric metric, double milliseconds);
    static void GPU(std::uint64_t frame, RenderPass pass, double milliseconds);
    static void Pass(RenderPass pass);
    static void Draw(std::uint64_t vertices,
                     bool instanced = false,
                     bool immediate = false,
                     bool multi = false);
};

class CpuScope
{
public:
    explicit CpuScope(CpuMetric metric, bool detailed = false);
    ~CpuScope();
    CpuScope(const CpuScope&) = delete;
    CpuScope& operator=(const CpuScope&) = delete;

private:
    CpuMetric metric;
    bool enabled;
    std::chrono::steady_clock::time_point start;
};
} // namespace tutorial
