#include "../SimpleGame/SkeletalAnimation.h"
#include "../SimpleGame/EnvironmentMesh.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <sstream>

using namespace tutorial;

namespace
{
int checks = 0;

void U32(std::string& bytes, std::size_t offset, std::uint32_t value)
{
    for (int i = 0; i < 4; ++i)
    {
        bytes[offset + i] = char(value >> (i * 8));
    }
}

void F32(std::string& bytes, std::size_t offset, float value)
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    U32(bytes, offset, bits);
}

void Hash(std::string& bytes)
{
    std::uint64_t hash = 14695981039346656037ull;
    for (std::size_t i = 64; i < bytes.size(); ++i)
    {
        hash = (hash ^ static_cast<unsigned char>(bytes[i])) * 1099511628211ull;
    }
    U32(bytes, 48, std::uint32_t(hash));
    U32(bytes, 52, std::uint32_t(hash >> 32));
}

std::string Fixture()
{
    std::string bytes(64 + 2 * 76 + 3 * 20 + 3 * 2 * 40, 0);
    std::memcpy(&bytes[0], "SGSKIN1\0", 8);
    U32(bytes, 8, 1);
    U32(bytes, 12, 2);
    U32(bytes, 16, 3);
    U32(bytes, 20, 3);
    F32(bytes, 24, 2);
    F32(bytes, 28, 1);
    U32(bytes, 32, 123);
    U32(bytes, 40, std::uint32_t(bytes.size() - 64));
    const auto pose = [&](std::size_t offset, bool child, bool rotated)
    {
        F32(bytes, offset + 4, child ? .5f : 0.f);
        F32(bytes, offset + 20, rotated ? std::sqrt(.5f) : 0);
        F32(bytes, offset + 24, rotated ? std::sqrt(.5f) : 1);
        for (int i = 7; i < 10; ++i)
        {
            F32(bytes, offset + i * 4, 1);
        }
    };
    U32(bytes, 64, 0xffffffffu);
    std::memcpy(&bytes[68], "root", 4);
    pose(100, false, false);
    U32(bytes, 140, 0);
    std::memcpy(&bytes[144], "child", 5);
    pose(176, true, false);
    for (int i = 0; i < 3; ++i)
    {
        bytes[216 + i * 20] = char(i == 0 ? 0 : 1);
        F32(bytes, 220 + i * 20, 1);
    }
    for (int frame = 0; frame < 3; ++frame)
    {
        pose(276 + frame * 80, false, false);
        pose(316 + frame * 80, true, frame == 1);
    }
    Hash(bytes);
    return bytes;
}

bool Read(const std::string& bytes, SkeletalClipData& clip, std::uint64_t checksum = 123)
{
    std::istringstream input(bytes, std::ios::in | std::ios::binary);
    std::string error;
    return SkeletalAnimation::Read(input, checksum, 3, clip, error);
}

void Reject(std::string bytes, bool rehash = true)
{
    if (rehash && bytes.size() >= 64)
    {
        Hash(bytes);
    }
    SkeletalClipData clip;
    clip.duration = 7;
    clip.bones.resize(1);
    clip.bones[0].name = "untouched";
    assert(!Read(bytes, clip));
    assert(clip.duration == 7 && clip.bones.size() == 1 && clip.bones[0].name == "untouched");
    ++checks;
}

