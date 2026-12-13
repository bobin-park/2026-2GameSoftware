#pragma once
#include <array>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

namespace tutorial
{
struct EnvironmentMaterialSettings
{
    float normal = 0;
    float bump = 0;
    float contrast = 0;
    float specular = 0;
};

struct EnvironmentMaterialData
{
    static constexpr std::uint32_t BaseLayers = 4;
    static constexpr std::uint32_t Layers = 7;
    std::uint32_t size = 0;
    std::uint32_t loadedLayers = BaseLayers;
    std::array<EnvironmentMaterialSettings, Layers> settings{};
    // Bottom row first, straight RGBA. RGB color is sRGB; all other channels are linear data.
    std::array<std::vector<unsigned char>, Layers> colorRoughness, normalHeight;
};

class EnvironmentMaterials
{
public:
    // The base descriptor covers bark, leaf, stone and moss. Insect layers load by filename.
    // No arbitrary paths supplied by the descriptor.
    // Both operations are atomic on failure and do not create GL resources.
    static bool ReadSettings(std::istream& input, EnvironmentMaterialData& destination, std::string& error);
    static bool Load(const std::wstring& directory, EnvironmentMaterialData& destination, std::string& error);
};
} // namespace tutorial
