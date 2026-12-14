#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include "MonitorServer.h"
#include <atomic>
#include <chrono>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <sstream>
#include <thread>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <locale>
#include <iomanip>

#pragma comment(lib, "Ws2_32.lib")

namespace monitoring
{
namespace
{
using Clock = std::chrono::steady_clock;
constexpr std::size_t MaxEntities = 10000;
constexpr std::size_t MaxBytes = 4 * 1024 * 1024;

bool VideoRange(const std::string& range, std::streamoff size, std::streamoff& first, std::streamoff& last)
{
    const auto dash = range.find('-', 6);
    if (range.compare(0, 6, "bytes=") != 0 || dash == std::string::npos)
    {
        return false;
    }
    const auto read = [&](size_t begin, size_t end)
    {
        std::streamoff number = 0;
        if (begin == end)
        {
            return std::streamoff{-1};
        }
        for (size_t i = begin; i < end; ++i)
        {
            if (range[i] < '0' || range[i] > '9')
            {
                return std::streamoff{-1};
            }
            number = std::min(size, number * 10 + (range[i] - '0'));
        }
        return number;
    };
    if (dash == 6)
    {
        const auto suffix = read(dash + 1, range.size());
        first = size - suffix;
        last = size - 1;
        return suffix > 0;
    }
    first = read(6, dash);
    last = dash + 1 == range.size() ? size - 1 : std::min(size - 1, read(dash + 1, range.size()));
    return first >= 0 && first <= last && first < size;
}

std::string Quote(const std::string& value)
{
    const char* hex = "0123456789abcdef";
    std::string result = "\"";
    for (unsigned char c : value)
    {
        if (c == '"' || c == '\\')
        {
            result += '\\';
            result += static_cast<char>(c);
        }
        else if (c < 0x20)
        {
            result += "\\u00";
            result += hex[c >> 4];
            result += hex[c & 15];
        }
        else
        {
            result += static_cast<char>(c);
        }
    }
    return result + '"';
}

bool Nonblocking(SOCKET socket)
{
    u_long enabled = 1;
    return ioctlsocket(socket, FIONBIO, &enabled) == 0;
}

bool Wait(SOCKET socket, bool writing)
{
    fd_set set;
    FD_ZERO(&set);
    FD_SET(socket, &set);
    timeval timeout = {0, 50000};
    return select(0, writing ? nullptr : &set, writing ? &set : nullptr, nullptr, &timeout) > 0;
}

bool ValidPosition(const Position& position)
{
    return std::isfinite(position.x) && std::isfinite(position.y) && std::isfinite(position.z);
}

std::string Number(double value)
{
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::setprecision(12) << value;
    return stream.str();
}

std::string PositionJson(const Position& position)
{
    return "{\"x\":" + Number(position.x) + ",\"y\":" + Number(position.y) + ",\"z\":" + Number(position.z) +
           "}";
}

std::string Serialize(const Snapshot& snapshot, std::uint64_t sequence)
{
    if (snapshot.worldId.empty() || snapshot.channelId.empty() || snapshot.entities.size() > MaxEntities ||
        snapshot.villages.size() > 1000)
    {
        return {};
    }
    const auto& player = snapshot.player;
    const auto& region = snapshot.regionMap;
    if (!ValidPosition(player.position) || !std::isfinite(player.temperature) ||
        !std::isfinite(player.fullness) || player.fullness < 0 || player.fullness > 100 ||
        (region.available && (!ValidPosition(region.hatch) || !ValidPosition(region.center) ||
                              !std::isfinite(region.halfSize) || region.halfSize < 0 || region.halfSize > 1000)) ||
        (player.statsAvailable &&
         (player.maxHealth <= 0 || player.health < 0 || player.health > player.maxHealth ||
          player.level < 1 || player.experience < 0 || player.requiredExperience < 0 || player.attack < 0 ||
          player.defense < 0)))
    {
        return {};
    }
    std::set<std::string> ids;
    std::map<std::string, std::pair<unsigned, unsigned>> counts;
    auto valid = [](const std::string& text)
    {
        return text.size() <= 1024;
    };
    if (!valid(snapshot.worldId) || !valid(snapshot.channelId))
    {
        return {};
    }
    for (const auto& village : snapshot.villages)
    {
        if (village.id.empty() || !valid(village.id) || !valid(village.name) || !valid(village.state) ||
            !counts.emplace(village.id, std::make_pair(0u, 0u)).second)
        {
            return {};
        }
    }
    unsigned npcs = 0;
    unsigned monsters = 0;
    for (const auto& entity : snapshot.entities)
    {
        if (!ValidPosition(entity.position) || entity.id.empty() || !valid(entity.id) ||
            !valid(entity.name) || !valid(entity.state) || !valid(entity.villageId) ||
            !ids.insert(entity.id).second ||
            (!entity.villageId.empty() && counts.find(entity.villageId) == counts.end()))
        {
            return {};
        }
        entity.monster ? ++monsters : ++npcs;
        if (!entity.villageId.empty())
        {
            auto& count = counts.at(entity.villageId);
            entity.monster ? ++count.second : ++count.first;
        }
    }

    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
    std::string json = "{\"schema_version\":6,\"world_id\":" + Quote(snapshot.worldId) +
                       ",\"channel_id\":" + Quote(snapshot.channelId) +
                       ",\"sequence\":" + std::to_string(sequence) +
                       ",\"timestamp_ms\":" + std::to_string(timestamp) +
                       ",\"count_scope\":\"loaded_alive\",\"counts\":{\"npc\":" + std::to_string(npcs) +
                       ",\"monster\":" + std::to_string(monsters) + "},\"villages\":[";
    bool first = true;
    for (const auto& village : snapshot.villages)
    {
        const auto& count = counts.at(village.id);
        json += first ? "" : ",";
        first = false;
        json += "{\"id\":" + Quote(village.id) + ",\"name\":" + Quote(village.name) +
                ",\"state\":" + Quote(village.state) + ",\"npc_count\":" + std::to_string(count.first) +
                ",\"monster_count\":" + std::to_string(count.second) + "}";
    }
    json += "],\"entities\":[";
    first = true;
    for (const auto& entity : snapshot.entities)
    {
        json += first ? "" : ",";
        first = false;
        json += "{\"id\":" + Quote(entity.id) + ",\"name\":" + Quote(entity.name) +
                ",\"state\":" + Quote(entity.state) + ",\"village_id\":" + Quote(entity.villageId) +
                ",\"kind\":" + Quote(entity.monster ? "monster" : "npc") +
                ",\"position\":" + PositionJson(entity.position) + "}";
        if (json.size() > MaxBytes)
        {
            return {};
        }
    }
    json += "],\"player\":{\"position\":" + PositionJson(player.position) + ",\"stats\":";
    if (player.statsAvailable)
    {
        json +=
            "{\"hp\":" + std::to_string(player.health) + ",\"max_hp\":" + std::to_string(player.maxHealth) +
            ",\"level\":" + std::to_string(player.level) + ",\"exp\":" + std::to_string(player.experience) +
            ",\"required_exp\":" + std::to_string(player.requiredExperience) +
            ",\"attack\":" + std::to_string(player.attack) +
            ",\"defense\":" + std::to_string(player.defense) +
            ",\"fullness_pct\":" + Number(player.fullness) +
            ",\"temperature_celsius\":" + Number(player.temperature) + "}";
    }
    else
    {
        json += "null";
    }
    json += "},\"region_map\":";
    if (region.available)
    {
        json += "{\"hatch\":" + PositionJson(region.hatch) + ",\"center\":" + PositionJson(region.center) +
                ",\"half_size\":" + Number(region.halfSize) + "}";
    }
    else
    {
        json += "null";
    }
    json += ",\"map_markers\":[";
    bool firstMarker = true;
    for (const auto& marker : snapshot.mapMarkers)
    {
        if (!std::isfinite(marker.position.x) || !std::isfinite(marker.position.z))
        {
            continue;
        }
        json += firstMarker ? "[" : ",[";
        firstMarker = false;
        json += std::to_string(marker.icon) + "," + Number(marker.position.x) + "," + Number(marker.position.z) + "]";
    }
    json += "]";
    const auto appendRows =
        [&](const char* name, const std::vector<std::vector<std::string>>& rows, size_t columns)
    {
        if (rows.size() > 10000)
        {
            return false;
        }
        json += std::string(",\"") + name + "\":[";
        bool firstRow = true;
        for (const auto& row : rows)
        {
            if (row.size() != columns)
            {
                return false;
            }
            json += firstRow ? "[" : ",[";
            firstRow = false;
            for (size_t i = 0; i < row.size(); ++i)
            {
                if (row[i].size() > 4096)
                {
                    return false;
                }
                json += (i ? "," : "") + Quote(row[i]);
            }
            json += "]";
            if (json.size() > MaxBytes)
            {
                return false;
            }
        }
        json += "]";
        return true;
    };
    if (!appendRows("relationships", snapshot.relationships, 9) || !appendRows("story", snapshot.story, 2) ||
        !appendRows("game_info", snapshot.gameInfo, 4) || !appendRows("quests", snapshot.quests, 9) ||
        !appendRows("storyboard", snapshot.storyboard, 6) || !appendRows("gameplay", snapshot.gameplay, 3))
    {
        return {};
    }
    json += "}";
    return json.size() <= MaxBytes ? json : std::string();
}
} // namespace

struct MonitorServer::Impl
{
    SOCKET listener = INVALID_SOCKET;
    bool winsock = false;
    std::atomic<bool> running{false};
    std::thread worker;
    std::mutex mutex;
    std::shared_ptr<const std::string> latest;
    Clock::time_point published;
    std::uint64_t sequence = 0;
    std::string token;
    std::string error;
    std::string html;
    std::string summary;
    std::string referenceImage;
    std::string audioFolder;
    std::string minimapFolder;
    std::string uiFolder;
    std::string dashboardFolder;
    std::string host;

