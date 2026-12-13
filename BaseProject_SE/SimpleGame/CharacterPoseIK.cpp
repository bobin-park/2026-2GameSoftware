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
    pelvis = character_ik::Bone(model, "pelvis");
    spine = character_ik::Bone(model, "spine");
    head = character_ik::Bone(model, "head");
    upperArm = character_ik::Bone(model, "upper_arm_R");
    forearm = character_ik::Bone(model, "forearm_R");
    hand = character_ik::Bone(model, "hand_R");
    unsigned fingerIndex = 0;
    for (unsigned digit = 0; digit < 4; ++digit)
    {
        for (unsigned segment = 0; segment < 3; ++segment)
        {
            fingers[fingerIndex++] =
                character_ik::Bone(model,
                                   "finger_R_" + std::to_string(digit) + "_" + std::to_string(segment));
        }
    }
    fingers[12] = character_ik::Bone(model, "thumb_R_0");
    fingers[13] = character_ik::Bone(model, "thumb_R_1");
    leftUpperArm = character_ik::Bone(model, "upper_arm_L");
    leftForearm = character_ik::Bone(model, "forearm_L");
    leftHand = character_ik::Bone(model, "hand_L");
    fingerIndex = 0;
    for (unsigned digit = 0; digit < 4; ++digit)
    {
        for (unsigned segment = 0; segment < 3; ++segment)
        {
            leftFingers[fingerIndex++] =
                character_ik::Bone(model,
                                   "finger_L_" + std::to_string(digit) + "_" + std::to_string(segment));
        }
    }
    leftFingers[12] = character_ik::Bone(model, "thumb_L_0");
    leftFingers[13] = character_ik::Bone(model, "thumb_L_1");
    for (unsigned i = 0; i < tail.size(); ++i)
    {
        tail[i] = character_ik::Bone(model, "tail_" + std::to_string(i));
    }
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

SceneMatrix CharacterPoseCorrection::RightToolSocket(const CharacterPlayback& playback) const
{
    if (hand < 0)
    {
        return SceneMatrix::Identity();
    }
    // Tool +Y follows the across-palm X axis; +Z is the palm normal.
    auto grip = SceneMatrix::Identity();
    grip.m[0] = 0;
    grip.m[1] = -1;
    grip.m[4] = 1;
    grip.m[5] = 0;
    grip.m[13] = .055f;
    grip.m[14] = .040f;
    return playback.worldBones[hand] * grip;
}

void CharacterPoseCorrection::HoldRightTool(const CharacterModel& model,
                                            CharacterPlayback& playback,
                                            CharacterTool tool)
{
    if (tool != CharacterTool::None)
    {
        HoldItemHand(model, playback, upperArm, forearm, hand, fingers, false);
    }
}

SceneMatrix CharacterPoseCorrection::LeftFoodSocket(const CharacterPlayback& playback) const
{
    if (leftHand < 0)
    {
        return SceneMatrix::Identity();
    }
    auto grip = SceneMatrix::Identity();
    grip.m[0] = 0;
    grip.m[1] = 1;
    grip.m[4] = -1;
    grip.m[5] = 0;
    grip.m[13] = .055f;
    grip.m[14] = .040f;
    return playback.worldBones[leftHand] * grip;
}

void CharacterPoseCorrection::HoldLeftFood(const CharacterModel& model, CharacterPlayback& playback)
{
    HoldItemHand(model, playback, leftUpperArm, leftForearm, leftHand, leftFingers, true);
}

void CharacterPoseCorrection::HoldItemHand(const CharacterModel& model,
                                           CharacterPlayback& playback,
                                           int arm,
                                           int elbow,
                                           int palm,
                                           const std::array<int, 14>& digits,
                                           bool left)
{
    CpuScope scope(CpuMetric::AnimationSample);
    if (palm < 0 || arm < 0 || elbow < 0 || playback.Clip() == 6)
    {
        return;
    }
    auto& bones = playback.worldBones;
    if (playback.Clip() != 4 && playback.Clip() != 5)
    {
        // Carry without replacing the approved walk/run shoulder rhythm.
        const Vec3 target = bones[palm].Point({}) + Vec3{0, .10f, .12f};
        character_ik::Leg(model, bones, arm, elbow, palm, target);
        const float side = left ? -1.f : 1.f;
        const Vec3 shaft{0, .9928768f * side, .1191452f * side};
        const Vec3 normal{0, -.1191452f, .9928768f};
        auto rotation = SceneMatrix::Identity();
        rotation.m[0] = shaft.x;
        rotation.m[1] = shaft.y;
        rotation.m[2] = shaft.z;
        rotation.m[4] = -side;
        rotation.m[5] = rotation.m[6] = 0;
        rotation.m[8] = normal.x;
        rotation.m[9] = normal.y;
        rotation.m[10] = normal.z;
        character_ik::Orient(model, bones, palm, rotation);
    }
    for (unsigned i = 0; i < digits.size(); ++i)
    {
        const int bone = digits[i];
        if (bone < 0)
        {
            continue;
        }
        const float angles[] = {.35f, .45f, .25f};
        const float side = left ? -1.f : 1.f;
        const float x = (i < 12 ? angles[i % 3] : i == 12 ? .25f : .40f) * side;
        const float z = i == 12 ? -.25f * side : 0;
        BonePose rx, rz;
        rx.rotation = {{std::sin(x * .5f), 0, 0, std::cos(x * .5f)}};
        rz.rotation = {{0, 0, std::sin(z * .5f), std::cos(z * .5f)}};
        const int parent = model.bones[bone].parent;
        const auto rotation = (parent >= 0 ? bones[parent] : SceneMatrix::Identity()) *
                              SkeletalAnimation::Matrix(model.bones[bone].bind) *
                              SkeletalAnimation::Matrix(rz) * SkeletalAnimation::Matrix(rx);
        character_ik::Orient(model, bones, unsigned(bone), rotation);
    }
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        playback.skin[i] = bones[i] * model.bones[i].inverseBind;
    }
}

