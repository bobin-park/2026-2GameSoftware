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
    while (true)
    {
        if (_kbhit() && (_getch() | 32) == 'q')
        {
            break;
        }
        snapshot.entities.back().state = (tick++ / 6) % 2 == 0 ? "wandering" : "chasing";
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
