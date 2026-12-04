#pragma once
#include "Dependencies/glew.h"
#include "TutorialWorld.h"
#include "SpriteWorldRenderer.h"

namespace tutorial
{
// Owns the 2D world view, postprocessing and HUD. Gameplay remains in 3D coordinates.
class Renderer
{
public:
    Renderer() = default;
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    bool Initialize(World& world);
    void Resize(int width, int height);
    void Render(World& world, float revealProgress = 1.f);
    enum class StartButton { None, NewGame, Continue, Sound, Quit, Count };
    static StartButton StartButtonAt(float x, float y);
    void RenderStartMenu(StartButton hovered, bool hasSave, bool soundEnabled, const std::string& error,
                         float seconds);
    bool ShowsYellowDust() const;
    bool ShowsRain() const;
    bool ShowsSnow() const;
#ifndef NDEBUG
    const char* CycleWeatherPreview();
    const char* ResetWeatherPreview();
#endif
    void Shutdown();

    bool IsInitialized() const
    {
        return ready;
    }

private:
    static constexpr int BloomScale = 4;
    static constexpr int BloomPasses = 4;

    void FirstLevelHUD(const World& world, const float* cameraMatrix);
    void HUD(const World& world);
    void DialoguePanel(float x, float y, float width, float height, const std::string& speaker);
    bool CreateTargets();
    void DeleteTargets();
    void Postprocess(const World& world, const float* matrix);
    void UpdateInventoryPortrait(const World& world);

    SpriteWorldRenderer spriteWorld;
    GLuint environmentUI = 0, inventoryUI = 0;
    GLuint startMenuBackground = 0, startMenuLandscape = 0, startMenuTitle = 0;
    GLuint portraitFbo = 0, portraitColor = 0, portraitDepth = 0;
    bool portraitTargetAttempted = false, portraitVisible = false;
    double portraitTime = -1;
    GLuint minimapFrame = 0, minimapMarkers = 0, minimapResourceMarkers = 0;
    GLuint roastedCoconutUI = 0;
    GLuint itemModelUI = 0;
    GLuint inventoryBarUI = 0;
    GLuint dialogueUI = 0;
    GLuint inventoryProfileUI = 0;
    GLuint craftingCatalogIcon = 0;
    bool ready = false;
    GLuint vao = 0, postProgram = 0, blurProgram = 0;
    GLuint sceneFbo = 0, sceneColor = 0, sceneDepth = 0;
    GLuint bloomFbo[2]{}, bloomColor[2]{};
    GLint postDepthLocation = -1, postDustOriginLocation = -1, postDustSpanLocation = -1;
#ifndef NDEBUG
    enum class WeatherPreview { Automatic, YellowDust, Rain, Snow, HeatHaze };
    WeatherPreview weatherPreview = WeatherPreview::Automatic;
#endif
    GLint postDustStrengthLocation = -1, postRainLocation = -1;
    GLint postHeatHazeLocation = -1;
    GLint postSceneLocation = -1, postBloomLocation = -1, postPixelLocation = -1;
    GLint blurImageLocation = -1, blurStepLocation = -1, blurExtractLocation = -1;
    int width = 1280, height = 800;
};
} // namespace tutorial
