#pragma once
#include "Dependencies/glew.h"
#include "SceneTypes.h"

namespace tutorial
{
namespace ui
{
void Begin();
void Flush();
void Shutdown();
void SetWhite(GLuint texture, float coordinate);
void Quad(float x,
          float y,
          float width,
          float height,
          Color color,
          float alpha = 1,
          GLuint texture = 0,
          float u0 = 0,
          float v0 = 0,
          float u1 = 1,
          float v1 = 1);
void Grid(const unsigned char* cells, int side, float x, float y, float tile);
} // namespace ui
} // namespace tutorial
