// Standalone example, NOT a second entry point for SimpleGame.
#include "MonitorServer.h"
#include <chrono>
#include <iostream>
#include <thread>
#include <conio.h>

int main()
{
    monitoring::MonitorServer server;
    if (!server.Start(8765, "dashboard.html"))
    {
        std::cerr << server.LastError() << '\n';
        return 1;
    }
    std::cout << "Dashboard: http://127.0.0.1:8765/\nToken: " << server.Token()
              << "\nSynthetic demo data only. Press Q to stop.\n";

    monitoring::Snapshot snapshot;
    snapshot.worldId = "demo-world";
    snapshot.channelId = "local-01";
    snapshot.villages = {{"village-01", u8"솔빛 마을", u8"평온"},
                         {"village-02", u8"강가 마을", u8"야간 경계"}};
    snapshot.entities = {{"resident-01", u8"곰 주민", "working", "village-01", false},
                         {"resident-02", u8"부엉이 주민", "resting", "village-01", false},
                         {"resident-03", u8"비버 주민", "wandering", "village-02", false},
                         {"human-42", u8"탐험지 사냥꾼", "wandering", "", true}};
    unsigned tick = 0;
    snapshot.player.statsAvailable = true;
    snapshot.player.health = 80;
    snapshot.player.maxHealth = 100;
    snapshot.player.level = 1;
    snapshot.player.requiredExperience = 100;
    snapshot.player.attack = 10;
    snapshot.player.defense = 2;
    for (std::size_t index = 0; index < snapshot.entities.size(); ++index)
    {
        snapshot.entities[index].position = {static_cast<double>(index) * 15 - 20, 0, 15};
    }
    while (true)
    {
        if (_kbhit() && (_getch() | 32) == 'q')
        {
            break;
        }
        snapshot.entities.back().state = (tick++ / 6) % 2 == 0 ? "wandering" : "chasing";
        snapshot.player.position.x = static_cast<double>(tick % 40) - 20;
        if (!server.Publish(snapshot))
        {
            std::cerr << server.LastError() << '\n';
            return 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    server.Stop();
    return 0;
}
