#include "stdafx.h"
#include "EnvironmentMesh.h"
#include "Profiler.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>

namespace tutorial
{
namespace
{
std::uint32_t U32(const unsigned char* bytes)
{
    return std::uint32_t(bytes[0]) | (std::uint32_t(bytes[1]) << 8) | (std::uint32_t(bytes[2]) << 16) |
           (std::uint32_t(bytes[3]) << 24);
}

float Float(const unsigned char* bytes)
{
    const std::uint32_t bits = U32(bytes);
    float value = 0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

bool Fail(std::string& error, const char* reason)
{
    error = reason;
    return false;
}
} // namespace

bool EnvironmentMesh::Read(std::istream& input, EnvironmentMeshData& destination, std::string& error, Bounds bounds)
{
    error.clear();
    try
    {
        std::array<unsigned char, HeaderBytes> header{};
        if (!input.read(reinterpret_cast<char*>(header.data()), header.size()))
        {
            return Fail(error, "truncated_header");
        }
        const unsigned char magic[] = {'S', 'G', 'M', 'E', 'S', 'H', '1', 0};
        if (!std::equal(std::begin(magic), std::end(magic), header.begin()))
        {
            return Fail(error, "invalid_magic");
        }
        const auto version = U32(header.data() + 8);
        const auto stride = U32(header.data() + 12);
        if (!((version == 1 && stride == 40) || (version == Version && stride == Stride)))
        {
            return Fail(error, "unsupported_format");
        }
        const auto count = U32(header.data() + 16);
        if (count == 0 || count > MaximumVertices || count % 3 != 0)
        {
            return Fail(error, "invalid_vertex_count");
        }
        const auto bytes = U32(header.data() + 20);
        if (bytes != count * stride)
        {
            return Fail(error, "invalid_byte_count");
        }
        std::vector<unsigned char> payload(bytes);
        if (!input.read(reinterpret_cast<char*>(payload.data()), payload.size()) ||
            input.peek() != std::char_traits<char>::eof())
        {
            return Fail(error, "invalid_file_length");
        }
        std::uint64_t hash = 14695981039346656037ull;
        for (unsigned char byte : payload)
        {
            hash = (hash ^ byte) * 1099511628211ull;
        }
        const std::uint64_t expected =
            std::uint64_t(U32(header.data() + 24)) | (std::uint64_t(U32(header.data() + 28)) << 32);
        if (hash != expected)
        {
            return Fail(error, "payload_checksum");
        }

        EnvironmentMeshData next;
        next.version = version;
        next.checksum = hash;
        next.vertices.reserve(count);
        next.minimum = {2, 2, 2};
        next.maximum = {-2, -2, -2};
        for (std::uint32_t i = 0; i < count; ++i)
        {
            const auto* p = payload.data() + i * stride;
            float fields[17]{};
            for (std::uint32_t field = 0; field < stride / 4; ++field)
            {
                fields[field] = Float(p + field * 4);
                if (!std::isfinite(fields[field]))
                {
                    return Fail(error, "nonfinite_vertex");
                }
            }
            for (int field = 0; field < 3; ++field)
            {
                if (std::abs(fields[field]) > (bounds == Bounds::GroundProp ? 2.f : 4.f))
                {
                    return Fail(error, "position_out_of_bounds");
                }
            }
            for (int field = 6; field < 10; ++field)
            {
                if (fields[field] < 0 || fields[field] > 1)
                {
                    return Fail(error, "invalid_color_or_sway");
                }
            }
            const float normalLength = fields[3] * fields[3] + fields[4] * fields[4] + fields[5] * fields[5];
            if (std::abs(normalLength - 1) > .01f)
            {
                return Fail(error, "invalid_normal");
            }
            next.vertices.push_back({{fields[0], fields[1], fields[2]},
                                     {fields[3], fields[4], fields[5]},
                                     {fields[6], fields[7], fields[8]},
                                     fields[9]});
            if (version == Version)
            {
                const float tangentLength =
                    fields[12] * fields[12] + fields[13] * fields[13] + fields[14] * fields[14];
                const float perpendicular =
                    fields[3] * fields[12] + fields[4] * fields[13] + fields[5] * fields[14];
                if (std::abs(fields[10]) > 64 || std::abs(fields[11]) > 64)
                {
                    return Fail(error, "invalid_uv");
                }
                if (std::abs(tangentLength - 1) > .01f || std::abs(perpendicular) > .01f ||
                    (fields[15] != -1 && fields[15] != 1))
                {
                    return Fail(error, "invalid_tangent_frame");
                }
                if (fields[16] < 0 || fields[16] >= MaterialCount || std::floor(fields[16]) != fields[16])
                {
                    return Fail(error, "invalid_material");
                }
                auto& vertex = next.vertices.back();
                vertex.uv[0] = fields[10];
                vertex.uv[1] = fields[11];
                vertex.tangent = {fields[12], fields[13], fields[14]};
                vertex.tangentSign = fields[15];
                vertex.material = fields[16];
            }
            const auto& position = next.vertices.back().position;
            next.minimum = {std::min(next.minimum.x, position.x),
                            std::min(next.minimum.y, position.y),
                            std::min(next.minimum.z, position.z)};
            next.maximum = {std::max(next.maximum.x, position.x),
                            std::max(next.maximum.y, position.y),
                            std::max(next.maximum.z, position.z)};
        }
        if ((bounds != Bounds::Face && std::abs(next.minimum.y) > .025f) || next.maximum.y < .001f ||
            next.maximum.x - next.minimum.x < .001f || next.maximum.z - next.minimum.z < .001f)
        {
            return Fail(error, "invalid_ground_bounds");
        }
        for (std::size_t i = 0; i < next.vertices.size(); i += 3)
        {
            if (next.vertices[i].material != next.vertices[i + 1].material ||
                next.vertices[i].material != next.vertices[i + 2].material)
            {
                return Fail(error, "mixed_triangle_material");
            }
            const auto u = next.vertices[i + 1].position - next.vertices[i].position;
            const auto v = next.vertices[i + 2].position - next.vertices[i].position;
            const Vec3 area{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
            if (area.x * area.x + area.y * area.y + area.z * area.z <= 1e-16f)
            {
                return Fail(error, "degenerate_triangle");
            }
        }
        destination = std::move(next);
        return true;
    }
    catch (...)
    {
        return Fail(error, "mesh_read_exception");
    }
}

bool EnvironmentMesh::Load(const std::wstring& path, EnvironmentMeshData& destination, std::string& error, Bounds bounds)
{
    CpuScope scope(CpuMetric::EnvironmentImport);
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        return Fail(error, "file_unavailable");
    }
    return Read(file, destination, error, bounds);
}
} // namespace tutorial