void CharacterPoseCorrection::HoldTorch(const CharacterModel& model, CharacterPlayback& playback)
{
    CpuScope scope(CpuMetric::AnimationSample);
    if (tail[2] < 0 || tail[3] < 0 || tail[4] < 0 || playback.Clip() == 6)
    {
        return;
    }
    auto& bones = playback.worldBones;
    const auto socket = bones[model.socket];
    // Preserve the authored attachment frame while the terminal tail wraps around the shaft.
    const Vec3 target = socket.Point({.070f, -.025f, 0});
    if (character_ik::Leg(model, bones, tail[2], tail[3], tail[4], target))
    {
        const Vec3 pivot = bones[tail[4]].Point({});
        auto rotation = character_ik::RotationBetween(bones[tail[4]].Normal({0, 1, 0}),
                                                      socket.Normal({-.058f, 0, -.069f}));
        const Vec3 offset = pivot - rotation.Point(pivot);
        rotation.m[12] = offset.x;
        rotation.m[13] = offset.y;
        rotation.m[14] = offset.z;
        character_ik::TransformBranch(model, bones, tail[4], rotation);
    }
    bones[model.socket] = socket; // nondeforming socket, fixed to the carried shaft
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        playback.skin[i] = bones[i] * model.bones[i].inverseBind;
    }
}

float CharacterPoseCorrection::ReachTail(const CharacterModel& model,
                                         CharacterPlayback& playback,
                                         const SceneMatrix& placement,
                                         Vec3 target,
                                         float amount)
{
    CpuScope scope(CpuMetric::AnimationSample);
    tailLimited = false;
    if (amount <= 0 || playback.Clip() != 3 || model.socket >= model.bones.size())
    {
        return 0;
    }
    for (int bone : tail)
    {
        if (bone < 0)
        {
            return 0;
        }
    }
    SceneMatrix inverse;
    if (!placement.Inverse(inverse))
    {
        return 0;
    }
    auto& bones = playback.worldBones;
    const Vec3 root = bones[tail[0]].Point({});
    const Vec3 tip = bones[model.socket].Point({});
    float length = 0;
    for (unsigned i = 0; i < tail.size(); ++i)
    {
        const unsigned next = i + 1 < tail.size() ? unsigned(tail[i + 1]) : model.socket;
        length += character_ik::Length(bones[next].Point({}) - bones[tail[i]].Point({}));
    }
    Vec3 goal = inverse.Point(target);
    const float distance = character_ik::Length(goal - root);
    if (distance > length * .90f)
    {
        goal = root + (goal - root) * (length * .90f / distance);
        tailLimited = true;
    }
    goal = tip + (goal - tip) * std::max(0.f, std::min(1.f, amount));
    for (unsigned iteration = 0; iteration < 20; ++iteration)
    {
        if (character_ik::Length(bones[model.socket].Point({}) - goal) < .001f)
        {
            break;
        }
        for (int index = int(tail.size()) - 1; index >= 0; --index)
        {
            const unsigned joint = unsigned(tail[index]);
            const Vec3 pivot = bones[joint].Point({});
            const auto delta =
                character_ik::RotationBetween(bones[model.socket].Point({}) - pivot, goal - pivot);
            const auto dq = CharacterModel::DualQuaternion(delta);
            BonePose rotation;
            rotation.rotation = {{dq[0], dq[1], dq[2], dq[3]}};
            const float angle = 2 * std::acos(std::min(1.f, std::abs(dq[3])));
            CharacterPose from, to;
            to.rigid = rotation;
            auto transform =
                CharacterModel::Matrix(CharacterModel::Blend(from, to, angle > .20f ? .20f / angle : 1));
            const Vec3 offset = pivot - transform.Point(pivot);
            transform.m[12] = offset.x;
            transform.m[13] = offset.y;
            transform.m[14] = offset.z;
            character_ik::TransformBranch(model, bones, joint, transform);
        }
    }
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        playback.skin[i] = bones[i] * model.bones[i].inverseBind;
    }
    return character_ik::Length(placement.Point(bones[model.socket].Point({})) - placement.Point(goal));
}

