#pragma once
#include "PlayerModelRenderer.h"
#include "Dependencies/glew.h"
#include "TutorialWorld.h"
#include "Environment3D.h"
#include <vector>
#include <map>

namespace tutorial
{
// One shared quad, one atlas and one bounded streaming instance buffer.
class SpriteWorldRenderer
{
public:
    bool Initialize();
    void Shutdown();
    void Render(World& world, const float* matrix, float wetness = 0.f, float snowCover = 0.f,
                bool rainVisible = false);
    bool StartMenuSceneReady() const;
    void RenderStartMenuScene(float cropX, float cropY, float seconds);

    bool PlayerPortraitReady() const
    {
        return playerModel.Ready();
    }

    void RenderPlayerPortrait()
    {
        playerModel.RenderPortrait();
    }

    GLuint HomeTexture() const
    {
        return homeAtlas;
    }

private:
    struct Instance
    {
        Vec3 position;
        float kind;
        Vec3 right;
        float tile;
        Vec3 up;
        float alpha;
        Color color;
        float phase;
        // CPU-only ordering metadata; not exposed as a vertex attribute.
        float footDepth = 0;
        float walkPhase = 0;
        float walkAmount = 0;
    };

    struct WalkState
    {
        Vec3 previous;
        float phase = 0;
        std::uint64_t seen = 0;
        float lastMoveTime = -1;
        float yaw = 0;
        float lastSampleTime = -1;
        int lastFrame = -1;
    };

    std::map<ActorId, WalkState> walking;
    std::uint64_t walkFrame = 0;
    unsigned int walkRevision = 0;

    void Submit(const std::vector<Instance>& batch);
    GLuint program = 0, vao = 0, quad = 0, buffer = 0, atlas = 0;
    GLuint walkAtlas = 0;
    GLuint tailAtlas = 0;
    GLuint biomeAtlas = 0;
    GLuint riverWater = 0, riverBanks = 0;
    GLuint homeAtlas = 0;
    GLuint fireAtlas = 0, torchAtlas = 0;
    GLuint grizzlyAtlas = 0;
    std::uint64_t grizzlyAtlasBytes = 0;
    std::uint64_t fireAtlasBytes = 0, torchAtlasBytes = 0;
    GLint fireCountLocation = -1, fireLightsLocation = -1;
    std::uint64_t homeAtlasBytes = 0;
    std::uint64_t riverWaterBytes = 0, riverBankBytes = 0;
    std::uint64_t biomeAtlasBytes = 0;
    std::uint64_t tailAtlasBytes = 0;
    std::uint64_t walkAtlasBytes = 0;
    GLint matrixLocation = -1, timeLocation = -1, lightLocation = -1;
    GLint groundSaturationLocation = -1, nightObserverLocation = -1;
    GLint groundWeatherLocation = -1;
    std::uint64_t atlasBytes = 0;
    std::vector<Instance> ground, shadows, sprites;
    Environment3D environment;
    PlayerModelRenderer playerModel;
};
} // namespace tutorial
