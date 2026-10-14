#include "stdafx.h"
#include "TimeWeatherManager.h"
#include "DrawCallCounter.h"
#include "Renderer.h"
#include "FirstLevel.h"
#include "RenderShaders.h"
#include "KoreanText.h"
#include "ActorUI.h"
#include "UIRenderQueue.h"
#include "GpuProfiler.h"
#include "Dependencies/freeglut.h"
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <sstream>

namespace tutorial
{
namespace
{
const float Pi = 3.14159265f;

Vec3 Cross(Vec3 a, Vec3 b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float Dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 Normal(Vec3 a)
{
    float n = std::sqrt(Dot(a, a));
    return n > .00001f ? a * (1 / n) : Vec3{0, 1, 0};
}

Color Tint(Color c, float f)
{
    return {c.r * f, c.g * f, c.b * f};
}

// Column-major orthographic view-projection, Y up and a fixed 45-degree yaw.
void Camera(float* m, Vec3 target, float span, float aspect)
{
    Vec3 f = Normal({-1, -1, -1}), r = Normal(Cross(f, {0, 1, 0})), u = Cross(r, f);
    Vec3 eye = target - f * 80.f;

    for (int i = 0; i < 16; ++i)
        m[i] = 0;

    m[0] = r.x / (span * aspect);
    m[4] = r.y / (span * aspect);
    m[8] = r.z / (span * aspect);
    m[1] = u.x / span;
    m[5] = u.y / span;
    m[9] = u.z / span;
    m[2] = f.x / 120.f;
    m[6] = f.y / 120.f;
    m[10] = f.z / 120.f;
    m[12] = -Dot(r, eye) / (span * aspect);
    m[13] = -Dot(u, eye) / span;
    m[14] = -Dot(f, eye) / 120.f - 1;
    m[15] = 1;
}

GLuint Compile(GLenum kind, const char* source)
{
    GLuint s = glCreateShader(kind);
    glShaderSource(s, 1, &source, nullptr);
    glCompileShader(s);

    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);

    if (!ok)
    {
        char log[2048]{};
        glGetShaderInfoLog(s, 2048, nullptr, log);
        std::fprintf(stderr, "Tutorial shader: %s\n", log);
        glDeleteShader(s);
        return 0;
    }

    return s;
}

void Panel(float x, float y, float w, float h, Color c, float alpha = 1)
{
    ActorUIScope actor;
    if (actor.Visible())
        ui::Quad(x, y, w, h, c, alpha);
}

void Text(float x,
          float y,
          const std::string& value,
          Color color = {.95f, .93f, .83f},
          void* font = GLUT_BITMAP_HELVETICA_18)
{
    ActorUIScope actor;
    if (!actor.Visible())
        return;
    int size = font == GLUT_BITMAP_TIMES_ROMAN_24 ? 26 : (font == GLUT_BITMAP_HELVETICA_18 ? 19 : 15);
    text::Draw(x, y, value, color, size);
}

void Wrapped(float x, float y, const std::string& value, float maxWidth)
{
    std::istringstream words(value);
    std::string word, line;

    while (words >> word)
    {
        std::string next = line.empty() ? word : line + " " + word;
        int width = text::Measure(next, 19);

        if (width > maxWidth && !line.empty())
        {
            Text(x, y, line);
            y += 26;
            line = word;
        }
        else
            line = next;
    }
    if (!line.empty())
        Text(x, y, line);
}
} // namespace

void Geometry::Triangle(Vec3 a, Vec3 b, Vec3 c, Color color, float material)
{
    ActorGeometryScope actor(*this);
    Vec3 n = Normal(Cross(b - a, c - a));
    vertices.push_back({a, n, color, material});
    vertices.push_back({b, n, color, material});
    vertices.push_back({c, n, color, material});
}

void Geometry::Box(Vec3 p, Vec3 s, Color color, float material)
{
    ActorGeometryScope actor(*this, "", p);
    s = s * .5f;
    Vec3 v[8];
    for (int i = 0; i < 8; ++i)
        v[i] = p + Vec3{(i & 1) ? s.x : -s.x, (i & 2) ? s.y : -s.y, (i & 4) ? s.z : -s.z};
    const int faces[6][4] =
        {{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}};
    for (const auto& f : faces)
    {
        Triangle(v[f[0]], v[f[1]], v[f[2]], color, material);
        Triangle(v[f[0]], v[f[2]], v[f[3]], color, material);
    }
}

void Geometry::Ellipsoid(Vec3 p, Vec3 s, Color color, int slices, int rings, float material)
{
    ActorGeometryScope actor(*this, "", p);
    // Cache unit-sphere topology by resolution, independent of instance scale/color.
    static std::map<std::pair<int, int>, std::vector<Vec3>> spheres;
    auto key = std::make_pair(slices, rings);
    auto found = spheres.find(key);
    if (found == spheres.end())
    {
        std::vector<Vec3> model;
        auto point = [slices, rings](int a, int b)
        {
            float u = float(a) * 2 * Pi / slices, v = float(b) * Pi / rings;
            return Vec3{std::sin(v) * std::cos(u), std::cos(v), std::sin(v) * std::sin(u)};
        };
        for (int b = 0; b < rings; ++b)
        {
            for (int a = 0; a < slices; ++a)
            {
                Vec3 v0 = point(a, b), v1 = point(a + 1, b), v2 = point(a + 1, b + 1), v3 = point(a, b + 1);
                model.insert(model.end(), {v0, v1, v2, v0, v2, v3});
            }
        }
        found = spheres.emplace(key, std::move(model)).first;
    }

    for (Vec3 unit : found->second)
    {
        vertices.push_back({p + Vec3{unit.x * s.x, unit.y * s.y, unit.z * s.z},
                            Normal({unit.x / s.x, unit.y / s.y, unit.z / s.z}),
                            color,
                            material});
    }
}

void Geometry::Disc(Vec3 p, float x, float z, Color c, float material)
{
    ActorGeometryScope actor(*this, "", p);
    static const std::array<Vec3, 49> circle = []
    {
        std::array<Vec3, 49> result{};
        for (int i = 0; i <= 48; ++i)
            result[i] = {std::cos(i * 2 * Pi / 48), 0, std::sin(i * 2 * Pi / 48)};
        return result;
    }();

    for (int i = 0; i < 48; ++i)
    {
        Triangle(p,
                 p + Vec3{circle[i + 1].x * x, 0, circle[i + 1].z * z},
                 p + Vec3{circle[i].x * x, 0, circle[i].z * z},
                 c,
                 material);
    }
}

void Geometry::Roof(Vec3 p, float w, float d, float h, Color c)
{
    ActorGeometryScope actor(*this, "", p);
    Vec3 a = p + Vec3{-w * .5f, 0, -d * .5f}, b = p + Vec3{w * .5f, 0, -d * .5f},
         e = p + Vec3{0, h, -d * .5f};
    Vec3 shift{0, 0, d};
    Triangle(a, b, e, Tint(c, .85f), 8);
    Triangle(a + shift, e + shift, b + shift, c, 8);
    Triangle(a, e, e + shift, c, 8);
    Triangle(a, e + shift, a + shift, c, 8);
    Triangle(e, b, b + shift, c, 8);
    Triangle(e, b + shift, e + shift, c, 8);
}

void Geometry::Path(Vec3 a, Vec3 b, float width, Color color)
{
    ActorGeometryScope actor(*this, "", a);
    Vec3 side = Normal(Cross(b - a, {0, 1, 0})) * (width * .5f);
    a.y = b.y = .035f;
    Triangle(a - side, b + side, b - side, color, 5);
    Triangle(a - side, a + side, b + side, color, 5);
}

Renderer::~Renderer()
{
    Shutdown();
}

void Renderer::DeleteTargets()
{
    GLuint textures[] = {sceneColor, sceneDepth, bloomColor[0], bloomColor[1]};
    glDeleteTextures(4, textures);
    GLuint fbos[] = {sceneFbo, bloomFbo[0], bloomFbo[1]};
    glDeleteFramebuffers(3, fbos);
    sceneFbo = sceneColor = sceneDepth = bloomFbo[0] = bloomFbo[1] = bloomColor[0] = bloomColor[1] = 0;
}

void Renderer::Shutdown()
{
    if (!program && !shadowProgram && !postProgram && !blurProgram && !particleProgram && !vao && !sceneFbo)
        return;
    ready = false;
    spriteWorld.Shutdown();
    instances.Shutdown();
    modelCache.Clear();
    chunks.Shutdown();
    ui::Shutdown();
    GpuProfiler::Shutdown();
    animalModels.clear();
    humanModel.vertices.clear();
    lootModel.vertices.clear();
    attackModel.vertices.clear();
    rockModel.vertices.clear();
    waterModel.vertices.clear();
    treeModel.vertices.clear();
    campModel.vertices.clear();
    villageHouseModel.vertices.clear();
    streamGroundModel.vertices.clear();
    for (auto& model : resourceModels)
        model.vertices.clear();
    renderedRevision = 0;
    text::Shutdown();
    DeleteTargets();
    GLuint buffers[] = {staticBuffer, dynamicBuffer, particleBuffer};
    glDeleteBuffers(3, buffers);
    if (vao)
        glDeleteVertexArrays(1, &vao);
    GLuint programs[] = {program, shadowProgram, postProgram, blurProgram, particleProgram};
    for (GLuint p : programs)
        if (p)
            glDeleteProgram(p);
    GLuint textures[] = {shadowDepth, particleAtlas};
    glDeleteTextures(2, textures);
    if (shadowFbo)
        glDeleteFramebuffers(1, &shadowFbo);
    program = shadowProgram = postProgram = blurProgram = particleProgram = 0;
    vao = staticBuffer = dynamicBuffer = particleBuffer = shadowDepth = shadowFbo = particleAtlas = 0;
}

namespace
{
GLuint Link(const char* vs, const char* fs)
{
    CpuScope scope(CpuMetric::ShaderCompile);
    GLuint a = Compile(GL_VERTEX_SHADER, vs), b = Compile(GL_FRAGMENT_SHADER, fs);
    if (!a || !b)
    {
        if (a)
            glDeleteShader(a);
        if (b)
            glDeleteShader(b);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, a);
    glAttachShader(p, b);
    glLinkProgram(p);
    glDeleteShader(a);
    glDeleteShader(b);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[2048]{};
        glGetProgramInfoLog(p, 2048, nullptr, log);
        std::fprintf(stderr, "셰이더 연결 실패: %s\n", log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

void TextureParameters()
{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void LightCamera(float* m, Vec3 target, Vec3 toSun)
{
    const float span = 48, depth = 180;
    target.x = std::floor(target.x * 2048 / (span * 2)) * (span * 2) / 2048;
    target.z = std::floor(target.z * 2048 / (span * 2)) * (span * 2) / 2048;
    Vec3 f = Normal(toSun * -1.f), r = Normal(Cross(f, {0, 1, 0})), u = Cross(r, f), eye = target - f * 110;
    for (int i = 0; i < 16; ++i)
        m[i] = 0;
    m[0] = r.x / span;
    m[4] = r.y / span;
    m[8] = r.z / span;
    m[1] = u.x / span;
    m[5] = u.y / span;
    m[9] = u.z / span;
    m[2] = f.x / depth;
    m[6] = f.y / depth;
    m[10] = f.z / depth;
    m[12] = -Dot(r, eye) / span;
    m[13] = -Dot(u, eye) / span;
    m[14] = -Dot(f, eye) / depth - 1;
    m[15] = 1;
}
} // namespace

bool Renderer::CreateTargets()
{
    CpuScope scope(CpuMetric::RenderTargets);
    DeleteTargets();
    glActiveTexture(GL_TEXTURE0);
    glGenFramebuffers(1, &sceneFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
    glGenTextures(1, &sceneColor);
    glBindTexture(GL_TEXTURE_2D, sceneColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
    TextureParameters();
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColor, 0);
    glGenTextures(1, &sceneDepth);
    glBindTexture(GL_TEXTURE_2D, sceneDepth);
    glTexImage2D(GL_TEXTURE_2D,
                 0,
                 GL_DEPTH_COMPONENT24,
                 width,
                 height,
                 0,
                 GL_DEPTH_COMPONENT,
                 GL_FLOAT,
                 nullptr);
    TextureParameters();
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sceneDepth, 0);
    bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glGenFramebuffers(2, bloomFbo);
    glGenTextures(2, bloomColor);
    for (int i = 0; i < 2; ++i)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[i]);
        glBindTexture(GL_TEXTURE_2D, bloomColor[i]);
        glTexImage2D(GL_TEXTURE_2D,
                     0,
                     GL_RGBA16F,
                     std::max(1, width / 2),
                     std::max(1, height / 2),
                     0,
                     GL_RGBA,
                     GL_FLOAT,
                     nullptr);
        TextureParameters();
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomColor[i], 0);
        ok = ok && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!ok)
        std::fprintf(stderr, "후처리 프레임버퍼 생성에 실패했습니다.\n");
    return ok;
}

bool Renderer::Initialize(World& world)
{
    program = Link(shaders::WorldVertex, shaders::WorldFragment);
    shadowProgram = Link(shaders::WorldVertex, shaders::ShadowFragment);
    postProgram = Link(shaders::ScreenVertex, shaders::PostFragment);
    blurProgram = Link(shaders::ScreenVertex, shaders::BlurFragment);
    particleProgram = Link(shaders::ParticleVertex, shaders::ParticleFragment);
    if (!program || !shadowProgram || !postProgram || !blurProgram || !particleProgram)
    {
        Shutdown();
        return false;
    }
    instancesLocation = glGetUniformLocation(program, "useInstances");
    shadowInstancesLocation = glGetUniformLocation(shadowProgram, "useInstances");
    matrixLocation = glGetUniformLocation(program, "viewProjection");
    timeLocation = glGetUniformLocation(program, "clockTime");
    lightLocation = glGetUniformLocation(program, "lanternLit");
    daylightLocation = glGetUniformLocation(program, "daylight");
    sunDirectionLocation = glGetUniformLocation(program, "sunDirection");
    sunIntensityLocation = glGetUniformLocation(program, "sunIntensity");
    shadowsEnabledLocation = glGetUniformLocation(program, "shadowsEnabled");
    sunLocation = glGetUniformLocation(program, "sunMatrix");
    shadowSampler = glGetUniformLocation(program, "shadowMap");
    shadowMatrixLocation = glGetUniformLocation(shadowProgram, "viewProjection");
    shadowTimeLocation = glGetUniformLocation(shadowProgram, "clockTime");
    postSceneLocation = glGetUniformLocation(postProgram, "sceneImage");
    postBloomLocation = glGetUniformLocation(postProgram, "bloomImage");
    postPixelLocation = glGetUniformLocation(postProgram, "pixel");
    blurImageLocation = glGetUniformLocation(blurProgram, "sourceImage");
    blurStepLocation = glGetUniformLocation(blurProgram, "sampleStep");
    blurExtractLocation = glGetUniformLocation(blurProgram, "extractBright");
    particleMatrixLocation = glGetUniformLocation(particleProgram, "viewProjection");
    particleSampler = glGetUniformLocation(particleProgram, "spriteAtlas");
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &staticBuffer);
    glGenBuffers(1, &dynamicBuffer);
    glGenBuffers(1, &particleBuffer);
    glGenFramebuffers(1, &shadowFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
    glGenTextures(1, &shadowDepth);
    glBindTexture(GL_TEXTURE_2D, shadowDepth);
    glTexImage2D(GL_TEXTURE_2D,
                 0,
                 GL_DEPTH_COMPONENT24,
                 ShadowSize,
                 ShadowSize,
                 0,
                 GL_DEPTH_COMPONENT,
                 GL_FLOAT,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float border[] = {1, 1, 1, 1};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowDepth, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    bool shadowOk = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!shadowOk || !text::Initialize() || !CreateParticleAtlas() || !CreateTargets())
    {
        Shutdown();
        return false;
    }
    if (!spriteWorld.Initialize())
    {
        Shutdown();
        return false;
    }
    GpuProfiler::Initialize();
    ready = true;
    return true;
}

void Renderer::Resize(int w, int h)
{
    int nw = std::max(w, 1), nh = std::max(h, 1);
    bool changed = nw != width || nh != height;
    width = nw;
    height = nh;
    if (ready && changed)
        ready = CreateTargets();
    glViewport(0, 0, width, height);
}

void Renderer::BuildVillage(const World& world)
{
    auto& g = scenery;
    g.vertices.clear();
    g.Box({-2, -.6f, -11}, {240, 1, 220}, {.34f, .5f, .27f}, 4);
    g.Disc({-22, .001f, -25}, 24, 19, {.32f, .48f, .31f}, 4);
    g.Disc({0, .012f, 5}, 18, 20, {.5f, .61f, .35f}, 4);
    Color path{.76f, .67f, .48f};
    g.Path({0, 0, 26}, {0, 0, -8}, 4, path);
    g.Path({0, 0, -8}, {-25, 0, -8}, 3, path);
    g.Path({-25, 0, -8}, {-25, 0, -24}, 3, path);
    g.Path({-25, 0, -24}, {17, 0, -24}, 3, path);
    g.Path({17, 0, -24}, {17, 0, -4}, 3, path);
    g.Path({17, 0, -4}, {3, 0, 3}, 3, path);
    g.Path({-14, 0, 5}, {12, 0, 5}, 3, path);
    g.Disc({0, .045f, 0}, 5.5f, 5.5f, {.72f, .65f, .52f}, 5);
    g.Path({-25, 0, -24}, {-60, 0, -24}, 3.5f, path);
    g.Path({-60, 0, -24}, {-60, 0, -60}, 3.5f, path);
    g.Path({-60, 0, -60}, {45, 0, -60}, 3.5f, path);
    g.Path({45, 0, -60}, {60, 0, 32}, 3.5f, path);
    g.Path({60, 0, 32}, {0, 0, 32}, 4, path);
    g.Path({0, 0, 32}, {-60, 0, 32}, 3.5f, path);
    g.Path({-60, 0, 32}, {-60, 0, -24}, 3.5f, path);
    for (int i = 0; i < 24; ++i)
    {
        float a = i * 2 * Pi / 24;
        g.Box({std::cos(a) * 5.3f, .1f, std::sin(a) * 5.3f}, {.65f, .12f, .65f}, {.62f, .61f, .53f});
    }
    // Sandy bank keeps the walkable shore and water silhouette consistent.
    g.Disc({29, .02f, -13}, 12.1f, 17.1f, {.73f, .71f, .5f});
    {
        ActorGeometryScope actor(g, "lake", {29, 0, -13});
        for (int ring = 0; ring < 24; ++ring)
            for (int segment = 0; segment < 96; ++segment)
            {
                float r0 = float(ring) / 24, r1 = float(ring + 1) / 24, a = segment * 2 * Pi / 96,
                      b = (segment + 1) * 2 * Pi / 96;
                auto water = [](float r, float a)
                {
                    return Vec3{29 + 10.3f * r * std::cos(a), .16f, -13 + 15.3f * r * std::sin(a)};
                };
                g.Triangle(water(r0, a), water(r1, b), water(r1, a), {.23f, .57f, .64f}, 1);
                g.Triangle(water(r0, a), water(r0, b), water(r1, b), {.23f, .57f, .64f}, 1);
            }
    }
    size_t houseIndex = 0;
    for (const auto& h : world.houses)
    {
        ActorGeometryScope actor(g, "house/" + std::to_string(houseIndex++), h.position);
        Vec3 p = h.position;
        g.Box(p + Vec3{0, h.height * .5f, 0}, {h.width, h.height, h.depth}, {.86f, .79f, .6f}, 6);
        g.Box(p + Vec3{0, .3f, 0}, {h.width + .3f, .6f, h.depth + .3f}, {.54f, .55f, .46f}, 5);
        g.Roof(p + Vec3{0, h.height, 0}, h.width + 1, h.depth + 1, 2, h.roof);
        g.Box(p + Vec3{h.width * .27f, h.height + 1.3f, -.8f}, {.7f, 2, .7f}, {.55f, .4f, .32f}, 5);
        g.Box(p + Vec3{0, 1.1f, h.depth * .5f + .025f}, {1.1f, 2.2f, .12f}, {.32f, .26f, .19f}, 7);
        for (int s = -1; s <= 1; s += 2)
        {
            g.Box(p + Vec3{s * h.width * .3f, 2.1f, h.depth * .5f + .05f},
                  {1.1f, 1.1f, .13f},
                  {.28f, .36f, .32f});
            g.Box(p + Vec3{s * h.width * .3f, 2.1f, h.depth * .5f + .13f},
                  {.85f, .85f, .1f},
                  {.96f, .72f, .38f},
                  10);
            g.Box(p + Vec3{s * h.width * .3f, 2.1f, h.depth * .5f + .2f},
                  {.08f, .9f, .05f},
                  {.43f, .34f, .23f});
        }
        // Timber framing, curved doorway, window boxes and a low resident hatch.
        for (int side = -1; side <= 1; side += 2)
            g.Box(p + Vec3{side * (h.width * .5f - .12f), h.height * .5f, h.depth * .5f + .06f},
                  {.18f, h.height, .16f},
                  {.36f, .25f, .16f},
                  7);
        g.Box(p + Vec3{0, h.height - .18f, h.depth * .5f + .1f}, {h.width, .2f, .18f}, {.4f, .28f, .18f}, 7);
        g.Ellipsoid(p + Vec3{0, 2.2f, h.depth * .5f + .09f}, {.56f, .46f, .09f}, {.38f, .25f, .14f}, 16, 8);
        g.Box(p + Vec3{-h.width * .32f, .5f, h.depth * .5f + .08f},
              {.58f, .95f, .14f},
              {.36f, .25f, .16f},
              7);
        g.Box(p + Vec3{h.width * .28f, 1.38f, h.depth * .5f + .35f},
              {1.3f, .28f, .52f},
              {.52f, .33f, .19f},
              7);
        for (int flower = 0; flower < 5; ++flower)
            g.Ellipsoid(p + Vec3{h.width * .28f - .48f + flower * .24f, 1.63f, h.depth * .5f + .35f},
                        {.15f, .16f, .15f},
                        {.82f, .38f, .43f},
                        8,
                        5);
        g.Box(p + Vec3{0, .12f, h.depth * .5f + .6f}, {2, .22f, 1.1f}, {.64f, .62f, .52f});
    }
    size_t treeIndex = 0;
    for (const auto& t : world.trees)
    {
        ActorGeometryScope actor(g, "tree/" + std::to_string(treeIndex++), t.position);
        float s = t.size;
        Vec3 p = t.position;

        g.Box(p + Vec3{0, s * 1.1f, 0}, {.48f, s * 2.2f, .48f}, {.4f, .29f, .19f}, 7);
        g.Ellipsoid(p + Vec3{0, s * 2.2f, 0},
                    {s * 1.4f, s * 1.5f, s * 1.3f},
                    t.kind ? Color{.35f, .53f, .29f} : Color{.27f, .45f, .32f},
                    9,
                    5,
                    2);
        g.Ellipsoid(p + Vec3{s * .45f, s * 3, 0},
                    {s, s, s},
                    t.kind ? Color{.49f, .62f, .32f} : Color{.39f, .58f, .34f},
                    8,
                    5,
                    2);
    }
    // Garden beds, low fences and flowers give the settlement a lived-in scale.
    for (int row = 0; row < 3; ++row)
    {
        g.Box({-16.f, .08f, 16.f + row * 1.3f}, {5, .16f, .9f}, {.36f, .25f, .16f}, 9);
        for (int i = 0; i < 7; ++i)
            g.Ellipsoid({-18.f + i * .65f, .36f, 16.f + row * 1.3f},
                        {.25f, .28f, .25f},
                        {.43f, .61f, .28f},
                        6,
                        4);
    }
    for (int i = 0; i < 13; ++i)
    {
        g.Box({-20.f + i * 1.3f, .55f, 23}, {.13f, 1.1f, .13f}, {.72f, .63f, .44f});
    }
    g.Box({-12.2f, .7f, 23}, {16, .13f, .13f}, {.72f, .63f, .44f});
    for (int i = 0; i < 640; ++i)
    {
        float x = -87 + float((i * 37) % 170), z = -80 + float((i * 29) % 139);
        Vec3 p{x, 0, z};
        if (!world.CanWalk(p) || Distance(p, world.resin) < 2 || Distance(p, world.stone) < 2)
            continue;
        if (std::abs(x) < 2.8f || std::abs(x + 25) < 2 || std::abs(z + 24) < 2 || std::abs(z - 5) < 2)
            continue;
        g.Box(p + Vec3{0, .18f, 0}, {.055f, .36f, .055f}, {.28f, .43f, .22f});
        g.Ellipsoid(p + Vec3{0, .4f, 0},
                    {.15f, .12f, .15f},
                    i % 3 ? Color{.89f, .76f, .4f} : Color{.79f, .52f, .55f},
                    5,
                    3);
    }
    for (int i = 0; i < 9; ++i)
        g.Box({19.f + i * .65f, .21f, -7}, {.58f, .2f, 2.2f}, {.58f, .42f, .27f}, 7);
    for (int i = 0; i < 4; ++i)
        g.Box({19.f + i * 1.6f, .45f, -8.2f}, {.15f, .9f, .15f}, {.42f, .3f, .2f});
    // Market canopy and a tiny resident's raised counter.
    g.Box({5, 1, 13}, {3, 1.6f, 1.4f}, {.56f, .4f, .25f});
    for (int s = -1; s <= 1; s += 2)
        g.Box({5 + s * 1.4f, 2, 13}, {.12f, 4, .12f}, {.45f, .33f, .24f});
    g.Roof({5, 3.8f, 13}, 3.6f, 2.2f, .4f, {.79f, .46f, .35f});
    for (int i = 0; i < 5; ++i)
        g.Ellipsoid({4 + i * .45f, 1.95f, 13}, {.2f, .18f, .2f}, {.82f, .55f, .2f}, 6, 4);
    g.Box({3, .25f, 14}, {1.2f, .5f, 1.1f}, {.64f, .48f, .31f});
    for (int i = 0; i < 7; ++i)
    {
        float x = -23.f + i * 6;
        Vec3 p{x, 0, -26.2f};
        g.Box(p + Vec3{0, .6f, 0}, {.12f, 1.2f, .12f}, {.4f, .3f, .2f});
        g.Ellipsoid(p + Vec3{0, 1.3f, 0}, {.2f, .3f, .2f}, {.94f, .76f, .39f}, 6, 4, 3);
    }
    ActorGeometryScope lanternActor(g, "lantern", world.lantern);
    g.Disc({0, .11f, 0}, 1.2f, 1.2f, {.52f, .51f, .43f});
    g.Box({0, 1.7f, 0}, {.32f, 3.4f, .32f}, {.33f, .29f, .22f});
    g.Box({0, 3.2f, 0}, {1.2f, .12f, 1.2f}, {.32f, .3f, .22f});
    g.Roof({0, 4.35f, 0}, 1.5f, 1.5f, .65f, {.35f, .42f, .34f});
}

void Renderer::BuildAnimal(Geometry& g,
                           Vec3 p,
                           float s,
                           int species,
                           Color coat,
                           Color shirt,
                           float phase,
                           float yaw)
{
    size_t start = g.vertices.size();
    float stride = std::sin(phase) * .21f;
    const float headWidth = species == 1 ? .63f : (species == 3 ? .43f : .53f);

    g.Ellipsoid({-.22f, .3f, stride}, {.2f, .31f, .28f}, Tint(coat, .72f));
    g.Ellipsoid({.22f, .3f, -stride}, {.2f, .31f, .28f}, Tint(coat, .72f));
    g.Ellipsoid({0, .95f, 0}, {.52f, .65f, .36f}, shirt);
    g.Ellipsoid({-.55f, .95f, -stride}, {.16f, .4f, .17f}, coat);
    g.Ellipsoid({.55f, .95f, stride}, {.16f, .4f, .17f}, coat);
    g.Ellipsoid({0, 1.8f, 0}, {headWidth, .52f, .46f}, coat, 16, 10);
    for (int side = -1; side <= 1; side += 2)
    {
        float ear = species == 0 ? .58f : (species == 2 ? .34f : .25f);
        g.Ellipsoid({side * .34f, 2.21f + (species == 0 ? .23f : 0), 0}, {.17f, ear, .14f}, coat, 8, 5);
        g.Ellipsoid({side * .34f, 2.21f + (species == 0 ? .23f : 0), .1f},
                    {.09f, ear * .65f, .055f},
                    {.8f, .58f, .52f},
                    6,
                    4);
        g.Ellipsoid({side * .2f, 1.88f, .39f}, {.085f, .11f, .06f}, {.13f, .15f, .13f}, 7, 4);
        g.Ellipsoid({side * .18f, 1.92f, .445f}, {.025f, .035f, .018f}, {1, .96f, .84f}, 5, 3, 3);
    }
    g.Ellipsoid({0, 1.61f, .43f}, {.27f, .2f, .23f}, {.9f, .82f, .64f});
    g.Ellipsoid({0, 1.72f, .62f}, {.095f, .075f, .075f}, {.2f, .19f, .16f}, 6, 4);
    g.Ellipsoid({0, .75f, -.42f}, species == 2 ? Vec3{.28f, .48f, .55f} : Vec3{.21f, .2f, .23f}, coat);
    g.Box({0, .94f, .354f}, {.08f, .72f, .04f}, Tint(shirt, .65f));
    for (int button = 0; button < 3; ++button)
        g.Ellipsoid({.08f, .75f + button * .19f, .38f}, {.035f, .035f, .025f}, {.93f, .77f, .43f}, 6, 4);
    g.Ellipsoid({0, 1.43f, .02f}, {.46f, .13f, .36f}, {.82f, .5f, .29f}, 14, 6);
    g.Box({.24f, 1.19f, .38f}, {.17f, .42f, .08f}, {.82f, .5f, .29f});
    g.Ellipsoid({.49f, .7f, -.08f}, {.21f, .28f, .23f}, {.43f, .28f, .15f}, 10, 6);
    for (int side = -1; side <= 1; side += 2)
    {
        g.Ellipsoid({side * .22f, 2.05f, .4f}, {.12f, .03f, .04f}, Tint(coat, .6f), 8, 4);
        g.Ellipsoid({side * .34f, 1.63f, .35f}, {.13f, .09f, .045f}, {.85f, .57f, .46f}, 8, 4);
    }
    if (species == 2)
    {
        g.Ellipsoid({0, .64f, -.81f}, {.23f, .28f, .32f}, {.92f, .85f, .66f}, 12, 6);
        for (int side = -1; side <= 1; side += 2)
            g.Ellipsoid({side * .31f, 1.6f, .21f}, {.28f, .15f, .22f}, {.94f, .81f, .58f}, 10, 6);
    }
    if (species == 3)
        for (int side = -1; side <= 1; side += 2)
            g.Box({side * .37f, 1.7f, .47f}, {.27f, .022f, .025f}, {.34f, .3f, .25f});
    float c = std::cos(yaw), sn = std::sin(yaw);
    for (size_t i = start; i < g.vertices.size(); ++i)
    {
        auto& v = g.vertices[i];
        Vec3 q = v.position * s, n = v.normal;
        v.position =
            p + Vec3{c * q.x + sn * q.z, q.y + std::abs(std::sin(phase)) * .035f * s, -sn * q.x + c * q.z};
        v.normal = {c * n.x + sn * n.z, n.y, -sn * n.x + c * n.z};
    }
}

void Renderer::BindGeometry(GLuint buffer)
{
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    const size_t offsets[] = {offsetof(Vertex, position),
                              offsetof(Vertex, normal),
                              offsetof(Vertex, color),
                              offsetof(Vertex, material)};
    for (GLuint i = 0; i < 4; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              i == 3 ? 1 : 3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<const void*>(offsets[i]));
    }
}

