#include "stdafx.h"
#include "PlayerModelRenderer.h"
#include "DrawCallCounter.h"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstddef>
#include <iostream>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace tutorial
{
namespace
{
const char* VertexSource = R"GLSL(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in uvec4 joints0;
layout(location=4) in uvec4 joints1;
layout(location=5) in vec4 weights0;
layout(location=6) in vec4 weights1;
struct BoneDQ { vec4 real; vec4 dual; };
layout(std140) uniform CharacterPalette { BoneDQ bones[96]; };
uniform mat4 viewProjection;
uniform mat4 actor;
out vec3 worldNormal;
out vec3 worldPoint;
out vec2 texcoord;
void main()
{
    vec4 real=vec4(0), dual=vec4(0);
    for(int i=0;i<8;++i)
    {
        uint joint=i<4?joints0[i]:joints1[i-4];
        float weight=i<4?weights0[i]:weights1[i-4];
        BoneDQ b=bones[joint];
        float w=weight*(dot(real,b.real)<0.?-1.:1.);
        real+=b.real*w;
        dual+=b.dual*w;
    }
    float norm=length(real);
    real/=norm;
    dual/=norm;
    vec3 translated=position+2.*cross(real.xyz,cross(real.xyz,position)+real.w*position);
    translated+=2.*(real.w*dual.xyz-dual.w*real.xyz+cross(real.xyz,dual.xyz));
    vec4 p=actor*vec4(translated,1);
    worldPoint=p.xyz;
    vec3 rotated=normal+2.*cross(real.xyz,cross(real.xyz,normal)+real.w*normal);
    worldNormal=transpose(inverse(mat3(actor)))*rotated;
    texcoord=uv;
    gl_Position=viewProjection*p;
}
)GLSL";
const char* FragmentSource = R"GLSL(#version 330 core
in vec3 worldNormal;
in vec3 worldPoint;
in vec2 texcoord;
uniform sampler2D colorMap;
uniform sampler2D blinkMap;
uniform float faceBlend;
uniform float damageFlash;
uniform vec3 lightDirection;
uniform float daylight;
uniform int fireCount;
uniform vec4 fireLights[17];
out vec4 color;
void main()
{
    vec3 base=texture(colorMap,texcoord).rgb;
    if(faceBlend>0.)
        base=mix(base,texture(blinkMap,texcoord).rgb,faceBlend);
    vec3 n=normalize(worldNormal);
    float diffuse=max(dot(n,normalize(lightDirection)),0.);
    float day=smoothstep(0.,.26,daylight);
    vec3 ambient=mix(vec3(.34,.39,.49),vec3(1.),day);
    vec3 lit=base*mix(.72+.28*diffuse,.55+.45*diffuse,day)*ambient;
    for(int i=0;i<fireCount;++i)
    {
        float radius=fireLights[i].w;
        float f=max(0.,1.-distance(worldPoint,fireLights[i].xyz)/abs(radius));
        lit+=base*vec3(1.18,.82,.48)*f*f*(1.-daylight*.7)*(radius<0.?1.8:1.);
    }
    color=vec4(mix(pow(max(lit,vec3(0)),vec3(2.2)),vec3(1.,.025,.015),clamp(damageFlash,0.,1.)*.75),1);
}
)GLSL";

