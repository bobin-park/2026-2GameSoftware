#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace monitoring
{
struct Entity
{
    std::string id;
    std::string name;
    std::string state;
    std::string villageId; // Empty for wilderness entities.
    bool monster = false;  // NPC and monster counts are mutually exclusive.
};

struct Village
{
    std::string id;
    std::string name;
    std::string state;
};

struct Snapshot
{
    std::string worldId;
    std::string channelId;
    std::vector<Village> villages;
    std::vector<Entity> entities; // Loaded, living entities only; IDs must be unique.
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
