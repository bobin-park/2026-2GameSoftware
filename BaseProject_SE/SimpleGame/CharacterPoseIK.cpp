#include "stdafx.h"
#include "CharacterPoseIK.h"
#include "Profiler.h"
#include <algorithm>

namespace tutorial
{
namespace character_ik
{
namespace
{
float Dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 Cross(Vec3 a, Vec3 b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

SceneMatrix Around(Vec3 point, const SceneMatrix& rotation)
{
    auto result = rotation;
    const auto delta = point - rotation.Point(point);
    result.m[12] = delta.x;
    result.m[13] = delta.y;
    result.m[14] = delta.z;
    return result;
}
} // namespace

int Bone(const CharacterModel& model, const std::string& name)
{
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        if (model.bones[i].name == name)
        {
            return int(i);
        }
    }
    return -1;
}

float Length(Vec3 value)
{
    return std::sqrt(Dot(value, value));
}

SceneMatrix RotationBetween(Vec3 from, Vec3 to)
{
    const float a = Length(from), b = Length(to);
    if (a < .000001f || b < .000001f)
    {
        return SceneMatrix::Identity();
    }
    from = from * (1 / a);
    to = to * (1 / b);
    const float dot = std::max(-1.f, std::min(1.f, Dot(from, to)));
    Vec3 axis = Cross(from, to);
    BonePose pose;
    if (dot < -.9999f)
    {
        axis = Cross(from, std::abs(from.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0});
        axis = axis * (1 / Length(axis));
        pose.rotation = {{axis.x, axis.y, axis.z, 0}};
    }
    else
    {
        const float length = std::sqrt(2 * (1 + dot));
        pose.rotation = {{axis.x / length, axis.y / length, axis.z / length, length * .5f}};
    }
    return SkeletalAnimation::Matrix(pose);
}

void TransformBranch(const CharacterModel& model,
                     CharacterPlayback::Palette& world,
                     unsigned root,
                     const SceneMatrix& transform)
{
    std::array<bool, CharacterModel::MaximumBones> affected{};
    for (unsigned i = root; i < model.bones.size(); ++i)
    {
        affected[i] = i == root || (model.bones[i].parent >= 0 && affected[model.bones[i].parent]);
        if (affected[i])
        {
            world[i] = transform * world[i];
        }
    }
}

bool Leg(const CharacterModel& model,
         CharacterPlayback::Palette& world,
         unsigned hip,
         unsigned knee,
         unsigned ankle,
         Vec3 target)
{
    const Vec3 a = world[hip].Point({}), b = world[knee].Point({}), c = world[ankle].Point({});
    const float upper = Length(b - a), lower = Length(c - b), distance = Length(target - a);
    if (distance < .00001f || distance >= upper + lower - .0001f ||
        distance <= std::abs(upper - lower) + .0001f)
    {
        return false;
    }
    const Vec3 direction = (target - a) * (1 / distance);
    Vec3 bend = b - a - direction * Dot(b - a, direction);
    if (Length(bend) < .00001f)
    {
        bend = Vec3{0, 0, 1} - direction * direction.z;
    }
    if (Length(bend) < .00001f)
    {
        bend = Vec3{1, 0, 0} - direction * direction.x;
    }
    bend = bend * (1 / Length(bend));
    const float along = (upper * upper - lower * lower + distance * distance) / (2 * distance);
    const float height = std::sqrt(std::max(0.f, upper * upper - along * along));
    const Vec3 desiredKnee = a + direction * along + bend * height;
    TransformBranch(model, world, hip, Around(a, RotationBetween(b - a, desiredKnee - a)));
    const Vec3 pivot = world[knee].Point({});
    TransformBranch(model,
                    world,
                    knee,
                    Around(pivot, RotationBetween(world[ankle].Point({}) - pivot, target - pivot)));
    return Length(world[ankle].Point({}) - target) < .0001f;
}

void Orient(const CharacterModel& model,
            CharacterPlayback::Palette& world,
            unsigned bone,
            const SceneMatrix& rotation)
{
    auto current = world[bone];
    current.m[12] = current.m[13] = current.m[14] = 0;
    SceneMatrix inverse;
    if (current.Inverse(inverse))
    {
        auto desired = rotation;
        desired.m[12] = desired.m[13] = desired.m[14] = 0;
        TransformBranch(model, world, bone, Around(world[bone].Point({}), desired * inverse));
    }
}
} // namespace character_ik

void CharacterPoseCorrection::Configure(const CharacterModel& model)
{
    *this = CharacterPoseCorrection{};
    for (unsigned side = 0; side < 2; ++side)
    {
        auto& foot = feet[side];
        const std::string suffix = side ? "_R" : "_L";
        foot.hip = character_ik::Bone(model, "thigh" + suffix);
        foot.knee = character_ik::Bone(model, "shin" + suffix);
        foot.ankle = character_ik::Bone(model, "foot" + suffix);
        if (foot.ankle < 0 || foot.hip < 0 || foot.knee < 0)
        {
            foot.ankle = -1;
            continue;
        }
        std::array<bool, CharacterModel::MaximumBones> below{};
        for (unsigned i = unsigned(foot.ankle); i < model.bones.size(); ++i)
        {
            below[i] = int(i) == foot.ankle || (model.bones[i].parent >= 0 && below[model.bones[i].parent]);
        }
        float minimum = 100;
        Vec3 lowest;
        for (const auto& vertex : model.vertices)
        {
            float weight = 0;
            for (unsigned j = 0; j < 8; ++j)
            {
                if (below[vertex.joints[j]])
                {
                    weight += vertex.weights[j];
                }
            }
            if (weight > .6f && vertex.position.y < minimum)
            {
                minimum = vertex.position.y;
                lowest = vertex.position;
            }
        }
        if (minimum == 100)
        {
            foot.ankle = -1;
            continue;
        }
        foot.sole = model.bones[foot.ankle].inverseBind.Point(lowest);
    }
}

unsigned CharacterPoseCorrection::PlantedFeet() const
{
    return unsigned(feet[0].planted) + unsigned(feet[1].planted);
}

void CharacterPoseCorrection::Ground(const CharacterModel& model,
                                     CharacterPlayback& playback,
                                     const SceneMatrix& placement,
                                     double time,
                                     unsigned revision,
                                     bool paused)
{
    CpuScope scope(CpuMetric::AnimationSample);
    const double dt = time - previousTime;
    const Vec3 position = placement.Point({});
    if (cached && (paused || dt == 0) && revision == previousRevision &&
        Distance(position, previousPosition) < .00001f && previousClip == playback.Clip())
    {
        playback.worldBones = cachedWorld;
        for (unsigned i = 0; i < model.bones.size(); ++i)
        {
            playback.skin[i] = playback.worldBones[i] * model.bones[i].inverseBind;
        }
        previousTime = time;
        return;
    }
    const bool reset = previousTime < 0 || revision != previousRevision || dt < 0 || dt > .5 ||
                       Distance(position, previousPosition) > 2 || previousClip != playback.Clip();
    SceneMatrix inverse;
    if (!placement.Inverse(inverse))
    {
        return;
    }
    maximumSlip = 0;
    for (auto& foot : feet)
    {
        if (foot.ankle < 0)
        {
            continue;
        }
        if (reset || playback.Clip() == 0 || playback.Clip() >= 3)
        {
            foot.planted = foot.released = false;
            foot.lift = 0;
            foot.releaseBlend = 0;
            continue;
        }
        auto& bones = playback.worldBones;
        const auto authored = bones[foot.ankle];
        const Vec3 sole = authored.Point(foot.sole);
        const bool contact = sole.y < .035f;
        if (!contact)
        {
            foot.planted = foot.released = false;
        }
        if (contact && !foot.planted && !foot.released)
        {
            foot.rotation = placement * authored;
            foot.anchor = foot.rotation.Point(foot.sole);
            foot.anchor.y = position.y;
            foot.planted = true;
        }
        if (foot.planted)
        {
            const auto desiredRotation = inverse * foot.rotation;
            auto rotation = desiredRotation;
            rotation.m[12] = rotation.m[13] = rotation.m[14] = 0;
            const Vec3 target = inverse.Point(foot.anchor) - rotation.Point(foot.sole);
            if (character_ik::Length(target - authored.Point({})) > .24f ||
                !character_ik::Leg(model, bones, foot.hip, foot.knee, foot.ankle, target))
            {
                foot.planted = false;
                foot.released = true;
                foot.releaseOffset = target - authored.Point({});
                foot.releaseBlend = 1;
            }
            else
            {
                character_ik::Orient(model, bones, foot.ankle, rotation);
                maximumSlip = std::max(
                    maximumSlip,
                    character_ik::Length(placement.Point(bones[foot.ankle].Point(foot.sole)) - foot.anchor));
            }
        }
        // Reach-limited release must lift rather than drag the sole along the ground.
        if (!paused && dt > 0)
        {
            const float desired = contact && foot.released ? .065f : 0;
            foot.lift += (desired - foot.lift) * std::min(1.f, float(dt) * 24);
        }
        if (!foot.planted && (foot.lift > .0001f || foot.releaseBlend > .0001f))
        {
            Vec3 target = authored.Point({}) + foot.releaseOffset * foot.releaseBlend + Vec3{0, foot.lift, 0};
            const Vec3 hip = bones[foot.hip].Point({});
            const float reach =
                character_ik::Length(bones[foot.knee].Point({}) - hip) +
                character_ik::Length(bones[foot.ankle].Point({}) - bones[foot.knee].Point({})) - .002f;
            const float distance = character_ik::Length(target - hip);
            if (distance > reach)
            {
                target = hip + (target - hip) * (reach / distance);
            }
            character_ik::Leg(model, bones, foot.hip, foot.knee, foot.ankle, target);
            character_ik::Orient(model, bones, foot.ankle, authored);
        }
        if (!paused && dt > 0 && !foot.planted)
        {
            foot.releaseBlend *= std::exp(-float(dt) * 18);
        }
    }
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        playback.skin[i] = playback.worldBones[i] * model.bones[i].inverseBind;
    }
    previousTime = time;
    previousPosition = position;
    previousRevision = revision;
    previousClip = playback.Clip();
    cachedWorld = playback.worldBones;
    cached = true;
}
} // namespace tutorial
