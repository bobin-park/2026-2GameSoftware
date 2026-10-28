#pragma once
#include "CharacterModel.h"

namespace tutorial
{
namespace character_ik
{
int Bone(const CharacterModel& model, const std::string& name);
float Length(Vec3 value);
SceneMatrix RotationBetween(Vec3 from, Vec3 to);
void TransformBranch(const CharacterModel& model,
                     CharacterPlayback::Palette& world,
                     unsigned root,
                     const SceneMatrix& transform);
bool Leg(const CharacterModel& model,
         CharacterPlayback::Palette& world,
         unsigned hip,
         unsigned knee,
         unsigned ankle,
         Vec3 target);
void Orient(const CharacterModel& model,
            CharacterPlayback::Palette& world,
            unsigned bone,
            const SceneMatrix& rotation);
} // namespace character_ik
} // namespace tutorial
