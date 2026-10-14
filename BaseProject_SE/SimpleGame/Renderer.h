#pragma once
#include "Dependencies/glew.h"
#include "TutorialWorld.h"
#include "RenderQueue.h"
#include "ModelCache.h"
#include "DayNightShadowController.h"
#include "SpriteWorldRenderer.h"
#include <array>
#include <map>

namespace tutorial
{
struct Vertex
{
    Vec3 position, normal;
    Color color;
    float material;
};

class Geometry
{
public:
    std::vector<Vertex> vertices;
    InstanceQueue* instanceQueue = nullptr;
    Color instanceTint{-1, -1, -1};
    void BeginScene(SceneGraph& graph, const std::string& group);
    void EndScene(bool sprite = false);
    bool ResolveScene();

    void Triangle(Vec3 a, Vec3 b, Vec3 c, Color color, float material = 0);
    void Box(Vec3 p, Vec3 size, Color color, float material = 0);
    void Ellipsoid(Vec3 p, Vec3 size, Color color, int slices = 12, int rings = 8, float material = 0);
    void Disc(Vec3 p, float x, float z, Color color, float material = 0);
    void Roof(Vec3 p, float width, float depth, float height, Color color);
    void Path(Vec3 a, Vec3 b, float width, Color color);
    void Append(const Geometry& model,
                Vec3 position,
                float size = 1,
                float yaw = 0,
                float phase = 0,
                int animationKind = 0);

private:
    friend class ActorGeometryScope;

    struct Batch
    {
        ActorId actor;
        size_t begin, end;
        Vec3 origin;
        float yaw;
    };

    SceneGraph* scene = nullptr;
    ActorId root = 0;
    ActorId captureActor = 0;
    Vec3 captureOrigin{};
    float captureYaw = 0;
    std::string prefix;
    unsigned int objectIndex = 0;
    int captureDepth = 0;
    bool spriteGeometry = false;
    std::vector<Batch> batches;
    std::vector<ActorId> previousActors;
    std::vector<Vertex> sourceVertices;
    std::vector<float> resolvedState;
};

// Groups all model parts into one actor; ungrouped primitives become scenery actors.
class ActorGeometryScope
{
public:
    ActorGeometryScope(Geometry& geometry,
                       const std::string& name = "",
                       Vec3 origin = {},
                       float yaw = 0,
                       const std::string& parentName = "");
    ~ActorGeometryScope();
    ActorGeometryScope(const ActorGeometryScope&) = delete;
    ActorGeometryScope& operator=(const ActorGeometryScope&) = delete;

private:
    Geometry& geometry;
    bool owner = false;
    ActorId actor = 0;
    size_t begin = 0;
    Vec3 origin;
    float yaw = 0;
};

// GPU ownership is local to the view and released before the GLUT context closes.
class Renderer
{
public:
    Renderer() = default;
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    bool Initialize(World& world);
    void Resize(int width, int height);
    void Render(World& world);
    void Shutdown();

    bool IsInitialized() const
    {
        return ready;
    }

private:
    void BuildVillage(const World& world);
    void RebuildScenery(World& world);
    void BuildFirstLevel(const FirstLevel& level);
    void RenderFirstLevelActors(const World& world);
    void FirstLevelHUD(const World& world);
    void BuildHuman(Geometry& mesh, const HumanMonster& monster);
    void BuildAnimal(Geometry& mesh,
                     Vec3 p,
                     float size,
                     int species,
                     Color coat,
                     Color shirt,
                     float phase,
                     float yaw);
    void Human(Geometry& mesh, const HumanMonster& monster);
    void Giraffe(const World& world);
    void Animal(Geometry& mesh,
                Vec3 p,
                float size,
                int species,
                Color coat,
                Color shirt,
                float phase,
                float yaw);
    void Draw(GLuint buffer, size_t count, const float* matrix, float time, bool lit);
    void HUD(const World& world);
    bool CreateTargets();
    void DeleteTargets();
    void BindGeometry(GLuint buffer);
    void Postprocess();
    void BuildParticles(const World& world);
    bool CreateParticleAtlas();

    GLuint shadowProgram = 0, postProgram = 0, blurProgram = 0, particleProgram = 0;
    GLuint shadowFbo = 0, shadowDepth = 0, sceneFbo = 0, sceneColor = 0, sceneDepth = 0;
    GLuint bloomFbo[2]{}, bloomColor[2]{}, particleAtlas = 0, particleBuffer = 0;
    GLint sunLocation = -1, shadowSampler = -1;
    GLint shadowMatrixLocation = -1, shadowTimeLocation = -1;
    GLint postSceneLocation = -1, postBloomLocation = -1, postPixelLocation = -1;
    GLint blurImageLocation = -1, blurStepLocation = -1, blurExtractLocation = -1;
    GLint particleMatrixLocation = -1, particleSampler = -1;
    float sunMatrix[16]{};
    Geometry particles;

    bool ready = false;
    static constexpr int ShadowSize = 2048;
    GLuint program = 0, vao = 0, staticBuffer = 0, dynamicBuffer = 0;
    GLint matrixLocation = -1, timeLocation = -1, lightLocation = -1;
    GLint daylightLocation = -1;
    GLint sunDirectionLocation = -1, sunIntensityLocation = -1, shadowsEnabledLocation = -1;
    DayNightShadowController dayNightShadow;
    SpriteWorldRenderer spriteWorld;
    // Legacy 3D code is retained for migration/reference, not the default view.
    bool useSpriteWorld = true;
    Geometry scenery, dynamic;
    InstanceQueue instances;
    ModelCache modelCache;
    ChunkQueue chunks;
    GLint instancesLocation = -1, shadowInstancesLocation = -1;
    std::map<std::array<float, 7>, Geometry> animalModels;
    Geometry humanModel;
    Geometry lootModel;
    Geometry attackModel;
    Geometry rockModel, waterModel, treeModel, campModel, villageHouseModel;
    std::array<Geometry, 4> resourceModels;
    Geometry streamGroundModel;
    std::array<Geometry, 3> welcomeModels;
    unsigned int renderedRevision = 0;
    int width = 1280, height = 800;
};
} // namespace tutorial
