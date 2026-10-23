#pragma once
#include "TimeWeatherManager.h"
#include <memory>
#include <string>

namespace tutorial
{
class World;

// Versioned data codec. Never serializes object memory, scene handles or GPU resources.
class SaveSystem
{
public:
    static bool Encode(const World& world, std::string& bytes, std::string& error);
    static std::unique_ptr<World> Decode(const std::string& bytes,
                                         TimeWeatherSettings& settings,
                                         double& calendarSeconds,
                                         std::string& error);
    static bool WriteFile(const std::wstring& path, const World& world, std::string& error);
    static std::unique_ptr<World> ReadFile(const std::wstring& path,
                                           TimeWeatherSettings& settings,
                                           double& calendarSeconds,
                                           std::string& error);
    static std::wstring DefaultPath();
    static void RebuildScene(World& world, unsigned revision);
};
} // namespace tutorial
