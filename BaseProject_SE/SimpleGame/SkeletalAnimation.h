#pragma once
#include "SceneGraph.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <iosfwd>

namespace tutorial
{
struct BonePose
{
    Vec3 translation;
    std::array<float, 4> rotation{{0, 0, 0, 1}}; // XYZW, unit quaternion. v1 supports rigid bones.
};

struct SkeletonBone
{
    std::string name;
    int parent = -1;
    BonePose bind;
    SceneMatrix inverseBind;
};

struct SkinInfluence
{
    std::uint8_t joints[4]{};
    float weights[4]{1, 0, 0, 0};
};

static_assert(sizeof(SkinInfluence) == 20, "Skin influence layout changed");
static_assert(offsetof(SkinInfluence, weights) == 4, "Skin weight offset changed");
static_assert(sizeof(SceneMatrix) == 16 * sizeof(float), "Palette matrices must be contiguous float16");

struct SkeletalClipData
{
    std::vector<SkeletonBone> bones;
    std::vector<SkinInfluence> influences;
    std::vector<BonePose> frames; // Frame-major, including the duplicate loop endpoint.
    std::uint32_t frameCount = 0;
    float fps = 0, duration = 0;
};

class SkeletalAnimation
{
public:
    static constexpr std::uint32_t MaximumBones = 32;
    static constexpr std::uint32_t MaximumFrames = 1201;
    using Palette = std::array<SceneMatrix, MaximumBones>;

    // A sidecar is accepted only for the exact decoded mesh. Atomic on failure; no GL/gameplay state.
    static bool Read(std::istream& input,
                     std::uint64_t meshChecksum,
                     std::uint32_t vertexCount,
                     SkeletalClipData& destination,
                     std::string& error);
    static bool Load(const std::wstring& path,
                     std::uint64_t meshChecksum,
                     std::uint32_t vertexCount,
                     SkeletalClipData& destination,
                     std::string& error);
    static bool Sample(const SkeletalClipData& clip, double seconds, Palette& destination);
    static SceneMatrix Matrix(const BonePose& pose);
};
} // namespace tutorial
