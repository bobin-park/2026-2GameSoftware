#include "stdafx.h"
#include "WorldDevelopment.h"
#include "Renderer.h"
#include "FirstLevel.h"
#include "KoreanText.h"
#include "ActorUI.h"
#include "UIRenderQueue.h"
#include "MinimapLayout.h"
#include "TimeWeatherManager.h"
#include "GpuProfiler.h"
#include "HomeSpriteLayout.h"

#include <algorithm>
#include <cmath>

namespace tutorial
{
void Renderer::DialoguePanel(float x, float y, float width, float height, const std::string& speaker)
{
    ActorUIScope actor;
    if (actor.Visible())
    {
        // Nine-slice: corners and leaf ornament retain their size at both dialogue widths.
        const float xs[] = {x, x + 110, x + width - 42, x + width};
        const float ys[] = {y, y + 60, y + height - 27, y + height};
        const float us[] = {.02f, .13f, .94f, .98f};
        const float vs[] = {.07f, .27f, .65f, .725f};
        for (int row = 0; row < 3; ++row)
        {
            for (int column = 0; column < 3; ++column)
            {
                ui::Quad(xs[column],
                         ys[row],
                         xs[column + 1] - xs[column],
                         ys[row + 1] - ys[row],
                         {1, 1, 1},
                         1,
                         dialogueUI,
                         us[column],
                         vs[row],
                         us[column + 1],
                         vs[row + 1]);
            }
        }
        if (!speaker.empty())
        {
            text::Draw(x + 76, y + 70, speaker, {.35f, .19f, .08f}, 23);
        }
    }
}

namespace
{
void Card(float x, float y, float width, float height, Color color, float alpha = .95f)
{
    ActorUIScope actor;
    if (actor.Visible())
        ui::Quad(x, y, width, height, color, alpha);
}

void Label(float x, float y, const std::string& value, int size = 19, Color color = {.96f, .91f, .78f})
{
    ActorUIScope actor;
    if (actor.Visible())
        text::Draw(x, y, value, color, size);
}

void Art(GLuint texture,
         float x,
         float y,
         float width,
         float height,
         float u0 = 0,
         float v0 = 0,
         float u1 = 1,
         float v1 = 1)
{
    ActorUIScope actor;
    if (actor.Visible())
        ui::Quad(x, y, width, height, {1, 1, 1}, 1, texture, u0, v0, u1, v1);
}

void ReturnHomeIcon(float x, float y)
{
    ActorUIScope actor;
    if (!actor.Visible())
    {
        return;
    }

    const Color outline{.26f, .13f, .07f};
    ui::Quad(x + 20, y + 32, 36, 25, outline);
    ui::Quad(x + 23, y + 32, 30, 22, {.80f, .59f, .34f});
    ui::Quad(x + 33, y + 41, 11, 15, outline);
    ui::Quad(x + 35, y + 43, 7, 11, {.50f, .29f, .14f});
    ui::Quad(x + 25, y + 38, 6, 7, {.97f, .80f, .45f});
    ui::Quad(x + 46, y + 17, 9, 15, outline);
    ui::Triangle(x + 13, y + 35, x + 38, y + 15, x + 63, y + 35, outline);
    ui::Triangle(x + 19, y + 33, x + 38, y + 18, x + 57, y + 33, {.65f, .29f, .14f});
    ui::Quad(x + 16, y + 55, 44, 3, outline);
}

void ParchmentFrame(GLuint texture, float x, float y, float width, float height, bool compactEnds = false)
{
    // Reuse the inventory slot artwork without stretching its inked corners.
    const float xs[] = {x, x + 10, x + width - 10, x + width};
    const float ys[] = {y, y + 10, y + height - 10, y + height};
    const float us[] = {.098f, compactEnds ? .121f : .112f, compactEnds ? .216f : .225f, .239f};
    const float vs[] = {.595f, .625f, .841f, .871f};
    for (int row = 0; row < 3; ++row)
    {
        for (int column = 0; column < 3; ++column)
        {
            Art(texture,
                xs[column],
                ys[row],
                xs[column + 1] - xs[column],
                ys[row + 1] - ys[row],
                us[column],
                vs[row],
                us[column + 1],
                vs[row + 1]);
        }
    }
}

const Color PanelInk{.25f, .15f, .08f};
const Color PanelMutedInk{.48f, .35f, .24f};
const Color MissingMaterialInk{.63f, .20f, .13f};

std::string MaterialAmount(ResourceItem item, int owned, int required)
{
    return std::string(HarvestableObject::Name(item)) + " " + std::to_string(owned) + "/" +
           std::to_string(required);
}

void SelectionFrame(GLuint texture, InventoryCellRect rect, float outset)
{
    Art(texture, rect.x - outset, rect.y - outset, rect.width + 2 * outset,
        rect.height + 2 * outset, .286f, .609f, .426f, .860f);
}

void SlotFrame(GLuint texture, InventoryCellRect rect)
{
    Art(texture, rect.x, rect.y, rect.width, rect.height, .098f, .595f, .239f, .871f);
}

void PanelButton(GLuint texture, InventoryCellRect rect, const char* label, bool enabled)
{
    ParchmentFrame(texture, rect.x, rect.y, rect.width, rect.height);
    if (!enabled)
    {
        Card(rect.x + 8, rect.y + 7, rect.width - 16, rect.height - 14, {.49f, .34f, .20f}, .17f);
    }
    constexpr int size = 16;
    Label(rect.x + (rect.width - text::Measure(label, size)) * .5f,
          rect.y + (rect.height + size) * .5f - 2.f, label, size,
          enabled ? PanelInk : PanelMutedInk);
}

std::string FitLabel(std::string value, int& size, float width)
{
    while (size > 12 && text::Measure(value, size) > width)
    {
        --size;
    }
    if (text::Measure(value, size) <= width)
    {
        return value;
    }
    const std::string suffix = "…";
    while (!value.empty() && text::Measure(value + suffix, size) > width)
    {
        size_t end = value.size() - 1;
        while (end > 0 && (static_cast<unsigned char>(value[end]) & 0xc0) == 0x80)
        {
            --end;
        }
        value.resize(end);
    }
    return value + suffix;
}

void EnvironmentPanel(GLuint texture, const TimeWeatherState& weather)
{
    constexpr float x = 665, y = 8, width = 343, height = 172;
    Art(texture, x, y, width, height);
    ActorUIScope actor;
    if (!actor.Visible())
        return;
    const float cx = x + width * .26f, cy = y + height * .515f;
    const float angle = (-135.f + 90.f * static_cast<int>(weather.season)) * .01745329252f;
    const float dx = std::cos(angle), dy = std::sin(angle);
    ui::Triangle(cx + dx * 48,
                 cy + dy * 48,
                 cx - dy * 7,
                 cy + dx * 7,
                 cx + dy * 7,
                 cy - dx * 7,
                 {.22f, .12f, .06f});
    ui::Triangle(cx + dx * 43,
                 cy + dy * 43,
                 cx - dy * 4,
                 cy + dx * 4,
                 cx + dy * 4,
                 cy - dx * 4,
                 {.96f, .68f, .2f});
    ui::Quad(cx - 4, cy - 4, 8, 8, {.55f, .31f, .12f});
    const Color ink{.22f, .13f, .07f};
    int hour = static_cast<int>(weather.hour);
    int minute = static_cast<int>((weather.hour - hour) * 60);
    const std::string clock = std::string(hour < 12 ? "오전 " : "오후 ") +
                              std::to_string(hour % 12 == 0 ? 12 : hour % 12) + ":" +
                              (minute < 10 ? "0" : "") + std::to_string(minute);
    std::string date = std::to_string(weather.dayOfYear + 1) + "일";
    if (weather.weather != SeasonalWeather::Clear)
    {
        date += " · ";
        date += TimeWeatherManager::WeatherName(weather.weather);
    }
    int dateSize = 22;
    const auto dateLabel = FitLabel(std::move(date), dateSize, 125.f);
    Label(x + 188, y + 79, dateLabel, dateSize, ink);
    Label(x + 184,
          y + 121,
          clock + "  " + std::to_string(static_cast<int>(weather.temperatureCelsius)) + "°C",
          14,
          ink);
}

void VitalsBadges(GLuint parchment, const PlayerStats& stats)
{
    const Color rim{.25f, .13f, .071f};
    const auto ellipse = [](float x, float y, float rx, float ry, Color color)
    {
        constexpr int segments = 24;
        for (int i = 0; i < segments; ++i)
        {
            const float a = i * 6.2831853f / segments;
            const float b = (i + 1) * 6.2831853f / segments;
            ui::Triangle(x, y, x + rx * std::cos(a), y + ry * std::sin(a),
                         x + rx * std::cos(b), y + ry * std::sin(b), color);
        }
    };
    const auto badge = [&](float y, float ratio, Color face, Color fill)
    {
        ParchmentFrame(parchment, 851, y - 12, 140, 24);
        Card(860, y - 5, 122, 10, rim, 1.f);
        const float filled = 120.f * std::max(0.f, std::min(1.f, ratio));
        if (filled > 0.f)
        {
            Card(861, y - 4, filled, 8, fill, 1.f);
        }
        ellipse(829, y, 19, 19, rim);
        ellipse(829, y, 16, 16, {.68f, .44f, .24f});
        ellipse(829, y, 14, 14, face);
    };

    constexpr float fullnessX = 829.f, fullnessY = 188.f;
    constexpr float healthX = 829.f, healthY = 231.f;
    badge(fullnessY, static_cast<float>(stats.survival.Fullness() / 100.0),
          {.96f, .77f, .30f}, {.95f, .69f, .20f});
    badge(healthY, float(stats.health) / std::max(1, stats.MaxHealth()),
          {.88f, .64f, .48f}, {.78f, .24f, .20f});
    // Sweep the stomach from its upper inlet to the narrow outlet at the lower left.
    const Vec3 outline[] = {{-3, -15, 0}, {3, -15, 0}, {3, -9, 0}, {10, -9, 0},
                            {15, -4, 0}, {15, 4, 0}, {10, 11, 0}, {2, 14, 0},
                            {-6, 12, 0}, {-10, 9, 0}, {-16, 10, 0}, {-16, 5, 0},
                            {-10, 4, 0}, {-6, -1, 0}, {-4, -7, 0}};
    const auto stomach = [&](float scale, Color color)
    {
        constexpr size_t count = sizeof(outline) / sizeof(outline[0]);
        const auto triangle = [&](Vec3 a, Vec3 b)
        {
            ui::Triangle(fullnessX + scale * 2, fullnessY + scale * 3,
                         fullnessX + scale * a.x, fullnessY + scale * a.y,
                         fullnessX + scale * b.x, fullnessY + scale * b.y, color);
        };
        for (size_t i = 0; i < count; ++i)
        {
            const Vec3 point = outline[i];
            const Vec3 from = (outline[(i + count - 1) % count] + point) * .5f;
            const Vec3 to = (point + outline[(i + 1) % count]) * .5f;
            Vec3 previous = from;
            for (int step = 1; step <= 4; ++step)
            {
                const float t = step * .25f;
                const float u = 1.f - t;
                const Vec3 next = from * (u * u) + point * (2.f * u * t) + to * (t * t);
                triangle(previous, next);
                previous = next;
            }
        }
    };
    stomach(.78f, rim);
    stomach(.65f, {.60f, .32f, .22f});
    ellipse(fullnessX + 5, fullnessY - 2, 3, 1.6f, {.76f, .47f, .32f});
    // Heart lobes meet at the upper notch and taper to a point.
    ellipse(healthX - 4.5f, healthY - 3.f, 6.2f, 5.8f, rim);
    ellipse(healthX + 4.5f, healthY - 3.f, 6.2f, 5.8f, rim);
    ui::Triangle(healthX - 9.5f, healthY, healthX + 9.5f, healthY, healthX, healthY + 11.f, rim);
    const Color heart{.76f, .19f, .17f};
    ellipse(healthX - 4.5f, healthY - 3.f, 4.7f, 4.4f, heart);
    ellipse(healthX + 4.5f, healthY - 3.f, 4.7f, 4.4f, heart);
    ui::Triangle(healthX - 8.f, healthY - 1.f, healthX + 8.f, healthY - 1.f, healthX, healthY + 9.f, heart);
    ellipse(healthX - 6.f, healthY - 4.5f, 1.8f, 1.2f, {.98f, .56f, .43f});
}
void ItemIcon(float x,
              float y,
              ResourceItem item,
              bool owned,
              GLuint markers,
              float iconScale = 1.f,
              GLuint homeTexture = 0,
              GLuint roastedCoconut = 0,
              GLuint itemModelIcon = 0)
{
    ActorUIScope actor;
    if (!actor.Visible() || item == ResourceItem::Count)
        return;
    float alpha = owned ? 1.f : .3f;
    const bool hasModelIcon = item <= ResourceItem::ClimateHerb || item == ResourceItem::Torch ||
                              item == ResourceItem::TrailRation || item == ResourceItem::FruitMeal ||
                              item == ResourceItem::StorageKit || item == ResourceItem::CookingKit ||
                              item == ResourceItem::GardenKit || item == ResourceItem::HerbalPoultice ||
                              item == ResourceItem::FieldNotebook ||
                              (item >= ResourceItem::WarmMeal && item <= ResourceItem::CoconutTreat) ||
                              item == ResourceItem::CampfireKit || item == ResourceItem::RoastedBanana ||
                              (item >= ResourceItem::WinterFur && item <= ResourceItem::BananaSkewer) ||
                              (item >= ResourceItem::HoneyDrop && item <= ResourceItem::NightLantern) ||
                              (item >= ResourceItem::NightFlower && item < ResourceItem::QueenWax) ||
                              item == ResourceItem::WaxTorch;
    if (itemModelIcon && hasModelIcon)
    {
        constexpr int atlasColumns = 8;
        constexpr int atlasRows = 11;
        static_assert(int(ResourceItem::WaxTorch) < atlasColumns * atlasRows, "Item icon atlas capacity exceeded");
        const float column = float(int(item) % atlasColumns);
        const float row = float(int(item) / atlasColumns);
        ui::Quad(x,
                 y,
                 34 * iconScale,
                 34 * iconScale,
                 {1, 1, 1},
                 alpha,
                 itemModelIcon,
                 column / atlasColumns,
                 row / atlasRows,
                 (column + 1) / atlasColumns,
                 (row + 1) / atlasRows);
        return;
    }
    if (item == ResourceItem::RoastedCoconut && roastedCoconut)
    {
        ui::Quad(x, y, 34 * iconScale, 34 * iconScale, {1, 1, 1}, alpha, roastedCoconut);
        return;
    }
    if (!IsBaseDecor(item) && IsFacilityKit(item) && item != ResourceItem::GardenKit && item != ResourceItem::CampfireKit &&
        item != ResourceItem::DryingRackKit && homeTexture)
    {
        const auto region = HomeSpriteRegion(item == ResourceItem::StorageKit ? 0 : 1);
        const float aspect = (region.right - region.left) * 2 / (region.bottom - region.top);
        const float width = 34 * iconScale * std::min(1.f, aspect);
        const float height = 34 * iconScale / std::max(1.f, aspect);
        ui::Quad(x + (34 * iconScale - width) * .5f,
                 y + (34 * iconScale - height) * .5f,
                 width,
                 height,
                 {1, 1, 1},
                 alpha,
                 homeTexture,
                 region.left,
                 region.top,
                 region.right,
                 region.bottom);
        return;
    }
    if (item == ResourceItem::Banana || item == ResourceItem::Stone)
    {
        const auto icon =
            minimap::IconRect(item == ResourceItem::Banana ? minimap::Icon::Fruit : minimap::Icon::Stone);
        const float scale = 32.f * iconScale / std::max(icon.width, icon.height);
        const float width = icon.width * scale, height = icon.height * scale;
        ui::Quad(x + (34 * iconScale - width) * .5f,
                 y + (34 * iconScale - height) * .5f,
                 width,
                 height,
                 {1, 1, 1},
                 alpha,
                 markers,
                 icon.u0,
                 icon.v0,
                 icon.u1,
                 icon.v1);
        return;
    }
    auto rect = [&](float dx, float dy, float w, float h, Color color)
    {
        ui::Quad(x + dx * iconScale, y + dy * iconScale, w * iconScale, h * iconScale, color, alpha);
    };
    Color metal{.65f, .75f, .78f}, wood{.65f, .4f, .2f}, cream{.9f, .83f, .65f};
    switch (item)
    {
    case ResourceItem::QueenWax:
        rect(6, 14, 21, 13, {.70f, .42f, .12f});
        rect(8, 11, 17, 12, {.94f, .65f, .20f});
        rect(11, 10, 11, 5, {1.f, .83f, .33f});
        rect(11, 22, 14, 3, {.86f, .55f, .16f});
        break;
    case ResourceItem::Antidote:
        rect(9, 11, 16, 19, {.10f, .29f, .28f});
        rect(11, 12, 12, 17, {.30f, .70f, .58f});
        rect(12, 7, 10, 6, {.45f, .27f, .12f});
        rect(13, 17, 8, 7, cream);
        rect(15, 20, 4, 1, {.18f, .42f, .31f});
        break;
    case ResourceItem::BananaBoomerang:
        ui::Triangle(x + 3 * iconScale, y + 9 * iconScale, x + 17 * iconScale, y + 19 * iconScale,
                     x + 17 * iconScale, y + 28 * iconScale, {.78f, .49f, .08f});
        ui::Triangle(x + 17 * iconScale, y + 19 * iconScale, x + 31 * iconScale, y + 8 * iconScale,
                     x + 17 * iconScale, y + 28 * iconScale, {.96f, .73f, .16f});
        break;
    case ResourceItem::Staff:
        rect(15, 3, 4, 28, {.64f, .15f, .09f});
        rect(13, 4, 8, 4, {.94f, .72f, .27f});
        rect(13, 26, 8, 4, {.94f, .72f, .27f});
        break;
    case ResourceItem::CoconutBomb:
        rect(8, 12, 18, 17, {.43f, .25f, .14f});
        rect(10, 9, 14, 20, {.58f, .36f, .20f});
        rect(16, 5, 3, 5, {.65f, .45f, .28f});
        rect(19, 4, 5, 4, {.96f, .64f, .17f});
        break;
    case ResourceItem::WoodTile:
    case ResourceItem::MarbleTile:
    case ResourceItem::StoneTile:
    {
        const Color face = item == ResourceItem::WoodTile ? wood
                           : item == ResourceItem::MarbleTile ? cream
                                                             : Color{.48f, .50f, .47f};
        rect(4, 5, 26, 25, {.29f, .23f, .18f});
        rect(5, 6, 24, 22, face);
        if (item == ResourceItem::MarbleTile)
        {
            rect(6, 13, 13, 1, {.63f, .60f, .54f});
            rect(17, 14, 10, 1, {.63f, .60f, .54f});
        }
        else
        {
            rect(12, 6, 1, 22, {.30f, .25f, .21f});
            rect(21, 6, 1, 22, {.30f, .25f, .21f});
            if (item == ResourceItem::StoneTile)
            {
                rect(5, 16, 24, 1, {.30f, .25f, .21f});
            }
        }
        break;
    }
    case ResourceItem::WoodFence:
    case ResourceItem::StoneFence:
    case ResourceItem::WovenFence:
    {
        const Color post = item == ResourceItem::StoneFence ? Color{.40f, .39f, .36f} : wood;
        rect(4, 5, 5, 25, post);
        rect(25, 5, 5, 25, post);
        for (int y = 9; y < 26; y += item == ResourceItem::WoodFence ? 11 : 5)
        {
            rect(8, float(y), 18, 3, post);
        }
        break;
    }
    case ResourceItem::Bed:
        rect(3, 10, 4, 17, wood);
        rect(5, 20, 26, 5, wood);
        rect(8, 15, 22, 6, {.37f, .52f, .47f});
        rect(8, 14, 7, 6, cream);
        rect(7, 25, 3, 5, wood);
        rect(26, 25, 3, 5, wood);
        break;
    case ResourceItem::Tent:
        for (int row = 0; row < 10; ++row)
        {
            rect(16.f - row * 1.4f, 7.f + row * 2.f, 2.f + row * 2.8f, 2.f, wood);
            if (row > 4)
            {
                rect(16.f - (row - 4) * .5f, 7.f + row * 2.f, 2.f + row - 4, 2.f, {.32f, .22f, .14f});
            }
        }
        break;
    case ResourceItem::SleepingBag:
        rect(9, 4, 16, 27, {.31f, .39f, .25f});
        rect(11, 6, 12, 6, cream);
        rect(11, 13, 12, 16, {.50f, .58f, .35f});
        rect(11, 20, 12, 1, {.34f, .43f, .29f});
        break;
    case ResourceItem::Bucket:
    case ResourceItem::WaterBucket:
        rect(7, 12, 20, 7, {.29f, .19f, .13f});
        if (item == ResourceItem::WaterBucket)
        {
            rect(9, 15, 16, 4, {.32f, .65f, .70f});
            rect(12, 15, 7, 1, {.58f, .79f, .79f});
        }
        rect(9, 18, 16, 13, wood);
        rect(11, 6, 2, 6, metal);
        rect(21, 6, 2, 6, metal);
        rect(12, 4, 10, 2, metal);
        rect(8, 13, 18, 2, metal);
        rect(9, 25, 16, 2, metal);
        rect(15, 18, 1, 7, {.44f, .28f, .14f});
        break;
    case ResourceItem::NightFlowerTea:
    case ResourceItem::HoneyNightFlowerTea:
        rect(24, 13, 6, 10, {.36f, .47f, .52f});
        rect(25, 15, 3, 5, cream);
        rect(7, 11, 18, 15, {.40f, .56f, .60f});
        rect(8, 10, 16, 5, {.45f, .30f, .62f});
        rect(14, 11, 4, 2, item == ResourceItem::HoneyNightFlowerTea
                                ? Color{.98f, .65f, .23f} : Color{.73f, .57f, .84f});
        rect(6, 26, 21, 3, {.29f, .42f, .49f});
        break;
    case ResourceItem::NightFlower:
        rect(15, 14, 4, 16, {.16f, .40f, .25f});
        rect(10, 21, 8, 4, {.20f, .49f, .30f});
        rect(7, 9, 20, 8, {.40f, .42f, .79f});
        rect(11, 5, 12, 16, {.54f, .54f, .91f});
        rect(14, 10, 6, 6, {.97f, .73f, .29f});
        break;
    case ResourceItem::PlantFiber:
        rect(7, 8, 4, 23, {.35f, .48f, .16f});
        rect(15, 2, 4, 29, {.55f, .64f, .22f});
        rect(23, 7, 4, 24, {.42f, .56f, .18f});
        break;
    case ResourceItem::Twig:
        rect(3, 17, 29, 5, wood);
        rect(20, 7, 4, 14, wood);
        break;
    case ResourceItem::Clay:
        rect(4, 14, 26, 16, {.62f, .34f, .21f});
        rect(10, 8, 16, 12, {.75f, .46f, .3f});
        break;
    case ResourceItem::Mushroom:
        rect(14, 13, 7, 18, {.9f, .82f, .62f});
        rect(4, 7, 27, 12, {.61f, .25f, .12f});
        break;
    case ResourceItem::Resin:
        rect(10, 9, 16, 22, {.94f, .53f, .08f});
        rect(14, 3, 8, 9, {1, .67f, .12f});
        break;
    case ResourceItem::Rope:
        rect(5, 8, 25, 5, wood);
        rect(5, 21, 25, 5, wood);
        rect(5, 8, 5, 18, wood);
        rect(25, 8, 5, 18, wood);
        break;
    case ResourceItem::FiberBag:
        rect(6, 9, 24, 23, {.55f, .51f, .24f});
        rect(10, 2, 15, 5, wood);
        rect(15, 9, 5, 22, cream);
        break;
    case ResourceItem::ClayPot:
    case ResourceItem::MushroomSoup:
        rect(6, 12, 24, 19, {.65f, .36f, .22f});
        rect(3, 10, 30, 5, wood);
        rect(10, 8, 16, 4, {.35f, .43f, .16f});
        break;
    case ResourceItem::DryingRackKit:
        rect(3, 3, 4, 30, wood);
        rect(28, 3, 4, 30, wood);
        rect(3, 4, 29, 4, wood);
        rect(11, 10, 4, 18, {.64f, .42f, .22f});
        rect(21, 10, 4, 18, {.64f, .42f, .22f});
        break;
    case ResourceItem::RainCover:
        rect(4, 7, 28, 25, {.35f, .49f, .30f});
        rect(13, 2, 10, 8, {.43f, .57f, .34f});
        break;
    case ResourceItem::BananaSkewer:
        rect(3, 17, 29, 3, wood);
        rect(6, 11, 8, 12, {.9f, .64f, .12f});
        rect(20, 11, 8, 12, {.9f, .64f, .12f});
        break;
    case ResourceItem::FieldNotebook:
        rect(4, 3, 26, 29, wood);
        rect(9, 5, 19, 25, {.88f, .81f, .61f});
        rect(13, 12, 11, 2, {.32f, .3f, .15f});
        rect(13, 19, 11, 2, {.32f, .3f, .15f});
        break;
    case ResourceItem::WinterFur:
        // Prototype material marker only; final hand-drawn item art belongs to the art stage.
        rect(3, 5, 28, 26, {.12f, .08f, .05f});
        rect(6, 7, 22, 21, {.48f, .29f, .17f});
        rect(9, 9, 15, 16, {.67f, .46f, .29f});
        rect(10, 11, 3, 9, {.32f, .18f, .10f});
        rect(20, 16, 3, 8, {.32f, .18f, .10f});
        break;
    case ResourceItem::Torch:
    case ResourceItem::ResinTorch:
    case ResourceItem::WaxTorch:
        rect(14, 12, 6, 22, wood);
        rect(10, 9, 14, 10, item == ResourceItem::ResinTorch
                                ? Color{.79f, .37f, .10f}
                                : item == ResourceItem::WaxTorch ? cream : Color{.65f, .51f, .28f});
        rect(11, 3, 12, 9, {1, .37f, .04f});
        rect(15, 0, 5, 11, {1, .8f, .26f});
        break;
    case ResourceItem::CampfireKit:
        rect(3, 24, 29, 8, metal);
        rect(8, 19, 20, 7, wood);
        rect(11, 8, 14, 14, {1, .38f, .04f});
        rect(16, 2, 6, 18, {1, .8f, .24f});
        break;
    case ResourceItem::TrailRation:
    case ResourceItem::PicnicWrap:
        rect(4, 7, 26, 21, {.4f, .5f, .2f});
        rect(14, 7, 4, 21, {.85f, .7f, .4f});
        break;
    case ResourceItem::GardenKit:
        rect(2, 15, 30, 16, {.3f, .18f, .08f});
        rect(5, 18, 24, 9, {.48f, .3f, .14f});
        rect(15, 5, 4, 17, {.3f, .45f, .15f});
        rect(7, 8, 11, 6, {.45f, .6f, .2f});
        rect(18, 3, 9, 6, {.55f, .65f, .25f});
        break;
    case ResourceItem::FruitMeal:
    case ResourceItem::WarmMeal:
        rect(3, 13, 28, 17, wood);
        rect(6, 6, 10, 12, {1, .75f, .15f});
        rect(19, 6, 9, 12, {.7f, .45f, .2f});
        break;
    case ResourceItem::HerbalPoultice:
        rect(4, 5, 26, 25, {.9f, .85f, .65f});
        rect(14, 9, 5, 17, {.4f, .55f, .2f});
        rect(9, 15, 15, 5, {.4f, .55f, .2f});
        break;
    case ResourceItem::CoconutTreat:
        rect(3, 19, 28, 10, wood);
        rect(5, 9, 10, 12, {.85f, .63f, .32f});
        rect(18, 7, 11, 14, {.92f, .75f, .45f});
        rect(8, 11, 3, 3, {.98f, .92f, .75f});
        rect(21, 10, 3, 3, {.98f, .92f, .75f});
        break;
    case ResourceItem::Pickaxe:
    case ResourceItem::Axe:
        rect(13, 4, 5, 27, wood);
        rect(item == ResourceItem::Axe ? 15.f : 2.f, 3, item == ResourceItem::Axe ? 15.f : 28.f, 8, metal);
        break;
    case ResourceItem::WinterCoat:
        rect(8, 6, 18, 24, {.65f, .35f, .65f});
        rect(1, 6, 6, 16, {.65f, .35f, .65f});
        rect(27, 6, 6, 16, {.65f, .35f, .65f});
        rect(15, 6, 3, 24, {.95f, .9f, .75f});
        break;
    case ResourceItem::Umbrella:
        rect(14, 10, 3, 21, wood);
        rect(3, 6, 26, 9, {.3f, .7f, .9f});
        rect(9, 2, 14, 5, {.3f, .7f, .9f});
        break;
    case ResourceItem::IceBag:
        rect(5, 7, 24, 24, {.25f, .7f, .85f});
        rect(12, 2, 10, 6, metal);
        rect(10, 12, 6, 6, {.9f, 1, 1});
        rect(19, 20, 6, 6, {.9f, 1, 1});
        break;
    case ResourceItem::ClimateHerb:
    case ResourceItem::Seaweed:
        for (int i = 0; i < 3; ++i)
            rect(5.f + i * 9, 5.f + i * 3, 5, 23.f - i * 3, {.2f, .75f, .4f});
        break;
    default:
        rect(6, 8, 23, 20, item == ResourceItem::Banana ? Color{1, .8f, .15f} : wood);
        rect(10, 4, 14, 5, item == ResourceItem::Snail ? metal : Color{.3f, .65f, .25f});
        break;
    }
}

void FreshnessBar(const ItemSlot& slot, float ratio, float x, float y, float width)
{
    if (slot.count <= 0 || Inventory::ShelfLifeDays(slot.item) == 0)
    {
        return;
    }
    const Color color = ratio > .5f    ? Color{.3f, .6f, .2f}
                        : ratio > .25f ? Color{.8f, .55f, .12f}
                                       : Color{.5f, .46f, .4f};
    Card(x, y, width, 3, {.2f, .16f, .1f}, 1);
    Card(x, y, width * ratio, 3, color, 1);
}

} // namespace

namespace
{
constexpr float MenuButtonLeft = 452.f;
constexpr float MenuButtonWidth = 376.f;
constexpr float MenuButtonTop = 302.f;
constexpr float MenuButtonHeight = 57.f;
constexpr float MenuButtonStep = 75.f;
constexpr InventoryCellRect MenuSoundButton{28.f, 710.f, 64.f, 62.f};
constexpr Renderer::StartButton MenuActions[] = {Renderer::StartButton::NewGame,
                                                  Renderer::StartButton::Continue,
                                                  Renderer::StartButton::Quit};
}

Renderer::StartButton Renderer::StartButtonAt(float x, float y)
{
    if (MenuSoundButton.Contains(x, y))
    {
        return StartButton::Sound;
    }
    if (x < MenuButtonLeft || x >= MenuButtonLeft + MenuButtonWidth)
    {
        return StartButton::None;
    }
    for (size_t i = 0; i < std::size(MenuActions); ++i)
    {
        const float top = MenuButtonTop + i * MenuButtonStep;
        if (y >= top && y < top + MenuButtonHeight)
        {
            return MenuActions[i];
        }
    }
    return StartButton::None;
}

void Renderer::RenderStartMenu(StartButton hovered, bool hasSave, bool soundEnabled, const std::string& error,
                               float seconds)
{
    CpuScope scope(CpuMetric::UICollect);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(.12f, .18f, .14f, 1.f);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);

