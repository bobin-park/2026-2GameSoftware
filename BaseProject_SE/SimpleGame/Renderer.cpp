#include "stdafx.h"
#include "Renderer.h"
#include "FirstLevel.h"
#include "TimeWeatherManager.h"
#include "RenderShaders.h"
#include "KoreanText.h"
#include "ActorUI.h"
#include "UIRenderQueue.h"
#include "DrawCallCounter.h"
#include "GpuProfiler.h"
#include "CameraView.h"

#include <algorithm>
#include <cstdio>
#include <sstream>

namespace tutorial
{
namespace
{
float Dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Column-major orthographic view-projection with a fixed pitch and a rotatable yaw.
void Camera(float* m, Vec3 target, float span, float aspect, unsigned turn)
{
    const auto view = CameraView::AtTurn(turn);
    const Vec3 f = view.forward;
    const Vec3 r = view.right;
    const Vec3 u = view.up;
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

void Text(float x, float y, const std::string& value, Color color = {.95f, .93f, .83f}, int size = 19)
{
    ActorUIScope actor;
    if (!actor.Visible())
        return;
    text::Draw(x, y, value, color, size);
}

void Wrapped(float x, float y, const std::string& value, float maxWidth, Color color = {.95f, .93f, .83f})
{
    std::istringstream words(value);
    std::string word, line;

    while (words >> word)
    {
        std::string next = line.empty() ? word : line + " " + word;
        int width = text::Measure(next, 19);

        if (width > maxWidth && !line.empty())
        {
            Text(x, y, line, color);
            y += 26;
            line = word;
        }
        else
            line = next;
    }
    if (!line.empty())
        Text(x, y, line, color);
}
} // namespace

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

} // namespace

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
    if (!ready && !vao && !postProgram && !blurProgram && !sceneFbo)
        return;
    ready = false;
    spriteWorld.Shutdown();
    glDeleteFramebuffers(1, &portraitFbo);
    glDeleteRenderbuffers(1, &portraitDepth);
    glDeleteTextures(1, &portraitColor);
    portraitFbo = portraitDepth = portraitColor = 0;
    portraitTargetAttempted = portraitVisible = false;
    portraitTime = -1;
    GLuint uiTextures[] = {environmentUI,
                           inventoryUI,
                           startMenuBackground,
                           startMenuLandscape,
                           startMenuTitle,
                           minimapFrame,
                           minimapMarkers,
                           minimapResourceMarkers,
                           itemModelUI,
                           inventoryBarUI,
                           roastedCoconutUI,
                           dialogueUI,
                           inventoryProfileUI,
                           craftingCatalogIcon};
    glDeleteTextures(static_cast<GLsizei>(sizeof(uiTextures) / sizeof(*uiTextures)), uiTextures);
    environmentUI = inventoryUI = 0;
    startMenuBackground = 0;
    startMenuLandscape = 0;
    startMenuTitle = 0;
    minimapFrame = minimapMarkers = minimapResourceMarkers = 0;
    roastedCoconutUI = 0;
    itemModelUI = 0;
    inventoryBarUI = 0;
    dialogueUI = 0;
    inventoryProfileUI = 0;
    craftingCatalogIcon = 0;
    ui::Shutdown();
    text::Shutdown();
    GpuProfiler::Shutdown();
    DeleteTargets();
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (postProgram)
        glDeleteProgram(postProgram);
    if (blurProgram)
        glDeleteProgram(blurProgram);
    vao = postProgram = blurProgram = 0;
}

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
                     std::max(1, width / BloomScale),
                     std::max(1, height / BloomScale),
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

