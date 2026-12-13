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
// Initialization only. The caller owns the returned GL texture.
// Mipmaps are opt-in for padded minimap art; text/inventory sampling is unchanged.
GLuint LoadTexture(const wchar_t* relativePath, bool mipmapped = false, bool smallMarkers = false);
void Triangle(float ax, float ay, float bx, float by, float cx, float cy, Color color);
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
void RadialReveal(float progress, float aspect);
void Grid(const unsigned char* cells, int side, float x, float y, float tile);
} // namespace ui
} // namespace tutorial