void Renderer::Draw(GLuint buffer, size_t count, const float* matrix, float time, bool lit)
{
    glUseProgram(program);
    glUniform1i(instancesLocation, 0);
    glUniformMatrix4fv(matrixLocation, 1, GL_FALSE, matrix);
    glUniformMatrix4fv(sunLocation, 1, GL_FALSE, sunMatrix);
    glUniform1f(timeLocation, time);
    glUniform1f(lightLocation, lit ? 1.f : 0.f);
    glUniform1f(daylightLocation, TimeWeatherManager::Instance().State().daylight);
    const auto& sun = dayNightShadow.State();
    glUniform3f(sunDirectionLocation, sun.toSun.x, sun.toSun.y, sun.toSun.z);
    glUniform1f(sunIntensityLocation, sun.intensity);
    glUniform1i(shadowsEnabledLocation, sun.shadowsEnabled ? 1 : 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, shadowDepth);
    glUniform1i(shadowSampler, 1);
    BindGeometry(buffer);
    DrawCallCounter::DrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(count));
}

void Renderer::BuildHuman(Geometry& mesh, const HumanMonster& monster)
{
    const size_t start = mesh.vertices.size();
    const float stride = std::sin(monster.animationPhase) * .22f;
    const Color skin{.74f, .56f, .43f};
    const Color clothing{.31f, .25f, .28f};

    // Human silhouette: long legs, exposed face, short hair, no animal ears or tail.
    mesh.Ellipsoid({-.19f, .48f, stride}, {.16f, .48f, .18f}, clothing);
    mesh.Ellipsoid({.19f, .48f, -stride}, {.16f, .48f, .18f}, clothing);
    mesh.Box({-.19f, .12f, .12f + stride}, {.32f, .24f, .46f}, {.2f, .18f, .17f});
    mesh.Box({.19f, .12f, .12f - stride}, {.32f, .24f, .46f}, {.2f, .18f, .17f});
    mesh.Ellipsoid({0, 1.22f, 0}, {.43f, .52f, .28f}, clothing);
    mesh.Box({0, 1.02f, .05f}, {.85f, .12f, .52f}, {.42f, .31f, .19f}, 7);
    mesh.Ellipsoid({0, 1.82f, 0}, {.13f, .2f, .14f}, skin);
    mesh.Ellipsoid({0, 2.15f, 0}, {.32f, .4f, .3f}, skin, 16, 10);
    mesh.Ellipsoid({0, 2.4f, -.04f}, {.34f, .2f, .3f}, {.19f, .15f, .13f});
    mesh.Ellipsoid({0, 2.13f, .3f}, {.065f, .1f, .085f}, skin);

    for (int side : {-1, 1})
    {
        mesh.Ellipsoid({side * .52f, 1.22f, side * stride}, {.14f, .4f, .15f}, clothing);
        mesh.Ellipsoid({side * .52f, .84f, side * stride}, {.12f, .15f, .12f}, skin);
        mesh.Ellipsoid({side * .12f, 2.23f, .28f}, {.045f, .045f, .03f}, {.15f, .13f, .12f});
        mesh.Ellipsoid({side * .32f, 2.16f, 0}, {.075f, .12f, .07f}, skin);
    }

    const float cosine = std::cos(monster.yaw);
    const float sine = std::sin(monster.yaw);

    for (size_t i = start; i < mesh.vertices.size(); ++i)
    {
        auto& vertex = mesh.vertices[i];
        const Vec3 p = vertex.position;
        const Vec3 n = vertex.normal;
        vertex.position = monster.position + Vec3{cosine * p.x + sine * p.z, p.y, -sine * p.x + cosine * p.z};
        vertex.normal = {cosine * n.x + sine * n.z, n.y, -sine * n.x + cosine * n.z};
    }

    mesh.Ellipsoid(monster.position + Vec3{0, 3.f, 0}, {.12f, .22f, .12f}, {.95f, .22f, .12f}, 6, 4, 3);
}