    void Handle(SOCKET client)
    {
        const auto deadline = Clock::now() + std::chrono::seconds(2);
        std::string request;
        char buffer[2048];
        while (running && Clock::now() < deadline && request.find("\r\n\r\n") == std::string::npos)
        {
            if (!Wait(client, false))
            {
                continue;
            }
            const int received = recv(client, buffer, sizeof(buffer), 0);
            if (received <= 0)
            {
                if (received < 0 && WSAGetLastError() == WSAEWOULDBLOCK)
                {
                    continue;
                }
                return;
            }
            request.append(buffer, received);
            if (request.size() > 8192)
            {
                return;
            }
        }
        const auto end = request.find("\r\n\r\n");
        if (end == std::string::npos)
        {
            return;
        }
        std::istringstream input(request.substr(0, end));
        std::string line;
        std::getline(input, line);
        std::istringstream start(line);
        std::string method, path, version;
        start >> method >> path >> version;
        std::map<std::string, std::string> headers;
        while (std::getline(input, line))
        {
            const auto colon = line.find(':');
            if (colon == std::string::npos)
            {
                return;
            }
            std::string key = line.substr(0, colon);
            std::transform(key.begin(),
                           key.end(),
                           key.begin(),
                           [](unsigned char c)
                           {
                               return static_cast<char>(std::tolower(c));
                           });
            std::string value = line.substr(colon + 1);
            const auto begin = value.find_first_not_of(" \t");
            const auto last = value.find_last_not_of(" \t\r");
            value = begin == std::string::npos || last == std::string::npos
                        ? ""
                        : value.substr(begin, last - begin + 1);
            if (!headers.emplace(key, value).second)
            {
                return;
            }
        }

        const std::string origin = headers["origin"];
        const bool allowed = origin.empty() || origin == "null" || origin == "http://" + host;
        std::string status = "403 Forbidden";
        std::string body = "{\"error\":\"access_denied\"}";
        std::string contentType = "application/json; charset=utf-8";
        std::string mediaHeaders;
        const bool motionVideo = path == "/motion-residents.mp4" ||
                                 path == "/motion-residents-game.mp4" || path == "/motion-bosses-game.mp4";
        const bool housePreview = path == "/house-thatch.png" || path == "/house-timber.png" ||
                                  path == "/house-tiled.png" || path == "/house-brick.png";
        const bool fieldCapture = path == "/game-world-weather.png" || path == "/game-world-winter.png" ||
                                  path == "/game-village-work.png";
        if (headers["host"] == host && allowed && version == "HTTP/1.1")
        {
            if (method == "OPTIONS" && (path == "/state" || path == "/summary"))
            {
                status = "204 No Content";
                body.clear();
            }
            else if (method == "GET" && path == "/" && !html.empty())
            {
                status = "200 OK";
                body = html;
                contentType = "text/html; charset=utf-8";
            }
            else if (method == "GET" && path == "/monitor-reference.png" && !referenceImage.empty())
            {
                status = "200 OK";
                body = referenceImage;
                contentType = "image/png";
            }
            else if (method == "GET" &&
                     (path == "/markers-small-v4.png" || path == "/resource-markers-v1.png" ||
                      path == "/ui/Items/item-model-icons-v1.png" ||
                      path == "/game-ui-inventory.png" || path == "/game-ui-crafting.png" ||
                      path == "/game-ui-clock.png" ||
                      path == "/game-ui-shop.png" || path == "/game-ui-trade.png" ||
                      path == "/game-ui-start.png" || fieldCapture || path == "/resident-appearance.png" ||
                      path == "/resident-profession-hats.png" ||
                      path == "/village-props-preview.png" || housePreview ||
                      path == "/motion-player.png" || path == "/motion-monsters.png" ||
                      path == "/motion-interactions.png" || path == "/motion-resident-reactions.png" ||
                      motionVideo))
            {
                status = "404 Not Found";
                body.clear();
                const bool guide = path.compare(0, 4, "/ui/") == 0;
                const bool dashboardAsset = path.compare(0, 8, "/motion-") == 0 ||
                                            path.compare(0, 9, "/game-ui-") == 0 ||
                                            fieldCapture ||
                                            path == "/resident-appearance.png" ||
                                            path == "/resident-profession-hats.png" ||
                                            path == "/village-props-preview.png" || housePreview;
                const auto& folder = dashboardAsset ? dashboardFolder : guide ? uiFolder : minimapFolder;
                if (!folder.empty())
                {
                    const std::string name = path.substr(guide ? 4 : 1);
                    std::ifstream file(folder + name, std::ios::binary | std::ios::ate);
                    const auto bytes = file.tellg();
                    if (bytes > 0 && bytes <= static_cast<std::streamoff>(MaxBytes))
                    {
                        const auto size = static_cast<std::streamoff>(bytes);
                        std::streamoff first = 0, last = size - 1;
                        const auto range = headers.find("range");
                        const bool partial = motionVideo && range != headers.end();
                        if (motionVideo)
                        {
                            mediaHeaders = "Accept-Ranges: bytes\r\n";
                        }
                        if (partial && !VideoRange(range->second, size, first, last))
                        {
                            status = "416 Range Not Satisfiable";
                            mediaHeaders += "Content-Range: bytes */" + std::to_string(size) + "\r\n";
                        }
                        else
                        {
                            const auto length = last - first + 1;
                            file.seekg(first);
                            body.resize(static_cast<std::size_t>(length));
                            if (file.read(&body[0], static_cast<std::streamsize>(length)))
                            {
                                status = partial ? "206 Partial Content" : "200 OK";
                                contentType = motionVideo ? "video/mp4" : "image/png";
                                if (partial)
                                {
                                    mediaHeaders += "Content-Range: bytes " + std::to_string(first) + "-" +
                                                    std::to_string(last) + "/" + std::to_string(size) + "\r\n";
                                }
                            }
                            else
                            {
                                body.clear();
                            }
                        }
                    }
                }
            }
            else if (method == "GET" && path.compare(0, 7, "/audio/") == 0)
            {
                status = "404 Not Found";
                body = "Audio unavailable.";
                const std::string name = path.substr(7);
                const auto extension = name.find('.');
                const bool valid = extension != std::string::npos && extension > 0 &&
                                   name.substr(extension) == ".wav" &&
                                   name.substr(0, extension).find_first_not_of("abcdefghijklmnopqrstuvwxyz-") == std::string::npos;
                if (valid && !audioFolder.empty())
                {
                    std::ifstream file(audioFolder + name, std::ios::binary | std::ios::ate);
                    const auto bytes = file.tellg();
                    constexpr std::streamoff MaxAudioBytes = 16 * 1024 * 1024;
                    if (bytes > 0 && bytes <= MaxAudioBytes)
                    {
                        file.seekg(0);
                        std::string audio(static_cast<std::size_t>(bytes), '\0');
                        if (file.read(&audio[0], static_cast<std::streamsize>(bytes)))
                        {
                            status = "200 OK";
                            body = std::move(audio);
                            contentType = "audio/wav";
                        }
                    }
                }
            }
            else if (method == "GET" && path == "/summary" && headers["x-monitor-token"] == token)
            {
                status = summary.empty() ? "404 Not Found" : "200 OK";
                body = summary.empty() ? "Summary document unavailable." : summary;
                contentType = "text/plain; charset=utf-8";
            }
            else if (method == "GET" && path == "/state" && headers["x-monitor-token"] == token)
            {
                std::shared_ptr<const std::string> snapshot;
                Clock::time_point updated;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    snapshot = latest;
                    updated = published;
                }
                if (snapshot && Clock::now() - updated < std::chrono::seconds(3))
                {
                    status = "200 OK";
                    body = *snapshot;
                }
                else
                {
                    status = "503 Service Unavailable";
                    body = "{\"error\":\"snapshot_unavailable_or_stale\"}";
                }
            }
        }
        std::string response = "HTTP/1.1 " + status + "\r\nContent-Type: " + contentType +
                               "\r\nContent-Length: " + std::to_string(body.size()) +
                               "\r\nConnection: close\r\nCache-Control: no-store\r\n"
                               "X-Content-Type-Options: nosniff\r\nVary: Origin\r\n" + mediaHeaders;
        if (allowed && !origin.empty())
        {
            response += "Access-Control-Allow-Origin: " + origin +
                        "\r\nAccess-Control-Allow-Methods: GET, OPTIONS\r\n"
                        "Access-Control-Allow-Headers: X-Monitor-Token\r\n"
                        "Access-Control-Allow-Private-Network: true\r\n";
        }
        response += "\r\n" + body;
        std::size_t offset = 0;
        while (running && offset < response.size() && Clock::now() < deadline)
        {
            if (!Wait(client, true))
            {
                continue;
            }
            const int sent =
                send(client, response.data() + offset, static_cast<int>(response.size() - offset), 0);
            if (sent <= 0)
            {
                if (sent < 0 && WSAGetLastError() == WSAEWOULDBLOCK)
                {
                    continue;
                }
                return;
            }
            offset += sent;
        }
    }

