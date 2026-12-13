#pragma once
#include <set>
#include "SceneGraph.h"
#include "WorldManager.h"
#include "GiraffeController.h"
#include "NeckActionComponent.h"
#include <cmath>
#include <string>
#include <vector>
#include <memory>
#include <cstdint>

// Prototype world data: intentionally independent of GLUT and OpenGL.
namespace tutorial
{
class FirstLevel;

struct Resident
{
    const char* name;
    const char* line;
    Vec3 home;
    Vec3 position;
    float size;
    int species;
    Color coat;
    Color shirt;
    bool wander;
};

// Prototype encounter actors, separate from social residents and quest targets.
struct HumanMonster
{
    Vec3 home;
    Vec3 position;
    float patrolRadius = 2.f;
    float speed = 1.3f;
    float yaw = 0;
    float animationPhase = 0;
    int waypoint = 0;
};

struct MovementSettings
{
    float walkSpeed = 5.f;
    float runSpeed = 6.5f;
};

struct House
{
    Vec3 position;
    float width, depth, height;
    Color roof;
};

struct Tree
{
    Vec3 position;
    float size;
    int kind;
};

struct Obstacle
{
    Vec3 center;
    float x, z;
    bool circle;
};

struct Input
{
#ifndef NDEBUG
    enum : unsigned char
    {
        DebugSpawnBoss = 0xF5, DebugToggleDayNight = 0xF6, DebugNextSeason = 0xF7, DebugNextWeather = 0xF8,
        DebugRaiseWorldLevels = 0xF9, DebugRaiseSettlementLevels = 0xFA
    };
#endif
    bool down[256]{};
    bool pressed[256]{};
    bool sprintHeld = false;
    bool moveClicked = false, pointerValid = false, pointerCancelled = false;
    bool leftHeld = false, leftReleased = false;
    float pointerUIX = -1, pointerUIY = -1;
    Vec3 cursorWorld, moveTarget;
    float clickUIX = -1, clickUIY = -1;

    void Key(unsigned char key, bool value);
    void Clear();
    void Consume();
};

class World
{
public:
    World();
    ~World();
    void StartFirstLevel(std::uint32_t seed = 0,
                         bool legacyStart = false,
                         WorldTerrain terrain = WorldTerrain::CampsiteOnly);
    void Reset();
    void Update(float dt, Input& input);
    void SynchronizeScene(bool readBack);
    bool ActorActive(const std::string& name) const;
    float ViewZoom() const;
    unsigned cameraTurn = 0;
    static constexpr float MinimumViewZoom = 8.f;
    static constexpr float MaximumViewZoom = 22.f;
    bool CanWalk(Vec3 p) const;
    Vec3 Goal() const;
    std::string Objective() const;
    std::string Prompt() const;
    std::string Region() const;
    int Target() const;

    bool QuitRequested() const
    {
        return quit;
    }

    struct ClickTarget
    {
        std::string name;
        Vec3 position;
        Vec3 marker;
        NeckAction action = NeckAction::Gather;
        std::string hint;
        bool characterInfo = false;
    };
    ClickTarget hoveredTarget;
    bool travelHatchHovered = false;

    Vec3 player{0, 0, 19}, camera{0, 0, 19};
    SceneGraph scene;
    std::unique_ptr<FirstLevel> firstLevel;
    unsigned int sceneRevision = 1;
    bool revealRequested = false;
    Vec3 resin{-25, 0, -24}, stone{17, 0, -19}, lantern{0, 0, 0};
    std::vector<Resident> residents;
    std::vector<HumanMonster> monsters;
    MovementSettings movement;
    GiraffeController giraffe;
    NeckActionComponent neckAction;
    std::vector<House> houses;
    std::vector<Tree> trees;
    std::vector<Obstacle> obstacles;
    std::vector<Vec3> route;
    bool accepted = false, hasResin = false, hasStone = false, repaired = false, complete = false;
    bool paused = false, journal = false, moving = false;
    bool running = false;
    float movementPhase = 0;
    bool playerFootstepPending = false;
    float idleTime = 0;
    float time = 0, elapsed = 0, finishedTime = 0, yaw = 0, zoom = MaximumViewZoom;
    bool residentGreetingPending = false;
    std::string speaker, dialogue;
    int friendships = 0;

private:
    friend class FirstLevel;
    ClickTarget PickClickTarget(Vec3 cursor, bool hovering = false, bool residentsOnly = false) const;
    float hoverUpdateDelay = 0.f;
    void ResetScene();
    void UpdateGameplay(float dt, Input& input);
    unsigned int graphRevision = 0;
    std::map<std::string, Vec3> scenePositions;
    std::map<std::string, float> sceneYaws;
    std::set<std::string> sceneLoot;
    bool quit = false;
    float routeCountdown = 0;

    void FindRoute();
    void UpdateMonsters(float dt);
    void Interact(int target);
    void Say(const std::string& name, const std::string& text);
};
} // namespace tutorial