void Renderer::Render(World& world)
{
    if (!ready)
        return;

    Profiler::Set(PerfCounter::RenderTargetBytes,
                  std::uint64_t(width) * height * 12 +
                      std::uint64_t(std::max(1, width / 2)) * std::max(1, height / 2) * 16 +
                      std::uint64_t(ShadowSize) * ShadowSize * 4);
    Profiler::Set(PerfCounter::Residents, world.residents.size());
    Profiler::Set(PerfCounter::Enemies, world.monsters.size());
    Profiler::Set(PerfCounter::FrameWidth, width);
    Profiler::Set(PerfCounter::FrameHeight, height);
    Profiler::Set(PerfCounter::Paused, world.paused ? 1 : 0);
    Profiler::Set(PerfCounter::FirstLevel, world.firstLevel ? 1 : 0);
    world.SynchronizeScene(false);
    if (!world.scene.Find("world") || !world.scene.Find("actors") || !world.scene.Find("scenery"))
    {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return;
    }
    // Default view is now the shared 2D atlas; gameplay/physics remain in XZ/Y space.
    if (useSpriteWorld)
    {
        float spriteMatrix[16];
        Camera(spriteMatrix, world.camera, world.ViewZoom(), float(width) / height);
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
        glViewport(0, 0, width, height);
        glClearColor(.42f, .45f, .25f, 1);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        spriteWorld.Render(world, spriteMatrix);
        Postprocess();
        glBindVertexArray(0);
        glUseProgram(0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);
        ActorUIPass uiPass(world.scene);
        CpuScope uiCollect(CpuMetric::UICollect);
        Profiler::Set(PerfCounter::Actors, world.scene.Size());
        const Actor* uiRoot = world.scene.Find("ui");
        if (uiRoot && world.scene.IsVisible(uiRoot->Id()))
        {
            HUD(world);
        }
        return;
    }
    if (renderedRevision != world.sceneRevision)
    {
        RebuildScenery(world);
        chunks.Rebuild(scenery);
    }

    if (scenery.ResolveScene())
    {
        chunks.Rebuild(scenery);
    }

    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    float matrix[16];
    Camera(matrix, world.camera, world.ViewZoom(), float(width) / height);
    instances.Begin();
    dynamic.instanceQueue = &instances;
    auto& g = dynamic;
    {
        CpuScope scope(CpuMetric::DynamicGeometry);
        dynamic.BeginScene(world.scene, "actors");
        if (world.firstLevel)
        {
            RenderFirstLevelActors(world);
        }
        else
        {
            for (size_t i = 0; i < world.residents.size(); ++i)
            {
                const auto& r = world.residents[i];
                ActorGeometryScope actor(g, "resident/" + std::to_string(i), r.position);
                Animal(g,
                       r.position,
                       r.size,
                       r.species,
                       r.coat,
                       r.shirt,
                       world.time * (r.wander ? 5.f : 1.f) + float(i),
                       .35f + std::sin(world.time * .3f + float(i)) * .25f);
            }
            Giraffe(world);

            size_t monsterIndex = 0;
            for (const auto& monster : world.monsters)
            {
                ActorGeometryScope actor(g,
                                         "monster/" + std::to_string(monsterIndex++),
                                         monster.position,
                                         monster.yaw);
                Human(g, monster);
            }
            // Visible halo protects player readability when partially occluded by scenery.
            {
                ActorGeometryScope actor(g, "player/halo", world.player, 0, "player");
                Vec3 halo = world.player + Vec3{0, 4.5f, 0};
                g.Ellipsoid(halo, {.12f, .14f, .12f}, {1, .85f, .4f}, 6, 4, 3);
            }
            if (!world.hasResin)
            {
                ActorGeometryScope actor(g, "resin", world.resin);
                g.Ellipsoid(world.resin + Vec3{0, .4f, 0}, {.85f, .42f, .75f}, {.43f, .28f, .16f});
                g.Ellipsoid(world.resin + Vec3{0, 1, 0}, {.3f, .5f, .3f}, {1, .64f, .17f}, 7, 5, 3);
            }
            if (!world.hasStone)
            {
                ActorGeometryScope actor(g, "stone", world.stone);
                g.Ellipsoid(world.stone + Vec3{0, .5f, 0}, {.5f, .45f, .5f}, {.83f, .94f, .81f}, 7, 5, 3);
            }
            {
                ActorGeometryScope actor(g, "lantern/light", world.lantern, 0, "lantern");
                g.Ellipsoid(world.lantern + Vec3{0, 3.8f, 0},
                            {.43f, .58f, .43f},
                            world.complete ? Color{1, .79f, .3f} : Color{.31f, .36f, .29f},
                            8,
                            6,
                            world.complete ? 3.f : 0.f);
            }
            if (!world.complete)
            {
                Vec3 goal = world.Goal();
                for (Vec3 p : world.route)
                    g.Disc(p + Vec3{0, .09f, 0}, .12f, .12f, {.99f, .79f, .35f}, 3);
                g.Ellipsoid(goal + Vec3{0, 4.2f + std::sin(world.time * 2) * .2f, 0},
                            {.24f, .38f, .24f},
                            {1, .8f, .32f},
                            6,
                            4,
                            3);
            }
            else
                for (int i = 0; i < 36; ++i)
                {
                    float a = i * 2.4f + world.time * .22f;
                    g.Ellipsoid({std::cos(a) * (2 + i % 5),
                                 1.4f + std::sin(world.time + i) * .8f,
                                 std::sin(a) * (2 + i % 5)},
                                {.04f, .06f, .04f},
                                {1, .84f, .4f},
                                4,
                                3,
                                3);
                }
            for (int i = 0; i < 18; ++i)
            {
                float a = world.time * .3f + i;
                g.Ellipsoid({-25 + std::cos(a) * 7, 1.3f + std::sin(a * 2) * .5f, -24 + std::sin(a) * 6},
                            {.06f, .05f, .06f},
                            {.94f, .85f, .48f},
                            4,
                            3,
                            3);
            }
        }

        dynamic.EndScene();
    }
    glBindBuffer(GL_ARRAY_BUFFER, dynamicBuffer);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                g.vertices.size() * sizeof(Vertex),
                                g.vertices.data(),
                                GL_STREAM_DRAW);
    Profiler::Set(PerfCounter::StaticVertices, scenery.vertices.size());
    Profiler::Set(PerfCounter::DynamicVertices, g.vertices.size());
    dayNightShadow.Update(TimeWeatherManager::Instance().State());
    const auto& sun = dayNightShadow.State();
    Profiler::Set(PerfCounter::SunShadowsEnabled, sun.shadowsEnabled ? 1 : 0);
    if (sun.shadowsEnabled)
    {
        LightCamera(sunMatrix, world.camera, sun.toSun);
        CpuScope cpu(CpuMetric::ShadowSubmit);
        GpuScope gpu(RenderPass::Shadow);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
        glViewport(0, 0, ShadowSize, ShadowSize);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUseProgram(shadowProgram);
        glUniform1i(shadowInstancesLocation, 0);
        glUniformMatrix4fv(shadowMatrixLocation, 1, GL_FALSE, sunMatrix);
        glUniform1f(shadowTimeLocation, world.time);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.5f, 2.f);
        chunks.Draw(sunMatrix);
        BindGeometry(dynamicBuffer);
        DrawCallCounter::DrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(g.vertices.size()));
        instances.Draw(shadowInstancesLocation, sunMatrix);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    {
        CpuScope cpu(CpuMetric::WorldSubmit);
        GpuScope gpu(RenderPass::World);
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
        glViewport(0, 0, width, height);
        glClearColor(.49f, .62f, .51f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        Draw(staticBuffer, 0, matrix, world.time, world.complete);
        chunks.Draw(matrix);
        Draw(dynamicBuffer, g.vertices.size(), matrix, world.time, world.complete);
        instances.Draw(instancesLocation, matrix);
    }
    {
        CpuScope cpu(CpuMetric::ParticleSubmit);
        GpuScope gpu(RenderPass::Particles);
        particles.BeginScene(world.scene, "effects");
        BuildParticles(world);
        particles.EndScene(true);
        Profiler::Set(PerfCounter::ParticleVertices, particles.vertices.size());
        glBindBuffer(GL_ARRAY_BUFFER, particleBuffer);
        DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                    particles.vertices.size() * sizeof(Vertex),
                                    particles.vertices.data(),
                                    GL_STREAM_DRAW);
        glUseProgram(particleProgram);
        glUniformMatrix4fv(particleMatrixLocation, 1, GL_FALSE, matrix);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, particleAtlas);
        glUniform1i(particleSampler, 0);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        BindGeometry(particleBuffer);
        DrawCallCounter::DrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(particles.vertices.size()));
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    Postprocess();
    glBindVertexArray(0);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    ActorUIPass uiPass(world.scene);
    CpuScope uiCollect(CpuMetric::UICollect);
    Profiler::Set(PerfCounter::Actors, world.scene.Size());
    const Actor* ui = world.scene.Find("ui");
    if (ui && world.scene.IsVisible(ui->Id()))
        HUD(world);
}

