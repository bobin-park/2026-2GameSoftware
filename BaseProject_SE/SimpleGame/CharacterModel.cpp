#include "stdafx.h"
#include "CharacterModel.h"
#include "Profiler.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <set>
#include <stdexcept>

namespace tutorial
{
namespace
{
class Reader
{
public:
    explicit Reader(const std::vector<unsigned char>& data) : bytes(data)
    {
    }

    std::uint32_t U32()
    {
        Require(4);
        std::uint32_t result = 0;
        for (int i = 0; i < 4; ++i)
        {
            result |= std::uint32_t(bytes[offset++]) << (i * 8);
        }
        return result;
    }

    std::uint64_t U64()
    {
        const auto low = U32();
        return low | (std::uint64_t(U32()) << 32);
    }

    float Float()
    {
        const auto value = U32();
        float result;
        std::memcpy(&result, &value, 4);
        if (!std::isfinite(result))
        {
            throw std::runtime_error("non-finite value");
        }
        return result;
    }

    unsigned Byte()
    {
        Require(1);
        return bytes[offset++];
    }

    std::string Name(unsigned size)
    {
        Require(size);
        std::string result;
        bool ended = false;
        for (unsigned i = 0; i < size; ++i)
        {
            const auto c = Byte();
            if (!c)
            {
                ended = true;
            }
            else if (ended || c < 32 || c > 126)
            {
                throw std::runtime_error("invalid fixed name");
            }
            else
            {
                result += char(c);
            }
        }
        if (!ended || result.empty())
        {
            throw std::runtime_error("unterminated name");
        }
        return result;
    }

    Vec3 Vector()
    {
        const float x = Float(), y = Float(), z = Float();
        return {x, y, z};
    }

    CharacterPose Pose()
    {
        CharacterPose p;
        p.rigid.translation = Vector();
        float length = 0;
        for (auto& q : p.rigid.rotation)
        {
            q = Float();
            length += q * q;
        }
        p.scale = Vector();
        if (std::abs(length - 1) > .002f || std::abs(p.scale.x - 1) > .00002f ||
            std::abs(p.scale.y - 1) > .00002f || std::abs(p.scale.z - 1) > .00002f ||
            std::abs(p.rigid.translation.x) > 20 || std::abs(p.rigid.translation.y) > 20 ||
            std::abs(p.rigid.translation.z) > 20)
        {
            throw std::runtime_error("invalid bone transform");
        }
        for (auto& q : p.rigid.rotation)
        {
            q /= std::sqrt(length);
        }
        return p;
    }

    void Require(std::size_t count)
    {
        if (count > bytes.size() - offset)
        {
            throw std::runtime_error("truncated character");
        }
    }

