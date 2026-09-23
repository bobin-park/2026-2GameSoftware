#include "stdafx.h"
#include "Dependencies/glew.h"
#include "KoreanText.h"
#include "UIRenderQueue.h"
#include "Profiler.h"
#include <Windows.h>
#include <map>
#include <vector>
#include <algorithm>

namespace tutorial
{
namespace text
{
namespace
{
constexpr int AtlasSide = 1024;
constexpr size_t MaxPages = 8;

struct Page
{
    GLuint texture = 0;
    int x = 4, y = 1, row = 3;
};

struct Glyph
{
    GLuint texture;
    int width, height, advance;
    float u0, v0, u1, v1;
};

HDC dc = nullptr;
std::map<int, HFONT> fonts;
std::map<std::pair<wchar_t, int>, Glyph> glyphs;
std::vector<Page> pages;

std::wstring Wide(const std::string& s)
{
    int n =
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0)
        return L"";
    std::wstring result(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &result[0], n);
    return result;
}

HFONT Font(int size)
{
    auto found = fonts.find(size);
    if (found != fonts.end())
        return found->second;
    HFONT font = CreateFontW(-size,
                             0,
                             0,
                             0,
                             FW_MEDIUM,
                             FALSE,
                             FALSE,
                             FALSE,
                             HANGUL_CHARSET,
                             OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS,
                             ANTIALIASED_QUALITY,
                             DEFAULT_PITCH,
                             L"맑은 고딕");
    if (font)
        fonts[size] = font;
    return font;
}

Page* Allocate(int width, int height, int& x, int& y)
{
    glActiveTexture(GL_TEXTURE0);
    if (pages.empty())
        pages.push_back({});
    Page* page = &pages.back();
    if (page->x + width + 1 > AtlasSide)
    {
        page->x = 1;
        page->y += page->row;
        page->row = 0;
    }
    if (page->y + height + 1 > AtlasSide)
    {
        if (pages.size() >= MaxPages)
            return nullptr;
        pages.push_back({});
        page = &pages.back();
    }
    if (!page->texture)
    {
        std::vector<unsigned char> rgba(AtlasSide * AtlasSide * 4, 0);
        for (int py = 0; py < 3; ++py)
            for (int px = 0; px < 3; ++px)
                for (int c = 0; c < 4; ++c)
                    rgba[(py * AtlasSide + px) * 4 + c] = 255;
        glGenTextures(1, &page->texture);
        glBindTexture(GL_TEXTURE_2D, page->texture);
        glTexImage2D(GL_TEXTURE_2D,
                     0,
                     GL_RGBA8,
                     AtlasSide,
                     AtlasSide,
                     0,
                     GL_RGBA,
                     GL_UNSIGNED_BYTE,
                     rgba.data());
        Profiler::Add(PerfCounter::UploadBytes, rgba.size());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        if (pages.size() == 1)
            ui::SetWhite(page->texture, 1.5f / AtlasSide);
    }
    x = page->x;
    y = page->y;
    page->x += width + 1;
    page->row = std::max(page->row, height + 1);
    return page;
}

const Glyph* GetGlyph(wchar_t character, int size)
{
    auto key = std::make_pair(character, size);
    auto found = glyphs.find(key);
    if (found != glyphs.end())
        return &found->second;
    CpuScope scope(CpuMetric::GlyphRaster);
    Profiler::Add(PerfCounter::GlyphMisses);
    HFONT font = Font(size);
    if (!font)
        return nullptr;
    HGDIOBJ oldFont = SelectObject(dc, font);
    SIZE extent{};
    GetTextExtentPoint32W(dc, &character, 1, &extent);
    int width = std::max(1, static_cast<int>(extent.cx) + 4), height = size + 10;
    int x = 0, y = 0;
    Page* page = glyphs.size() < 8192 ? Allocate(width, height, x, y) : nullptr;
    if (!page)
    {
        SelectObject(dc, oldFont);
        Profiler::Add(PerfCounter::AtlasFull);
        auto fallback = glyphs.find(std::make_pair(L'?', 18));
        return fallback == glyphs.end() ? nullptr : &fallback->second;
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!bitmap || !pixels)
    {
        if (bitmap)
            DeleteObject(bitmap);
        SelectObject(dc, oldFont);
        return nullptr;
    }
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
    PatBlt(dc, 0, 0, width, height, BLACKNESS);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    TextOutW(dc, 2, 0, &character, 1);
    GdiFlush();
    const unsigned char* source = static_cast<const unsigned char*>(pixels);
    std::vector<unsigned char> rgba(static_cast<size_t>(width) * height * 4);
    for (size_t i = 0; i < rgba.size(); i += 4)
    {
        rgba[i] = rgba[i + 1] = rgba[i + 2] = 255;
        rgba[i + 3] = source[i];
    }
    SelectObject(dc, oldBitmap);
    SelectObject(dc, oldFont);
    DeleteObject(bitmap);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, page->texture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    Profiler::Add(PerfCounter::UploadBytes, rgba.size());
    Glyph glyph{page->texture,
                width,
                height,
                static_cast<int>(extent.cx),
                float(x) / AtlasSide,
                float(y) / AtlasSide,
                float(x + width) / AtlasSide,
                float(y + height) / AtlasSide};
    return &glyphs.emplace(key, glyph).first->second;
}
} // namespace

bool Initialize()
{
    if (!dc)
        dc = CreateCompatibleDC(nullptr);
    return dc && GetGlyph(L'?', 18);
}

void Shutdown()
{
    for (auto& page : pages)
        glDeleteTextures(1, &page.texture);
    pages.clear();
    glyphs.clear();
    for (auto& font : fonts)
        DeleteObject(font.second);
    fonts.clear();
    if (dc)
        DeleteDC(dc);
    dc = nullptr;
}

int Measure(const std::string& text, int size)
{
    if (!dc)
        return 0;
    size = std::max(8, std::min(64, size));
    int width = 0;
    for (wchar_t c : Wide(text))
        if (const Glyph* glyph = GetGlyph(c, size))
            width += glyph->advance;
    return width;
}

void Draw(float x, float baseline, const std::string& text, Color color, int size)
{
    if (!dc)
        return;
    size = std::max(8, std::min(64, size));
    for (wchar_t c : Wide(text))
    {
        const Glyph* glyph = GetGlyph(c, size);
        if (!glyph)
            continue;
        ui::Quad(x,
                 baseline - size,
                 float(glyph->width),
                 float(glyph->height),
                 color,
                 1,
                 glyph->texture,
                 glyph->u0,
                 glyph->v0,
                 glyph->u1,
                 glyph->v1);
        x += glyph->advance;
    }
    Profiler::Set(PerfCounter::AtlasPages, pages.size());
    Profiler::Set(PerfCounter::AtlasBytes, pages.size() * AtlasSide * AtlasSide * 4);
}
} // namespace text
} // namespace tutorial