bool Renderer::CreateParticleAtlas()
{
    const int cell = 32, side = 128;
    std::vector<unsigned char> pixels(side * side * 4, 0);
    for (int frame = 0; frame < 16; ++frame)
        for (int y = 1; y < cell - 1; ++y)
            for (int x = 1; x < cell - 1; ++x)
            {
                float u = (x + .5f) / cell * 2 - 1, v = (y + .5f) / cell, alpha = 0;
                Color c{1, .7f, .25f};
                if (frame < 8)
                {
                    float bend = std::sin(v * 7 + frame * .785f) * .16f * v;
                    float radius = (1 - v) * .65f + .025f;
                    alpha = std::max(0.f, 1 - std::abs(u - bend) / radius) * std::min(1.f, v * 12);
                    c = {1, .35f + .55f * (1 - v), .08f + .3f * (1 - v)};
                }
                else if (frame < 12)
                {
                    float r = u * u + (v * 2 - 1) * (v * 2 - 1);
                    alpha = std::max(0.f, 1 - r) * .22f;
                    c = {.8f, .83f, .78f};
                }
                else
                {
                    float r = std::sqrt(u * u + (v * 2 - 1) * (v * 2 - 1));
                    alpha = std::max(0.f, 1 - std::abs(r - (.25f + (frame - 12) * .15f)) / .1f) * .5f;
                    c = {.7f, .95f, 1};
                }
                int i = (((frame / 4) * cell + y) * side + (frame % 4) * cell + x) * 4;
                pixels[i] = static_cast<unsigned char>(c.r * 255);
                pixels[i + 1] = static_cast<unsigned char>(c.g * 255);
                pixels[i + 2] = static_cast<unsigned char>(c.b * 255);
                pixels[i + 3] = static_cast<unsigned char>(alpha * 255);
            }
    glGenTextures(1, &particleAtlas);
    glBindTexture(GL_TEXTURE_2D, particleAtlas);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, side, side, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    Profiler::Add(PerfCounter::UploadBytes, pixels.size());
    TextureParameters();
    return particleAtlas != 0;
}

