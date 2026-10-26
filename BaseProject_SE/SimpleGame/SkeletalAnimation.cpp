#include "stdafx.h"
#include "SkeletalAnimation.h"
#include "Profiler.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <set>

namespace tutorial
{
namespace
{
std::uint32_t U32(const unsigned char* p)
{
    return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) |
           (std::uint32_t(p[3]) << 24);
}

std::uint64_t U64(const unsigned char* p)
{
    return std::uint64_t(U32(p)) | (std::uint64_t(U32(p + 4)) << 32);
}

float Float(const unsigned char* p)
{
    const auto bits = U32(p);
    float result = 0;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

bool Fail(std::string& error, const char* reason)
{
    error = reason;
    return false;
}

bool Pose(const unsigned char* p, BonePose& result)
{
    float values[10]{};
    for (int i = 0; i < 10; ++i)
    {
        values[i] = Float(p + i * 4);
        if (!std::isfinite(values[i]))
        {
            return false;
        }
    }
    for (int i = 0; i < 3; ++i)
    {
        if (std::abs(values[i]) > 8 || std::abs(values[7 + i] - 1) > .0001f)
        {
            return false;
        }
    }
    float squared = 0;
    for (int i = 3; i < 7; ++i)
    {
        squared += values[i] * values[i];
    }
    if (std::abs(squared - 1) > .001f)
    {
        return false;
    }
    result.translation = {values[0], values[1], values[2]};
    for (int i = 0; i < 4; ++i)
    {
        result.rotation[i] = values[3 + i] / std::sqrt(squared);
    }
    return true;
}

BonePose Interpolate(const BonePose& a, const BonePose& b, float t)
{
    BonePose result;
    result.translation = a.translation * (1 - t) + b.translation * t;
    float dot = 0;
    for (int i = 0; i < 4; ++i)
    {
        dot += a.rotation[i] * b.rotation[i];
    }
    const float sign = dot < 0 ? -1.f : 1.f;
    dot = std::min(1.f, std::abs(dot));
    float left = 1 - t, right = t;
    if (dot < .9995f)
    {
        const float angle = std::acos(dot);
        left = std::sin((1 - t) * angle) / std::sin(angle);
        right = std::sin(t * angle) / std::sin(angle);
    }
    float squared = 0;
    for (int i = 0; i < 4; ++i)
    {
        result.rotation[i] = a.rotation[i] * left + b.rotation[i] * right * sign;
        squared += result.rotation[i] * result.rotation[i];
    }
    for (float& value : result.rotation)
    {
        value /= std::sqrt(squared);
    }
    return result;
}
} // namespace

SceneMatrix SkeletalAnimation::Matrix(const BonePose& pose)
{
    const auto& q = pose.rotation;
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    auto result = SceneMatrix::Identity();
    result.m[0] = 1 - 2 * (y * y + z * z);
    result.m[1] = 2 * (x * y + z * w);
    result.m[2] = 2 * (x * z - y * w);
    result.m[4] = 2 * (x * y - z * w);
    result.m[5] = 1 - 2 * (x * x + z * z);
    result.m[6] = 2 * (y * z + x * w);
    result.m[8] = 2 * (x * z + y * w);
    result.m[9] = 2 * (y * z - x * w);
    result.m[10] = 1 - 2 * (x * x + y * y);
    result.m[12] = pose.translation.x;
    result.m[13] = pose.translation.y;
    result.m[14] = pose.translation.z;
    return result;
}

bool SkeletalAnimation::Read(std::istream& input,
                             std::uint64_t meshChecksum,
                             std::uint32_t vertexCount,
                             SkeletalClipData& destination,
                             std::string& error)
{
    error.clear();
    try
    {
        unsigned char header[64]{};
        if (!input.read(reinterpret_cast<char*>(header), sizeof(header)))
        {
            return Fail(error, "skin_truncated_header");
        }
        if (std::memcmp(header, "SGSKIN1\0", 8) != 0 || U32(header + 8) != 1 || U32(header + 44) ||
            U64(header + 56))
        {
            return Fail(error, "skin_format");
        }
        const auto bones = U32(header + 12), vertices = U32(header + 16), frames = U32(header + 20);
        const float fps = Float(header + 24), duration = Float(header + 28);
        if (!bones || bones > MaximumBones || !vertices || vertices > 90000 || vertices != vertexCount ||
            frames < 2 || frames > MaximumFrames || U64(header + 32) != meshChecksum)
        {
            return Fail(error, "skin_capacity_or_mesh_mismatch");
        }
        if (!std::isfinite(fps) || fps < 1 || fps > 60 || !std::isfinite(duration) || duration <= 0 ||
            duration > 20 || std::abs((frames - 1) / fps - duration) > .0001f)
        {
            return Fail(error, "skin_clip_timing");
        }
        const std::uint64_t bytes =
            std::uint64_t(bones) * 76 + std::uint64_t(vertices) * 20 + std::uint64_t(frames) * bones * 40;
        if (U32(header + 40) != bytes)
        {
            return Fail(error, "skin_byte_count");
        }
        std::vector<unsigned char> payload(static_cast<std::size_t>(bytes));
        if (!input.read(reinterpret_cast<char*>(payload.data()), payload.size()) ||
            input.peek() != std::char_traits<char>::eof())
        {
            return Fail(error, "skin_file_length");
        }
        std::uint64_t hash = 14695981039346656037ull;
        for (auto byte : payload)
        {
            hash = (hash ^ byte) * 1099511628211ull;
        }
        if (hash != U64(header + 48))
        {
            return Fail(error, "skin_checksum");
        }
        SkeletalClipData next;
        next.bones.reserve(bones);
        next.influences.reserve(vertices);
        next.frameCount = frames;
        next.fps = fps;
        next.duration = duration;
        std::set<std::string> names;
        Palette bindWorld;
        const auto* p = payload.data();
        for (std::uint32_t i = 0; i < bones; ++i, p += 76)
        {
            SkeletonBone bone;
            const auto parent = U32(p);
            if ((i == 0 && parent != 0xffffffffu) || (i > 0 && parent >= i))
            {
                return Fail(error, "skin_hierarchy");
            }
            bone.parent = i == 0 ? -1 : int(parent);
            const auto* end = std::find(p + 4, p + 36, 0);
            if (end == p + 4 || end == p + 36)
            {
                return Fail(error, "skin_bone_name");
            }
            for (const auto* c = p + 4; c != end; ++c)
            {
                if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') ||
                      *c == '_' || *c == '-' || *c == '.'))
                {
                    return Fail(error, "skin_bone_name");
                }
            }
            bone.name.assign(reinterpret_cast<const char*>(p + 4), reinterpret_cast<const char*>(end));
            if (!names.insert(bone.name).second || !Pose(p + 36, bone.bind))
            {
                return Fail(error, "skin_bind_pose");
            }
            bindWorld[i] = Matrix(bone.bind);
            if (bone.parent >= 0)
            {
                bindWorld[i] = bindWorld[bone.parent] * bindWorld[i];
            }
            if (!bindWorld[i].Inverse(bone.inverseBind))
            {
                return Fail(error, "skin_inverse_bind");
            }
            next.bones.push_back(bone);
        }
        for (std::uint32_t i = 0; i < vertices; ++i, p += 20)
        {
            SkinInfluence influence;
            float total = 0;
            for (int j = 0; j < 4; ++j)
            {
                influence.joints[j] = p[j];
                influence.weights[j] = Float(p + 4 + j * 4);
                if (p[j] >= bones || !std::isfinite(influence.weights[j]) || influence.weights[j] < 0 ||
                    influence.weights[j] > 1)
                {
                    return Fail(error, "skin_influence");
                }
                total += influence.weights[j];
            }
            if (std::abs(total - 1) > .0001f)
            {
                return Fail(error, "skin_weight_sum");
            }
            next.influences.push_back(influence);
        }
        next.frames.resize(std::size_t(frames) * bones);
        for (auto& pose : next.frames)
        {
            if (!Pose(p, pose))
            {
                return Fail(error, "skin_key_pose");
            }
            p += 40;
        }
        for (std::uint32_t i = 0; i < bones; ++i)
        {
            const auto& a = next.frames[i];
            const auto& b = next.frames[(frames - 1) * bones + i];
            const auto delta = a.translation - b.translation;
            float dot = 0;
            for (int j = 0; j < 4; ++j)
            {
                dot += a.rotation[j] * b.rotation[j];
            }
            if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z > 1e-8f || std::abs(dot) < .99999f)
            {
                return Fail(error, "skin_open_loop");
            }
        }
        destination = std::move(next);
        return true;
    }
    catch (...)
    {
        return Fail(error, "skin_read_exception");
    }
}

