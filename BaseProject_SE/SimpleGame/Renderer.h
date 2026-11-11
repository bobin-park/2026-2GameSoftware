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
    void Render(World& world);
    void Shutdown();

    bool IsInitialized() const
    {
        return ready;
    }

private:
    void FirstLevelHUD(const World& world);
    void HUD(const World& world);
    void DialoguePanel(float x, float y, float width, float height, const std::string& speaker);
    bool CreateTargets();
    void DeleteTargets();
    void Postprocess();
    void UpdateInventoryPortrait(const World& world);

    SpriteWorldRenderer spriteWorld;
    GLuint environmentUI = 0, inventoryUI = 0;
    GLuint portraitFbo = 0, portraitColor = 0, portraitDepth = 0;
    bool portraitTargetAttempted = false, portraitVisible = false;
    double portraitTime = -1;
    GLuint minimapFrame = 0, minimapMarkers = 0;
    GLuint woodItemUI = 0;
    GLuint roastedBananaUI = 0, roastedCoconutUI = 0;
    GLuint resinItemUI = 0;
    GLuint gatherItemUI = 0;
    GLuint craftItemUI = 0;
    GLuint foodItemUI = 0;
    GLuint inventoryBarUI = 0;
    GLuint dialogueUI = 0;
    GLuint inventoryProfileUI = 0;
    GLuint missionUI = 0;
    GLuint craftingUI = 0;
    GLuint craftingCatalogIcon = 0;
    bool ready = false;
    GLuint vao = 0, postProgram = 0, blurProgram = 0;
    GLuint sceneFbo = 0, sceneColor = 0, sceneDepth = 0;
    GLuint bloomFbo[2]{}, bloomColor[2]{};
    GLint postSceneLocation = -1, postBloomLocation = -1, postPixelLocation = -1;
    GLint blurImageLocation = -1, blurStepLocation = -1, blurExtractLocation = -1;
    int width = 1280, height = 800;
};
} // namespace tutorial