void CharacterPoseCorrection::OfferGift(const CharacterModel& model,
                                        CharacterPlayback& playback, float weight)
{
    if (leftUpperArm < 0 || leftForearm < 0 || leftHand < 0)
    {
        return;
    }

    CpuScope scope(CpuMetric::AnimationSample);
    auto& bones = playback.worldBones;
    const Vec3 shoulder = bones[leftUpperArm].Point({});
    const Vec3 elbow = bones[leftForearm].Point({});
    const SceneMatrix palm = bones[leftHand];
    const Vec3 wrist = palm.Point({});
    const float length = character_ik::Length(elbow - shoulder) + character_ik::Length(wrist - elbow);
    const Vec3 offered = shoulder + Vec3{.13f, -.37f, .79f} * length;
    const Vec3 target = wrist + (offered - wrist) * weight;
    if (character_ik::Leg(model, bones, leftUpperArm, leftForearm, leftHand, target))
    {
        character_ik::Orient(model, bones, leftHand, palm);
        for (unsigned i = 0; i < model.bones.size(); ++i)
        {
            playback.skin[i] = bones[i] * model.bones[i].inverseBind;
        }
    }
}

void CharacterPoseCorrection::Sit(const CharacterModel& model,
                                  CharacterPlayback& playback,
                                  float height,
                                  float weight)
{
    if (pelvis < 0 || weight <= 0.f)
    {
        return;
    }

    CpuScope scope(CpuMetric::AnimationSample);
    auto& bones = playback.worldBones;
    std::array<SceneMatrix, 2> standing{};
    for (size_t i = 0; i < feet.size(); ++i)
    {
        if (feet[i].ankle >= 0)
        {
            standing[i] = bones[feet[i].ankle];
        }
    }
    auto drop = SceneMatrix::Identity();
    drop.m[13] = (height + .085f - bones[pelvis].Point({}).y) * weight;
    drop.m[14] = -.08f * weight;
    character_ik::TransformBranch(model, bones, pelvis, drop);

    for (size_t i = 0; i < feet.size(); ++i)
    {
        const auto& foot = feet[i];
        if (foot.ankle < 0)
        {
            continue;
        }
        const Vec3 target = standing[i].Point({}) + Vec3{0, 0, .30f * weight};
        const Vec3 pivot = bones[foot.hip].Point({});
        const Vec3 thigh = bones[foot.knee].Point({}) - pivot;
        const Vec3 bent = thigh * (1.f - weight) + Vec3{0, -.05f, .36f} * weight;
        const auto rotation = character_ik::RotationBetween(thigh, bent);
        character_ik::TransformBranch(model, bones, foot.hip, character_ik::Around(pivot, rotation));
        if (character_ik::Leg(model, bones, foot.hip, foot.knee, foot.ankle, target))
        {
            character_ik::Orient(model, bones, foot.ankle, standing[i]);
        }
    }

    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        playback.skin[i] = bones[i] * model.bones[i].inverseBind;
    }
}