bool SkeletalAnimation::Load(const std::wstring& path,
                             std::uint64_t meshChecksum,
                             std::uint32_t vertexCount,
                             SkeletalClipData& destination,
                             std::string& error)
{
    CpuScope scope(CpuMetric::SkeletonImport);
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        return Fail(error, "skin_file_unavailable");
    }
    return Read(file, meshChecksum, vertexCount, destination, error);
}

bool SkeletalAnimation::Sample(const SkeletalClipData& clip, double seconds, Palette& destination)
{
    const auto count = clip.bones.size();
    if (!std::isfinite(seconds) || count == 0 || count > MaximumBones || clip.frameCount < 2 ||
        clip.frameCount > MaximumFrames || clip.duration > 20 || clip.fps > 60 ||
        !std::isfinite(clip.duration) || clip.duration <= 0 || !std::isfinite(clip.fps) || clip.fps <= 0 ||
        clip.frames.size() != std::size_t(clip.frameCount) * count ||
        std::abs((clip.frameCount - 1) / clip.fps - clip.duration) > .0001f)
    {
        return false;
    }
    const double frame = std::fmod(std::max(0., seconds), double(clip.duration)) * clip.fps;
    const auto index = std::min(std::uint32_t(frame), clip.frameCount - 2);
    const float t = float(std::min(1., frame - index));
    Palette next, world;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& bone = clip.bones[i];
        if (bone.parent < -1 || bone.parent >= int(i))
        {
            return false;
        }
        world[i] =
            Matrix(Interpolate(clip.frames[index * count + i], clip.frames[(index + 1) * count + i], t));
        if (bone.parent >= 0)
        {
            world[i] = world[bone.parent] * world[i];
        }
        next[i] = world[i] * bone.inverseBind;
    }
    destination = next;
    return true;
}
} // namespace tutorial
