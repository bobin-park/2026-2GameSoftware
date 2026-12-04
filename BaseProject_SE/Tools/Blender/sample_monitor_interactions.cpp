// Offline sampler for the monitor. Reuse the game's animation and IK code.
#include "CharacterModel.h"
#include "HomeBase.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        return 1;
    }
    std::ifstream source(argv[1], std::ios::binary);
    tutorial::CharacterModel model;
    std::string error;
    if (!tutorial::CharacterModel::Read(source, model, error))
    {
        std::cerr << error << '\n';
        return 1;
    }
    std::ofstream output(argv[2], std::ios::binary);
    const auto write = [&](const auto& value)
    {
        output.write(reinterpret_cast<const char*>(&value), sizeof(value));
    };
    write(static_cast<std::uint32_t>(model.vertices.size()));
    write(static_cast<std::uint32_t>(model.bones.size()));
    const auto chair = tutorial::FurnitureSize(tutorial::ResourceItem::WoodenChair);
    write(chair.scale / model.scale);
    for (const auto& part : model.parts)
    {
        for (unsigned i = part.first; i < part.first + part.count; ++i)
        {
            const auto& vertex = model.vertices[i];
            write(vertex.position);
            write(vertex.uv);
            write(vertex.joints);
            write(vertex.weights);
            write(part.material);
        }
    }

    constexpr unsigned Frames = 12;
    enum class Motion { PickUp, Eat, Drink, Sit, Rise, Give, Receive, Count };
    for (unsigned clip = 0; clip < static_cast<unsigned>(Motion::Count); ++clip)
    {
        tutorial::CharacterPoseCorrection correction;
        correction.Configure(model);
        for (unsigned frame = 0; frame < Frames; ++frame)
        {
            tutorial::CharacterPlayback playback;
            playback.Update(model, {}, 0., 0, false, false, false, 0.f);
            const float t = static_cast<float>(frame) / (Frames - 1);
            const auto motion = static_cast<Motion>(clip);
            switch (motion)
            {
            case Motion::PickUp:
                correction.PickUp(model, playback, t, false);
                break;
            case Motion::Eat:
            case Motion::Drink:
                correction.HoldLeftFood(model, playback);
                correction.Consume(model, playback, t, motion == Motion::Drink, true);
                break;
            case Motion::Sit:
            case Motion::Rise:
            {
                const float blend = motion == Motion::Sit ? t : 1.f - t;
                correction.Sit(model, playback, chair.SeatHeight() / model.scale,
                               blend * blend * (3.f - 2.f * blend));
                break;
            }
            case Motion::Give:
            case Motion::Receive:
                correction.HoldLeftFood(model, playback);
                correction.OfferGift(model, playback, std::sin(t * 3.14159265f));
                break;
            default:
                break;
            }
            for (std::size_t bone = 0; bone < model.bones.size(); ++bone)
            {
                write(tutorial::CharacterModel::DualQuaternion(playback.Skin()[bone]));
            }
            write(correction.LeftFoodSocket(playback).Point({}));
        }
    }
    return output ? 0 : 1;
}
