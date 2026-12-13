#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace monitoring
{
struct Position
{
    double x = 0, y = 0, z = 0;
};

struct Player
{
    Position position;
    bool statsAvailable = false;
    int health = 0, maxHealth = 0, level = 0;
    std::int64_t experience = 0, requiredExperience = 0;
    int attack = 0, defense = 0;
    double temperature = 37, fullness = 100;
};

struct Entity
{
    std::string id;
    std::string name;
    std::string state;
    std::string villageId; // Empty for wilderness entities.
    bool monster = false;  // NPC and monster counts are mutually exclusive.
    Position position;
};

struct Village
{
    std::string id;
    std::string name;
    std::string state;
};

struct RegionMap
{
    bool available = false;
    Position hatch;
    Position center;
    double halfSize = 0;
};

struct Snapshot
{
    std::string worldId;
    std::string channelId;
    std::vector<Village> villages;
    std::vector<Entity> entities; // Loaded, living entities only; IDs must be unique.
    Player player;
    RegionMap regionMap;
    struct MapMarker
    {
        unsigned icon;
        Position position;
    };
    std::vector<MapMarker> mapMarkers;
    std::vector<std::vector<std::string>> gameplay;
    // UI-ready read-only summaries; empty means this mode does not provide them.
    std::vector<std::vector<std::string>> relationships;
    std::vector<std::vector<std::string>> story;
    std::vector<std::vector<std::string>> gameInfo;
    std::vector<std::vector<std::string>> quests;
    std::vector<std::vector<std::string>> storyboard;
};

// Owner thread: Start/Publish/Stop. Worker never reads game objects.
class MonitorServer
{
public:
    MonitorServer();
    ~MonitorServer();
    MonitorServer(const MonitorServer&) = delete;
    MonitorServer& operator=(const MonitorServer&) = delete;

    // dashboardPath is optional: serves that single trusted HTML file at /.
    bool Start(std::uint16_t port, const std::string& dashboardPath = "");
    bool Publish(const Snapshot& snapshot);
    void Stop();
    std::string Token() const;
    std::string LastError() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace monitoring