    const bool animated = startMenuLandscape != 0 && spriteWorld.StartMenuSceneReady();
    const GLuint background = animated ? startMenuLandscape : startMenuBackground;
    if (background != 0 && width > 0 && height > 0)
    {
        constexpr float canvasWidth = 1280.f;
        constexpr float canvasHeight = 800.f;
        constexpr float imageAspect = 1600.f / 1000.f;
        const float viewportAspect = static_cast<float>(width) / height;
        const float cropX = (1.f - std::min(1.f, viewportAspect / imageAspect)) * .5f;
        const float cropY = (1.f - std::min(1.f, imageAspect / viewportAspect)) * .5f;
        ui::Begin();
        Art(background, 0, 0, canvasWidth, canvasHeight, cropX, cropY, 1.f - cropX, 1.f - cropY);
        ui::Flush();
        if (animated)
        {
            spriteWorld.RenderStartMenuScene(cropX, cropY, seconds);
        }
    }

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    ui::Begin();
    const auto centered = [](float y, const std::string& label, int size, Color color)
    {
        text::Draw(640.f - text::Measure(label, size) * .5f, y, label, color, size);
    };
    if (startMenuTitle)
    {
        Art(startMenuTitle, 430.f, 105.f, 420.f, 150.f);
    }
    else
    {
        centered(202, "몽그리", 64, {.94f, .98f, .82f});
        centered(198, "몽그리", 64, {.11f, .25f, .16f});
    }

