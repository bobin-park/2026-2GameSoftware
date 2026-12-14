#pragma once
#include "CharacterModel.h"
#include "CharacterExpression.h"
#include "Dependencies/glew.h"

namespace tutorial
{
class PlayerModelRenderer
{
public:
    PlayerModelRenderer() = default;
    ~PlayerModelRenderer();
    PlayerModelRenderer(const PlayerModelRenderer&) = delete;
    PlayerModelRenderer& operator=(const PlayerModelRenderer&) = delete;
    bool Initialize();
    void Shutdown();

    bool Ready() const
    {
        return program != 0;
    }

    void Prepare(const SceneMatrix& actor,
                 double time,
                 unsigned revision,
                 bool paused,
                 bool moving,
                 bool running,
                                  float movementPhase,
                 unsigned action = 0,
                 float actionProgress = 0,
                 Vec3 tailTarget = {},
                 float tailReach = 0,
                 CharacterTool tool = CharacterTool::None,
                 bool holdingTorch = false,
                 bool happy = false,
                 double expressionTime = -1,
                 bool holdingFood = false,
                 float pickupProgress = -1.f,
                 float consumeProgress = -1.f,
                 bool drinking = false,
                 float seatHeight = 0.f,
                 float seatWeight = 0.f,
                 float giftReach = 0.f);
    Vec3 Socket() const;
    SceneMatrix SocketMatrix() const;
    SceneMatrix RightToolMatrix() const;
    struct ToolMotion
    {
        float arm = 0.f;
        float grip = 0.f;
    };
    bool SampleToolMotion(float progress, ToolMotion& destination) const;
    SceneMatrix LeftFoodMatrix() const;
    Vec3 BonePoint(const char* name) const;
    SceneMatrix AttachmentMatrix(const char* bone, float floorOffset) const;
    void Render(const float* viewProjection,
                Vec3 light,
                float daylight,
                const std::array<std::array<float, 4>, 17>& fires,
                int fireCount,
                const SceneMatrix* modelPlacement = nullptr, float damageFlash = 0.f);
    void RenderPortrait();

private:
    void CacheToolMotion();

    CharacterModel model;
    std::array<ToolMotion, 49> toolMotion{};
    bool toolMotionReady = false;
    CharacterPlayback playback;
    CharacterPoseCorrection correction;
    CharacterExpression expression;
    SceneMatrix placement;
    SceneMatrix portraitProjection;
    GLuint program = 0, vao = 0, vertexBuffer = 0, boneBuffer = 0;
    std::vector<GLuint> textures;
    std::array<GLuint, 5> faces{};
    bool facesReady = false;
    GLint faceBlendLocation = -1, damageFlashLocation = -1;
    GLint matrixLocation = -1, actorLocation = -1, lightLocation = -1, daylightLocation = -1;
    GLint fireCountLocation = -1, firesLocation = -1;
    std::uint64_t textureBytes = 0;
};
} // namespace tutorial
