#include "stdafx.h"
#include "UIRenderQueue.h"
#include "ActorUI.h"
#include "DrawCallCounter.h"
#include "GpuProfiler.h"
#include "MinimapLayout.h"
#include <vector>
#include <cstddef>
#include <algorithm>
#include <cmath>
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <string>
#include <iostream>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace tutorial
{
namespace ui
{
namespace
{
struct UIVertex
{
    float x, y, u, v, r, g, b, a;
};

struct Command
{
    GLuint texture;
    size_t begin, count;
};

std::vector<UIVertex> vertices;
std::vector<Command> commands;
GLuint buffer = 0, vao = 0, whiteTexture = 0;
float whiteUV = 0;
std::uint64_t textureBytes = 0;

void Submit(const UIVertex* data, size_t count, GLuint texture)
{
    SceneMatrix matrix = ActorUIScope::Matrix();
    size_t begin = vertices.size();
    for (size_t i = 0; i < count; ++i)
    {
        UIVertex vertex = data[i];
        Vec3 p = matrix.Point({vertex.x, vertex.y, 0});
        vertex.x = p.x;
        vertex.y = p.y;
        vertices.push_back(vertex);
    }
    if (!commands.empty() && commands.back().texture == texture)
        commands.back().count += count;
    else
        commands.push_back({texture, begin, count});
}
} // namespace

void Begin()
{
    vertices.clear();
    commands.clear();
    Profiler::Set(PerfCounter::UITextureBytes, textureBytes);
}

void SetWhite(GLuint texture, float coordinate)
{
    whiteTexture = texture;
    whiteUV = coordinate;
}

GLuint LoadTexture(const wchar_t* relativePath, bool mipmapped, bool smallMarkers)
{
    CpuScope scope(CpuMetric::ShaderCompile);
    using Microsoft::WRL::ComPtr;
    wchar_t executable[32768]{};
    DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (!length || length >= 32768)
        return 0;
    std::wstring path(executable, length);
    path.resize(path.find_last_of(L"\\/") + 1);
    path += relativePath;
    HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE)
        return 0;
    GLuint texture = 0;
    HRESULT result = S_OK;
    {
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        UINT width = 0, height = 0;
        result = CoCreateInstance(CLSID_WICImagingFactory,
                                  nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(factory.GetAddressOf()));
        if (SUCCEEDED(result))
            result = factory->CreateDecoderFromFilename(path.c_str(),
                                                        nullptr,
                                                        GENERIC_READ,
                                                        WICDecodeMetadataCacheOnLoad,
                                                        &decoder);
        if (SUCCEEDED(result))
            result = decoder->GetFrame(0, &frame);
        if (SUCCEEDED(result))
            result = factory->CreateFormatConverter(&converter);
        if (SUCCEEDED(result))
            result = converter->Initialize(frame.Get(),
                                           GUID_WICPixelFormat32bppRGBA,
                                           WICBitmapDitherTypeNone,
                                           nullptr,
                                           0,
                                           WICBitmapPaletteTypeCustom);
        if (SUCCEEDED(result))
            result = converter->GetSize(&width, &height);
        if (SUCCEEDED(result) && (!width || !height || width > 4096 || height > 4096))
            result = E_INVALIDARG;
        if (SUCCEEDED(result))
        {
            std::vector<unsigned char> pixels(size_t(width) * height * 4);
            result =
                converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data());
            if (SUCCEEDED(result))
            {
                if (smallMarkers)
                {
                    pixels = minimap::BuildSmallAtlas(pixels, width, height);
                    width = minimap::AtlasWidth;
                    height = minimap::AtlasHeight;
                }
                glGenTextures(1, &texture);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, texture);
                glTexImage2D(GL_TEXTURE_2D,
                             0,
                             GL_RGBA8,
                             width,
                             height,
                             0,
                             GL_RGBA,
                             GL_UNSIGNED_BYTE,
                             pixels.data());
                glTexParameteri(GL_TEXTURE_2D,
                                GL_TEXTURE_MIN_FILTER,
                                mipmapped ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                Profiler::Add(PerfCounter::UploadBytes, pixels.size());
                textureBytes += pixels.size();
                if (mipmapped)
                {
                    // Four levels smooth small icons without reaching adjacent atlas cells.
                    // Generated once at initialization, never during HUD submission.
                    constexpr int maximumLevel = 4;
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, maximumLevel);
                    glGenerateMipmap(GL_TEXTURE_2D);
                    UINT mipWidth = width, mipHeight = height;
                    for (int level = 1; level <= maximumLevel && (mipWidth > 1 || mipHeight > 1); ++level)
                    {
                        mipWidth = std::max(1u, mipWidth / 2);
                        mipHeight = std::max(1u, mipHeight / 2);
                        textureBytes += std::uint64_t(mipWidth) * mipHeight * 4;
                    }
                }
            }
        }
    }
    if (SUCCEEDED(initialized))
        CoUninitialize();
    if (!texture)
        std::cerr << "ui_texture_load_failed hresult=" << static_cast<unsigned long>(result) << '\n';
    return texture;
}