GLuint Compile(GLenum type, const char* source)
{
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[2048]{};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "player_shader_error: " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool LoadTexture(const std::wstring& path, GLuint& texture, std::uint64_t& bytes)
{
    using Microsoft::WRL::ComPtr;
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool success = false;
    {
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> converter;
        UINT width = 0, height = 0;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,
                                       nullptr,
                                       CLSCTX_INPROC_SERVER,
                                       IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(),
                                                         nullptr,
                                                         GENERIC_READ,
                                                         WICDecodeMetadataCacheOnLoad,
                                                         &decoder)) &&
            SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&width, &height)) &&
            width >= 16 && width <= 2048 && height == width &&
            SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
            SUCCEEDED(converter->Initialize(frame.Get(),
                                            GUID_WICPixelFormat32bppRGBA,
                                            WICBitmapDitherTypeNone,
                                            nullptr,
                                            0,
                                            WICBitmapPaletteTypeCustom)))
        {
            std::vector<unsigned char> pixels(std::size_t(width) * height * 4);
            if (SUCCEEDED(converter->CopyPixels(nullptr, width * 4, UINT(pixels.size()), pixels.data())))
            {
                for (unsigned y = 0; y < height / 2; ++y)
                {
                    for (unsigned x = 0; x < width * 4; ++x)
                    {
                        std::swap(pixels[y * width * 4 + x], pixels[(height - 1 - y) * width * 4 + x]);
                    }
                }
                glGenTextures(1, &texture);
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
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glGenerateMipmap(GL_TEXTURE_2D);
                Profiler::Add(PerfCounter::UploadBytes, pixels.size());
                for (unsigned side = width; side; side /= 2)
                {
                    bytes += std::uint64_t(side) * side * 4;
                }
                success = texture && glGetError() == GL_NO_ERROR;
            }
        }
    }
    if (SUCCEEDED(initialized))
    {
        CoUninitialize();
    }
    return success;
}
} // namespace

PlayerModelRenderer::~PlayerModelRenderer()
{
    Shutdown();
}

bool PlayerModelRenderer::Initialize()
{
    Shutdown();
    wchar_t executable[32768]{};
    const DWORD count = GetModuleFileNameW(nullptr, executable, 32768);
    if (!count || count >= 32768)
    {
        return false;
    }
    std::wstring directory(executable, count);
    directory.resize(directory.find_last_of(L"\\/") + 1);
    directory += L"Assets\\Models\\Monkey_v1\\";
    std::string error;
    if (!CharacterModel::Load(directory + L"monkey.sgchar", model, error))
    {
        std::cerr << "player_3d_fallback: " << error << '\n';
        return false;
    }
    // Fit the shared model once in a front three-quarter view.
    constexpr float rightX = .94f, rightZ = -.342f;
    const auto first = model.vertices.front().position;
    float minX = rightX * first.x + rightZ * first.z, maxX = minX;
    float minY = first.y, maxY = minY;
    for (const auto& vertex : model.vertices)
    {
        const auto& p = vertex.position;
        const float x = rightX * p.x + rightZ * p.z;
        minX = std::min(minX, x);
        maxX = std::max(maxX, x);
        minY = std::min(minY, p.y);
        maxY = std::max(maxY, p.y);
    }
    constexpr float aspect = 256.f / 168.f;
    const float span = std::max(.1f, std::max((maxX - minX) / aspect, maxY - minY) * .63f);
    portraitProjection = SceneMatrix::Identity();
    portraitProjection.m[0] = rightX / (span * aspect);
    portraitProjection.m[8] = rightZ / (span * aspect);
    portraitProjection.m[5] = 1 / span;
    portraitProjection.m[2] = -.0342f;
    portraitProjection.m[10] = -.094f;
    portraitProjection.m[12] = -(minX + maxX) / (2 * span * aspect);
    portraitProjection.m[13] = -(minY + maxY) / (2 * span);
    CpuScope scope(CpuMetric::ShaderCompile);
    const GLuint vertex = Compile(GL_VERTEX_SHADER, VertexSource);
    const GLuint fragment = Compile(GL_FRAGMENT_SHADER, FragmentSource);
    if (!vertex || !fragment)
    {
        if (vertex)
            glDeleteShader(vertex);
        if (fragment)
            glDeleteShader(fragment);
        Shutdown();
        return false;
    }
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[2048]{};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "player_link_error: " << log << '\n';
        Shutdown();
        return false;
    }
    glUseProgram(program);
    matrixLocation = glGetUniformLocation(program, "viewProjection");
    actorLocation = glGetUniformLocation(program, "actor");
    lightLocation = glGetUniformLocation(program, "lightDirection");
    daylightLocation = glGetUniformLocation(program, "daylight");
    fireCountLocation = glGetUniformLocation(program, "fireCount");
    firesLocation = glGetUniformLocation(program, "fireLights");
    glUniform1i(glGetUniformLocation(program, "colorMap"), 12);
    glUniform1i(glGetUniformLocation(program, "blinkMap"), 13);
    faceBlendLocation = glGetUniformLocation(program, "faceBlend");
    damageFlashLocation = glGetUniformLocation(program, "damageFlash");
    glUniformBlockBinding(program, glGetUniformBlockIndex(program, "CharacterPalette"), 4);
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vertexBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    static_assert(sizeof(CharacterVertex) == 72, "Character vertex layout mismatch");
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                model.vertices.size() * sizeof(CharacterVertex),
                                model.vertices.data(),
                                GL_STATIC_DRAW);
    const unsigned offsets[] = {0, 12, 24, 32, 36, 40, 56};
    const int sizes[] = {3, 3, 2, 4, 4, 4, 4};
    for (unsigned i = 0; i < 7; ++i)
    {
        glEnableVertexAttribArray(i);
        if (i == 3 || i == 4)
        {
            glVertexAttribIPointer(i,
                                   sizes[i],
                                   GL_UNSIGNED_BYTE,
                                   sizeof(CharacterVertex),
                                   reinterpret_cast<const void*>(std::uintptr_t(offsets[i])));
        }
        else
        {
            glVertexAttribPointer(i,
                                  sizes[i],
                                  GL_FLOAT,
                                  GL_FALSE,
                                  sizeof(CharacterVertex),
                                  reinterpret_cast<const void*>(std::uintptr_t(offsets[i])));
        }
    }
    glGenBuffers(1, &boneBuffer);
    glBindBuffer(GL_UNIFORM_BUFFER, boneBuffer);
    DrawCallCounter::BufferData(GL_UNIFORM_BUFFER,
                                CharacterModel::MaximumBones * 8 * sizeof(float),
                                nullptr,
                                GL_DYNAMIC_DRAW);
    glActiveTexture(GL_TEXTURE12);
    textures.resize(model.parts.size());
    for (unsigned i = 0; i < textures.size(); ++i)
    {
        if (!LoadTexture(directory + L"color-" + std::to_wstring(i) + L".png", textures[i], textureBytes))
        {
            std::cerr << "player_texture_fallback material=" << i << '\n';
            Shutdown();
            return false;
        }
    }
    // Optional expressions: an incomplete set retains the existing neutral face.
    const wchar_t* faceFiles[] = {L"face-blink.png",
                                  L"face-happy.png",
                                  L"face-happy-blink.png",
                                  L"face-hit.png",
                                  L"face-death.png"};
    std::uint64_t faceBytes = 0;
    facesReady = true;
    for (unsigned i = 0; i < faces.size(); ++i)
    {
        if (!LoadTexture(directory + faceFiles[i], faces[i], faceBytes))
        {
            facesReady = false;
            break;
        }
    }
    if (!facesReady)
    {
        glDeleteTextures(GLsizei(faces.size()), faces.data());
        faces.fill(0);
        std::cerr << "player_face_maps_fallback: neutral face retained\n";
    }
    else
    {
        textureBytes += faceBytes;
    }
    glBindVertexArray(0);
    if (!vao || !vertexBuffer || !boneBuffer || glGetError() != GL_NO_ERROR)
    {
        Shutdown();
        return false;
    }
    correction.Configure(model);
    CacheToolMotion();
    std::cout << "player_3d_loaded bones=" << model.bones.size() << " vertices=" << model.vertices.size()
              << '\n';
    return true;
}