    const char* labels[] = {"새 게임 시작", "이전 게임 이어하기", "게임 나가기"};
    for (size_t i = 0; i < std::size(MenuActions); ++i)
    {
        const auto button = MenuActions[i];
        const bool enabled = button != StartButton::Continue || hasSave;
        const float top = MenuButtonTop + i * MenuButtonStep;
        const bool active = enabled && hovered == button;
        const bool primary = button == StartButton::NewGame;
        const Color border = primary ? Color{.37f, .23f, .13f} : Color{.65f, .48f, .31f};
        Color fill{.98f, .91f, .78f};
        Color ink = PanelInk;
        if (primary)
        {
            fill = active ? Color{.48f, .31f, .18f} : Color{.38f, .24f, .14f};
            ink = {1.f, .95f, .85f};
        }
        else if (!enabled)
        {
            fill = {.89f, .82f, .70f};
            ink = PanelMutedInk;
        }
        else if (active)
        {
            fill = {1.f, .86f, .64f};
        }
        Card(MenuButtonLeft, top, MenuButtonWidth, MenuButtonHeight, border, 1.f);
        Card(MenuButtonLeft + 1, top + 1, MenuButtonWidth - 2, MenuButtonHeight - 2, fill, 1.f);
        centered(top + 36, labels[i], 23, ink);
    }
    const auto& sound = MenuSoundButton;
    const float iconX = sound.x + 18.f;
    const float iconY = sound.y + 31.f;
    const Color speaker = soundEnabled ? Color{.18f, .31f, .19f} : Color{.51f, .24f, .16f};
    SlotFrame(inventoryUI, sound);
    if (hovered == StartButton::Sound)
    {
        SelectionFrame(inventoryUI, sound, 2.f);
    }
    Card(iconX, iconY - 6.f, 8.f, 12.f, speaker, 1.f);
    ui::Triangle(iconX + 7.f, iconY - 6.f, iconX + 17.f, iconY - 14.f, iconX + 17.f, iconY + 14.f, speaker);
    ui::Triangle(iconX + 7.f, iconY - 6.f, iconX + 17.f, iconY + 14.f, iconX + 7.f, iconY + 6.f, speaker);
    if (soundEnabled)
    {
        for (const float radius : {10.f, 16.f})
        {
            for (int i = 0; i < 8; ++i)
            {
                const float a = -.70f + i * .175f;
                const float b = a + .175f;
                const float centerX = iconX + 16.f;
                const float outer = radius + 2.3f;
                const float ax = centerX + radius * std::cos(a);
                const float ay = iconY + radius * std::sin(a);
                const float bx = centerX + radius * std::cos(b);
                const float by = iconY + radius * std::sin(b);
                const float ox = centerX + outer * std::cos(a);
                const float oy = iconY + outer * std::sin(a);
                const float px = centerX + outer * std::cos(b);
                const float py = iconY + outer * std::sin(b);
                ui::Triangle(ax, ay, ox, oy, px, py, speaker);
                ui::Triangle(ax, ay, px, py, bx, by, speaker);
            }
        }
    }
    else
    {
        const float x = iconX + 22.f;
        ui::Triangle(x, iconY - 6.f, x + 2.f, iconY - 8.f, x + 13.f, iconY + 4.f, speaker);
        ui::Triangle(x, iconY - 6.f, x + 13.f, iconY + 4.f, x + 11.f, iconY + 6.f, speaker);
        ui::Triangle(x, iconY + 4.f, x + 11.f, iconY - 8.f, x + 13.f, iconY - 6.f, speaker);
        ui::Triangle(x, iconY + 4.f, x + 13.f, iconY - 6.f, x + 2.f, iconY + 6.f, speaker);
    }
    if (hovered == StartButton::Sound)
    {
        const char* hint = soundEnabled ? "소리 끄기" : "소리 켜기";
        ParchmentFrame(inventoryUI, 103.f, 724.f, 118.f, 34.f);
        Label(162.f - text::Measure(hint, 15) * .5f, 746.f, hint, 15, PanelInk);
    }
    if (!error.empty() || !hasSave)
    {
        const auto message = error.empty() ? std::string("이어할 저장 파일이 없습니다.") : error;
        int size = 16;
        while (size > 8 && text::Measure(message, size) > 650)
        {
            --size;
        }
        const float messageWidth = text::Measure(message, size) + 32.f;
        Card(640.f - messageWidth * .5f, 535.f, messageWidth, 36.f, {.99f, .94f, .80f}, .90f);
        centered(559, message, size, {.39f, .19f, .13f});
    }
    ui::Flush();
    glDisable(GL_BLEND);
}

