#pragma once
#include "SkeletalAnimation.h"
#include <array>
#include <istream>

namespace tutorial
{
struct CharacterPose
{
    BonePose rigid;
    Vec3 scale{1, 1, 1};
};

struct CharacterVertex
{
    Vec3 position, normal;
    float uv[2]{};
    std::uint8_t joints[8]{};
    float weights[8]{};
};

struct CharacterPart
{
    std::uint32_t first = 0, count = 0, material = 0;
};

enum class CharacterTool
{
    None,
    Axe,
    Pickaxe,
    Carry
};

struct CharacterClip
{
    std::uint32_t frames = 0;
    float fps = 24, speed = 0;
    std::vector<CharacterPose> poses;
};

struct CharacterModel
{
    static constexpr unsigned MaximumBones = 96;
    std::vector<SkeletonBone> bones;
    std::vector<CharacterVertex> vertices;
    std::vector<CharacterPart> parts;
    std::array<CharacterClip, 7> clips;
    unsigned socket = 0;
    float scale = 1.4f;
    static bool Read(std::istream& input, CharacterModel& result, std::string& error);
    static bool Load(const std::wstring& path, CharacterModel& result, std::string& error);
    static SceneMatrix Matrix(const CharacterPose& pose);
    static std::array<float, 8> DualQuaternion(const SceneMatrix& matrix);
    static CharacterPose Blend(const CharacterPose& a, const CharacterPose& b, float amount);
    CharacterPose Sample(unsigned clip, unsigned bone, double seconds) const;
};

// Presentation state only: reads resolved movement, never changes game rules or Actor transforms.
class CharacterPlayback
{
    friend class CharacterPoseCorrection;

public:
    using Palette = std::array<SceneMatrix, CharacterModel::MaximumBones>;
    void Update(const CharacterModel& model,
                Vec3 position,
                double time,
                unsigned revision,
                bool paused,
                bool moving,
                bool running,
                float movementPhase,
                unsigned action = 0,
                float actionProgress = 0);

    const Palette& Skin() const
    {
        return skin;
    }

    const Palette& WorldBones() const
    {
        return worldBones;
    }

    unsigned Clip() const
    {
        return clip;
    }

    double ClipTime() const
    {
        return clipTime;
    }

private:
    bool initialized = false;
    unsigned revision = 0, clip = 0;
    double lastTime = 0, clipTime = 0;
    float blendTime = 1;
    Vec3 previous;
    std::array<CharacterPose, CharacterModel::MaximumBones> pose{}, transition{};
    Palette skin{}, worldBones{};
};

// Bounded presentation-only corrections; never move the Actor or alter collision/harvest rules.
class CharacterPoseCorrection
{
public:
    void Configure(const CharacterModel& model);
    void Ground(const CharacterModel& model,
                CharacterPlayback& playback,
                const SceneMatrix& placement,
                double time,
                unsigned revision,
                bool paused);
    unsigned PlantedFeet() const;
    float ReachTail(const CharacterModel& model,
                    CharacterPlayback& playback,
                    const SceneMatrix& placement,
                    Vec3 target,
                    float amount);
    void HoldRightTool(const CharacterModel& model, CharacterPlayback& playback, CharacterTool tool);
    void HoldLeftFood(const CharacterModel& model, CharacterPlayback& playback);
    void HoldTorch(const CharacterModel& model, CharacterPlayback& playback);
    void PickUp(const CharacterModel& model, CharacterPlayback& playback, float progress, bool useLeftHand);
    void Sit(const CharacterModel& model, CharacterPlayback& playback, float height, float weight);
    void OfferGift(const CharacterModel& model, CharacterPlayback& playback, float weight);
    void Consume(const CharacterModel& model, CharacterPlayback& playback, float progress,
                 bool drinking, bool canSupportCup);
    SceneMatrix RightToolSocket(const CharacterPlayback& playback) const;
    SceneMatrix LeftFoodSocket(const CharacterPlayback& playback) const;

    bool TailLimited() const
    {
        return tailLimited;
    }

    float MaximumSlip() const
    {
        return maximumSlip;
    }

private:
    struct Foot
    {
        int hip = -1, knee = -1, ankle = -1;
        Vec3 sole, anchor, releaseOffset;
        SceneMatrix rotation;
        bool planted = false, released = false;
        float lift = 0;
        float releaseBlend = 0;
    };

    std::array<Foot, 2> feet;
    double previousTime = -1;
    unsigned previousRevision = 0, previousClip = 0;
    Vec3 previousPosition;
    float maximumSlip = 0;
    CharacterPlayback::Palette cachedWorld{};
    bool cached = false;
    std::array<int, 5> tail{{-1, -1, -1, -1, -1}};
    bool tailLimited = false;
    int pelvis = -1, spine = -1, head = -1;
    int upperArm = -1, forearm = -1, hand = -1;
    std::array<int, 14> fingers{};
    int leftUpperArm = -1, leftForearm = -1, leftHand = -1;
    std::array<int, 14> leftFingers{};
    void HoldItemHand(const CharacterModel& model,
                      CharacterPlayback& playback,
                      int arm,
                      int elbow,
                      int palm,
                      const std::array<int, 14>& digits,
                      bool left);
};
} // namespace tutorial