void PlayerModelRenderer::Shutdown()
{
    if (!textures.empty())
        glDeleteTextures(GLsizei(textures.size()), textures.data());
    if (boneBuffer)
        glDeleteBuffers(1, &boneBuffer);
    if (vertexBuffer)
        glDeleteBuffers(1, &vertexBuffer);
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (program)
        glDeleteProgram(program);
    textures.clear();
    if (faces[0])
    {
        glDeleteTextures(GLsizei(faces.size()), faces.data());
    }
    faces.fill(0);
    facesReady = false;
    program = vao = vertexBuffer = boneBuffer = 0;
    textureBytes = 0;
    model = CharacterModel{};
    playback = CharacterPlayback{};
    correction = CharacterPoseCorrection{};
    expression = CharacterExpression{};
}

void PlayerModelRenderer::Prepare(const SceneMatrix& actor,
                                  double time,
                                  unsigned revision,
                                  bool paused,
                                  bool moving,
                                  bool running,
                                  float movementPhase,
                                  unsigned action,
                                  float actionProgress,
                                  Vec3 tailTarget,
                                  float tailReach,
                                  CharacterTool tool,
                                  bool holdingTorch,
                                  bool happy,
                                  double expressionTime,
                                  bool holdingFood,
                                  float pickupProgress,
                                  float consumeProgress,
                                  bool drinking,
                                  float seatHeight,
                                  float seatWeight,
                                  float giftReach)
{
    Transform scale;
    scale.scale = {model.scale, model.scale, model.scale};
    placement = actor * SceneMatrix::FromTransform(scale);
    playback.Update(model,
                    actor.Point({}),
                    time,
                    revision,
                    paused,
                    moving,
                    running,
                    movementPhase,
                    action,
                    actionProgress);
    correction.Ground(model, playback, placement, time, revision, paused);
    expression.Update(expressionTime >= 0 ? expressionTime : time,
                      revision,
                      paused,
                      action == 6,
                      action == 5,
                      happy);
    correction.ReachTail(model, playback, placement, tailTarget, tailReach);
    correction.HoldRightTool(model, playback, tool);
    if (holdingFood || consumeProgress >= 0.f || giftReach > 0.f)
    {
        correction.HoldLeftFood(model, playback);
    }
    if (giftReach > 0.f)
    {
        correction.OfferGift(model, playback, giftReach);
    }
    if (consumeProgress >= 0.f)
    {
        correction.Consume(model, playback, consumeProgress, drinking, tool == CharacterTool::None);
    }
    if (pickupProgress >= 0.f)
    {
        correction.PickUp(model, playback, pickupProgress, tool != CharacterTool::None);
    }
    if (seatWeight > 0.f)
    {
        correction.Sit(model, playback, seatHeight / model.scale, seatWeight);
    }
    if (holdingTorch)
    {
        correction.HoldTorch(model, playback);
    }
}