void Renderer::BuildParticles(const World& w)
{
    if (w.firstLevel)
    {
        // Level-one water and fire are static meshes animated entirely in GLSL.
        particles.vertices.clear();
        return;
    }

    struct Sprite
    {
        Vec3 p;
        float size;
        Color c;
        int frame;
        bool water;
        std::string name;
        std::string parent;
        Vec3 origin;
    };

    std::vector<Sprite> sprites;
    if (w.complete)
        sprites.push_back({w.lantern + Vec3{0, 3.8f, 0},
                           1.3f,
                           {2.6f, 1.7f, 1},
                           int(w.time * 10) % 8,
                           false,
                           "effects/flame",
                           "lantern",
                           w.lantern});
    size_t houseIndex = 0;
    for (const auto& h : w.houses)
    {
        std::string parent = "house/" + std::to_string(houseIndex++);
        for (int i = 0; i < 3; ++i)
        {
            float age = std::fmod(w.time * .28f + i * .333f, 1.f);
            sprites.push_back({h.position + Vec3{h.width * .27f + age * .7f, h.height + 2.4f + age * 3, -.8f},
                               .6f + age,
                               {1, 1, 1},
                               8 + int(age * 3),
                               false,
                               parent + "/smoke/" + std::to_string(i),
                               parent,
                               h.position});
        }
    }
    for (int i = 0; i < 18; ++i)
    {
        float a = i * 2 * Pi / 18, age = std::fmod(w.time * .65f + i * .137f, 1.f);
        sprites.push_back({{29 + std::cos(a) * 9.7f, .24f, -13 + std::sin(a) * 14.7f},
                           .5f + age,
                           {1, 1, 1},
                           12 + int(age * 4),
                           true,
                           "lake/wave/" + std::to_string(i),
                           "lake",
                           {29, 0, -13}});
    }
    const Vec3 forward = Normal({-1, -1, -1}), right = Normal(Cross(forward, {0, 1, 0})),
               up = Cross(right, forward);
    std::sort(sprites.begin(),
              sprites.end(),
              [forward](const Sprite& a, const Sprite& b)
              {
                  return Dot(a.p, forward) > Dot(b.p, forward);
              });
    particles.vertices.clear();
    for (const auto& s : sprites)
    {
        ActorGeometryScope actor(particles, s.name, s.origin, 0, s.parent);
        Vec3 r = (s.water ? Vec3{1, 0, 0} : right) * (s.size * .5f),
             u = (s.water ? Vec3{0, 0, 1} : up) * (s.size * .5f);
        Vertex a{s.p - r - u, {0, 0, 0}, s.c, float(s.frame)}, b{s.p + r - u, {1, 0, 0}, s.c, float(s.frame)};
        Vertex c{s.p + r + u, {1, 1, 0}, s.c, float(s.frame)}, d{s.p - r + u, {0, 1, 0}, s.c, float(s.frame)};
        particles.vertices.insert(particles.vertices.end(), {a, b, c, a, c, d});
    }
}