    void Run()
    {
        while (running)
        {
            if (!Wait(listener, false))
            {
                continue;
            }
            const SOCKET client = accept(listener, nullptr, nullptr);
            if (client == INVALID_SOCKET)
            {
                continue;
            }
            if (Nonblocking(client))
            {
                try
                {
                    Handle(client);
                }
                catch (...)
                {
                    // A failed monitoring request must not terminate the game.
                }
            }
            closesocket(client);
        }
    }
};

MonitorServer::MonitorServer() : impl(new Impl)
{
}

MonitorServer::~MonitorServer()
{
    Stop();
}

bool MonitorServer::Start(std::uint16_t port, const std::string& dashboardPath)
{
    Stop();
    impl->error.clear();
    impl->sequence = 0;
    impl->latest.reset();
    impl->html.clear();
    impl->summary.clear();
    impl->referenceImage.clear();
    impl->audioFolder.clear();
    impl->minimapFolder.clear();
    impl->uiFolder.clear();
    impl->dashboardFolder.clear();
    auto fail = [this](const std::string& message)
    {
        impl->error = message;
        Stop();
        return false;
    };
    if (port == 0)
    {
        return fail("Port must be nonzero.");
    }
    if (!dashboardPath.empty())
    {
        std::ifstream file(dashboardPath, std::ios::binary | std::ios::ate);
        if (!file || file.tellg() < 0 || file.tellg() > static_cast<std::streamoff>(MaxBytes))
        {
            return fail("Cannot read dashboard HTML (limit: 4 MiB).");
        }
        file.seekg(0);
        impl->html.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        const auto slash = dashboardPath.find_last_of("\\/");
        const std::string folder = slash == std::string::npos ? "" : dashboardPath.substr(0, slash + 1);
        impl->dashboardFolder = folder.empty() ? "./" : folder;
        impl->audioFolder = folder + "Assets/Audio/";
        impl->minimapFolder = folder + "Assets/UI/Minimap/";
        impl->uiFolder = folder + "Assets/UI/";
        std::ifstream imageFile(folder + "monitor-reference.png", std::ios::binary | std::ios::ate);
        if (imageFile && imageFile.tellg() > 0 &&
            imageFile.tellg() <= static_cast<std::streamoff>(MaxBytes))
        {
            imageFile.seekg(0);
            impl->referenceImage.assign(std::istreambuf_iterator<char>(imageFile),
                                        std::istreambuf_iterator<char>());
        }
        std::ifstream summaryFile(folder + "Game_Summary.md", std::ios::binary | std::ios::ate);
        if (summaryFile && summaryFile.tellg() > 0 &&
            summaryFile.tellg() <= static_cast<std::streamoff>(MaxBytes))
        {
            summaryFile.seekg(0);
            impl->summary.assign(std::istreambuf_iterator<char>(summaryFile),
                                 std::istreambuf_iterator<char>());
        }
    }
    WSADATA data{};
    const int startup = WSAStartup(MAKEWORD(2, 2), &data);
    if (startup != 0)
    {
        return fail("WSAStartup: " + std::to_string(startup));
    }
    impl->winsock = true;
    impl->listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (impl->listener == INVALID_SOCKET)
    {
        return fail("socket: " + std::to_string(WSAGetLastError()));
    }
    const BOOL exclusive = TRUE;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (setsockopt(impl->listener,
                   SOL_SOCKET,
                   SO_EXCLUSIVEADDRUSE,
                   reinterpret_cast<const char*>(&exclusive),
                   sizeof(exclusive)) != 0 ||
        bind(impl->listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
        listen(impl->listener, 8) != 0 || !Nonblocking(impl->listener))
    {
        return fail("listen/bind: " + std::to_string(WSAGetLastError()));
    }
    try
    {
        std::random_device random;
        const char* hex = "0123456789abcdef";
        impl->token.clear();
        for (int index = 0; index < 32; ++index)
        {
            impl->token += hex[random() & 15];
        }
        impl->host = "127.0.0.1:" + std::to_string(port);
        impl->running = true;
        impl->worker = std::thread(
            [this]
            {
                impl->Run();
            });
    }
    catch (const std::exception& exception)
    {
        return fail(exception.what());
    }
    return true;
}

bool MonitorServer::Publish(const Snapshot& snapshot)
{
    if (!impl->running)
    {
        impl->error = "Server is not running.";
        return false;
    }
    auto json = Serialize(snapshot, impl->sequence + 1);
    if (json.empty())
    {
        impl->error = "Invalid IDs, village reference, text length or snapshot size.";
        return false;
    }
    auto next = std::make_shared<const std::string>(std::move(json));
    {
        std::lock_guard<std::mutex> lock(impl->mutex);
        impl->latest.swap(next);
        impl->published = Clock::now();
    }
    ++impl->sequence;
    impl->error.clear();
    return true;
}

void MonitorServer::Stop()
{
    impl->running = false;
    if (impl->worker.joinable())
    {
        impl->worker.join();
    }
    if (impl->listener != INVALID_SOCKET)
    {
        closesocket(impl->listener);
        impl->listener = INVALID_SOCKET;
    }
    if (impl->winsock)
    {
        WSACleanup();
        impl->winsock = false;
    }
}

std::string MonitorServer::Token() const
{
    return impl->token;
}

std::string MonitorServer::LastError() const
{
    return impl->error;
}
} // namespace monitoring