bool Renderer::Initialize(World&)
{
    postProgram = Link(shaders::ScreenVertex, shaders::PostFragment);
    blurProgram = Link(shaders::ScreenVertex, shaders::BlurFragment);
    if (!postProgram || !blurProgram)
    {
        Shutdown();
        return false;
    }
    postSceneLocation = glGetUniformLocation(postProgram, "sceneImage");
    postBloomLocation = glGetUniformLocation(postProgram, "bloomImage");
    postPixelLocation = glGetUniformLocation(postProgram, "pixel");
    postDepthLocation = glGetUniformLocation(postProgram, "sceneDepth");
    postDustOriginLocation = glGetUniformLocation(postProgram, "dustOrigin");
    postDustSpanLocation = glGetUniformLocation(postProgram, "dustSpan");
    postDustStrengthLocation = glGetUniformLocation(postProgram, "dustStrength");
    postRainLocation = glGetUniformLocation(postProgram, "precipitation");
    postHeatHazeLocation = glGetUniformLocation(postProgram, "heatHaze");
    blurImageLocation = glGetUniformLocation(blurProgram, "sourceImage");
    blurStepLocation = glGetUniformLocation(blurProgram, "sampleStep");
    blurExtractLocation = glGetUniformLocation(blurProgram, "extractBright");
    glGenVertexArrays(1, &vao);
    if (!text::Initialize() || !CreateTargets() || !spriteWorld.Initialize())
    {
        Shutdown();
        return false;
    }
    GpuProfiler::Initialize();
    environmentUI = ui::LoadTexture(L"Assets\\UI\\environment-runtime.png");
    inventoryUI = ui::LoadTexture(L"Assets\\UI\\inventory-ui-v1.png");
    startMenuBackground = ui::LoadTexture(L"Assets\\UI\\start-menu-background.png", true);
    startMenuLandscape = ui::LoadTexture(L"Assets\\UI\\start-menu-landscape.png", true);
    startMenuTitle = ui::LoadTexture(L"Assets\\UI\\start-menu-title.png", true);
    inventoryBarUI = ui::LoadTexture(L"Assets\\UI\\Inventory\\inventory-seven-equipment-v1.png", true);
    minimapFrame = ui::LoadTexture(L"Assets\\UI\\Minimap\\frame-v1.png", true);
    minimapMarkers = ui::LoadTexture(L"Assets\\UI\\Minimap\\markers-small-v4.png", true, true);
    roastedCoconutUI = ui::LoadTexture(L"Assets\\Sprites\\Food\\roasted-coconut-v1.png", true);
    minimapResourceMarkers = ui::LoadTexture(L"Assets\\UI\\Minimap\\resource-markers-v1.png", true);
    itemModelUI = ui::LoadTexture(L"Assets\\UI\\Items\\item-model-icons-v1.png", true);
    dialogueUI = ui::LoadTexture(L"Assets\\UI\\Dialogue\\speech-bubble-v1.png", true);
    inventoryProfileUI = ui::LoadTexture(L"Assets\\UI\\Inventory\\inventory-tab-frame-v1.png", true);
    craftingCatalogIcon = ui::LoadTexture(L"Assets\\UI\\Crafting\\catalog-book-v1.png", true);
    if (!environmentUI || !inventoryUI || !minimapFrame || !minimapMarkers || !minimapResourceMarkers || !dialogueUI ||
        !inventoryProfileUI || !craftingCatalogIcon ||
        !roastedCoconutUI || !itemModelUI || !inventoryBarUI)
    {
        Shutdown();
        return false;
    }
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

void Renderer::Render(World& world, float revealProgress)
{
    if (!ready)
        return;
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
    float matrix[16];
    Camera(matrix, world.camera, world.ViewZoom(), float(width) / height, world.cameraTurn);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
    glViewport(0, 0, width, height);
    const auto& climate = TimeWeatherManager::Instance().State();
    const float daylight = climate.daylight;
    const float twilight = std::max(0.f, std::min(1.f, daylight / .26f));
    const float skyLight = twilight * twilight * (3.f - 2.f * twilight);
    glClearColor(.001f + .419f * skyLight, .002f + .448f * skyLight, .005f + .245f * skyLight, 1);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    float wetness = climate.groundWetness;
    float snowCover = climate.snowCover;
#ifndef NDEBUG
    if (weatherPreview != WeatherPreview::Automatic)
    {
        wetness = ShowsRain() ? 1.f : 0.f;
        snowCover = ShowsSnow() ? 1.f : 0.f;
    }
#endif
    spriteWorld.Render(world, matrix, wetness, snowCover, ShowsRain());
    Postprocess(world, matrix);
    UpdateInventoryPortrait(world);
    Profiler::Set(PerfCounter::RenderTargetBytes,
                  std::uint64_t(width) * height * 12 +
                      std::uint64_t(std::max(1, width / BloomScale)) *
                          std::max(1, height / BloomScale) * 16 +
                      (portraitColor ? 256u * 168u * 8u : 0u));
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
    if (revealProgress < 1.f)
    {
        ui::RadialReveal(revealProgress, static_cast<float>(width) / height);
    }
}

void Renderer::UpdateInventoryPortrait(const World& world)
{
    if (!world.journal || !world.firstLevel || !spriteWorld.PlayerPortraitReady())
    {
        portraitVisible = false;
        return;
    }
    if (portraitVisible && world.elapsed >= portraitTime && world.elapsed - portraitTime < 1.0 / 15.0)
    {
        return;
    }
    constexpr int portraitWidth = 256, portraitHeight = 168;
    if (!portraitTargetAttempted)
    {
        portraitTargetAttempted = true;
        glGenFramebuffers(1, &portraitFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, portraitFbo);
        glActiveTexture(GL_TEXTURE0);
        glGenTextures(1, &portraitColor);
        glBindTexture(GL_TEXTURE_2D, portraitColor);
        glTexImage2D(GL_TEXTURE_2D,
                     0,
                     GL_RGBA8,
                     portraitWidth,
                     portraitHeight,
                     0,
                     GL_RGBA,
                     GL_UNSIGNED_BYTE,
                     nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, portraitColor, 0);
        glGenRenderbuffers(1, &portraitDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, portraitDepth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, portraitWidth, portraitHeight);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, portraitDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (!complete)
        {
            glDeleteFramebuffers(1, &portraitFbo);
            glDeleteRenderbuffers(1, &portraitDepth);
            glDeleteTextures(1, &portraitColor);
            portraitFbo = portraitDepth = portraitColor = 0;
        }
    }
    if (!portraitFbo)
    {
        return;
    }
    GpuScope gpu(RenderPass::InventoryPortrait);
    glBindFramebuffer(GL_FRAMEBUFFER, portraitFbo);
    glViewport(0, 0, portraitWidth, portraitHeight);
    glClearColor(0, 0, 0, 0);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    spriteWorld.RenderPlayerPortrait();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    portraitTime = world.elapsed;
    portraitVisible = true;
}

#ifndef NDEBUG
const char* Renderer::CycleWeatherPreview()
{
    const auto season = TimeWeatherManager::Instance().State().season;
    if (season == Season::Spring && weatherPreview == WeatherPreview::Automatic)
    {
        weatherPreview = WeatherPreview::YellowDust;
        return u8"몽그리 — 날씨 미리보기: 황사 (F8)";
    }
    if (((season == Season::Summer || season == Season::Autumn) && weatherPreview == WeatherPreview::Automatic) ||
        (season == Season::Spring && weatherPreview == WeatherPreview::YellowDust))
    {
        weatherPreview = WeatherPreview::Rain;
        return u8"몽그리 — 날씨 미리보기: 비 (F8)";
    }
    if (season == Season::Summer && weatherPreview == WeatherPreview::Rain)
    {
        weatherPreview = WeatherPreview::HeatHaze;
        return u8"몽그리 — 날씨 미리보기: 아지랑이 (F8)";
    }
    if (season == Season::Winter && weatherPreview == WeatherPreview::Automatic)
    {
        weatherPreview = WeatherPreview::Snow;
        return u8"몽그리 — 날씨 미리보기: 눈 (F8)";
    }
    return ResetWeatherPreview();
}

const char* Renderer::ResetWeatherPreview()
{
    weatherPreview = WeatherPreview::Automatic;
    return u8"몽그리";
}
#endif

bool Renderer::ShowsYellowDust() const
{
#ifndef NDEBUG
    if (weatherPreview != WeatherPreview::Automatic)
    {
        return weatherPreview == WeatherPreview::YellowDust;
    }
#endif
    const auto& climate = TimeWeatherManager::Instance().State();
    return climate.weather == SeasonalWeather::YellowDust;
}

bool Renderer::ShowsRain() const
{
#ifndef NDEBUG
    if (weatherPreview != WeatherPreview::Automatic)
    {
        return weatherPreview == WeatherPreview::Rain;
    }
#endif
    return TimeWeatherManager::Instance().State().raining;
}

bool Renderer::ShowsSnow() const
{
#ifndef NDEBUG
    if (weatherPreview != WeatherPreview::Automatic)
    {
        return weatherPreview == WeatherPreview::Snow;
    }
#endif
    return TimeWeatherManager::Instance().State().weather == SeasonalWeather::Snow;
}

void Renderer::Postprocess(const World& world, const float* matrix)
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
        int bw = std::max(1, width / BloomScale), bh = std::max(1, height / BloomScale);
        for (int pass = 0; pass < BloomPasses; ++pass)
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
    const auto& climate = TimeWeatherManager::Instance().State();
    const bool dusty = ShowsYellowDust();
    const float strength = dusty ? .33f + .27f * climate.daylight : 0.f;
    glUniform1f(postDustStrengthLocation, strength);
    if (dusty)
    {
        const Vec3 player = world.player;
        const auto project = [&](int row)
        {
            return matrix[row] * player.x + matrix[4 + row] * player.y +
                   matrix[8 + row] * player.z + matrix[12 + row];
        };
        glUniform3f(postDustOriginLocation, project(0), project(1), project(2));
        glUniform2f(postDustSpanLocation, world.ViewZoom() * float(width) / height, world.ViewZoom());
    }

    // Keep rain on the world composite so the HUD stays clear.
    float rainStrength = ShowsRain() ? (climate.season == Season::Summer ? 1.f : .65f) : 0.f;
    float snowStrength = ShowsSnow() ? 1.f : 0.f;
    const float heat = std::max(0.f, std::min(1.f, (climate.temperatureCelsius - 34.f) / 6.f));
    float shimmer = climate.season == Season::Summer && !dusty && rainStrength == 0.f && snowStrength == 0.f
                        ? heat * climate.daylight : 0.f;
#ifndef NDEBUG
    if (weatherPreview != WeatherPreview::Automatic)
    {
        rainStrength = ShowsRain() ? 1.f : 0.f;
        snowStrength = ShowsSnow() ? 1.f : 0.f;
        shimmer = weatherPreview == WeatherPreview::HeatHaze ? 1.f : 0.f;
    }
#endif
    if (dusty || shimmer > 0.f)
    {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, sceneDepth);
    }
    glUniform1i(postDepthLocation, 2);
    const auto camera = CameraView::AtTurn(world.cameraTurn);
    const float upToHeight = camera.up.y * world.ViewZoom();
    const float depthToHeight = camera.forward.y * 120.f;
    glUniform4f(postHeatHazeLocation, shimmer, upToHeight, depthToHeight,
                -matrix[13] * upToHeight - matrix[14] * depthToHeight);
    glUniform4f(postRainLocation, rainStrength, std::fmod(world.elapsed, 120.f), climate.daylight, snowStrength);
    DrawCallCounter::DrawArrays(GL_TRIANGLES, 0, 3);
    glActiveTexture(GL_TEXTURE0);
}