void Renderer::Postprocess()
{
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(vao);
    {
        CpuScope cpu(CpuMetric::BloomSubmit);
        GpuScope gpu(RenderPass::Bloom);
        glUseProgram(blurProgram);
        glUniform1i(blurImageLocation, 0);
        glActiveTexture(GL_TEXTURE0);
        int bw = std::max(1, width / 2), bh = std::max(1, height / 2);
        for (int pass = 0; pass < 6; ++pass)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[pass % 2]);
            glViewport(0, 0, bw, bh);
            glBindTexture(GL_TEXTURE_2D, pass == 0 ? sceneColor : bloomColor[1 - pass % 2]);
            glUniform1i(blurExtractLocation, pass == 0 ? 1 : 0);
            glUniform2f(blurStepLocation,
                        pass % 2 == 0 ? 1.f / (pass == 0 ? width : bw) : 0,
                        pass % 2 ? 1.f / bh : 0);
            DrawCallCounter::DrawArrays(GL_TRIANGLES, 0, 3);
        }
    }
    CpuScope cpu(CpuMetric::CompositeSubmit);
    GpuScope gpu(RenderPass::Composite);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glUseProgram(postProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneColor);
    glUniform1i(postSceneLocation, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomColor[1]);
    glUniform1i(postBloomLocation, 1);
    glUniform2f(postPixelLocation, 1.f / width, 1.f / height);
    DrawCallCounter::DrawArrays(GL_TRIANGLES, 0, 3);
    glActiveTexture(GL_TEXTURE0);
}