Vec3 PlayerModelRenderer::Socket() const
{
    return placement.Point(playback.WorldBones()[model.socket].Point({}));
}

SceneMatrix PlayerModelRenderer::SocketMatrix() const
{
    return placement * playback.WorldBones()[model.socket];
}

SceneMatrix PlayerModelRenderer::RightToolMatrix() const
{
    return placement * correction.RightToolSocket(playback);
}

void PlayerModelRenderer::CacheToolMotion()
{
    toolMotionReady = false;
    constexpr unsigned action = 4;
    if (model.clips[action].frames < 2)
    {
        return;
    }
    const auto findBone = [&](const char* name)
    {
        return std::find_if(model.bones.begin(), model.bones.end(), [&](const SkeletonBone& bone)
        {
            return bone.name == name;
        });
    };
    const auto shoulder = findBone("upper_arm_R");
    const auto hand = findBone("hand_R");
    if (shoulder == model.bones.end() || hand == model.bones.end())
    {
        return;
    }

    CharacterPlayback swing;
    for (size_t i = 0; i < toolMotion.size(); ++i)
    {
        const float progress = static_cast<float>(i) / (toolMotion.size() - 1);
        swing.Update(model, {}, progress, static_cast<unsigned>(i), false, false, false, 0.f, action, progress);
        correction.HoldRightTool(model, swing, CharacterTool::Axe);
        const auto& bones = swing.WorldBones();
        const Vec3 arm = bones[hand - model.bones.begin()].Point({}) -
                         bones[shoulder - model.bones.begin()].Point({});
        const auto socket = correction.RightToolSocket(swing);
        const Vec3 shaft = socket.Point({0.f, 1.f, 0.f}) - socket.Point({});
        // Project the authored arm and shaft onto the resident mesh's pitch plane.
        toolMotion[i] = {std::atan2(-arm.z, -arm.y) + std::atan2(.22f, .87f),
                         std::atan2(shaft.z, shaft.y)};
    }
    toolMotionReady = true;
}

bool PlayerModelRenderer::SampleToolMotion(float progress, ToolMotion& destination) const
{
    if (!toolMotionReady)
    {
        return false;
    }
    const float frame = std::max(0.f, std::min(1.f, progress)) * (toolMotion.size() - 1);
    const auto first = static_cast<size_t>(frame);
    const auto next = std::min(first + 1, toolMotion.size() - 1);
    const float t = frame - static_cast<float>(first);
    constexpr float fullTurn = 6.28318530718f;
    const auto interpolate = [&](float a, float b)
    {
        return a + std::remainder(b - a, fullTurn) * t;
    };
    destination.arm = interpolate(toolMotion[first].arm, toolMotion[next].arm);
    destination.grip = interpolate(toolMotion[first].grip, toolMotion[next].grip);
    return true;
}