void Triangle(float ax, float ay, float bx, float by, float cx, float cy, Color color)
{
    UIVertex triangle[] = {{ax, ay, whiteUV, whiteUV, color.r, color.g, color.b, 1},
                           {bx, by, whiteUV, whiteUV, color.r, color.g, color.b, 1},
                           {cx, cy, whiteUV, whiteUV, color.r, color.g, color.b, 1}};
    Submit(triangle, 3, whiteTexture);
    Profiler::Add(PerfCounter::UITriangles);
}

void Quad(float x,
          float y,
          float width,
          float height,
          Color color,
          float alpha,
          GLuint texture,
          float u0,
          float v0,
          float u1,
          float v1)
{
    if (width <= 0 || height <= 0)
        return;
    if (!texture)
    {
        texture = whiteTexture;
        u0 = v0 = u1 = v1 = whiteUV;
    }
    UIVertex a{x, y, u0, v0, color.r, color.g, color.b, alpha};
    UIVertex b{x + width, y, u1, v0, color.r, color.g, color.b, alpha};
    UIVertex c{x + width, y + height, u1, v1, color.r, color.g, color.b, alpha};
    UIVertex d{x, y + height, u0, v1, color.r, color.g, color.b, alpha};
    UIVertex quad[] = {a, b, c, a, c, d};
    Submit(quad, 6, texture);
    Profiler::Add(PerfCounter::UIQuads);
}

void RadialReveal(float progress, float aspect)
{
    constexpr float centerX = 640.f;
    constexpr float centerY = 400.f;
    constexpr float feather = .28f;
    constexpr int sectors = 48;
    constexpr float fullTurn = 6.2831853f;

    // Radii are measured in half-screen heights to keep the opening round after resizing.
    const float cornerRadius = std::sqrt(1.f + aspect * aspect);
    const float eased = progress * progress * (3.f - 2.f * progress);
    const float radius = (cornerRadius + feather + .02f) * eased - feather;
    const float clearRadius = std::max(0.f, radius);
    const float darkRadius = std::max(0.f, radius + feather);
    const float outsideRadius = cornerRadius * 1.01f;
    const float centerOpacity = std::max(0.f, std::min(1.f, -radius / feather));

    const auto point = [&](float angle, float distance, float opacity)
    {
        return UIVertex{centerX + std::cos(angle) * distance * centerX / aspect,
                        centerY + std::sin(angle) * distance * centerY,
                        whiteUV, whiteUV, 0.f, 0.f, 0.f, opacity};
    };

    UIVertex mesh[sectors * 12];
    for (int sector = 0; sector < sectors; ++sector)
    {
        const float a = fullTurn * sector / sectors;
        const float b = fullTurn * (sector + 1) / sectors;
        const auto innerA = point(a, clearRadius, centerOpacity);
        const auto innerB = point(b, clearRadius, centerOpacity);
        const auto edgeA = point(a, darkRadius, 1.f);
        const auto edgeB = point(b, darkRadius, 1.f);
        const auto outerA = point(a, outsideRadius, 1.f);
        const auto outerB = point(b, outsideRadius, 1.f);
        const UIVertex slice[] = {innerA, edgeA, edgeB, innerA, edgeB, innerB,
                                  edgeA, outerA, outerB, edgeA, outerB, edgeB};
        std::copy(std::begin(slice), std::end(slice), mesh + sector * 12);
    }
    Submit(mesh, sectors * 12, whiteTexture);
    Profiler::Add(PerfCounter::UITriangles, sectors * 4);
}