void Renderer::HUD(const World& w)
{
    if (w.firstLevel)
    {
        FirstLevelHUD(w);
        return;
    }

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, 1280, 800, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    Panel(24, 24, 472, 116, {.13f, .21f, .19f}, .94f);
    Panel(24, 24, 5, 116, {.9f, .71f, .35f});
    Text(46, 53, "가시울 마을", {.97f, .8f, .46f}, GLUT_BITMAP_TIMES_ROMAN_24);
    Text(46, 80, "첫 불빛 / 작은 친절", {.8f, .84f, .73f});
    Text(46, 116, w.Objective(), {.99f, .96f, .83f}, GLUT_BITMAP_HELVETICA_12);
    Panel(1010, 24, 246, 78, {.13f, .21f, .19f}, .9f);
    Text(1028, 52, w.Region(), {.94f, .8f, .48f}, GLUT_BITMAP_HELVETICA_12);
    int seconds = static_cast<int>(w.complete ? w.finishedTime : w.elapsed);
    char timer[80];
    std::snprintf(timer, sizeof(timer), "늦은 오후 / %02d:%02d", seconds / 60, seconds % 60);
    Text(1028, 80, timer, {.91f, .91f, .81f}, GLUT_BITMAP_HELVETICA_12);
    Panel(24, 708, 1232, 68, {.13f, .21f, .19f}, .93f);
    Text(44, 735, w.Prompt(), {.99f, .85f, .47f});
    Text(44,
         759,
         "땅 클릭: 지정 위치로 이동  대상 클릭: 채집  WASD 이동  Shift 달리기  E 대화  TAB 수첩  ESC 휴식",
         {.79f, .85f, .77f},
         GLUT_BITMAP_HELVETICA_12);
    // Compact north-up map with player and current objective: always available.
    Panel(1070, 118, 186, 166, {.15f, .25f, .21f}, .88f);
    Panel(1080, 138, 166, 136, {.41f, .53f, .35f});
    Panel(1086, 143, 55, 62, {.23f, .39f, .27f});
    Panel(1182, 190, 20, 29, {.25f, .57f, .61f});
    Text(1080, 131, "숲 / 마을 / 호수", {.87f, .89f, .74f}, GLUT_BITMAP_HELVETICA_10);
    auto dot = [](Vec3 p, Color c, float size)
    {
        float x = 1080 + (p.x + 92) / 180 * 166, y = 138 + (p.z + 86) / 150 * 136;
        Panel(x - size * .5f, y - size * .5f, size, size, c);
    };
    for (const auto& r : w.residents)
        dot(r.position, {.85f, .81f, .66f}, 3);
    for (const auto& monster : w.monsters)
    {
        dot(monster.position, {.95f, .25f, .15f}, 5);
    }

    Text(1078, 305, "빨간 점: 인간형 몬스터", {.95f, .65f, .5f}, GLUT_BITMAP_HELVETICA_12);

    if (!w.complete)
        dot(w.Goal(), {1, .77f, .25f}, 7);
    dot(w.player, {1, 1, .94f}, 5);
    if (w.journal)
    {
        Panel(24, 160, 470, 184, {.13f, .21f, .19f}, .95f);
        Text(46, 190, "이웃의 의뢰 수첩", {.97f, .8f, .46f});
        Text(46, 223, std::string(w.accepted ? "[x]" : "[ ]") + " 입구에서 피프 만나기");
        Text(46, 250, std::string(w.hasResin ? "[x]" : "[ ]") + " 속삭임 숲의 호박 수지");
        Text(46, 277, std::string(w.hasStone ? "[x]" : "[ ]") + " 햇거울 호수의 햇돌");
        Text(46, 304, std::string(w.complete ? "[x]" : "[ ]") + " 브루노를 도와 마을 등불 밝히기");
        Text(46, 329, "재료는 순서에 상관없이 모을 수 있어요.", {.78f, .84f, .73f}, GLUT_BITMAP_HELVETICA_12);
    }
    if (w.complete && w.dialogue.empty())
    {
        Panel(360, 164, 560, 96, {.18f, .29f, .22f}, .96f);
        Text(391, 199, "새로운 이웃", {1, .83f, .43f}, GLUT_BITMAP_TIMES_ROMAN_24);
        Text(391, 229, "등불 복원 / 두 이웃과의 인연 / 자유롭게 탐험하세요");
    }
    if (!w.dialogue.empty())
    {
        Panel(170, 510, 940, 180, {.11f, .18f, .17f}, .98f);
        Panel(170, 510, 5, 180, {.96f, .74f, .36f});
        Text(196, 542, w.speaker, {.99f, .8f, .44f});
        Wrapped(196, 576, w.dialogue, 878);
        Text(946, 671, "[E] 계속", {.98f, .84f, .51f}, GLUT_BITMAP_HELVETICA_12);
    }
    if (w.paused)
    {
        Panel(0, 0, 1280, 800, {.04f, .09f, .08f}, .7f);
        Panel(420, 260, 440, 255, {.13f, .22f, .19f}, .98f);
        Text(470, 309, "잠시 쉬어 가요", {.97f, .81f, .46f}, GLUT_BITMAP_TIMES_ROMAN_24);
        Text(470, 361, "ESC   마을로 돌아가기");
        Text(470, 407, "R       처음부터 시작");
        Text(470, 453, "Q       게임 종료");
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
}
} // namespace tutorial
