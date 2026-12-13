#include "stdafx.h"
#include "EnvironmentMaterials.h"
#include "Profiler.h"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace tutorial
{
namespace
{
std::uint32_t U32(const unsigned char* p)
{
    return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) |
           (std::uint32_t(p[3]) << 24);
}

bool Fail(std::string& error, const char* reason)
{
    error = reason;
    return false;
}

bool ReadPng(IWICImagingFactory& factory,
             const std::wstring& path,
             std::uint32_t size,
             std::vector<unsigned char>& pixels)
{
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    GUID format{};
    UINT width = 0, height = 0, frames = 0;
    if (FAILED(factory.CreateDecoderFromFilename(path.c_str(),
                                                 nullptr,
                                                 GENERIC_READ,
                                                 WICDecodeMetadataCacheOnLoad,
                                                 &decoder)) ||
        FAILED(decoder->GetContainerFormat(&format)) || format != GUID_ContainerFormatPng ||
        FAILED(decoder->GetFrameCount(&frames)) || frames != 1 || FAILED(decoder->GetFrame(0, &frame)) ||
        FAILED(frame->GetSize(&width, &height)) || width != size || height != size ||
        FAILED(factory.CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(),
                                     GUID_WICPixelFormat32bppRGBA,
                                     WICBitmapDitherTypeNone,
                                     nullptr,
                                     0,
                                     WICBitmapPaletteTypeCustom)))
    {
        return false;
    }
    pixels.resize(std::size_t(size) * size * 4);
    if (FAILED(converter->CopyPixels(nullptr, size * 4, UINT(pixels.size()), pixels.data())))
    {
        return false;
    }
    // WIC is top-down; Blender/OpenGL UV v=0 refers to the bottom row.
    for (std::uint32_t y = 0; y < size / 2; ++y)
    {
        auto* a = pixels.data() + std::size_t(y) * size * 4;
        auto* b = pixels.data() + std::size_t(size - 1 - y) * size * 4;
        std::swap_ranges(a, a + size * 4, b);
    }
    return true;
}

struct ComLifetime
{
    HRESULT status = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    ~ComLifetime()
    {
        if (SUCCEEDED(status))
        {
            CoUninitialize();
        }
    }
};
} // namespace

bool EnvironmentMaterials::ReadSettings(std::istream& input,
                                        EnvironmentMaterialData& destination,
                                        std::string& error)
{
    error.clear();
    try
    {
        unsigned char bytes[96]{};
        if (!input.read(reinterpret_cast<char*>(bytes), sizeof(bytes)) ||
            input.peek() != std::char_traits<char>::eof())
        {
            return Fail(error, "material_file_length");
        }
        const unsigned char magic[] = {'S', 'G', 'M', 'A', 'T', '1', 0, 0};
        const auto size = U32(bytes + 12);
        if (!std::equal(std::begin(magic), std::end(magic), bytes) || U32(bytes + 8) != 1 || size < 64 ||
            size > 1024 || (size & (size - 1)) != 0 ||
            U32(bytes + 16) != EnvironmentMaterialData::BaseLayers || U32(bytes + 20) != 64)
        {
            return Fail(error, "material_format");
        }
        std::uint64_t hash = 14695981039346656037ull;
        for (std::size_t i = 32; i < sizeof(bytes); ++i)
        {
            hash = (hash ^ bytes[i]) * 1099511628211ull;
        }
        if (hash != (std::uint64_t(U32(bytes + 24)) | (std::uint64_t(U32(bytes + 28)) << 32)))
        {
            return Fail(error, "material_checksum");
        }
        EnvironmentMaterialData next;
        next.size = size;
        for (std::size_t layer = 0; layer < EnvironmentMaterialData::BaseLayers; ++layer)
        {
            float fields[4]{};
            for (std::size_t i = 0; i < 4; ++i)
            {
                const auto bits = U32(bytes + 32 + layer * 16 + i * 4);
                std::memcpy(fields + i, &bits, sizeof(float));
                if (!std::isfinite(fields[i]) || fields[i] < 0)
                {
                    return Fail(error, "invalid_material_settings");
                }
            }
            if (fields[0] > 2 || fields[1] > .05f || fields[2] > 2 || fields[3] > .25f)
            {
                return Fail(error, "invalid_material_settings");
            }
            next.settings[layer] = {fields[0], fields[1], fields[2], fields[3]};
        }
        destination = std::move(next);
        return true;
    }
    catch (...)
    {
        return Fail(error, "material_read_exception");
    }
}

bool EnvironmentMaterials::Load(const std::wstring& directory,
                                EnvironmentMaterialData& destination,
                                std::string& error)
{
    CpuScope scope(CpuMetric::EnvironmentMaterials);
    try
    {
        EnvironmentMaterialData next;
        std::ifstream file(directory + L"material_settings.sgmat", std::ios::binary);
        if (!file)
        {
            return Fail(error, "material_file_unavailable");
        }
        if (!ReadSettings(file, next, error))
        {
            return false;
        }
        ComLifetime com;
        if (FAILED(com.status) && com.status != RPC_E_CHANGED_MODE)
        {
            return Fail(error, "material_com_initialize");
        }
        Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory,
                                    nullptr,
                                    CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(factory.GetAddressOf()))))
        {
            return Fail(error, "material_wic_factory");
        }
        const wchar_t* names[] = {L"bark", L"leaf", L"stone", L"moss"};
        for (std::size_t i = 0; i < EnvironmentMaterialData::BaseLayers; ++i)
        {
            if (!ReadPng(*factory.Get(),
                         directory + names[i] + L"_color_rough.png",
                         next.size,
                         next.colorRoughness[i]) ||
                !ReadPng(*factory.Get(),
                         directory + names[i] + L"_normal_height.png",
                         next.size,
                         next.normalHeight[i]))
            {
                return Fail(error, "material_png_invalid");
            }
        }
        // An incomplete optional atlas must not disable the existing world materials.
        const auto scorpion = EnvironmentMaterialData::BaseLayers;
        if (ReadPng(*factory.Get(),
                    directory + L"scorpion_color_rough.png",
                    next.size,
                    next.colorRoughness[scorpion]) &&
            ReadPng(*factory.Get(),
                    directory + L"scorpion_normal_height.png",
                    next.size,
                    next.normalHeight[scorpion]))
        {
            next.settings[scorpion] = {.84f, 0.f, 1.f, .16f};
            next.loadedLayers = scorpion + 1;
            const wchar_t* insect[] = {L"boss_scorpion", L"wasp_detail"};
            for (const auto* name : insect)
            {
                const auto layer = next.loadedLayers;
                if (!ReadPng(*factory.Get(), directory + name + L"_color_rough.png", next.size,
                             next.colorRoughness[layer]) ||
                    !ReadPng(*factory.Get(), directory + name + L"_normal_height.png", next.size,
                             next.normalHeight[layer]))
                {
                    break;
                }
                next.settings[layer] = {.98f, .006f, 1.f, .34f};
                ++next.loadedLayers;
            }
        }
        destination = std::move(next);
        error.clear();
        return true;
    }
    catch (...)
    {
        return Fail(error, "material_load_exception");
    }
}
} // namespace tutorial