SceneMatrix PlayerModelRenderer::LeftFoodMatrix() const
{
    return placement * correction.LeftFoodSocket(playback);
}

Vec3 PlayerModelRenderer::BonePoint(const char* name) const
{
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        if (model.bones[i].name == name)
        {
            return placement.Point(playback.WorldBones()[i].Point({}));
        }
    }
    return placement.Point({});
}

SceneMatrix PlayerModelRenderer::AttachmentMatrix(const char* bone, float floorOffset) const
{
    Transform offset;
    offset.position.y = floorOffset;
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        if (model.bones[i].name == bone)
        {
            return placement * playback.Skin()[i] * SceneMatrix::FromTransform(offset);
        }
    }
    return placement * SceneMatrix::FromTransform(offset);
}

void PlayerModelRenderer::Render(const float* viewProjection,
                                 Vec3 light,
                                 float daylight,
                                 const std::array<std::array<float, 4>, 17>& fires,
                                 int fireCount,
                                 const SceneMatrix* modelPlacement, float damageFlash)
{
    glUseProgram(program);
    glBindVertexArray(vao);
    glBindBuffer(GL_UNIFORM_BUFFER, boneBuffer);
    std::array<std::array<float, 8>, CharacterModel::MaximumBones> palette{};
    for (unsigned i = 0; i < model.bones.size(); ++i)
    {
        palette[i] = CharacterModel::DualQuaternion(playback.Skin()[i]);
    }
    const auto bytes = model.bones.size() * sizeof(palette[0]);
    DrawCallCounter::BufferSubData(GL_UNIFORM_BUFFER, 0, bytes, palette.data());
    glBindBufferBase(GL_UNIFORM_BUFFER, 4, boneBuffer);
    Profiler::Add(PerfCounter::AnimationPalettes);
    Profiler::Add(PerfCounter::AnimationUniformBytes, bytes);
    Profiler::Set(PerfCounter::PlayerModelVertices, model.vertices.size());
    Profiler::Set(PerfCounter::PlayerModelTextureBytes, textureBytes);
    glUniformMatrix4fv(matrixLocation, 1, GL_FALSE, viewProjection);
    glUniformMatrix4fv(actorLocation, 1, GL_FALSE, modelPlacement ? modelPlacement->m : placement.m);
    glUniform3f(lightLocation, light.x, light.y, light.z);
    glUniform1f(daylightLocation, daylight);
    glUniform1f(damageFlashLocation, damageFlash);
    glUniform1i(fireCountLocation, fireCount);
    glUniform4fv(firesLocation, fireCount, fires[0].data());
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    for (const auto& part : model.parts)
    {
        GLuint primary = textures[part.material], blink = primary;
        float blend = 0;
        if (facesReady && part.material == CharacterExpression::FaceMaterial)
        {
            switch (expression.Face())
            {
            case CharacterFace::Happy:
                primary = faces[1];
                blink = faces[2];
                blend = expression.Blink();
                break;
            case CharacterFace::Hit:
                primary = blink = faces[3];
                break;
            case CharacterFace::Death:
                primary = blink = faces[4];
                break;
            default:
                blink = faces[0];
                blend = expression.Blink();
                break;
            }
        }
        glActiveTexture(GL_TEXTURE13);
        glBindTexture(GL_TEXTURE_2D, blink);
        glActiveTexture(GL_TEXTURE12);
        glBindTexture(GL_TEXTURE_2D, primary);
        glUniform1f(faceBlendLocation, blend);
        DrawCallCounter::DrawArrays(GL_TRIANGLES, part.first, part.count);
    }
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
}

void PlayerModelRenderer::RenderPortrait()
{
    const auto identity = SceneMatrix::Identity();
    const std::array<std::array<float, 4>, 17> noFires{};
    Render(portraitProjection.m, {.4f, .8f, .5f}, 1.f, noFires, 0, &identity);
}
} // namespace tutorial
