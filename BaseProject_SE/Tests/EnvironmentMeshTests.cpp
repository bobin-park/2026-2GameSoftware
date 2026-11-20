#include "../SimpleGame/EnvironmentMesh.h"
#include "../SimpleGame/EnvironmentMaterials.h"
#include "../SimpleGame/LakeGeometry.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>
#include <set>

using namespace tutorial;

namespace
{
int checks = 0;

void U32(std::string& bytes, std::size_t offset, std::uint32_t value)
{
    for (int i = 0; i < 4; ++i)
    {
        bytes[offset + i] = char((value >> (i * 8)) & 255);
    }
}

std::string Encode(const std::vector<EnvironmentVertex>& vertices, bool textured = false)
{
    std::string payload;
    for (const auto& vertex : vertices)
    {
        const float fields[] = {vertex.position.x,
                                vertex.position.y,
                                vertex.position.z,
                                vertex.normal.x,
                                vertex.normal.y,
                                vertex.normal.z,
                                vertex.color.r,
                                vertex.color.g,
                                vertex.color.b,
                                vertex.sway};
        for (float field : fields)
        {
            std::uint32_t bits = 0;
            std::memcpy(&bits, &field, sizeof(bits));
            const auto offset = payload.size();
            payload.resize(offset + 4);
            U32(payload, offset, bits);
        }
        if (textured)
        {
            const float extra[] = {vertex.uv[0],
                                   vertex.uv[1],
                                   vertex.tangent.x,
                                   vertex.tangent.y,
                                   vertex.tangent.z,
                                   vertex.tangentSign,
                                   vertex.material};
            for (float field : extra)
            {
                std::uint32_t bits = 0;
                std::memcpy(&bits, &field, sizeof(bits));
                const auto offset = payload.size();
                payload.resize(offset + 4);
                U32(payload, offset, bits);
            }
        }
    }
    std::uint64_t hash = 14695981039346656037ull;
    for (unsigned char byte : payload)
    {
        hash = (hash ^ byte) * 1099511628211ull;
    }
    std::string bytes("SGMESH1\0", 8);
    bytes.resize(EnvironmentMesh::HeaderBytes);
    U32(bytes, 8, textured ? 2 : 1);
    U32(bytes, 12, textured ? 68 : 40);
    U32(bytes, 16, std::uint32_t(vertices.size()));
    U32(bytes, 20, std::uint32_t(payload.size()));
    U32(bytes, 24, std::uint32_t(hash));
    U32(bytes, 28, std::uint32_t(hash >> 32));
    return bytes + payload;
}

void Reject(const std::string& bytes)
{
    EnvironmentMeshData destination;
    destination.minimum = {7, 8, 9};
    destination.vertices.push_back({{7, 8, 9}, {0, 1, 0}, {.3f, .4f, .5f}, .25f});
    std::string error;
    std::istringstream input(bytes, std::ios::in | std::ios::binary);
    assert(!EnvironmentMesh::Read(input, destination, error));
    assert(!error.empty() && destination.vertices.size() == 1);
    assert(destination.minimum.x == 7 && destination.vertices.front().position.y == 8);
    ++checks;
}

void TestFormatValidation()
{
    static_assert(sizeof(LakeVertex) == 36, "The lake must retain its original stride");
    static_assert(sizeof(EnvironmentVertex) == 68, "Environment v2 needs a separate stride");
    const std::vector<EnvironmentVertex> triangle = {{{0, 0, 0}, {0, 1, 0}, {.3f, .5f, .2f}, 0},
                                                     {{0, 1, 0}, {0, 1, 0}, {.3f, .5f, .2f}, 1},
                                                     {{1, 0, 1}, {0, 1, 0}, {.3f, .5f, .2f}, 0}};
    const auto valid = Encode(triangle);
    std::istringstream input(valid, std::ios::in | std::ios::binary);
    EnvironmentMeshData data;
    std::string error;
    assert(EnvironmentMesh::Read(input, data, error) && error.empty());
    assert(data.vertices.size() == 3 && data.vertices[1].sway == 1);
    assert(data.version == 1 && data.vertices[0].material == -1);
    assert(data.minimum.y == 0 && data.maximum.x == 1);
    ++checks;

    Reject("");
    Reject(valid.substr(0, 31));
    Reject(valid.substr(0, valid.size() - 1));
    Reject(valid + "x");
    auto bytes = valid;
    bytes[0] = 'X';
    Reject(bytes);
    for (const auto& entry : {std::pair<std::size_t, std::uint32_t>{8, 2},
                              {12, 36},
                              {16, 0},
                              {16, 4},
                              {16, 0xffffffffu},
                              {20, 119}})
    {
        bytes = valid;
        U32(bytes, entry.first, entry.second);
        Reject(bytes);
    }
    bytes = valid;
    bytes.back() ^= 1;
    Reject(bytes);
    auto vertices = triangle;
    vertices[0].position.x = std::numeric_limits<float>::quiet_NaN();
    Reject(Encode(vertices));
    vertices = triangle;
    vertices[0].normal.y = std::numeric_limits<float>::infinity();
    Reject(Encode(vertices));
    vertices = triangle;
    vertices[0].position.x = 2.01f;
    Reject(Encode(vertices));
    vertices = triangle;
    vertices[0].normal = {};
    Reject(Encode(vertices));
    vertices = triangle;
    vertices[0].color.r = -.01f;
    Reject(Encode(vertices));
    vertices = triangle;
    vertices[0].sway = 1.01f;
    Reject(Encode(vertices));
    vertices = triangle;
    for (auto& vertex : vertices)
    {
        vertex.position.y += .1f;
    }
    Reject(Encode(vertices));
    vertices = triangle;
    vertices[0].position = {.5f, 0, .5f};
    vertices[1].position = {1, 0, 1};
    vertices[2].position = {0, 0, 0};
    Reject(Encode(vertices));
    EnvironmentMeshData previous = data;
    assert(!EnvironmentMesh::Load(L"", data, error));
    assert(data.vertices.size() == previous.vertices.size());
    ++checks;
}

void TestTexturedValidation()
{
    std::vector<EnvironmentVertex> triangle = {{{0, 0, 0}, {0, 1, 0}, {.3f, .5f, .2f}, 0},
                                               {{0, 1, 0}, {0, 1, 0}, {.3f, .5f, .2f}, 1},
                                               {{1, 0, 1}, {0, 1, 0}, {.3f, .5f, .2f}, 0}};
    for (auto& vertex : triangle)
    {
        vertex.material = 2;
    }
    triangle[1].uv[1] = 1;
    triangle[2].uv[0] = 1;
    const auto encoded = Encode(triangle, true);
    EnvironmentMeshData data;
    std::string error;
    std::istringstream input(encoded, std::ios::in | std::ios::binary);
    assert(EnvironmentMesh::Read(input, data, error));
    assert(data.version == 2 && data.vertices[0].material == 2 && data.vertices[1].uv[1] == 1);
    ++checks;
    auto invalid = triangle;
    invalid[0].uv[0] = 65;
    Reject(Encode(invalid, true));
    invalid = triangle;
    invalid[0].uv[1] = std::numeric_limits<float>::quiet_NaN();
    Reject(Encode(invalid, true));
    for (Vec3 tangent : {Vec3{}, Vec3{0, 1, 0}, Vec3{2, 0, 0}})
    {
        invalid = triangle;
        invalid[0].tangent = tangent;
        Reject(Encode(invalid, true));
    }
    invalid = triangle;
    invalid[0].tangentSign = 0;
    Reject(Encode(invalid, true));
    for (float material : {-1.f, .5f, 6.f})
    {
        invalid = triangle;
        invalid[0].material = material;
        Reject(Encode(invalid, true));
    }
    invalid = triangle;
    invalid[0].material = 1;
    Reject(Encode(invalid, true));
    Reject(encoded.substr(0, encoded.size() - 1));
    Reject(encoded + "x");
    auto corrupt = encoded;
    corrupt.back() ^= 1;
    Reject(corrupt);
    U32(corrupt, 8, 3);
    Reject(corrupt);
}

void TestGatherableAsset(const char* path)
{
    std::ifstream file(path, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    assert(!bytes.empty());
    std::istringstream input(bytes, std::ios::in | std::ios::binary);
    EnvironmentMeshData data;
    std::string error;
    assert(EnvironmentMesh::Read(input, data, error) && error.empty());
    const auto acceptedCount = data.vertices.size();
    assert(data.version == 1 && acceptedCount > 0);
    ++checks;

    // A valid checksum must not let a collapsed face bypass the actual game loader.
    auto collapsed = bytes;
    collapsed.replace(32, 12, bytes.substr(32 + 40, 12));
    std::uint64_t hash = 14695981039346656037ull;
    for (std::size_t i = 32; i < collapsed.size(); ++i)
    {
        hash = (hash ^ static_cast<unsigned char>(collapsed[i])) * 1099511628211ull;
    }
    U32(collapsed, 24, std::uint32_t(hash));
    U32(collapsed, 28, std::uint32_t(hash >> 32));
    std::istringstream rejected(collapsed, std::ios::in | std::ios::binary);
    assert(!EnvironmentMesh::Read(rejected, data, error));
    assert(error == "degenerate_triangle" && data.vertices.size() == acceptedCount);
    ++checks;
}

void TestAsset(const char* path, bool tree)
{
    std::ifstream input(path, std::ios::binary);
    EnvironmentMeshData data;
    std::string error;
    assert(input && EnvironmentMesh::Read(input, data, error));
    assert(data.vertices.size() / 3 <= (tree ? 6000u : 3000u));
    assert(std::abs(data.minimum.y) < 1e-6f);
    assert(tree ? data.maximum.y > 1 && data.maximum.y <= 1.021f : data.maximum.y <= .601f);
    float maximumSway = 0;
    for (const auto& vertex : data.vertices)
    {
        assert(data.version == 2 ? (tree ? vertex.material < 2 : vertex.material >= 2)
                                 : vertex.material == -1);
        maximumSway = std::max(maximumSway, vertex.sway);
        if (vertex.position.y < .01f)
        {
            assert(vertex.sway == 0);
        }
    }
    assert(tree ? maximumSway > .9f : maximumSway == 0);
    ++checks;
}

void TestMaterials(const wchar_t* directory)
{
    EnvironmentMaterialData data;
    std::string error;
    assert(EnvironmentMaterials::Load(directory, data, error));
    assert(data.size == 1024 && data.settings[2].normal > data.settings[1].normal);
    for (std::size_t layer = 0; layer < 4; ++layer)
    {
        const auto& base = data.colorRoughness[layer];
        const auto& surface = data.normalHeight[layer];
        assert(base.size() == 1024 * 1024 * 4 && surface.size() == base.size());
        double linearColor[256]{};
        for (int i = 0; i < 256; ++i)
        {
            const double c = i / 255.;
            linearColor[i] = c <= .04045 ? c / 12.92 : std::pow((c + .055) / 1.055, 2.4);
        }
        double means[3]{};
        for (std::size_t i = 0; i < base.size(); i += 4)
        {
            for (int channel = 0; channel < 3; ++channel)
            {
                means[channel] += linearColor[base[i + channel]];
            }
            assert(base[i + 3] >= 160); // Roughness is data, not transparency.
            const float x = surface[i] / 127.5f - 1;
            const float y = surface[i + 1] / 127.5f - 1;
            const float z = surface[i + 2] / 127.5f - 1;
            assert(std::abs(x * x + y * y + z * z - 1) < .025f);
        }
        for (double mean : means)
        {
            assert(std::abs(mean / (1024 * 1024) - .5) < .004);
        }
        ++checks;
    }
    // Independent Blender lower-left fixture: catches top-down WIC data and premultiplied alpha.
    const auto& leaf = data.normalHeight[1];
    assert(leaf[0] == 128 && leaf[1] == 136 && leaf[2] == 255 && leaf[3] == 127);
    ++checks;
    std::ifstream file(std::wstring(directory) + L"material_settings.sgmat", std::ios::binary);
    std::string encoded((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    assert(encoded.size() == 96);
    for (const auto& bytes : {std::string{}, encoded.substr(0, 95), encoded + "x"})
    {
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        assert(!EnvironmentMaterials::ReadSettings(input, data, error));
        assert(data.size == 1024 && !data.colorRoughness[0].empty());
        ++checks;
    }
    for (const auto& entry :
         {std::pair<std::size_t, std::uint32_t>{8, 2}, {12, 2048}, {12, 65}, {16, 5}, {20, 65}, {24, 0}})
    {
        auto bytes = encoded;
        U32(bytes, entry.first, entry.second);
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        assert(!EnvironmentMaterials::ReadSettings(input, data, error));
        assert(data.size == 1024 && !data.colorRoughness[0].empty());
        ++checks;
    }
    for (const auto& entry : {std::pair<std::size_t, float>{32, -1.f},
                              {32, 2.1f},
                              {36, .051f},
                              {40, 2.1f},
                              {44, .26f},
                              {32, std::numeric_limits<float>::quiet_NaN()},
                              {36, std::numeric_limits<float>::infinity()}})
    {
        auto bytes = encoded;
        std::uint32_t bits = 0;
        std::memcpy(&bits, &entry.second, sizeof(bits));
        U32(bytes, entry.first, bits);
        std::uint64_t hash = 14695981039346656037ull;
        for (std::size_t i = 32; i < bytes.size(); ++i)
        {
            hash = (hash ^ static_cast<unsigned char>(bytes[i])) * 1099511628211ull;
        }
        U32(bytes, 24, std::uint32_t(hash));
        U32(bytes, 28, std::uint32_t(hash >> 32));
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        assert(!EnvironmentMaterials::ReadSettings(input, data, error));
        assert(data.size == 1024 && !data.colorRoughness[0].empty());
        ++checks;
    }
    assert(!EnvironmentMaterials::Load(L"__missing_environment_materials__/", data, error));
    assert(data.size == 1024 && !data.colorRoughness[0].empty());
    ++checks;
}

void TestScorpionAssets()
{
    const std::wstring directory = L"../../SimpleGame/Assets/Models/Environment_v2/";
    std::set<std::uint64_t> poseChecksums;
    for (const auto* file : {L"scorpion-idle.sgmesh",
                             L"scorpion-walk-a.sgmesh",
                             L"scorpion-walk-b.sgmesh",
                             L"scorpion-sting.sgmesh",
                             L"scorpion-windup.sgmesh",
                             L"scorpion-straighten.sgmesh",
                             L"scorpion-thrust.sgmesh",
                             L"scorpion-recover.sgmesh"})
    {
        EnvironmentMeshData mesh;
        std::string error;
        assert(EnvironmentMesh::Load(directory + file, mesh, error));
        assert(mesh.version == 2 && mesh.vertices.size() <= EnvironmentMesh::MaximumVertices);
        assert(poseChecksums.insert(mesh.checksum).second);
        assert(std::abs(mesh.minimum.y) < .001f && mesh.maximum.y < .8f);
        for (const auto& vertex : mesh.vertices)
        {
            assert(vertex.material == 4 && vertex.sway == 0);
            assert(vertex.uv[0] >= 0 && vertex.uv[0] <= 1);
            assert(vertex.uv[1] >= 0 && vertex.uv[1] <= 1);
        }
        ++checks;
    }
    EnvironmentMaterialData material;
    std::string error;
    assert(EnvironmentMaterials::Load(directory, material, error));
    assert(material.loadedLayers == 5 && material.size == 1024);
    assert(material.colorRoughness[4].size() == 1024 * 1024 * 4);
    assert(material.normalHeight[4].size() == material.colorRoughness[4].size());
    ++checks;
    // The original 4-layer descriptor remains valid; optional atlas data is loaded separately.
    TestMaterials(directory.c_str());
}

void TestPillbugAssets()
{
    const std::wstring directory = L"../../SimpleGame/Assets/Models/Environment_v2/";
    std::set<std::uint64_t> poseChecksums;
    for (const auto* pose : {L"idle", L"walk-a", L"walk-b", L"curl-a", L"curl-b", L"ball"})
    {
        EnvironmentMeshData mesh;
        std::string error;
        assert(EnvironmentMesh::Load(directory + L"pillbug-" + pose + L".sgmesh", mesh, error));
        assert(mesh.version == 2 && mesh.vertices.size() <= 30000);
        std::set<int> surfaces;
        for (const auto& vertex : mesh.vertices)
        {
            assert(vertex.material == 5 && vertex.sway == 0);
            surfaces.insert(static_cast<int>(vertex.uv[0]));
        }
        assert(surfaces == std::set<int>({0, 1, 2, 3, 4, 5}));
        assert(poseChecksums.insert(mesh.checksum).second);
        assert(std::abs(mesh.minimum.y) < .005f);
        ++checks;
    }
}
} // namespace

int main(int argc, char** argv)
{
    TestFormatValidation();
    TestTexturedValidation();
    if (argc == 2 && std::string(argv[1]) == "--pillbug")
    {
        TestPillbugAssets();
        std::printf("PASS: %d pillbug and environment mesh checks.\n", checks);
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--scorpion")
    {
        TestScorpionAssets();
        std::printf("PASS: %d scorpion and legacy material/mesh checks.\n", checks);
        return 0;
    }
    if ((argc == 5 && std::string(argv[1]) == "--gatherables") ||
        (argc >= 3 && std::string(argv[1]) == "--crafting"))
    {
        for (int i = 2; i < argc; ++i)
        {
            TestGatherableAsset(argv[i]);
        }
        std::printf("PASS: %d mesh checks including delivered meshes and collapsed-face rejection.\n",
                    checks);
        return 0;
    }
    if (argc >= 3)
    {
        TestAsset(argv[1], true);
        TestAsset(argv[2], false);
    }
    if (argc == 5)
    {
        TestAsset(argv[3], true);
        TestAsset(argv[4], false);
        TestMaterials(L"../../SimpleGame/Assets/Models/Environment_v2/");
    }
    std::printf("PASS: %d environment mesh checks; game rendering/performance not tested.\n", checks);
}
