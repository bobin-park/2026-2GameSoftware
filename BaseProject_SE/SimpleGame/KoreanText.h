#pragma once
#include <string>
#include "TutorialWorld.h"

namespace tutorial
{
namespace text
{
bool Initialize();
void Shutdown();
int Measure(const std::string& utf8, int size);
void Draw(float x, float baseline, const std::string& utf8, Color color, int size);
} // namespace text
} // namespace tutorial