void CharacterPoseCorrection::Consume(const CharacterModel& model,
                                      CharacterPlayback& playback,
                                      float progress,
                                      bool drinking,
                                      bool canSupportCup)
{
    if (head < 0 || leftUpperArm < 0 || leftForearm < 0 || leftHand < 0)
    {
        return;
    }

    CpuScope scope(CpuMetric::AnimationSample);
    const auto smooth = [](float value)
    {
        const float t = std::max(0.f, std::min(1.f, value));
        return t * t * (3.f - 2.f * t);
    };
    const float lift = smooth(progress / .38f) * (1.f - smooth((progress - .56f) / .44f));
    const float contact = smooth((progress - .33f) / .12f) * (1.f - smooth((progress - .55f) / .14f));
    auto& bones = playback.worldBones;
    const Vec3 headPoint = bones[head].Point({});
    const Vec3 nearMouth = headPoint + (drinking ? Vec3{-.13f, -.21f, .28f}
                                               : Vec3{-.10f, -.15f, .25f});
    const auto reach = [&](int shoulderBone, int elbowBone, int palmBone, Vec3 goal, float weight)
    {
        const Vec3 shoulder = bones[shoulderBone].Point({});
        const Vec3 elbowPoint = bones[elbowBone].Point({});
        const Vec3 wrist = bones[palmBone].Point({});
        Vec3 target = wrist + (goal - wrist) * weight;
        const float maxReach = .98f * (character_ik::Length(elbowPoint - shoulder) +
                                      character_ik::Length(wrist - elbowPoint));
        const float distance = character_ik::Length(target - shoulder);
        if (distance > maxReach && distance > .0001f)
        {
            target = shoulder + (target - shoulder) * (maxReach / distance);
        }
        const SceneMatrix carry = bones[palmBone];
        if (character_ik::Leg(model, bones, shoulderBone, elbowBone, palmBone, target))
        {
            character_ik::Orient(model, bones, palmBone, carry);
        }
    };

    reach(leftUpperArm, leftForearm, leftHand, nearMouth, lift);
    if (drinking && canSupportCup && upperArm >= 0 && forearm >= 0 && hand >= 0)
    {
        reach(upperArm, forearm, hand, bones[leftHand].Point({}) + Vec3{.16f, .02f, .04f}, lift);
    }
    const float pitch = (drinking ? -.19f : .12f) * contact;
    const auto nod = character_ik::RotationBetween({0, 1, 0}, {0, std::cos(pitch), std::sin(pitch)});
    character_ik::TransformBranch(model, bones, head, character_ik::Around(headPoint, nod));
    if (drinking)
    {
        const float tilt = -.46f * contact;
        const auto tipCup = character_ik::RotationBetween({0, 1, 0}, {0, std::cos(tilt), std::sin(tilt)});
        character_ik::TransformBranch(model, bones, leftHand,
                                      character_ik::Around(bones[leftHand].Point({}), tipCup));
    }
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        playback.skin[i] = bones[i] * model.bones[i].inverseBind;
    }
}

void CharacterPoseCorrection::PickUp(const CharacterModel& model,
                                    CharacterPlayback& playback,
                                    float progress,
                                    bool useLeftHand)
{
    if (pelvis < 0 || spine < 0)
    {
        return;
    }

    CpuScope scope(CpuMetric::AnimationSample);
    const auto smooth = [](float value)
    {
        const float t = std::max(0.f, std::min(1.f, value));
        return t * t * (3.f - 2.f * t);
    };
    const float crouch = smooth(progress / .40f) * (1.f - smooth((progress - .48f) / .52f));
    const float reach = smooth((progress - .10f) / .34f) * (1.f - smooth((progress - .46f) / .35f));
    auto& bones = playback.worldBones;
    std::array<SceneMatrix, 2> ankles{};
    for (size_t i = 0; i < feet.size(); ++i)
    {
        if (feet[i].ankle >= 0)
        {
            ankles[i] = bones[feet[i].ankle];
        }
    }

    auto shift = SceneMatrix::Identity();
    shift.m[13] = -.34f * crouch;
    shift.m[14] = -.11f * crouch;
    character_ik::TransformBranch(model, bones, pelvis, shift);
    const float lean = .83f * crouch;
    const auto hinge = character_ik::RotationBetween({0, 1, 0}, {0, std::cos(lean), std::sin(lean)});
    character_ik::TransformBranch(model, bones, spine, character_ik::Around(bones[spine].Point({}), hinge));

    for (size_t i = 0; i < feet.size(); ++i)
    {
        const auto& foot = feet[i];
        if (foot.ankle >= 0 && character_ik::Leg(model, bones, foot.hip, foot.knee, foot.ankle, ankles[i].Point({})))
        {
            character_ik::Orient(model, bones, foot.ankle, ankles[i]);
        }
    }

    const int arm = useLeftHand ? leftUpperArm : upperArm;
    const int elbow = useLeftHand ? leftForearm : forearm;
    const int palm = useLeftHand ? leftHand : hand;
    if (arm >= 0 && elbow >= 0 && palm >= 0 && reach > 0.f)
    {
        const Vec3 shoulder = bones[arm].Point({});
        const Vec3 wrist = bones[palm].Point({});
        const Vec3 ground{wrist.x * .66f, .085f, .69f};
        Vec3 target = wrist + (ground - wrist) * reach;
        const Vec3 offset = target - shoulder;
        const float distance = character_ik::Length(offset);
        const float maxReach = .985f * (character_ik::Length(bones[elbow].Point({}) - shoulder) +
                                       character_ik::Length(wrist - bones[elbow].Point({})));
        if (distance > maxReach && distance > .0001f)
        {
            target = shoulder + offset * (maxReach / distance);
        }
        character_ik::Leg(model, bones, arm, elbow, palm, target);
    }

    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        playback.skin[i] = bones[i] * model.bones[i].inverseBind;
    }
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