void Renderer::FirstLevelHUD(const World& world, const float* cameraMatrix)
{
    const FirstLevel& level = *world.firstLevel;
    const PlayerStats& stats = level.stats;
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, 1280, 800, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    constexpr float mapX = minimap::X, mapY = minimap::Y, mapScale = minimap::Scale;
    const float left = world.player.x - minimap::Width / (2 * mapScale);
    const float top = world.player.z - minimap::Height / (2 * mapScale);
    Card(mapX, mapY, minimap::Width, minimap::Height, {.09f, .13f, .12f}, 1);

    // Clip in logical UI coordinates before batching; no extra GL scissor/draw passes.
    auto mapQuad = [&](float x, float y, float width, float height, Color color)
    {
        minimap::Rect rect{x, y, width, height, 0, 0, 1, 1};
        if (minimap::Clip(rect))
            ui::Quad(rect.x, rect.y, rect.width, rect.height, color);
    };
    {
        ActorUIScope actor;
        if (actor.Visible())
        {
            const Color colors[] = {{.4f, .52f, .32f},
                                    {.24f, .28f, .23f},
                                    {.2f, .48f, .6f},
                                    {.7f, .4f, .25f}};
            int firstX = int(std::floor((left + FirstLevel::HalfSize) / FirstLevel::CellSize));
            int firstZ = int(std::floor((top + FirstLevel::HalfSize) / FirstLevel::CellSize));
            // At most 26x26 visible cells regardless of the explored world size.
            constexpr int visibleSide = 26;
            for (int z = 0; z < visibleSide; ++z)
            {
                for (int x = 0; x < visibleSide; ++x)
                {
                    Vec3 center{-FirstLevel::HalfSize + (firstX + x + .5f) * FirstLevel::CellSize,
                                0,
                                -FirstLevel::HalfSize + (firstZ + z + .5f) * FirstLevel::CellSize};
                    Color color{.09f, .13f, .12f}; // Unloaded terrain stays unknown.
                    int index = level.CellIndex(center);
                    if (level.InBaseCamp(world.player) && level.InBaseCamp(center))
                    {
                        color = {.49f, .58f, .34f};
                    }
                    else if (index >= 0)
                    {
                        const int cell = level.cells[index];
                        color = level.SharesBiome() && cell <= 1 ? level.groundColors[index]
                                                                 : colors[std::min(3, cell)];
                    }
                    else
                    {
                        const auto& chunks = level.infiniteWorld.Chunks();
                        auto chunk = chunks.find(InfiniteWorldManager::Coordinate(center));
                        if (chunk != chunks.end())
                        {
                            color = chunk->second.groundColor;
                            if (chunk->second.lakeRadius > 0 &&
                                Distance(center, chunk->second.lakeCenter) < 1.f)
                            {
                                color = colors[2];
                            }
                            if (chunk->second.lakeShape >= 0)
                            {
                                for (Vec3 offset : InfiniteWorldManager::LakeOffsets(chunk->second.lakeShape))
                                {
                                    if (Distance(center, chunk->second.lakeCenter + offset) < 1.f)
                                    {
                                        color = colors[2];
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    mapQuad(mapX + (center.x - FirstLevel::CellSize * .5f - left) * mapScale,
                            mapY + (center.z - FirstLevel::CellSize * .5f - top) * mapScale,
                            FirstLevel::CellSize * mapScale,
                            FirstLevel::CellSize * mapScale,
                            color);
                }
            }
        }
    }

    auto drawMarker = [&](Vec3 p, minimap::Rect rect, float size, GLuint texture)
    {
        ActorUIScope actor;
        if (!actor.Visible())
            return;

        const float ratio = size / std::max(rect.width, rect.height);
        rect.width *= ratio;
        rect.height *= ratio;
        rect.x = mapX + (p.x - left) * mapScale - rect.width * .5f;
        rect.y = mapY + (p.z - top) * mapScale - rect.height * .5f;
        if (minimap::Clip(rect))
            ui::Quad(rect.x,
                     rect.y,
                     rect.width,
                     rect.height,
                     {1, 1, 1},
                     1,
                     texture,
                     rect.u0,
                     rect.v0,
                     rect.u1,
                     rect.v1);
    };

    auto marker = [&](Vec3 p, minimap::Icon icon, float size)
    {
        drawMarker(p, minimap::IconRect(icon), size, minimapMarkers);
    };
    auto resourceIcon = [&](Vec3 p, int index, float size = 13.f)
    {
        const float u = float((index % 4) * 64 + 16) / 256.f;
        const float v = float((index / 4) * 64 + 16) / 128.f;
        drawMarker(p, {0, 0, 32, 32, u, v, u + .125f, v + .25f}, size, minimapResourceMarkers);
    };

    // Keep a neutral resource pip for herbs and unmapped resource types.
    auto resourcePip = [&](Vec3 p)
    {
        ActorUIScope actor;
        if (actor.Visible())
            mapQuad(mapX + (p.x - left) * mapScale - 2,
                    mapY + (p.z - top) * mapScale - 2,
                    4,
                    4,
                    {.95f, .83f, .47f});
    };
    if (level.errandActive)
        for (size_t i = 0; i < level.herbSites.size(); ++i)
            if (!level.herbsCollected[i])
                resourcePip(level.herbSites[i]);
    for (const auto& bag : level.loot)
    {
        if (bag.showDeathMarker)
        {
            marker(bag.position, minimap::Icon::Goal, 16);
        }
    }
    const bool searchingFirstResource = level.baseTutorial.stage == BaseTutorialStage::NightExploration &&
                                        !level.InBaseCamp(world.player) && !level.baseTutorial.exploredHarvest;
    const HarvestableObject* firstResource = nullptr;
    float firstResourceDistance = 100.f;
    auto resourceMarker = [&](const HarvestableObject& resource)
    {
        if (!resource.AvailableToHarvest())
        {
            return;
        }

        const auto item = resource.Item();
        if (searchingFirstResource && !level.InBaseCamp(resource.position) &&
            (item == ResourceItem::PlantFiber || item == ResourceItem::Mushroom || item == ResourceItem::Clay ||
             item == ResourceItem::NightFlower))
        {
            const float distance = Distance(world.player, resource.position);
            if (distance < firstResourceDistance)
            {
                firstResource = &resource;
                firstResourceDistance = distance;
            }
        }
        switch (item)
        {
        case ResourceItem::Wood:
            marker(resource.position, minimap::Icon::Wood, 11);
            break;
        case ResourceItem::Stone:
            marker(resource.position, minimap::Icon::Stone, 11);
            break;
        case ResourceItem::PlantFiber:
            resourceIcon(resource.position, 0);
            break;
        case ResourceItem::Mushroom:
            resourceIcon(resource.position, 1);
            break;
        case ResourceItem::Clay:
            resourceIcon(resource.position, 2);
            break;
        case ResourceItem::Seaweed:
            resourceIcon(resource.position, 3);
            break;
        case ResourceItem::Snail:
            resourceIcon(resource.position, 4);
            break;
        case ResourceItem::Coconut:
            resourceIcon(resource.position, 5);
            break;
        case ResourceItem::Banana:
            marker(resource.position, minimap::Icon::Fruit, 11);
            break;
        default:
            resourcePip(resource.position);
            break;
        }
    };
    std::array<bool, FirstLevel::CellCount> fruitTreeCells{};
    for (const auto& resource : level.resources)
    {
        const int cell = level.CellIndex(resource.position);
        if (resource.ReplacesScenery() && cell >= 0)
        {
            fruitTreeCells[cell] = true;
        }
        resourceMarker(resource);
    }
    // The starting map also renders trees and rocks directly from its obstacle cells.
    for (int cell = 0; cell < FirstLevel::CellCount; ++cell)
    {
        if (searchingFirstResource || level.cells[cell] != 1 || fruitTreeCells[cell])
        {
            continue;
        }
        const auto* actor = world.scene.Find("cell/" + std::to_string(cell));
        if (actor && world.scene.IsVisible(actor->Id()))
        {
            marker(world.scene.WorldPosition(actor->Id()),
                   level.IsTreeObstacle(cell) ? minimap::Icon::Wood : minimap::Icon::Stone, 11);
        }
    }
    for (const auto& chunk : level.infiniteWorld.Chunks())
    {
        if (!chunk.second.village.houses.empty())
        {
            marker(chunk.second.village.center, minimap::Icon::Goal, 14);
        }
        for (const auto& resource : chunk.second.resources)
        {
            if (!resource.loose)
            {
                resourceMarker(resource.harvest);
            }
        }
    }

    for (size_t i = 0; i < level.residents.size(); ++i)
    {
        const Actor* actor = world.scene.Find("resident/" + std::to_string(i));
        if (actor && world.scene.IsVisible(actor->Id()))
            marker(level.residents[i].position, minimap::Icon::Resident, 12);
    }
    for (const auto& enemy : level.enemies)
        if (enemy.health > 0)
            marker(enemy.actor.position, minimap::Icon::Enemy, 13);
    for (const auto& chunk : level.infiniteWorld.Chunks())
        for (const auto& npc : chunk.second.humans)
            if (npc.health > 0)
                marker(npc.position, npc.role == HumanRole::Civilian ? minimap::Icon::Resident : minimap::Icon::Enemy, 13);
    if (!level.intro.survivalMode || level.welcomeActive || level.errandActive || level.guardActive)
    {
        marker(level.intro.Active() || (level.welcomeActive && !level.welcomeComplete)
                   ? level.TutorialGoal(world.player)
                   : level.GuidePosition(),
               minimap::Icon::Goal,
               16);
    }
    if (searchingFirstResource && firstResource)
    {
        marker(firstResource->position, minimap::Icon::Goal, 16);
    }
    else if ((!searchingFirstResource && level.baseTutorial.stage == BaseTutorialStage::NightExploration) ||
        (level.baseTutorial.stage == BaseTutorialStage::Greeting && level.InBaseCamp(world.player)))
    {
        marker(level.TravelHatch(world.player), minimap::Icon::Goal, 16);
    }
    // Fixed upright portrait, drawn last so resources cannot cover the player.
    const int cook = level.CookingResidentIndex();
    if (!level.intro.Active() && (!level.welcomeActive || level.welcomeComplete) &&
        (!level.intro.survivalMode || level.cookingErrand.stage == CookingErrandStage::Active) &&
        !level.cookingErrand.Completed() && cook >= 0 && size_t(cook) < level.residents.size())
    {
        marker(level.residents[cook].position, minimap::Icon::Goal, 16);
    }
    if (level.infiniteWorld.Loaded(GrizzlyBoss::Home(level.seed)))
    {
        marker(level.grizzly.Active() ? level.grizzly.position : GrizzlyBoss::Home(level.seed),
               level.grizzly.Active() ? minimap::Icon::Enemy : minimap::Icon::Goal,
               18);
    }
    for (const auto& facility : level.home.facilities)
    {
        if (facility.kind == FacilityKind::Campfire)
        {
            resourceIcon(facility.position, 6, 16.f);
        }
    }
    marker(world.player, minimap::Icon::Player, 20);
    Art(minimapFrame, minimap::FrameX, minimap::FrameY, minimap::FrameWidth, minimap::FrameHeight);
    const auto& weather = TimeWeatherManager::Instance().State();
    EnvironmentPanel(environmentUI, weather);
    if (level.baseTutorial.Active() && !world.paused)
    {
        const auto& tutorial = level.baseTutorial;
        const char* title = "";
        const char* detail = "";
        switch (tutorial.stage)
        {
        case BaseTutorialStage::Tools:
            title = "1/4  첫 도구 만들기";
            detail = tutorial.ChoosingFruit() ? "보상 선택   [1] 바나나 1개   [2] 코코넛 1개"
                     : tutorial.axe          ? "왼쪽 아래 제작 도감에서 곡괭이를 만드세요."
                     : tutorial.pickaxe      ? "왼쪽 아래 제작 도감에서 도끼를 만드세요."
                                             : "왼쪽 아래 제작 도감에서 도끼와 곡괭이를 만드세요.";
            break;
        case BaseTutorialStage::Meal:
            title = "2/4  첫 끼니 만들기";
            if (tutorial.ate)
            {
                detail = "가방에 한 칸을 비우면 횃불 보상을 받습니다.";
            }
            else if (tutorial.roasted)
            {
                detail = "구운 과일을 선택하고 R로 먹으세요.";
            }
            else if (!tutorial.wood || !tutorial.stone)
            {
                detail = !tutorial.wood && !tutorial.stone ? "도끼로 나무 클릭 후 R로 목재 회수 · 곡괭이로 돌 클릭"
                         : !tutorial.wood ? "도끼로 나무를 클릭하고 떨어진 목재를 R로 회수하세요."
                                          : "곡괭이를 장착하고 바위를 클릭해 돌을 채집하세요.";
            }
            else if (std::none_of(level.home.facilities.begin(), level.home.facilities.end(), [&](const auto& facility)
                     { return facility.kind == FacilityKind::Campfire && level.InBaseCamp(facility.position); }))
            {
                detail = level.inventory.Count(ResourceItem::CampfireKit) > 0
                             ? "모닥불 꾸러미를 선택하고 거점의 빈 땅을 클릭하세요."
                             : "제작 도감의 생존 탭에서 모닥불 설치 꾸러미를 만드세요.";
            }
            else
            {
                detail = tutorial.fruitChoice == 1
                             ? "바나나를 선택하고 모닥불 앞에서 Shift+R로 구우세요."
                             : "코코넛을 선택하고 모닥불 앞에서 Shift+R로 구우세요.";
            }
            break;
        case BaseTutorialStage::NightExploration:
            title = "3/4  횃불을 들고 밤 탐사";
            detail = level.InBaseCamp(world.player) ? "밤이 되었어요. 횃불을 장착하고 H 또는 바닥 문에서 R."
                     : tutorial.exploredHarvest    ? "채집 완료 · 오른쪽 아래 집 버튼 또는 바닥 문에서 귀환."
                     : firstResource ? "미니맵 목표 표시를 찾아 자원에 다가간 뒤 클릭하세요."
                                     : "버섯·점토·식물 섬유 등 자원 하나를 클릭해 채집하세요.";
            break;
        case BaseTutorialStage::Greeting:
            title = "4/4  주민과 첫 인사";
            detail = level.InBaseCamp(world.player)
                         ? "아침이 되었어요. H 또는 바닥 문에서 R로 탐사지역에 가세요."
                         : "주민 가까이에서 R로 말 걸기 · R로 대화를 끝내 호감도 얻기";
            break;
        default:
            break;
        }
        constexpr float frameLeft = 24.f;
        constexpr float frameTop = 8.f;
        constexpr float frameWidth = 590.f;
        constexpr float frameHeight = InventoryUILayout::CatalogTop - frameTop - 4.f;
        constexpr float inset = 44.f;
        constexpr float textWidth = frameWidth - 2.f * inset;
        constexpr int detailSize = 15;
        const Color ink{.34f, .20f, .10f};
        ParchmentFrame(inventoryUI, frameLeft, frameTop, frameWidth, frameHeight, true);
        Label(frameLeft + inset, frameTop + 26.f, title, 21, {.30f, .16f, .075f});
#ifndef NDEBUG
        Label(frameLeft + frameWidth - inset - 76.f, frameTop + 25.f, "K 건너뛰기", 13, ink);
#endif

        const std::string message(detail);
        std::size_t split = message.size();
        if (text::Measure(message, detailSize) > textWidth)
        {
            split = message.rfind(' ');
            while (split != std::string::npos &&
                   text::Measure(message.substr(0, split), detailSize) > textWidth)
            {
                split = split > 0 ? message.rfind(' ', split - 1) : std::string::npos;
            }
        }
        const std::string lines[] = {message.substr(0, split),
                                     split < message.size() ? message.substr(split + 1) : ""};
        for (int line = 0; line < 2 && !lines[line].empty(); ++line)
        {
            int size = detailSize;
            while (size > 1 && text::Measure(lines[line], size) > textWidth)
            {
                --size;
            }
            Label(frameLeft + inset, frameTop + 47.f + 16.f * line, lines[line], size, ink);
        }
    }
    VitalsBadges(inventoryUI, stats);
    if (level.notebookOpen && !world.journal && !level.craftingOpen && !world.paused)
    {
        const Color ink{.22f, .15f, .10f};
        DialoguePanel(165, 225, 410, 345, "");
        Label(215, 278, "탐사 수첩 · J 닫기", 22, ink);
        const char* hints[] = {"풀숲 · 밧줄과 가방",
                               "나무 채집 드롭 · 꼬치와 제작 재료",
                               "호숫가 · 점토 냄비",
                               "숲 바닥 · 수프와 건조",
                               "나무 채집 드롭 · 방수 덮개 재료"};
        for (int i = 0; i < 5; ++i)
        {
            const bool known = (level.discoveryMask & (1u << i)) != 0;
            const auto item = static_cast<ResourceItem>(int(ResourceItem::PlantFiber) + i);
            Label(215, 320.f + i * 37, known ? HarvestableObject::Name(item) : "미발견 자원", 16, ink);
            Label(215, 337.f + i * 37, known ? hints[i] : "주변을 탐사하면 기록됩니다", 12, ink);
        }
        Label(215, 535, "밤에는 기온이 하락합니다 · 음식과 불을 준비하세요", 12, ink);
    }
    const auto drawItemPreview = [&](InventoryCellRect rect, ResourceItem item, bool available, float scale = .68f)
    {
        const float size = std::min(rect.width, rect.height) * scale;
        ItemIcon(rect.x + (rect.width - size) * .5f,
                 rect.y + (rect.height - size) * .5f,
                 item,
                 available,
                 minimapMarkers,
                 size / 34.f,
                 spriteWorld.HomeTexture(),
                 roastedCoconutUI,
                 itemModelUI);
    };
    const auto drawPlayerSlot = [&](int uiIndex, bool panel)
    {
        const auto rect = InventoryBarLayout::Cell(uiIndex, panel, level.inventory.OrdinaryCapacity() > 7);
        const int itemIndex = InventoryBarLayout::ItemIndex(uiIndex);
        const auto& slot = level.inventory.At(itemIndex);
        const bool equipment = InventoryBarLayout::IsEquipment(uiIndex);
        if (panel)
        {
            // Standalone slot artwork includes all four corners and transparent padding.
            SlotFrame(inventoryUI, rect);
            if (equipment && slot.count == 0)
            {
                const float sourceLeft = float(InventoryBarLayout::SourceLeft(uiIndex));
                const float sourceRight = sourceLeft + InventoryBarLayout::SourceWidth(uiIndex);
                const float inset = rect.width * .14f;
                Art(inventoryBarUI,
                    rect.x + inset,
                    rect.y + inset,
                    rect.width - 2 * inset,
                    rect.height - 2 * inset,
                    (sourceLeft + 7) / InventoryBarLayout::AtlasWidth,
                    (InventoryBarLayout::SlotTop + 9.f) / InventoryBarLayout::AtlasHeight,
                    (sourceRight - 7) / InventoryBarLayout::AtlasWidth,
                    (InventoryBarLayout::SlotBottom - 5.f) / InventoryBarLayout::AtlasHeight);
            }
        }
        if (!panel && equipment && slot.count > 0)
        {
            Art(inventoryBarUI,
                rect.x + 5,
                rect.y + 5,
                rect.width - 10,
                rect.height - 10,
                137.f / InventoryBarLayout::AtlasWidth,
                290.f / InventoryBarLayout::AtlasHeight,
                281.f / InventoryBarLayout::AtlasWidth,
                435.f / InventoryBarLayout::AtlasHeight);
        }
        if (level.inventory.SelectedIndex() == itemIndex)
        {
            SelectionFrame(inventoryUI, rect, 5.f);
        }
        if (slot.count <= 0)
            return;
        drawItemPreview(rect, slot.item, true);
        if (!equipment || slot.item == ResourceItem::CoconutBomb)
        {
            Label(rect.x + rect.width - 18,
                  rect.y + rect.height - 7,
                  std::to_string(slot.count),
                  13,
                  {.22f, .13f, .07f});
            FreshnessBar(slot,
                         level.inventory.Freshness(itemIndex),
                         rect.x + 12,
                         rect.y + rect.height - 6,
                         rect.width - 35);
        }
        else if (Inventory::MaxDurability(slot.item) > 0)
        {
            const float ratio = float(slot.durability) / Inventory::MaxDurability(slot.item);
            Card(rect.x + 10, rect.y + rect.height - 8, rect.width - 20, 3, {.24f, .17f, .09f});
            Card(rect.x + 10, rect.y + rect.height - 8, (rect.width - 20) * ratio, 3, {.46f, .60f, .23f});
        }
    };
    if (world.journal)
    {
        const bool expanded = level.inventory.OrdinaryCapacity() > Inventory::PlayerSlots;
        const auto panel = InventoryBarLayout::PanelBounds(expanded);
        const float xs[] = {panel.x, panel.x + 84, panel.x + panel.width - 84, panel.x + panel.width};
        const float ys[] = {panel.y, panel.y + 70, panel.y + panel.height - 75, panel.y + panel.height};
        const float us[] = {0, .095f, .905f, 1};
        const float vs[] = {0, .20f, .78f, 1};
        for (int row = 0; row < 3; ++row)
        {
            for (int column = 0; column < 3; ++column)
            {
                Art(inventoryProfileUI,
                    xs[column],
                    ys[row],
                    xs[column + 1] - xs[column],
                    ys[row + 1] - ys[row],
                    us[column],
                    vs[row],
                    us[column + 1],
                    vs[row + 1]);
            }
        }
        const float statsX = panel.x + 50;
        Card(panel.x + 45, panel.y + 50, 213, 142, {.25f, .14f, .08f}, 1);
        Card(panel.x + 49, panel.y + 54, 205, 134, {.56f, .39f, .25f}, 1);
        Card(panel.x + 275, panel.y + 50, 3, panel.height - 94, {.27f, .15f, .08f});
        Card(panel.x + 301, panel.y + panel.height - 145, 658, 4, {.27f, .15f, .08f});
        const Color profileInk{.98f, .91f, .77f};
        const int capacity = level.inventory.OrdinaryCapacity();
        int occupied = 0;
        for (int slot = 0; slot < capacity; ++slot)
        {
            occupied += level.inventory.At(slot).count > 0 ? 1 : 0;
        }
        Label(panel.x + 301, panel.y + 62,
              "인벤토리 · " + std::to_string(occupied) + "/" + std::to_string(capacity) + "칸",
              18, profileInk);
        Label(panel.x + 875, panel.y + 62, "Tab 닫기", 13, profileInk);
        if (portraitVisible)
        {
            Art(portraitColor, panel.x + 49, panel.y + 54, 205, 134, 0, 1, 1, 0);
        }
        Label(statsX,
              panel.y + 210,
              "레벨 " + std::to_string(stats.level) + " / HP " + std::to_string(stats.health) + "/" +
                  std::to_string(stats.MaxHealth()),
              17,
              profileInk);
        Card(statsX, panel.y + 217, 205, 8, {.18f, .13f, .08f}, 1);
        Card(statsX, panel.y + 217, 205.f * stats.health / stats.MaxHealth(), 8, {.66f, .3f, .22f}, 1);
        Label(statsX, panel.y + 241,
              "EXP " + std::to_string(stats.experience) + " / " + std::to_string(stats.RequiredExperience()),
              13, profileInk);
        Label(statsX,
              panel.y + 259,
              "포만 " + std::to_string(int(stats.survival.Fullness())) + " · 체온 " +
                  std::to_string(int(stats.Temperature())) + "°C",
              14,
              profileInk);
        Label(statsX,
              panel.y + 274,
              "공격력 " + std::to_string(stats.Attack()) + " / 방어 " + std::to_string(level.Defense()),
              16,
              profileInk);
        for (int i = 0; i < InventoryBarLayout::VisibleSlots(true, expanded); ++i)
        {
            drawPlayerSlot(i, true);
        }
    }

    Vec3 dialogueAnchor;
    if (!world.paused && !world.journal && !level.craftingOpen && level.ResidentDialogueAnchor(world, dialogueAnchor))
    {
        const float x = (1.f + cameraMatrix[0] * dialogueAnchor.x + cameraMatrix[4] * dialogueAnchor.y +
                         cameraMatrix[8] * dialogueAnchor.z + cameraMatrix[12]) * 640.f;
        const float y = (1.f - cameraMatrix[1] * dialogueAnchor.x - cameraMatrix[5] * dialogueAnchor.y -
                         cameraMatrix[9] * dialogueAnchor.z - cameraMatrix[13]) * 400.f;
        int fontSize = 15;
        const std::string line = level.ResidentDialogueText();
        while (fontSize > 1 && text::Measure(line, fontSize) > 600.f)
        {
            --fontSize;
        }
        const bool inviting = level.ResidentInvitationPending();
        const bool choosing = inviting || !level.residentTrade.actor.empty();
        const float bubbleWidth = std::max(56.f, float(text::Measure(line, fontSize)) + (choosing ? 32.f : 58.f));
        const float left = std::max(8.f, std::min(1272.f - bubbleWidth, x - bubbleWidth * .5f));
        const float top = std::max(8.f, std::min(750.f, y - 45.f));
        ParchmentFrame(inventoryUI, left, top, bubbleWidth, 34, true);
        Label(left + 16, top + 22, line, fontSize, PanelInk);
        if (!choosing)
        {
            Label(left + bubbleWidth - 29, top + 22, "R", 13, {.38f, .23f, .1f});
        }
        const float tip = std::max(left + 12.f, std::min(left + bubbleWidth - 12.f, x));
        ui::Triangle(tip - 6, top + 32, tip + 6, top + 32, tip, top + 41, PanelInk);
        ui::Triangle(tip - 3, top + 32, tip + 3, top + 32, tip, top + 37, {.97f, .88f, .71f});
    }
    else if (level.noticeTimer > 0 && !world.journal && !world.paused && !level.baseShopOpen &&
             !level.openStorage && !(level.intro.Active() && level.intro.speaking))
    {
        int size = 15;
        const auto message = FitLabel(level.notice, size, level.craftingOpen ? 500.f : 620.f);
        const float noticeWidth = std::max(56.f, float(text::Measure(message, size)) + 36.f);
        const float noticeX = level.craftingOpen ? 1256.f - noticeWidth : (1280.f - noticeWidth) * .5f;
        const float noticeTop = IsFacilityKit(level.pendingPlacement) ? 571.f : 646.f;
        ParchmentFrame(inventoryUI, noticeX, noticeTop, noticeWidth, 36, true);
        Label(noticeX + 18, noticeTop + 24, message, size, PanelInk);
    }
    Art(inventoryBarUI,
        InventoryBarLayout::Left,
        InventoryBarLayout::Top,
        InventoryBarLayout::Width,
        InventoryBarLayout::Height,
        float(InventoryBarLayout::CropLeft) / InventoryBarLayout::AtlasWidth,
        float(InventoryBarLayout::CropTop) / InventoryBarLayout::AtlasHeight,
        float(InventoryBarLayout::CropRight) / InventoryBarLayout::AtlasWidth,
        float(InventoryBarLayout::CropBottom) / InventoryBarLayout::AtlasHeight);
    for (int i = 0; i < InventoryBarLayout::VisibleSlots(false, false); ++i)
    {
        drawPlayerSlot(i, false);
    }
    Profiler::Set(PerfCounter::BodyTemperature, static_cast<std::uint64_t>(level.stats.Temperature() * 1000));

    if (!level.humanInteractionTarget.empty())
    {
        const HumanNPC* npc = level.infiniteWorld.FindHuman(level.humanInteractionTarget);
        if (npc)
        {
            const int peer = level.StreamResidentRelationship(npc->id);
            DialoguePanel(335, 247, 610, 255, "");
            Label(395, 302, "탐사지역 주민 · 교감", 24, PanelInk);
            Label(395,
                  335,
                  "종별 호감도 " + std::to_string(peer >= 0 ? level.animals[peer].affection : 0) + "/100",
                  18, PanelInk);
            Label(395,
                  368,
                  npc->fear > 0 ? "공포 상태: 잠시 거리를 두어 주세요."
                                : "1  교감하기 (종별 하루 첫 대화 +5)",
                  17, PanelInk);
            Label(395, 404, "2 / R / Esc 닫기 · 클릭 공격은 친밀도 감소", 16, PanelMutedInk);
            Label(395, 439, "교감 중에도 시간과 사냥꾼은 멈추지 않습니다.", 16, PanelMutedInk);
        }
    }
    if (level.CanUseHomeButton(world))
    {
        constexpr float x = InventoryUILayout::ReturnLeft;
        constexpr float y = InventoryUILayout::ReturnTop;
        constexpr float size = InventoryUILayout::ReturnSize;
        ParchmentFrame(inventoryUI, x, y, size, size);
        ReturnHomeIcon(x, y - 3.f);
        const bool atBase = level.InBaseCamp(world.player);
        Label(x + 22.f, y + 65.f, atBase ? "꾸미기" : "귀환", 14, {.29f, .16f, .075f});
    }

    if (level.baseShopOpen && level.CanUseHomeButton(world))
    {
        constexpr float left = InventoryUILayout::CatalogContentLeft;
        const Color ink = PanelInk;
        const Color subdued = PanelMutedInk;
        DialoguePanel(InventoryUILayout::CatalogLeft, InventoryUILayout::CatalogTop,
                      InventoryUILayout::CatalogWidth, InventoryUILayout::CatalogHeight, "");
        Label(left, 159, "거점 마을 상점", 24, ink);
        Label(left + 270.f, 157, "바깥 클릭 / Esc 닫기", 13, subdued);
        Label(left, 192, "보유 코인 " + std::to_string(level.stats.gold), 16, subdued);

        const auto buyButton = [&](int top, const char* label, bool ready)
        {
            constexpr float buttonLeft = InventoryUILayout::ShopBuyLeft;
            constexpr float buttonWidth = InventoryUILayout::ShopBuyWidth;
            PanelButton(inventoryUI,
                        {buttonLeft, float(top), buttonWidth, InventoryUILayout::ShopBuyHeight},
                        label, ready);
        };

        const int side = static_cast<int>(2.f * level.CurrentBaseCampHalfSize());
        const int expansion = level.BaseExpansionPrice();
        Label(left, 224, "거점 부지 확장", 20, ink);
        const std::string size = std::to_string(side) + " × " + std::to_string(side);
        const std::string nextSize = std::to_string(side + 8) + " × " + std::to_string(side + 8);
        Label(left, 244, expansion > 0 ? size + " → " + nextSize : size, 15, subdued);
        const auto expandLabel = expansion > 0 ? "확장 · " + std::to_string(expansion) : std::string("최대");
        buyButton(InventoryUILayout::ShopExpandTop, expandLabel.c_str(), expansion > 0 && level.stats.gold >= expansion);
        if (expansion > 0)
        {
            Label(left, 266, std::to_string(expansion) + "코인", 14,
                  level.stats.gold >= expansion ? subdued : MissingMaterialInk);
        }

        Card(left, 297, 400, 2, {.55f, .34f, .19f}, .65f);
        const char* categories[InventoryUILayout::ShopTabCount] = {"바닥", "울타리", "가구", "식탁", "휴식"};
        for (int category = 0; category < InventoryUILayout::ShopTabCount; ++category)
        {
            const float x = float(InventoryUILayout::ShopTabLeft + category * InventoryUILayout::ShopTabWidth);
            const float y = float(InventoryUILayout::ShopTabTop);
            const InventoryCellRect tab{x, y, InventoryUILayout::ShopTabWidth - 6, InventoryUILayout::ShopTabHeight};
            PanelButton(inventoryUI, tab, categories[category], true);
            if (category == level.baseShopCategory)
            {
                SelectionFrame(inventoryUI, tab, 2.f);
            }
        }
        const auto& items = FirstLevel::BaseShopItems(level.baseShopCategory);
        for (size_t index = 0; index < items.size(); ++index)
        {
            const auto& item = items[index];
            if (item.kit == ResourceItem::Count)
            {
                continue;
            }
            const int top = InventoryUILayout::ShopItemTop + static_cast<int>(index) * InventoryUILayout::ShopItemStep;
            const InventoryCellRect slot{left, float(top - 2), 40.f, 40.f};
            SlotFrame(inventoryUI, slot);
            drawItemPreview(slot, item.kit, true);
            Label(left + 51.f, float(top + 12), HarvestableObject::Name(item.kit), 17, ink);
            const auto price = std::to_string(item.price) + "코인";
            Label(left + 51.f, float(top + 29), price, 14, level.stats.gold >= item.price ? subdued : MissingMaterialInk);
            buyButton(top, "구매", level.stats.gold >= item.price);
        }
        Label(left, 644, "주민에게 아이템을 드래그하고 1을 눌러 판매하세요.", 14, subdued);
        if (level.noticeTimer > 0)
        {
            int size = 14;
            const auto message = FitLabel(level.notice, size, 400.f);
            Label(left, 664, message, size, ink);
        }
    }

    if (!world.paused && !world.journal && !level.openStorage)
    {
        const Color ink{.25f, .15f, .08f};
        ParchmentFrame(inventoryUI,
                       InventoryUILayout::CatalogButtonLeft,
                       InventoryUILayout::CraftPageTop,
                       InventoryUILayout::CatalogButtonWidth,
                       InventoryUILayout::CraftPageHeight);
        Art(craftingCatalogIcon,
            InventoryUILayout::CatalogButtonLeft + 6,
            InventoryUILayout::CraftPageTop + 4,
            64,
            64);
        if (level.craftingOpen && level.craftingCatalog)
        {
            // Reuse the existing batched UI path; the world remains visible on the right.
            DialoguePanel(InventoryUILayout::CatalogLeft,
                          InventoryUILayout::CatalogTop,
                          InventoryUILayout::CatalogWidth,
                          InventoryUILayout::CatalogHeight,
                          "");
            constexpr float contentLeft = InventoryUILayout::CatalogContentLeft;
            Label(contentLeft, 159, "제작 도감", 24, ink);
            Label(contentLeft + 270, 157, "바깥 클릭 / Esc 닫기", 13, PanelMutedInk);
            const char* categories[] = {"도구", "옷", "음식", "생존"};
            const ResourceItem categoryIcons[] = {ResourceItem::Axe,
                                                  ResourceItem::WinterCoat,
                                                  ResourceItem::FruitMeal,
                                                  ResourceItem::IceBag};
            for (int category = 0; category < 4; ++category)
            {
                const float x =
                    float(InventoryUILayout::CategoryLeft + category * InventoryUILayout::CategoryWidth);
                ParchmentFrame(inventoryUI, x, InventoryUILayout::CategoryTop, 96, 40);
                if (level.craftingCategory == category)
                {
                    SelectionFrame(inventoryUI, {x, InventoryUILayout::CategoryTop, 96.f, 40.f}, 2.f);
                }
                ItemIcon(x + 10,
                         InventoryUILayout::CategoryTop + 8,
                         categoryIcons[category],
                         true,
                         minimapMarkers,
                         .6f,
                         0,
                         0,
                         itemModelUI);
                Label(x + 40, InventoryUILayout::CategoryTop + 27, categories[category], 17, ink);
            }

            int visible = 0;
            for (int i = 0; i < int(CraftingSystem::Recipes().size()); ++i)
            {
                const auto& recipe = CraftingSystem::Recipes()[i];
                if (CraftingSystem::Category(recipe.output) != level.craftingCategory)
                {
                    continue;
                }
                const float x =
                    float(InventoryUILayout::CatalogGridLeft + visible % 6 * InventoryUILayout::CatalogCell);
                const float y =
                    float(InventoryUILayout::CatalogGridTop + visible / 6 * InventoryUILayout::CatalogCell);
                const InventoryCellRect slot{x, y, 60.f, 60.f};
                SlotFrame(inventoryUI, slot);
                if (level.selectedRecipe == i)
                {
                    SelectionFrame(inventoryUI, slot, 3.f);
                }
                drawItemPreview(slot, recipe.output, level.RecipeUnlocked(i));
                ++visible;
            }

            constexpr float contentWidth = 396;
            const auto fitted = [&](float x, float y, const std::string& value, int size, float width, Color color)
            {
                const auto fittedValue = FitLabel(value, size, width);
                Label(x, y, fittedValue, size, color);
            };
            Card(contentLeft, 374, contentWidth, 2, {.48f, .31f, .16f}, 1);
            if (level.selectedRecipe >= 0 && level.selectedRecipe < int(CraftingSystem::Recipes().size()))
            {
                const auto& recipe = CraftingSystem::Recipes()[level.selectedRecipe];
                const auto availability = level.RecipeAvailability(level.selectedRecipe, world.player);
                fitted(contentLeft, 405, HarvestableObject::Name(recipe.output), 22, contentWidth, ink);
                fitted(contentLeft, 433, recipe.description, 14, contentWidth, ink);
                Label(contentLeft, 465, "제작 재료 (보유 / 필요)", 14, ink);
                int index = 0;
                for (const auto& ingredient : recipe.Ingredients())
                {
                    if (ingredient.count == 0)
                    {
                        continue;
                    }
                    const float x = contentLeft + (index % 2) * 200;
                    const float y = 474.f + (index / 2) * 30;
                    ++index;
                    const int owned = level.inventory.Count(ingredient.item);
                    drawItemPreview({x, y, 24.f, 24.f}, ingredient.item, true, 1.f);
                    const auto material = MaterialAmount(ingredient.item, owned, ingredient.count);
                    fitted(x + 28,
                           y + 18,
                           material,
                           14,
                           164,
                           owned >= ingredient.count ? ink : MissingMaterialInk);
                }
                fitted(contentLeft, 639, CraftingSystem::StatusText(availability), 14, 226, ink);
                PanelButton(inventoryUI,
                            {InventoryUILayout::CatalogMakeLeft, InventoryUILayout::CatalogMakeTop,
                             InventoryUILayout::CatalogMakeWidth, InventoryUILayout::CatalogMakeHeight},
                            "만들기", availability.Ready());
            }
            else
            {
                Label(contentLeft, 436, "위의 아이템을 선택하세요.", 20, ink);
                Label(contentLeft, 467, "소개와 제작 재료를 확인할 수 있습니다.", 16, ink);
            }
        }
        if (level.craftingOpen && !level.craftingCatalog && level.selectedRecipe >= 0 &&
            level.selectedRecipe < int(CraftingSystem::Recipes().size()))
        {
            const auto& recipe = CraftingSystem::Recipes()[level.selectedRecipe];
            const auto availability = level.RecipeAvailability(level.selectedRecipe, world.player);
            const bool available = availability.Ready();
            DialoguePanel(InventoryUILayout::DetailLeft,
                          InventoryUILayout::DetailTop,
                          InventoryUILayout::DetailWidth,
                          InventoryUILayout::DetailHeight,
                          "");
            constexpr float contentLeft = InventoryUILayout::DetailLeft + 50.f;
            constexpr float contentWidth = InventoryUILayout::DetailWidth - 100.f;
            const auto fittedLabel = [&](float y, const std::string& value, int size)
            {
                while (size > 1 && text::Measure(value, size) > contentWidth)
                {
                    --size;
                }

                Label(contentLeft, y, value, size, ink);
            };

            fittedLabel(290, HarvestableObject::Name(recipe.output), 23);
            const InventoryCellRect preview{286.f, 300.f, 60.f, 60.f};
            SlotFrame(inventoryUI, preview);
            drawItemPreview(preview, recipe.output, true);
            fittedLabel(373, recipe.description, 14);
            int materialRow = 0;
            for (const auto& ingredient : recipe.Ingredients())
            {
                if (ingredient.count == 0)
                {
                    continue;
                }
                const float y = 391.f + materialRow++ * 28;
                const int owned = level.inventory.Count(ingredient.item);
                drawItemPreview({contentLeft, y - 14.f, 24.f, 24.f}, ingredient.item, true, 1.f);
                int size = 15;
                const auto material = FitLabel(MaterialAmount(ingredient.item, owned, ingredient.count),
                                               size, contentWidth - 32.f);
                Label(contentLeft + 32.f, y + 5, material, size,
                      owned >= ingredient.count ? ink : MissingMaterialInk);
            }
            fittedLabel(501, CraftingSystem::StatusText(availability), 14);
            PanelButton(inventoryUI,
                        {InventoryUILayout::MakeLeft, InventoryUILayout::MakeTop,
                         InventoryUILayout::MakeWidth, InventoryUILayout::MakeHeight},
                        "만들기", available);
            fittedLabel(566, "C / ESC 닫기 · 이동 가능", 12);
        }
    }

    if (!world.paused && !world.journal)
    {
        if (const auto* economy = level.VillageChestContents(world.player))
        {
            DialoguePanel(StorageUILayout::Left, StorageUILayout::Top, StorageUILayout::Width,
                          StorageUILayout::Height, "");
            constexpr float inset = 60.f;
            constexpr float contentLeft = StorageUILayout::Left + inset;
            constexpr float contentWidth = StorageUILayout::Width - 2.f * inset;
            constexpr float columnWidth = contentWidth / 3.f;
            constexpr float gridTop = StorageUILayout::Top + 118.f;
            constexpr float panelBottom = StorageUILayout::Top + StorageUILayout::Height;
            Label(contentLeft, StorageUILayout::Top + 78.f, "마을 공동 상자", 24, PanelInk);
            Label(contentLeft, StorageUILayout::Top + 105.f, "Lv." + std::to_string(economy->funds.Level()) +
                  " · 금고 " + std::to_string(economy->funds.savedGold) + "G", 16, PanelInk);
            size_t used = 0;
            const size_t first = level.villageChestPage * FirstLevel::VillageChestPageSize;
            for (size_t i = 0; i < economy->stock.size(); ++i)
            {
                const int amount = economy->stock[i];
                if (amount <= 0)
                {
                    continue;
                }
                const size_t index = used++;
                if (index < first || index >= first + FirstLevel::VillageChestPageSize)
                {
                    continue;
                }
                const size_t cell = index - first;
                const float x = contentLeft + static_cast<float>(cell % 3) * columnWidth;
                const float y = gridTop + static_cast<float>(cell / 3) * 53.f;
                const InventoryCellRect rect{x, y, 42.f, 42.f};
                const auto item = static_cast<ResourceItem>(i);
                SlotFrame(inventoryUI, rect);
                drawItemPreview(rect, item, true);
                int nameSize = 14;
                const auto name = FitLabel(HarvestableObject::Name(item), nameSize, columnWidth - 58.f);
                Label(x + 50.f, y + 16.f, name, nameSize, PanelInk);
                Label(x + 50.f, y + 36.f, std::to_string(amount) + "개", 13, PanelInk);
            }
            if (used == 0)
            {
                Label(contentLeft, gridTop + 25.f, "상자에 보관된 재료가 없습니다.", 16, PanelInk);
            }
            const auto pages = used > 0 ? 1 + (used - 1) / FirstLevel::VillageChestPageSize : 1;
            if (pages > 1)
            {
                Label(contentLeft, panelBottom - 64.f, "1 이전 · 2 다음    " +
                      std::to_string(level.villageChestPage + 1) + "/" + std::to_string(pages), 14, PanelInk);
            }
            Label(contentLeft, panelBottom - 40.f, "R / Esc 닫기", 14, PanelInk);
        }
    }
    if (!world.paused && level.openStorage)
    {
        const auto* facility = level.home.Find(level.openStorage);
        if (facility)
        {
            DialoguePanel(StorageUILayout::Left,
                          StorageUILayout::Top,
                          StorageUILayout::Width,
                          StorageUILayout::Height,
                          "");
            Label(244, 264, facility->decoration == ResourceItem::LowCabinet ? "낮은 수납장" : "보관함", 24, PanelInk);
            Label(220, 294, "내 가방", 17, {.25f, .15f, .08f});
            Label(540, 294, "12칸 · 신선도 감소 1/2", 15, PanelInk);
            const auto drawStorageSlot = [&](const ItemSlot& slot, float x, float y, bool worn)
            {
                const InventoryCellRect rect{x, y, 44.f, 44.f};
                SlotFrame(inventoryUI, rect);
                drawItemPreview(rect, slot.item, slot.count > 0);
                if (slot.count > 0)
                {
                    Label(x + 32, y + 39, std::to_string(slot.count), 10, {.25f, .15f, .08f});
                    FreshnessBar(slot, Inventory::Freshness(slot, world.elapsed), x + 6, y + 37, 22);
                    if (worn)
                    {
                        Label(x + 3, y + 12, "착용", 9, {.55f, .22f, .1f});
                    }
                }
            };
            for (int i = 0; i < level.inventory.OrdinaryCapacity(); ++i)
            {
                drawStorageSlot(level.inventory.At(i),
                                StorageUILayout::BagLeft + i % 6 * 48.f,
                                StorageUILayout::GridTop + i / 6 * 48.f,
                                level.inventory.WornIndex() == i);
            }
            for (int i = 0; i < HomeFacility::StorageCapacity; ++i)
            {
                drawStorageSlot(facility->storage.At(i),
                                StorageUILayout::ChestLeft + i % 6 * 48.f,
                                StorageUILayout::GridTop + i / 6 * 48.f,
                                false);
            }
            Label(220, 536, "아이템 클릭: 묶음 옮기기 · 착용 장비는 해제 후 보관", 15, {.25f, .15f, .08f});
            Label(220,
                  562,
                  "R / ESC 닫기 · 멀어지면 닫힙니다 · 시간은 계속 흐릅니다",
                  14,
                  {.25f, .15f, .08f});
            if (level.noticeTimer > 0)
            {
                int size = 13;
                while (size > 1 && text::Measure(level.notice, size) > 570)
                {
                    --size;
                }
                Label(220, 589, level.notice, size, {.38f, .23f, .1f});
            }
        }
    }
    if (!world.paused && !world.journal && !level.openStorage && level.openVillageChest.empty() && !level.intro.speaking &&
        !level.craftingOpen && !level.baseShopOpen && !level.notebookOpen && level.deathTimer <= 0 &&
        !level.ResidentDialogueAnchor(world, dialogueAnchor))
    {
        const auto showHint = [&](Vec3 anchor, const char* hint, bool characterInfo = false)
        {
            const float x = (1.f + cameraMatrix[0] * anchor.x + cameraMatrix[4] * anchor.y +
                             cameraMatrix[8] * anchor.z + cameraMatrix[12]) * 640.f;
            const float y = (1.f - cameraMatrix[1] * anchor.x - cameraMatrix[5] * anchor.y -
                             cameraMatrix[9] * anchor.z - cameraMatrix[13]) * 400.f;
            if (x < 16.f || x > 1264.f || y < 32.f || y > InventoryBarLayout::Top - 16.f)
            {
                return;
            }
            const Color accent{1.f, .87f, .55f};
            if (!characterInfo && TimeWeatherManager::Instance().State().isNight)
            {
                const Color outline{.10f, .07f, .06f};
                for (float dx : {-13.f, 5.f})
                {
                    for (float dy : {-13.f, 9.f})
                    {
                        Card(x + dx, y + dy, 8, 4, outline);
                    }
                }
                for (float dx : {-13.f, 9.f})
                {
                    Card(x + dx, y - 13, 4, 8, outline);
                    Card(x + dx, y + 5, 4, 8, outline);
                }
            }
            if (!characterInfo)
            {
                for (float dx : {-12.f, 6.f})
                {
                    for (float dy : {-12.f, 10.f})
                    {
                        Card(x + dx, y + dy, 6, 2, accent);
                    }
                }
                for (float dx : {-12.f, 10.f})
                {
                    Card(x + dx, y - 12, 2, 6, accent);
                    Card(x + dx, y + 6, 2, 6, accent);
                }
            }
            const float width = float(text::Measure(hint, 14)) + 20.f;
            const float left = std::max(8.f, std::min(x - width * .5f, 1272.f - width));
            const float top = std::max(8.f, y - (characterInfo ? 29.f : 42.f));
            Card(left, top, width, 24, {.15f, .10f, .07f}, .94f);
            Label(left + 10, top + 17, hint, 14, accent);
        };

        const auto& hover = world.hoveredTarget;
        const auto showForageLevel = [&](const LifeForage& forage, Vec3 position, std::int64_t actorLevel)
        {
            if (forage.leveled && forage.collected > 0.f && Distance(world.player, position) <= 26.f)
            {
                const auto label = "레벨 상승 · Lv." + std::to_string(actorLevel);
                showHint(position + Vec3{0, 3.15f, 0}, label.c_str(), true);
            }
        };
        for (size_t i = 0; i < level.animals.size(); ++i)
        {
            const auto& animal = level.animals[i];
            if (animal.forage.leveled && animal.forage.collected > 0.f &&
                world.ActorActive("resident/" + std::to_string(i)))
            {
                showForageLevel(animal.forage, level.residents[i].position, animal.growth.Level());
            }
        }
        for (const auto& entry : level.infiniteWorld.Chunks())
        {
            for (const auto& actor : entry.second.humans)
            {
                if (actor.health > 0 && actor.forage.leveled && actor.forage.collected > 0.f &&
                    world.ActorActive(actor.id))
                {
                    showForageLevel(actor.forage, actor.position, actor.growth.Level());
                }
            }
        }
        const auto selected = level.inventory.Selected();
        if (level.seat.facility)
        {
            if (!level.seat.rising)
            {
                if (const auto* chair = level.home.Find(level.seat.facility))
                {
                    showHint(chair->position + Vec3{0, 1.35f, 0}, "R / 이동 · 일어나기");
                }
            }
        }
        else if (IsFacilityKit(level.PlacementItem()))
        {
            const auto kit = level.PlacementItem();
            const bool moving = level.movingFurniture != 0;
            const int remaining = moving ? 0 : level.inventory.At(level.inventory.SelectedIndex()).count;
            std::string controls = moving ? "클릭 이동  /  ESC 취소" : "클릭 설치  /  ESC 취소";
            if (IsRotatableDecor(kit))
            {
                controls += "  /  R 회전 " + std::to_string(level.placementQuarterTurns * 90) + "°";
            }
            const char* status = moving ? "옮길 지면에 마우스를 올리세요" : "설치할 지면에 마우스를 올리세요";
            Color statusColor{1.f, .88f, .66f};
            if (level.placementPreviewVisible)
            {
                if (level.placementValid)
                {
                    status = moving ? "이동 가능" :
                             IsBaseDecor(kit) && remaining > 1 ? "설치 가능 · 연속 설치" : "설치 가능";
                    statusColor = {.72f, 1.f, .68f};
                }
                else
                {
                    status = FirstLevel::PlacementFailureText(level.placementFailure);
                    statusColor = {1.f, .62f, .55f};
                }
            }
            constexpr float top = InventoryBarLayout::Top - 78.f;
            Card(450, top, 380, 68, {.15f, .10f, .07f}, .94f);
            const std::string title = std::string(HarvestableObject::Name(kit)) +
                                      (moving ? " · 가구 이동" : " · 남은 수량 " + std::to_string(remaining));
            Label(464, top + 19, title, 15, {1.f, .88f, .66f});
            int statusSize = 14;
            const auto statusLabel = FitLabel(status, statusSize, 352.f);
            Label(464, top + 39, statusLabel, statusSize, statusColor);
            Label(464, top + 57, controls, 14, {1.f, .93f, .8f});
        }
        else if (world.travelHatchHovered)
        {
            const char* hint = !level.NearTravelHatch(world.player) ? "바닥 문 · 가까이 이동"
                               : level.InBaseCamp(world.player) ? "R 바닥 문 열기 · 탐사지역으로"
                               : "R 바닥 문 열기 · 거점 마을로";
            showHint(level.TravelHatch(world.player), hint);
        }
        else if (!hover.name.empty() && world.ActorActive(hover.name) && !world.neckAction.Busy())
        {
            if (hover.characterInfo)
            {
                if (const auto* actor = world.scene.Find(hover.name))
                {
                    const Vec3 anchor = world.scene.WorldPosition(actor->Id()) + (hover.marker - hover.position);
                    showHint(anchor, hover.hint.c_str(), true);
                }
            }
            else
            {
                showHint(hover.marker,
                         hover.action == NeckAction::Gather && Distance(world.player, hover.position) > 5.f
                             ? "가까이 이동" : hover.hint.c_str());
            }
        }
        else if (const auto* display = level.FindInteractionFacility(world, true))
        {
            const bool teaTable = display->decoration == ResourceItem::TeaTable;
            const char* hint = teaTable ? "R 티테이블에 올리기" : "R 선반에 진열";
            if (selected == ResourceItem::Count)
            {
                hint = teaTable ? "차 또는 과일을 선택해 R로 올리기" : "아이템을 선택해 R로 진열";
                for (int slot = 0; slot < display->DisplayCapacity(); ++slot)
                {
                    if (display->storage.At(slot).count > 0)
                    {
                        hint = "R 진열품 회수";
                        break;
                    }
                }
            }
            else if (IsFacilityKit(selected) || !display->AcceptsDisplayItem(selected))
            {
                hint = "이 아이템은 진열할 수 없음";
            }
            else if (teaTable && display->storage.At(0).count > 0)
            {
                hint = "빈손으로 R · 진열품 회수";
            }
            const float height = (teaTable ? HomeFacility::TeaTableTop : .8f) * FurnitureSize(display->decoration).scale;
            const bool movable = level.InBaseCamp(world.player) &&
                                 level.FindInteractionFacility(world, false, true) == display;
            const std::string controls = std::string(hint) + (movable ? " / M 이동" : "");
            showHint(display->position + Vec3{0, height, 0}, controls.c_str());
        }
        else if (const auto* facility = level.FindInteractionFacility(world, false))
        {
            const bool foodSelected = ItemNutrition(selected).fullness > 0;
            const char* hint = nullptr;
            if (IsSeat(facility->decoration))
            {
                hint = foodSelected ? "Shift+R 앉기" : "R 앉기";
            }
            else if (facility->decoration == ResourceItem::WoodenGate)
            {
                hint = facility->gateOpen
                           ? (foodSelected ? "Shift+R 울타리 문 닫기" : "R 울타리 문 닫기")
                           : (foodSelected ? "Shift+R 울타리 문 열기" : "R 울타리 문 열기");
            }
            else if (facility->decoration == ResourceItem::LowCabinet)
            {
                hint = foodSelected ? "Shift+R 낮은 수납장 열기" : "R 낮은 수납장 열기";
            }
            else if (facility->decoration == ResourceItem::FlowerPot)
            {
                hint = facility->flower == ResourceItem::Count
                           ? (IsPottedFlower(selected) ? "R 꽃 심기" : "꽃을 선택해 R로 심기")
                           : (selected == ResourceItem::Count ? "R 꽃 회수" : "빈손으로 R 꽃 회수");
            }
            else
            {
                switch (facility->kind)
                {
                case FacilityKind::Storage:
                    hint = foodSelected ? "Shift+R 보관함 열기" : "R 보관함 열기";
                    break;
                case FacilityKind::Garden:
                    hint = foodSelected ? "Shift+R 텃밭 사용" : "R 텃밭 사용";
                    break;
                case FacilityKind::Campfire:
                    hint = foodSelected ? "Shift+R 모닥불 사용" : "R 모닥불 사용";
                    break;
                case FacilityKind::DryingRack:
                    hint = foodSelected ? "Shift+R 건조대 사용" : "R 건조대 사용";
                    break;
                case FacilityKind::Cooking:
                    hint = foodSelected ? "Shift+R 조리대 사용" : "R 조리대 사용";
                    break;
                default:
                    break;
                }
            }
            if (hint)
            {
                const bool movable = level.InBaseCamp(world.player) &&
                                     level.FindInteractionFacility(world, false, true) == facility;
                const std::string controls = std::string(hint) + (movable ? " / M 이동" : "");
                showHint(facility->position + Vec3{0, .7f, 0}, controls.c_str());
            }
        }
        else if (const auto* furniture = level.InBaseCamp(world.player)
                                             ? level.FindInteractionFacility(world, false, true) : nullptr)
        {
            showHint(furniture->position + Vec3{0, .7f, 0}, "M 가구 이동");
        }
        else if (level.CanFillBucket(world.player))
        {
            showHint(world.player + Vec3{0, 1.8f, 0}, "R 양동이에 호숫물 담기");
        }
        else
        {
            const int resident = level.FindInteractionResident(world);
            if (resident >= 0)
            {
                showHint(level.residents[resident].position + Vec3{0, 2.3f, 0},
                         ItemNutrition(selected).fullness > 0 ? "Shift+R 대화" : "R 대화");
            }
        }
    }
    if (!level.intro.Active() && !world.journal)
    {
        const auto& boss = level.grizzly;
        if (boss.Active())
        {
            Card(340, 176, 600, 85, {.15f, .10f, .07f}, .9f);
            Label(355,
                  200,
                  std::string("겨울잠을 방해받은 거대 그리즐리 · ") + (boss.phaseTwo ? "2페이즈" : "1페이즈"),
                  18);
            Card(355, 210, 570, 10, {.2f, .16f, .12f});
            Card(355, 210, 570.f * boss.health / GrizzlyBoss::MaximumHealth, 10, {.8f, .22f, .12f});
            const char* action =
                boss.stage == GrizzlyStage::Windup || boss.stage == GrizzlyStage::Strike ? boss.PatternName()
                : boss.stage == GrizzlyStage::Transition ? "분노의 포효 · 공격 취소/페이즈 전환"
                : boss.stage == GrizzlyStage::Recovery   ? "회복 중 · 반격 기회"
                                                         : "거리 조절 · 전장 이탈 시 초기화";
            Label(355, 246, std::to_string(boss.health) + "/600 · " + action, 15);
        }
    }
    if (level.intro.Active() && level.intro.speaking && !world.paused)
    {
        constexpr float panelTop = 480;
        constexpr float textLeft = 100;
        DialoguePanel(24, panelTop, 1232, 210, "");
        const Color dialogueInk{.22f, .15f, .10f};
        Label(textLeft,
              panelTop + 70,
              std::string("박박사 · ") + level.intro.Title(),
              23,
              {.35f, .19f, .08f});
        const std::string explanation = level.intro.Explanation();
        size_t split = explanation.size();
        for (size_t i = 0; i < explanation.size(); ++i)
        {
            if ((static_cast<unsigned char>(explanation[i]) & 0xc0) != 0x80 &&
                text::Measure(explanation.substr(0, i), 17) > 1080)
            {
                split = i;
                break;
            }
        }
        Label(textLeft, panelTop + 100, explanation.substr(0, split), 17, dialogueInk);
        Label(textLeft, panelTop + 124, explanation.substr(split), 17, dialogueInk);
        Label(textLeft,
              panelTop + 152,
              "R / Space / Enter  확인하고 계속 · H  현재 설명 다시 듣기",
              17,
              dialogueInk);
    }
    if (world.paused)
    {
        Card(0, 0, 1280, 800, {.08f, .05f, .03f}, .67f);
        DialoguePanel(150, 110, 980, 580, "");
        Label(220, 177, "휴식 · 조작 안내", 28, PanelInk);
        Label(220, 206, "게임이 일시정지되어 있습니다", 16, PanelMutedInk);
        Card(220, 219, 840, 2, PanelMutedInk, .55f);
        Label(220, 253, "기본 조작", 21, PanelInk);
        const char* controls[] = {"WASD / 땅 클릭     이동 / 지정 위치 도착 후 정지",
                                  "Shift                     달리기",
                                  "대상 클릭              꼬리 채집 / 적 공격",
                                  "R                           대화 · 교감 · 줍기 · 의뢰",
                                  "아이템 드래그 / F       주민 선물 / 숲길 의뢰",
                                  "1~7                       아이템 선택 · 음식은 R 섭취",
                                  "Tab / C                  능력치·가방 / 제작창",
                                  "마우스 휠 / Q·E      확대·축소 / 카메라 45° 회전",
                                  "Shift+Q                회복약 사용",
                                  "R·Space·Enter / H   박박사 안내 확인 / 다시 듣기"};
        for (size_t i = 0; i < sizeof(controls) / sizeof(*controls); ++i)
            Label(220, 284.f + i * 30, controls[i], 16, PanelInk);
        Card(743, 236, 2, 292, PanelMutedInk, .55f);
        Label(770, 253, "메뉴", 21, PanelInk);
        Label(770, 284, "Esc  계속하기", 18, PanelInk);
        Label(770, 324, "N  새 지도 (성장·아이템 유지)", 15, PanelInk);
        Label(770, 366, "S  현재 게임 저장", 15, PanelInk);
        Label(770, 408, "L  시작 화면으로 (자동 저장 없음)", 15, PanelInk);
        Label(770, 450, "Q  종료 (자동 저장 없음)", 15, PanelInk);
#ifndef NDEBUG
        Label(770, 492, "개발: K 튜토리얼 스킵 / 의뢰·재료", 13, PanelMutedInk);
        Label(770, 514, "F6 낮·밤 전환 / F7 계절 변경", 13, PanelMutedInk);
#endif
        if (level.noticeTimer > 0)
        {
            int statusSize = 14;
            const auto status = FitLabel(level.notice, statusSize, 840.f);
            Label(220, 580, status, statusSize, PanelInk);
        }
        Label(220, 608, "미니맵 · 파랑 목표 / 빨강 적 / 초록 자원 / 노랑 약초·전리품", 15, PanelMutedInk);
        Label(220, 633, "Esc로 열린 창을 먼저 닫을 수 있습니다.", 14, PanelMutedInk);
    }

    if (level.dragSlot >= 0 && !world.paused)
    {
        const auto& slot = level.inventory.At(level.dragSlot);
        ItemIcon(level.dragUIX - 25,
                 level.dragUIY - 25,
                 slot.item,
                 slot.count > 0,
                 minimapMarkers,
                 50 / 34.f,
                 spriteWorld.HomeTexture(),
                 roastedCoconutUI,
                 itemModelUI);
        Label(level.dragUIX + 21, level.dragUIY + 25, std::to_string(slot.count), 13);
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
}
} // namespace tutorial
