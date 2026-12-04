#include "../SimpleGame/CharacterModel.h"
#include "../SimpleGame/EnvironmentMesh.h"
#include "../SimpleGame/CharacterPoseIK.h"
#include "../SimpleGame/NeckActionComponent.h"
#include "../SimpleGame/CharacterExpression.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <cstring>
using namespace tutorial;

namespace
{
void Require(bool ok, const char* message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}

void Rehash(std::string& bytes)
{
    std::uint64_t hash = 14695981039346656037ULL;
    for (std::size_t i = 44; i < bytes.size(); ++i)
    {
        hash = (hash ^ static_cast<unsigned char>(bytes[i])) * 1099511628211ULL;
    }
    std::memcpy(&bytes[36], &hash, 8);
}

void Reject(const std::string& bytes)
{
    CharacterModel model;
    model.scale = 9;
    std::string error;
    std::istringstream stream(bytes, std::ios::binary);
    Require(!CharacterModel::Read(stream, model, error), "malformed model accepted");
    Require(model.scale == 9 && model.bones.empty() && !error.empty(), "failure was not atomic");
}
} // namespace

int main(int argc, char** argv)
{
    try
    {
        const std::wstring path = L"../../SimpleGame/Assets/Models/Monkey_v1/monkey.sgchar";
        CharacterModel model;
        std::string error;
        Require(CharacterModel::Load(path, model, error), error.c_str());
        for (bool useLeftHand : {false, true})
        {
            CharacterPlayback pickup;
            CharacterPoseCorrection correction;
            correction.Configure(model);
            pickup.Update(model, {}, 0, 1, false, false, false, 0);
            const auto standing = pickup.WorldBones();
            correction.PickUp(model, pickup, .45f, useLeftHand);
            const int palm = character_ik::Bone(model, useLeftHand ? "hand_L" : "hand_R");
            Require(pickup.WorldBones()[palm].Point({}).y < standing[palm].Point({}).y - .20f,
                    "pickup hand did not lower");
            for (const auto* name : {"foot_L", "foot_R"})
            {
                const int foot = character_ik::Bone(model, name);
                Require(character_ik::Length(pickup.WorldBones()[foot].Point({}) - standing[foot].Point({})) < .02f,
                        "pickup moved a planted foot");
            }
        }
        for (bool drinking : {false, true})
        {
            CharacterPlayback eating;
            CharacterPoseCorrection correction;
            correction.Configure(model);
            eating.Update(model, {}, 0, 1, false, false, false, 0);
            correction.HoldLeftFood(model, eating);
            const auto before = correction.LeftFoodSocket(eating);
            const int head = character_ik::Bone(model, "head");
            const Vec3 face = eating.WorldBones()[head].Point({});
            correction.Consume(model, eating, .46f, drinking, true);
            const auto after = correction.LeftFoodSocket(eating);
            Require(character_ik::Length(after.Point({}) - face) <
                        character_ik::Length(before.Point({}) - face) - .20f,
                    "consumption did not raise the item toward the face");
            if (drinking)
            {
                Require(after.Normal({0, 1, 0}).z < before.Normal({0, 1, 0}).z - .20f,
                        "sip did not tilt the cup");
            }
        }
        if (argc > 1 && std::string(argv[1]) == "--actions-only")
        {
            CharacterPlayback sitting;
            CharacterPoseCorrection correction;
            correction.Configure(model);
            sitting.Update(model, {}, 0, 1, false, false, false, 0);
            const int pelvis = character_ik::Bone(model, "pelvis");
            const int knee = character_ik::Bone(model, "shin_R");
            Require(pelvis >= 0 && knee >= 0, "seat bones missing");
            const Vec3 standing = sitting.WorldBones()[pelvis].Point({});
            const Vec3 standingKnee = sitting.WorldBones()[knee].Point({});
            correction.Sit(model, sitting, .52f / model.scale, 1.f);
            Require(sitting.WorldBones()[pelvis].Point({}).y < standing.y - .10f &&
                        std::abs(sitting.WorldBones()[pelvis].Point({}).y - (.52f / model.scale + .085f)) < .001f &&
                        sitting.WorldBones()[knee].Point({}).z > standingKnee.z + .075f,
                    "seat pose did not lower hips and bend the legs");
            CharacterPlayback exchange;
            exchange.Update(model, {}, 0, 1, false, false, false, 0);
            correction.HoldLeftFood(model, exchange);
            const Vec3 idleHand = correction.LeftFoodSocket(exchange).Point({});
            correction.OfferGift(model, exchange, 1.f);
            Require(correction.LeftFoodSocket(exchange).Point({}).z > idleHand.z + .10f,
                    "gift pose did not reach forward");
            std::cout << "PASS: pickup, bite, sip, seated and gift poses.\n";
            return 0;
        }
        if (argc > 1 && std::string(argv[1]) == "--pickup-only")
        {
            std::cout << "PASS: pickup lowers either hand and retains both foot anchors.\n";
            return 0;
        }

        Require(model.bones.size() == 80 && model.parts.size() == 8, "wrong source model");
        Require(model.bones[model.socket].name == "tail_grip", "wrong tail socket");
        bool eightWeights = false;
        for (const auto& v : model.vertices)
        {
            eightWeights = eightWeights || v.weights[7] > 0;
        }
        Require(eightWeights, "eight influence data lost");
        // Ground truth is evaluated from the unmodified Blender source, not this C++ sampler.
        std::ifstream reference("../Fixtures/monkey-skin-v1.bin", std::ios::binary);
        Require(bool(reference), "missing Blender skin reference");
        unsigned referenceCount = 0;
        while (reference.peek() != std::char_traits<char>::eof())
        {
            unsigned clip, vertex;
            float time;
            Vec3 expected;
            reference.read(reinterpret_cast<char*>(&clip), 4);
            reference.read(reinterpret_cast<char*>(&vertex), 4);
            reference.read(reinterpret_cast<char*>(&time), 4);
            reference.read(reinterpret_cast<char*>(&expected), 12);
            Require(bool(reference) && clip < 7 && vertex < model.vertices.size(), "invalid reference");
            std::array<SceneMatrix, CharacterModel::MaximumBones> world;
            std::array<std::array<float, 8>, CharacterModel::MaximumBones> dq;
            for (unsigned i = 0; i < model.bones.size(); ++i)
            {
                const auto& bone = model.bones[i];
                world[i] = (bone.parent < 0 ? SceneMatrix::Identity() : world[bone.parent]) *
                           CharacterModel::Matrix(model.Sample(clip, i, time));
                dq[i] = CharacterModel::DualQuaternion(world[i] * bone.inverseBind);
            }
            const auto& v = model.vertices[vertex];
            float q[8]{};
            for (unsigned j = 0; j < 8; ++j)
            {
                const auto& b = dq[v.joints[j]];
                float dot = 0;
                for (unsigned k = 0; k < 4; ++k)
                {
                    dot += q[k] * b[k];
                }
                for (unsigned k = 0; k < 8; ++k)
                {
                    q[k] += b[k] * v.weights[j] * (dot < 0 ? -1.f : 1.f);
                }
            }
            const float length = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
            for (auto& x : q)
            {
                x /= length;
            }
            BonePose pose;
            pose.rotation = {{q[0], q[1], q[2], q[3]}};
            pose.translation = {2 * (q[3] * q[4] - q[7] * q[0] + q[1] * q[6] - q[2] * q[5]),
                                2 * (q[3] * q[5] - q[7] * q[1] + q[2] * q[4] - q[0] * q[6]),
                                2 * (q[3] * q[6] - q[7] * q[2] + q[0] * q[5] - q[1] * q[4])};
            const auto delta = SkeletalAnimation::Matrix(pose).Point(v.position) - expected;
            Require(std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z) < .00003f,
                    "C++ skinning differs from Blender reference");
            ++referenceCount;
        }
        Require(referenceCount > 100, "insufficient reference coverage");
        for (unsigned clip = 0; clip < 3; ++clip)
        {
            const double duration = (model.clips[clip].frames - 1) / double(model.clips[clip].fps);
            for (unsigned bone = 0; bone < model.bones.size(); ++bone)
            {
                const auto a = CharacterModel::Matrix(model.Sample(clip, bone, 0));
                const auto b = CharacterModel::Matrix(model.Sample(clip, bone, duration));
                for (int j = 0; j < 16; ++j)
                {
                    Require(std::abs(a.m[j] - b.m[j]) < .0001f, "loop timing mismatch");
                }
            }
        }
        CharacterPlayback playback;
        playback.Update(model, {}, 0, 1, false, false, false, 1);
        playback.Update(model, {0, 0, .5f}, .1, 1, false, true, false, 1);
        Require(playback.Clip() == 1 && std::abs(playback.ClipTime() - .1) < .0001, "walk distance cadence");
        const auto before = playback.Skin();
        playback.Update(model, {0, 0, .5f}, .2, 1, true, false, false, 1);
        Require(std::memcmp(before.data(), playback.Skin().data(), sizeof(before)) == 0,
                "paused pose changed");
        playback.Update(model, {0, 0, 1.15f}, .3, 1, false, true, true, 1);
        Require(playback.Clip() == 2, "run transition");
        playback.Update(model, {0, 0, 1.15f}, .4, 1, false, true, true, 1);
        Require(playback.Clip() == 0, "blocked movement must idle");
        playback.Update(model, {0, 0, 20}, .5, 1, false, true, true, 1);
        Require(playback.Clip() == 0 && playback.ClipTime() == 0, "teleport reset");
        playback.Update(model, {0, 0, 20}, .6, 2, false, true, true, 1);
        Require(playback.ClipTime() == 0, "scene reset");
        playback.Update(model, {0, 0, 20}, .7, 2, false, true, true, 1, 3, .4f);
        Require(playback.Clip() == 3 && std::abs(playback.ClipTime() - .8) < .00001,
                "harvest contact timing");
        playback.Update(model, {0, 0, 20}, .8, 2, false, true, true, 1, 4, .46f);
        Require(playback.Clip() == 4 && std::abs(playback.ClipTime() - .92) < .00001, "tool contact timing");
        playback.Update(model, {0, 0, 20}, .9, 2, false, false, false, 1, 5, .5f);
        Require(playback.Clip() == 5, "hit priority");
        playback.Update(model, {0, 0, 20}, 1., 2, false, false, false, 1, 6, 1.f);
        Require(playback.Clip() == 6 && std::abs(playback.ClipTime() - 3.25) < .00001, "death end timing");
        const auto corpse = playback.Skin();
        playback.Update(model, {0, 0, 20}, 1.1, 2, false, false, false, 1, 6, 1.5f);
        Require(std::memcmp(corpse.data(), playback.Skin().data(), sizeof(corpse)) == 0,
                "death must hold, not loop");
        playback.Update(model, {0, 0, 20}, 1.2, 2, false, false, false, 1);
        Require(playback.Clip() == 0, "respawn locomotion recovery");
        unsigned lockedSamples = 0;
        for (bool run : {false, true})
        {
            CharacterPlayback movement;
            CharacterPoseCorrection grounding;
            grounding.Configure(model);
            Transform actor;
            actor.scale = {model.scale, model.scale, model.scale};
            for (unsigned frame = 0; frame < 360; ++frame)
            {
                const double time = frame / 60.;
                actor.yaw = frame / 360.f;
                actor.position = {float(time) * (run ? 6.5f : 5.f), 0, 0};
                movement.Update(model, actor.position, time, 1, false, true, run, 1);
                grounding.Ground(model, movement, SceneMatrix::FromTransform(actor), time, 1, false);
                lockedSamples += grounding.PlantedFeet();
                Require(grounding.MaximumSlip() < .0001f, "planted sole moved in world space");
                for (const auto* side : {"_L", "_R"})
                {
                    const int hip = character_ik::Bone(model, std::string("thigh") + side);
                    const int knee = character_ik::Bone(model, std::string("shin") + side);
                    const int ankle = character_ik::Bone(model, std::string("foot") + side);
                    const auto& bones = movement.WorldBones();
                    const float upper = character_ik::Length(bones[knee].Point({}) - bones[hip].Point({}));
                    const float lower = character_ik::Length(bones[ankle].Point({}) - bones[knee].Point({}));
                    Require(upper > .1f && upper < .5f && lower > .1f && lower < .5f, "leg overextended");
                }
                if (frame == 180)
                {
                    const auto before = movement.Skin();
                    movement.Update(model, actor.position, time, 1, true, true, run, 1);
                    grounding.Ground(model, movement, SceneMatrix::FromTransform(actor), time, 1, true);
                    for (unsigned i = 0; i < model.bones.size(); ++i)
                    {
                        for (int j = 0; j < 16; ++j)
                        {
                            Require(std::abs(before[i].m[j] - movement.Skin()[i].m[j]) < .0001f,
                                    "paused grounding changed pose");
                        }
                    }
                }
            }
            actor.position.x += 20;
            movement.Update(model, actor.position, 6.1, 2, false, true, run, 1);
            grounding.Ground(model, movement, SceneMatrix::FromTransform(actor), 6.1, 2, false);
            Require(grounding.PlantedFeet() == 0, "foot anchors survived teleport/scene reset");
        }
        Require(lockedSamples > 10, "grounding never acquired contact");
        std::cout << "grounded_foot_samples=" << lockedSamples << '\n';
        std::ofstream tailReview("tail-review.bin", std::ios::binary);
        const unsigned reviewBones = unsigned(model.bones.size());
        tailReview.write(reinterpret_cast<const char*>(&reviewBones), 4);
        for (const auto& bone : model.bones)
        {
            char name[32]{};
            std::memcpy(name, bone.name.c_str(), bone.name.size());
            tailReview.write(name, 32);
        }
        for (Vec3 target : {Vec3{.4f, 1.6f, -.8f}, Vec3{0, .8f, 1.2f}, Vec3{20, 1, 20}})
        {
            CharacterPlayback gather;
            CharacterPoseCorrection correction;
            correction.Configure(model);
            Transform actor;
            actor.scale = {model.scale, model.scale, model.scale};
            const auto placement = SceneMatrix::FromTransform(actor);
            gather.Update(model, {}, 0, 1, false, false, false, 1, 3, .4f);
            const auto authored = gather.WorldBones();
            const float error = correction.ReachTail(model, gather, placement, target, 1);
            std::cout << "tail_target=" << target.x << ',' << target.y << ',' << target.z
                      << " error=" << error << " limited=" << correction.TailLimited() << '\n';
            Require(error < .06f, "tail solver did not converge toward reachable/clamped target");
            const int root = character_ik::Bone(model, "tail_0");
            for (int i = 0; i < 5; ++i)
            {
                const int joint = character_ik::Bone(model, "tail_" + std::to_string(i));
                const int next =
                    i == 4 ? int(model.socket) : character_ik::Bone(model, "tail_" + std::to_string(i + 1));
                const float oldLength =
                    character_ik::Length(authored[next].Point({}) - authored[joint].Point({}));
                const float newLength = character_ik::Length(gather.WorldBones()[next].Point({}) -
                                                             gather.WorldBones()[joint].Point({}));
                Require(std::abs(oldLength - newLength) < .0001f, "tail length changed");
            }
            for (int i = 0; i < root; ++i)
            {
                for (int j = 0; j < 16; ++j)
                {
                    Require(std::abs(authored[i].m[j] - gather.WorldBones()[i].m[j]) < .00001f,
                            "tail correction changed body/limb pose");
                }
            }
            tailReview.write(reinterpret_cast<const char*>(&target), 12);
            tailReview.write(reinterpret_cast<const char*>(gather.WorldBones().data()),
                             reviewBones * sizeof(SceneMatrix));
            const auto corrected = gather.Skin();
            correction.ReachTail(model, gather, placement, target, 0);
            Require(std::memcmp(corrected.data(), gather.Skin().data(), sizeof(corrected)) == 0,
                    "inactive tail correction modified pose");
        }
        EnvironmentMeshData torch;
        Require(EnvironmentMesh::Load(L"../../SimpleGame/Assets/Models/Torch_v1/torch.sgmesh", torch, error),
                error.c_str());
        Require(torch.vertices.size() > 10000 && torch.vertices.size() < 13000 &&
                    std::abs(torch.minimum.y) < .00001 && torch.maximum.y > 1,
                "approved 3D torch bounds");
        for (const auto* name : {L"axe", L"pickaxe"})
        {
            EnvironmentMeshData tool;
            Require(EnvironmentMesh::Load(std::wstring(L"../../SimpleGame/Assets/Models/Tools_v1/") + name +
                                              L".sgmesh",
                                          tool,
                                          error),
                    error.c_str());
            Require(tool.vertices.size() > 1000 && tool.maximum.y > .6f && std::abs(tool.minimum.y) < .00001f,
                    "hand tool mesh bounds");
        }
        NeckActionComponent harvestAction;
        Require(harvestAction.StartTailGather(0, "wood", {0, 0, 1}, true) && harvestAction.UsesRightTool() &&
                    harvestAction.Action() == NeckAction::Gather,
                "right-hand tool changed harvest semantics");
        harvestAction.Reset();
        Require(!harvestAction.UsesRightTool(), "tool presentation flag survived reset");
        Require(harvestAction.StartTailGather(0, "banana", {0, 1, 1}) && !harvestAction.UsesRightTool(),
                "fruit harvesting lost tail presentation");
        std::ofstream toolReview("tool-grip-review.bin", std::ios::binary);
        toolReview.write(reinterpret_cast<const char*>(&reviewBones), 4);
        for (const auto& bone : model.bones)
        {
            char name[32]{};
            std::memcpy(name, bone.name.c_str(), bone.name.size());
            toolReview.write(name, 32);
        }
        for (unsigned mode = 0; mode < 3; ++mode)
        {
            CharacterPlayback carrying;
            CharacterPoseCorrection correction;
            correction.Configure(model);
            carrying.Update(model, {}, .4, 1, false, mode > 0, mode == 2, 1);
            const auto source = carrying.WorldBones();
            correction.HoldLeftFood(model, carrying);
            const auto socket = correction.LeftFoodSocket(carrying);
            const int left = character_ik::Bone(model, "hand_L");
            const int right = character_ik::Bone(model, "hand_R");
            Require(character_ik::Length(socket.Point({}) - carrying.WorldBones()[left].Point({})) < .10f,
                    "food detached from left palm");
            const Vec3 up = socket.Normal({0, 1, 0});
            Require(up.y > .98f && character_ik::Length(up) > .99f, "food carry frame is not upright");
            for (int j = 0; j < 16; ++j)
            {
                Require(std::isfinite(socket.m[j]), "nonfinite left carry frame");
                Require(std::abs(source[right].m[j] - carrying.WorldBones()[right].m[j]) < .00001f,
                        "left food carry changed the right hand");
            }
        }
        const char* labels[] = {"carry-axe", "windup-axe", "impact-axe", "recover-pickaxe", "tail-torch"};
        const float progress[] = {0, .22f, .46f, .66f, 0};
        for (unsigned scene = 0; scene < 5; ++scene)
        {
            CharacterPlayback equipped;
            CharacterPoseCorrection correction;
            correction.Configure(model);
            equipped.Update(model,
                            {},
                            0,
                            1,
                            false,
                            false,
                            false,
                            1,
                            scene > 0 && scene < 4 ? 4 : 0,
                            progress[scene]);
            const auto source = equipped.WorldBones();
            const unsigned tool = scene == 4 ? 0 : scene == 3 ? 2 : 1;
            const unsigned holdingTorch = scene == 4 ? 1 : 0;
            correction.HoldRightTool(model,
                                     equipped,
                                     tool == 1   ? CharacterTool::Axe
                                     : tool == 2 ? CharacterTool::Pickaxe
                                                 : CharacterTool::None);
            if (holdingTorch)
            {
                correction.HoldTorch(model, equipped);
                for (int i = 0; i < 16; ++i)
                {
                    Require(std::abs(source[model.socket].m[i] - equipped.WorldBones()[model.socket].m[i]) <
                                .00001f,
                            "torch grip moved the carried shaft socket");
                }
            }
            const auto socket = correction.RightToolSocket(equipped);
            const int hand = character_ik::Bone(model, "hand_R");
            Require(character_ik::Length(socket.Point({}) - equipped.WorldBones()[hand].Point({})) < .10f,
                    "tool detached from right palm");
            for (const auto* name : {"thigh_L", "shin_L", "foot_L", "thigh_R", "shin_R", "foot_R"})
            {
                const int index = character_ik::Bone(model, name);
                for (int j = 0; j < 16; ++j)
                {
                    Require(std::abs(source[index].m[j] - equipped.WorldBones()[index].m[j]) < .00001f,
                            "tool grip changed a leg");
                }
            }
            char label[32]{};
            std::memcpy(label, labels[scene], std::strlen(labels[scene]));
            toolReview.write(label, 32);
            toolReview.write(reinterpret_cast<const char*>(&tool), 4);
            toolReview.write(reinterpret_cast<const char*>(&holdingTorch), 4);
            toolReview.write(reinterpret_cast<const char*>(&socket), 64);
            toolReview.write(reinterpret_cast<const char*>(&equipped.WorldBones()[model.socket]), 64);
            toolReview.write(reinterpret_cast<const char*>(equipped.WorldBones().data()),
                             reviewBones * sizeof(SceneMatrix));
        }
        CharacterExpression facial;
        unsigned blinkSamples = 0, fullBlinks = 0;
        float lastBlink = 0;
        for (unsigned frame = 0; frame < 1800; ++frame)
        {
            facial.Update(frame / 60., 1, false, false, false, false);
            Require(facial.Face() == CharacterFace::Neutral && facial.Blink() >= 0 && facial.Blink() <= 1,
                    "invalid neutral blink state");
            if (facial.Blink() > 0)
            {
                ++blinkSamples;
            }
            if (facial.Blink() == 1 && lastBlink < 1)
            {
                ++fullBlinks;
                facial.Update(frame / 60., 1, true, false, false, false);
                Require(facial.Blink() == 1, "pause changed closed eyelids");
            }
            lastBlink = facial.Blink();
        }
        Require(blinkSamples > 20 && fullBlinks >= 4 && fullBlinks <= 12, "natural blink cadence missing");
        facial.Update(30., 1, false, false, false, true);
        Require(facial.Face() == CharacterFace::Happy, "success face missing");
        facial.Update(30.01, 1, false, false, true, true);
        Require(facial.Face() == CharacterFace::Hit && facial.Blink() == 0,
                "hit must override happiness/blink");
        facial.Update(30.02, 1, false, true, true, true);
        Require(facial.Face() == CharacterFace::Death && facial.Blink() == 0, "death priority");
        facial.Update(30.03, 1, false, false, false, false);
        Require(facial.Face() == CharacterFace::Neutral && facial.Blink() == 0, "respawn face reset");
        facial.Update(0., 2, false, false, false, false);
        Require(facial.Face() == CharacterFace::Neutral && facial.Blink() == 0, "load/new scene blink reset");
        for (const char* state : {"blink", "happy", "happy-blink", "hit", "death"})
        {
            std::ifstream png(std::string("../../SimpleGame/Assets/Models/Monkey_v1/face-") + state + ".png",
                              std::ios::binary);
            unsigned char header[24]{};
            png.read(reinterpret_cast<char*>(header), sizeof(header));
            Require(bool(png) && header[0] == 137 && header[1] == 'P' && header[2] == 'N' && header[3] == 'G',
                    "invalid expression PNG");
            Require(header[16] == 0 && header[17] == 0 && header[18] == 4 && header[19] == 0 &&
                        header[20] == 0 && header[21] == 0 && header[22] == 4 && header[23] == 0,
                    "unbounded face texture");
        }
        std::ifstream file(path, std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(file)), {});
        Reject(bytes.substr(0, 100));
        auto changed = bytes;
        changed.back() ^= 1;
        Reject(changed);
        changed = bytes;
        changed[44] = 0; // root cannot parent itself, even with valid checksum
        changed[45] = changed[46] = changed[47] = 0;
        Rehash(changed);
        Reject(changed);
        changed = bytes;
        const auto vertexOffset = 44 + model.bones.size() * 76 + model.parts.size() * 12;
        changed[vertexOffset + 32] = char(255);
        Rehash(changed);
        Reject(changed);
        changed = bytes + 'x';
        Rehash(changed);
        Reject(changed);
        std::cout << "PASS: character parser, corrupt data, eight weights, locomotion, pause and reset\n";
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