void TestFixture()
{
    const auto bytes = Fixture();
    SkeletalClipData clip;
    assert(Read(bytes, clip));
    SkeletalAnimation::Palette zero, half, end;
    assert(SkeletalAnimation::Sample(clip, 0, zero));
    assert(SkeletalAnimation::Sample(clip, .25, half));
    assert(SkeletalAnimation::Sample(clip, 1, end));
    for (std::size_t bone = 0; bone < clip.bones.size(); ++bone)
    {
        for (int i = 0; i < 16; ++i)
        {
            assert(std::abs(zero[bone].m[i] - end[bone].m[i]) < 1e-6f);
            assert(std::abs(zero[bone].m[i] - (i % 5 == 0 ? 1.f : 0.f)) < 1e-6f);
        }
    }
    const auto point = half[1].Point({.1f, .5f, 0});
    assert(std::abs(point.x - .1f * std::sqrt(.5f)) < 1e-5f);
    assert(std::abs(point.y - .5f - .1f * std::sqrt(.5f)) < 1e-5f);
    assert(std::abs(std::hypot(point.x, point.y - .5f) - .1f) < 1e-5f);
    ++checks;
    const auto before = half;
    assert(!SkeletalAnimation::Sample(clip, std::numeric_limits<double>::infinity(), half));
    assert(half[1].m[0] == before[1].m[0]);
    assert(SkeletalAnimation::Sample(clip, 1e30, half));
    assert(SkeletalAnimation::Sample(clip, -1, half));
    assert(std::abs(half[1].m[0] - 1) < 1e-6f);
    ++checks;
    assert(!Read(bytes, clip, 124));
    ++checks;
    auto signedClip = bytes;
    for (int i = 0; i < 4; ++i)
    {
        const std::size_t offset = 396 + 12 + i * 4;
        F32(signedClip, offset, i < 2 ? 0.f : -std::sqrt(.5f));
    }
    Hash(signedClip);
    assert(Read(signedClip, clip) && SkeletalAnimation::Sample(clip, .25, half));
    assert(std::abs(half[1].m[0] - before[1].m[0]) < 1e-6f);
    ++checks;
    Reject("");
    Reject(bytes.substr(0, 63));
    Reject(bytes.substr(0, bytes.size() - 1));
    Reject(bytes + "x");
    auto corrupt = bytes;
    corrupt.back() ^= 1;
    Reject(corrupt, false);
    for (const auto& field : {std::pair<std::size_t, std::uint32_t>{8, 2},
                              {12, 0},
                              {12, 33},
                              {16, 0},
                              {16, 90001},
                              {20, 1},
                              {20, 1202},
                              {40, 1},
                              {44, 1},
                              {56, 1},
                              {64, 0},
                              {140, 1}})
    {
        corrupt = bytes;
        U32(corrupt, field.first, field.second);
        Reject(corrupt);
    }
    for (const auto& field : {std::pair<std::size_t, float>{24, 0.f},
                              {24, 61.f},
                              {28, 2.f},
                              {100, 9.f},
                              {128, 2.f},
                              {220, -.1f},
                              {220, .5f},
                              {220, 1.1f},
                              {436, .1f},
                              {396 + 24, 0.f},
                              {100, std::numeric_limits<float>::quiet_NaN()}})
    {
        corrupt = bytes;
        F32(corrupt, field.first, field.second);
        Reject(corrupt);
    }
    corrupt = bytes;
    corrupt[216] = 2;
    Reject(corrupt);
    corrupt = bytes;
    std::memset(&corrupt[68], 'X', 32);
    Reject(corrupt);
    corrupt = bytes;
    std::memset(&corrupt[144], 0, 32);
    std::memcpy(&corrupt[144], "root", 4);
    Reject(corrupt);
}

void TestActual(const wchar_t* species,
                const char* referenceFile,
                unsigned expectedBones,
                int expectedReferences)
{
    EnvironmentMeshData mesh;
    std::string error;
    const std::wstring meshPath =
        std::wstring(L"../../SimpleGame/Assets/Models/Environment_v2/") + species + L".sgmesh";
    const std::wstring skinPath =
        std::wstring(L"../../SimpleGame/Assets/Models/Environment_Skin_v1/") + species + L".sgskin";
    if (!EnvironmentMesh::Load(meshPath, mesh, error))
    {
        std::fprintf(stderr, "species_mesh_error=%ls reason=%s\n", species, error.c_str());
        assert(false);
    }
    SkeletalClipData clip;
    assert(
        SkeletalAnimation::Load(skinPath, mesh.checksum, std::uint32_t(mesh.vertices.size()), clip, error));
    assert(clip.bones.size() == expectedBones && clip.frameCount == 121 && clip.duration == 4 &&
           clip.fps == 30);
    assert(clip.influences.size() == mesh.vertices.size());
    ++checks;
    std::ifstream reference(referenceFile);
    assert(reference);
    double time = 0;
    int bone = 0, references = 0;
    float largest = 0;
    while (reference >> time >> bone)
    {
        SkeletalAnimation::Palette palette;
        assert(SkeletalAnimation::Sample(clip, time, palette));
        for (int i = 0; i < 16; ++i)
        {
            float expected = 0;
            assert(reference >> expected);
            largest = std::max(largest, std::abs(expected - palette[bone].m[i]));
        }
        ++references;
        ++checks;
    }
    assert(references == expectedReferences && largest < .0002f);
    std::printf("blender_reference_matrices=%d maximum_error=%.9f\n", references, largest);
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i)
    {
        if (mesh.vertices[i].position.y < .01f)
        {
            for (int j = 0; j < 4; ++j)
            {
                assert(clip.influences[i].joints[j] == 0 || clip.influences[i].weights[j] < 1e-7f);
            }
        }
    }
    ++checks;
    assert(!SkeletalAnimation::Load(L"__missing_skin__",
                                    mesh.checksum,
                                    std::uint32_t(mesh.vertices.size()),
                                    clip,
                                    error));
    assert(clip.bones.size() == expectedBones);
    ++checks;
}
} // namespace

int main()
{
    TestFixture();
    TestActual(L"broadleaf", "../../Art/Blender/SkeletonImport_v01/reference.tsv", 11, 88);
    TestActual(L"banana", "../../Art/Blender/TreeSpecies_v02/banana_reference.tsv", 12, 72);
    TestActual(L"palm", "../../Art/Blender/TreeSpecies_v02/palm_reference.tsv", 12, 72);
    std::printf("PASS: %d skeletal checks; no full game or FPS test.\n", checks);
}