void Grid(const unsigned char* cells, int side, float x, float y, float tile)
{
    static std::vector<unsigned char> previous;
    static std::vector<UIVertex> mesh;
    static float previousX = 0, previousY = 0, previousTile = 0;
    size_t count = static_cast<size_t>(side) * side;
    if (previous.size() != count || !std::equal(previous.begin(), previous.end(), cells) || previousX != x ||
        previousY != y || previousTile != tile)
    {
        previous.assign(cells, cells + count);
        previousX = x;
        previousY = y;
        previousTile = tile;
        mesh.clear();
        const Color colors[] = {{.4f, .52f, .32f}, {.24f, .28f, .23f}, {.2f, .48f, .6f}, {.7f, .4f, .25f}};
        for (size_t i = 0; i < count; ++i)
        {
            Color color = colors[std::min<int>(3, cells[i])];
            float px = x + (i % side) * tile, py = y + (i / side) * tile;
            UIVertex a{px, py, whiteUV, whiteUV, color.r, color.g, color.b, 1};
            UIVertex b{px + tile, py, whiteUV, whiteUV, color.r, color.g, color.b, 1};
            UIVertex c{px + tile, py + tile, whiteUV, whiteUV, color.r, color.g, color.b, 1};
            UIVertex d{px, py + tile, whiteUV, whiteUV, color.r, color.g, color.b, 1};
            mesh.insert(mesh.end(), {a, b, c, a, c, d});
        }
    }
    Submit(mesh.data(), mesh.size(), whiteTexture);
    Profiler::Add(PerfCounter::UIQuads, count);
}

void Flush()
{
    CpuScope cpu(CpuMetric::UISubmit);
    GpuScope gpu(RenderPass::UI);
    if (vertices.empty())
        return;
    if (!buffer)
    {
        glGenBuffers(1, &buffer);
        glGenVertexArrays(1, &vao);
    }
    glUseProgram(0);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                vertices.size() * sizeof(UIVertex),
                                vertices.data(),
                                GL_STREAM_DRAW);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, 1280, 800, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
    glClientActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2, GL_FLOAT, sizeof(UIVertex), nullptr);
    glTexCoordPointer(2, GL_FLOAT, sizeof(UIVertex), reinterpret_cast<void*>(offsetof(UIVertex, u)));
    glColorPointer(4, GL_FLOAT, sizeof(UIVertex), reinterpret_cast<void*>(offsetof(UIVertex, r)));
    for (const auto& command : commands)
    {
        glBindTexture(GL_TEXTURE_2D, command.texture);
        DrawCallCounter::DrawArrays(GL_TRIANGLES,
                                    static_cast<GLint>(command.begin),
                                    static_cast<GLsizei>(command.count));
        Profiler::Add(PerfCounter::UIBatches);
    }
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Shutdown()
{
    if (buffer)
        glDeleteBuffers(1, &buffer);
    if (vao)
        glDeleteVertexArrays(1, &vao);
    buffer = vao = whiteTexture = 0;
    textureBytes = 0;
    vertices.clear();
    commands.clear();
}
} // namespace ui
} // namespace tutorial