    std::size_t offset = 0;
    const std::vector<unsigned char>& bytes;
};
} // namespace

SceneMatrix CharacterModel::Matrix(const CharacterPose& pose)
{
    auto result = SkeletalAnimation::Matrix(pose.rigid);
    for (int row = 0; row < 3; ++row)
    {
        result.m[row] *= pose.scale.x;
        result.m[4 + row] *= pose.scale.y;
        result.m[8 + row] *= pose.scale.z;
    }
    return result;
}

std::array<float, 8> CharacterModel::DualQuaternion(const SceneMatrix& matrix)
{
    // Exported bones are rigid (only float-roundoff scale is accepted).
    const auto* m = matrix.m;
    std::array<float, 8> q{};
    const float trace = m[0] + m[5] + m[10];
    if (trace > 0)
    {
        const float s = std::sqrt(trace + 1) * 2;
        q[3] = s * .25f;
        q[0] = (m[6] - m[9]) / s;
        q[1] = (m[8] - m[2]) / s;
        q[2] = (m[1] - m[4]) / s;
    }
    else
    {
        const int i = m[0] > m[5] && m[0] > m[10] ? 0 : m[5] > m[10] ? 1 : 2;
        const int j = (i + 1) % 3, k = (i + 2) % 3;
        const float s = std::sqrt(1 + m[i * 5] - m[j * 5] - m[k * 5]) * 2;
        q[i] = s * .25f;
        q[j] = (m[i * 4 + j] + m[j * 4 + i]) / s;
        q[k] = (m[i * 4 + k] + m[k * 4 + i]) / s;
        q[3] = (m[j * 4 + k] - m[k * 4 + j]) / s;
    }
    float length = 0;
    for (unsigned i = 0; i < 4; ++i)
    {
        length += q[i] * q[i];
    }
    for (unsigned i = 0; i < 4; ++i)
    {
        q[i] /= std::sqrt(length);
    }
    const float x = m[12], y = m[13], z = m[14];
    q[4] = .5f * (x * q[3] + y * q[2] - z * q[1]);
    q[5] = .5f * (y * q[3] + z * q[0] - x * q[2]);
    q[6] = .5f * (z * q[3] + x * q[1] - y * q[0]);
    q[7] = -.5f * (x * q[0] + y * q[1] + z * q[2]);
    return q;
}

bool CharacterModel::Read(std::istream& input, CharacterModel& result, std::string& error)
{
    CpuScope scope(CpuMetric::SkeletonImport);
    try
    {
        input.seekg(0, std::ios::end);
        const auto size = input.tellg();
        if (size < 44 || size > 64 * 1024 * 1024)
        {
            throw std::runtime_error("character file size out of range");
        }
        input.seekg(0);
        std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
        if (!input.read(reinterpret_cast<char*>(bytes.data()), size))
        {
            throw std::runtime_error("character read failed");
        }
        Reader r(bytes);
        if (r.Name(8) != "SGCHAR1" || r.U32() != 1)
        {
            throw std::runtime_error("unsupported character format");
        }
        const auto bones = r.U32(), vertices = r.U32(), parts = r.U32(), clips = r.U32();
        CharacterModel data;
        data.socket = r.U32();
        data.scale = r.Float();
        const auto expected = r.U64();
        std::uint64_t hash = 14695981039346656037ULL;
        for (std::size_t i = 44; i < bytes.size(); ++i)
        {
            hash = (hash ^ bytes[i]) * 1099511628211ULL;
        }
        if (!bones || bones > MaximumBones || !vertices || vertices > 300000 || vertices % 3 || !parts ||
            parts > 16 || (clips != 3 && clips != 7) || data.socket >= bones || data.scale < .1f ||
            data.scale > 10 || hash != expected)
        {
            throw std::runtime_error("invalid character header or checksum");
        }
        data.bones.resize(bones);
        std::array<SceneMatrix, MaximumBones> bindWorld;
        std::set<std::string> names;
        for (unsigned i = 0; i < bones; ++i)
        {
            auto& bone = data.bones[i];
            bone.parent = static_cast<std::int32_t>(r.U32());
            bone.name = r.Name(32);
            const auto pose = r.Pose();
            bone.bind = pose.rigid;
            if (bone.parent < -1 || bone.parent >= int(i) || !names.insert(bone.name).second)
            {
                throw std::runtime_error("invalid bone hierarchy");
            }
            bindWorld[i] =
                (bone.parent < 0 ? SceneMatrix::Identity() : bindWorld[bone.parent]) * Matrix(pose);
            if (!bindWorld[i].Inverse(bone.inverseBind))
            {
                throw std::runtime_error("singular bind transform");
            }
        }
        unsigned end = 0;
        for (unsigned i = 0; i < parts; ++i)
        {
            CharacterPart part;
            part.first = r.U32();
            part.count = r.U32();
            part.material = r.U32();
            if (part.first != end || !part.count || part.count % 3 || part.count > vertices - end ||
                part.material != i)
            {
                throw std::runtime_error("invalid draw range");
            }
            end += part.count;
            data.parts.push_back(part);
        }
        if (end != vertices)
        {
            throw std::runtime_error("incomplete mesh ranges");
        }
        data.vertices.resize(vertices);
        for (auto& v : data.vertices)
        {
            v.position = r.Vector();
            v.normal = r.Vector();
            v.uv[0] = r.Float();
            v.uv[1] = r.Float();
            if (std::abs(v.position.x) > 20 || std::abs(v.position.y) > 20 || std::abs(v.position.z) > 20 ||
                std::abs(v.normal.x * v.normal.x + v.normal.y * v.normal.y + v.normal.z * v.normal.z - 1) >
                    .01f ||
                std::abs(v.uv[0]) > 10 || std::abs(v.uv[1]) > 10)
            {
                throw std::runtime_error("invalid vertex");
            }
            for (auto& j : v.joints)
            {
                j = static_cast<std::uint8_t>(r.Byte());
                if (j >= bones)
                {
                    throw std::runtime_error("invalid skin joint");
                }
            }
            float total = 0;
            for (auto& w : v.weights)
            {
                w = r.Float();
                if (w < 0 || w > 1)
                {
                    throw std::runtime_error("invalid skin weight");
                }
                total += w;
            }
            if (std::abs(total - 1) > .001f)
            {
                throw std::runtime_error("unnormalized weights");
            }
        }
        const char* clipNames[] = {"Idle", "Walk", "Run", "Harvest", "ToolUse", "Hit", "Death"};
        for (unsigned i = 0; i < clips; ++i)
        {
            if (r.Name(32) != clipNames[i])
            {
                throw std::runtime_error("incorrect locomotion clip order");
            }
            auto& clip = data.clips[i];
            clip.frames = r.U32();
            clip.fps = r.Float();
            clip.speed = r.Float();
            if (clip.frames < 2 || clip.frames > 1201 || clip.fps < 1 || clip.fps > 60 ||
                ((i == 1 || i == 2) ? clip.speed <= 0 : clip.speed != 0) || clip.speed > 20)
            {
                throw std::runtime_error("invalid clip timing");
            }
            r.Require(std::size_t(clip.frames) * bones * 40);
            clip.poses.reserve(std::size_t(clip.frames) * bones);
            for (unsigned j = 0; j < clip.frames * bones; ++j)
            {
                clip.poses.push_back(r.Pose());
            }
        }
        if (r.offset != bytes.size())
        {
            throw std::runtime_error("unexpected trailing data");
        }
        result = std::move(data);
        error.clear();
        return true;
    }
    catch (const std::exception& exception)
    {
        error = exception.what();
        return false;
    }
}

bool CharacterModel::Load(const std::wstring& path, CharacterModel& result, std::string& error)
{
    std::ifstream file(path, std::ios::binary);
    return Read(file, result, error);
}

CharacterPose CharacterModel::Blend(const CharacterPose& a, const CharacterPose& b, float t)
{
    CharacterPose result;
    result.rigid.translation = a.rigid.translation * (1 - t) + b.rigid.translation * t;
    result.scale = a.scale * (1 - t) + b.scale * t;
    float dot = 0;
    for (unsigned i = 0; i < 4; ++i)
    {
        dot += a.rigid.rotation[i] * b.rigid.rotation[i];
    }
    const float sign = dot < 0 ? -1.f : 1.f;
    dot = std::min(1.f, std::abs(dot));
    const float theta = std::acos(dot);
    const float wa = dot > .9995f ? 1 - t : std::sin((1 - t) * theta) / std::sin(theta);
    const float wb = dot > .9995f ? t : std::sin(t * theta) / std::sin(theta);
    float length = 0;
    for (unsigned i = 0; i < 4; ++i)
    {
        result.rigid.rotation[i] = wa * a.rigid.rotation[i] + wb * sign * b.rigid.rotation[i];
        length += result.rigid.rotation[i] * result.rigid.rotation[i];
    }
    for (auto& q : result.rigid.rotation)
    {
        q /= std::sqrt(length);
    }
    return result;
}

CharacterPose CharacterModel::Sample(unsigned clipIndex, unsigned bone, double seconds) const
{
    const auto& clip = clips[clipIndex];
    const double frame = clipIndex < 3 ? std::fmod(std::max(0.0, seconds) * clip.fps, double(clip.frames - 1))
                                       : std::min(std::max(0.0, seconds) * clip.fps, double(clip.frames - 1));
    const unsigned first = std::min(unsigned(frame), clip.frames - 2);
    return Blend(clip.poses[first * bones.size() + bone],
                 clip.poses[(first + 1) * bones.size() + bone],
                 float(frame - first));
}

void CharacterPlayback::Update(const CharacterModel& model,
                               Vec3 position,
                               double time,
                               unsigned sceneRevision,
                               bool paused,
                               bool moving,
                               bool running,
                               float worldScale,
                               unsigned action,
                               float actionProgress)
{
    CpuScope scope(CpuMetric::AnimationSample);
    const double dt = time - lastTime;
    const float distance = Distance(position, previous);
    if (action < 3 || action >= model.clips.size() || model.clips[action].frames < 2)
    {
        action = 0;
    }
    const bool reset = !initialized || revision != sceneRevision || dt < 0 || dt > .5 || distance > 2;
    if (reset)
    {
        clip = action;
        clipTime = action ? std::max(0.f, std::min(1.f, actionProgress)) * (model.clips[action].frames - 1) /
                                model.clips[action].fps
                          : 0;
        blendTime = 1;
        initialized = true;
    }
    else if (!paused && dt > 0)
    {
        const unsigned next = action ? action : moving && distance > .00001f ? (running ? 2 : 1) : 0;
        if (next != clip)
        {
            transition = pose;
            const double phase =
                clip > 0 && clip < 3 ? clipTime * model.clips[clip].fps / (model.clips[clip].frames - 1) : 0;
            clip = next;
            clipTime =
                clip ? std::fmod(phase, 1.0) * (model.clips[clip].frames - 1) / model.clips[clip].fps : 0;
            blendTime = 0;
        }
        const double duration = (model.clips[clip].frames - 1) / double(model.clips[clip].fps);
        if (action)
        {
            clipTime = std::max(0.f, std::min(1.f, actionProgress)) * duration;
        }
        else
        {
            clipTime += clip ? distance / (model.clips[clip].speed * std::max(.01f, worldScale)) : dt;
            clipTime = std::fmod(clipTime, duration);
        }
        blendTime = std::min(1.f, blendTime + float(dt) / (action ? .05f : .15f));
    }
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        const auto target = model.Sample(clip, i, clipTime);
        pose[i] = blendTime >= 1 ? target : CharacterModel::Blend(transition[i], target, blendTime);
        const int parent = model.bones[i].parent;
        worldBones[i] =
            (parent < 0 ? SceneMatrix::Identity() : worldBones[parent]) * CharacterModel::Matrix(pose[i]);
        skin[i] = worldBones[i] * model.bones[i].inverseBind;
    }
    lastTime = time;
    previous = position;
    revision = sceneRevision;
}
} // namespace tutorial