void Renderer::HUD(const World& w)
{
    if (w.firstLevel)
    {
        float matrix[16];
        Camera(matrix, w.camera, w.ViewZoom(), float(width) / height, w.cameraTurn);
        FirstLevelHUD(w, matrix);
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
    Text(46, 53, "가시울 마을", {.97f, .8f, .46f}, 26);
    Text(46, 80, "첫 불빛 / 작은 친절", {.8f, .84f, .73f});
    Text(46, 116, w.Objective(), {.99f, .96f, .83f}, 15);
    Panel(1010, 24, 246, 78, {.13f, .21f, .19f}, .9f);
    Text(1028, 52, w.Region(), {.94f, .8f, .48f}, 15);
    int seconds = static_cast<int>(w.complete ? w.finishedTime : w.elapsed);
    char timer[80];
    std::snprintf(timer, sizeof(timer), "늦은 오후 / %02d:%02d", seconds / 60, seconds % 60);
    Text(1028, 80, timer, {.91f, .91f, .81f}, 15);
    Panel(24, 708, 600, 40, {.13f, .21f, .19f}, .93f);
    Text(44, 735, w.Prompt(), {.99f, .85f, .47f});
    // Compact north-up map with player and current objective: always available.
    Panel(1070, 118, 186, 166, {.15f, .25f, .21f}, .88f);
    Panel(1080, 138, 166, 136, {.41f, .53f, .35f});
    Panel(1086, 143, 55, 62, {.23f, .39f, .27f});
    Panel(1182, 190, 20, 29, {.25f, .57f, .61f});
    Text(1080, 131, "숲 / 마을 / 호수", {.87f, .89f, .74f}, 15);
    auto dot = [](Vec3 p, Color c, float size)
    {
        float x = 1080 + (p.x + 92) / 180 * 166, y = 138 + (p.z + 86) / 150 * 136;
        Panel(x - size * .5f, y - size * .5f, size, size, c);
    };
    for (size_t i = 0; i < w.residents.size(); ++i)
    {
        if (w.ActorActive("resident/" + std::to_string(i)))
        {
            dot(w.residents[i].position, {.85f, .81f, .66f}, 3);
        }
    }
    for (const auto& monster : w.monsters)
    {
        dot(monster.position, {.95f, .25f, .15f}, 5);
    }

    Text(1078, 305, "빨간 점: 인간형 몬스터", {.95f, .65f, .5f}, 15);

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
        Text(46, 329, "재료는 순서에 상관없이 모을 수 있어요.", {.78f, .84f, .73f}, 15);
    }
    if (w.complete && w.dialogue.empty())
    {
        Panel(360, 164, 560, 96, {.18f, .29f, .22f}, .96f);
        Text(391, 199, "새로운 이웃", {1, .83f, .43f}, 26);
        Text(391, 229, "등불 복원 / 두 이웃과의 인연 / 자유롭게 탐험하세요");
    }
    if (!w.dialogue.empty())
    {
        DialoguePanel(170, 510, 940, 200, w.speaker);
        Wrapped(246, 617, w.dialogue, 800, {.22f, .15f, .10f});
        Text(946, 680, "[R] 계속", {.35f, .23f, .12f}, 15);
    }
    if (w.paused)
    {
        Panel(0, 0, 1280, 800, {.04f, .09f, .08f}, .7f);
        Panel(250, 180, 780, 420, {.13f, .22f, .19f}, .98f);
        Text(286, 224, "휴식 · 조작 안내", {.97f, .81f, .46f}, 26);
        Text(286, 270, "WASD / 땅 클릭   이동 · 지정 위치 도착 후 정지");
        Text(286, 308, "Shift   달리기 / 대상 클릭   채집");
        Text(286, 346, "R   대화·상호작용 / Tab   의뢰 수첩");
        Text(286, 384, "마우스 휠   확대·축소");
        Text(286, 438, "ESC   계속하기");
        Text(286, 476, "Shift+R   처음부터 시작 / 1   첫 레벨 시작");
        Text(286, 514, "Q   게임 종료");
#ifndef NDEBUG
        Text(286, 558, "개발(플레이 중): K   진행 의뢰 완료");
#endif
    }
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
}
} // namespace tutorial
