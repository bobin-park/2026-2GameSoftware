#pragma once
#include "../Tools/Monitoring/MonitorServer.h"
#include <chrono>

namespace tutorial
{
class World;

class GameMonitor
{
public:
    void Start();
    void Update(const World& world, bool startMenuOpen, bool revealing);
    void Stop();

private:
    monitoring::MonitorServer server;
    bool enabled = false;
    bool failed = false;
    std::chrono::steady_clock::time_point nextPublish{};
};
} // namespace tutorial
