#include "stdafx.h"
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

void ParchmentFrame(GLuint texture, float x, float y, float width, float height)
{
    // Reuse the inventory slot artwork without stretching its inked corners.
    const float xs[] = {x, x + 10, x + width - 10, x + width};
    const float ys[] = {y, y + 10, y + height - 10, y + height};
    const float us[] = {.098f, .112f, .225f, .239f};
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

void SelectionFrame(GLuint texture, float x, float y)
{
    // Crop to the gold frame, not the surrounding transparent padding/leaf tips.
    // Its inner opening then matches the parchment slot rather than shrinking inside it.
    // The visible quickbar parchment center is (x+32,y+30), not the input cell center.
    Art(texture, x - 12, y - 9, 88, 78, .286f, .609f, .426f, .860f);
}

void SlotFrame(GLuint texture, float x, float y, bool selected)
{
    // Normalized measured regions of inventory-ui-v1.png.
    Art(texture, x, y, 74, 64, .098f, .595f, .239f, .871f);
    if (selected)
        SelectionFrame(texture, x, y);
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
    Label(x + 188, y + 79, std::to_string(weather.dayOfYear + 1) + "일", 22, ink);
    Label(x + 184,
          y + 121,
          clock + "  " + std::to_string(static_cast<int>(weather.temperatureCelsius)) + "°C",
          14,
          ink);
}

void ItemIcon(float x,
              float y,
              ResourceItem item,
              bool owned,
              GLuint markers,
              GLuint woodTexture,
              float iconScale = 1.f,
              GLuint homeTexture = 0,
              GLuint roastedBanana = 0,
              GLuint roastedCoconut = 0,
              GLuint resinIcon = 0,
              GLuint gatherIcon = 0,
              GLuint craftIcon = 0,
              GLuint foodIcon = 0)
{
    ActorUIScope actor;
    if (!actor.Visible() || item == ResourceItem::Count)
        return;
    float alpha = owned ? 1.f : .3f;
    const int foodCell = item == ResourceItem::Banana         ? 0
                         : item == ResourceItem::Seaweed      ? 1
                         : item == ResourceItem::MushroomSoup ? 2
                         : item == ResourceItem::BananaSkewer ? 3
                                                              : -1;
    if (foodIcon && foodCell >= 0)
    {
        ui::Quad(x,
                 y,
                 34 * iconScale,
                 34 * iconScale,
                 {1, 1, 1},
                 alpha,
                 foodIcon,
                 foodCell / 4.f,
                 0,
                 (foodCell + 1) / 4.f,
                 1);
        return;
    }
    if (craftIcon &&
        ((item >= ResourceItem::Rope && item <= ResourceItem::RainCover) || item == ResourceItem::WinterFur ||
         item == ResourceItem::WinterCoat || item == ResourceItem::Umbrella || item == ResourceItem::IceBag))
    {
        const int cell = item == ResourceItem::WinterFur    ? 5
                         : item == ResourceItem::Umbrella   ? 7
                         : item == ResourceItem::IceBag     ? 8
                         : item == ResourceItem::WinterCoat ? 6
                                                            : int(item) - int(ResourceItem::Rope);
        ui::Quad(x,
                 y,
                 34 * iconScale,
                 34 * iconScale,
                 {1, 1, 1},
                 alpha,
                 craftIcon,
                 cell / 9.f,
                 0,
                 (cell + 1) / 9.f,
                 1);
        return;
    }
    if (gatherIcon &&
        (item == ResourceItem::PlantFiber || item == ResourceItem::Clay || item == ResourceItem::Mushroom))
    {
        const int cell = item == ResourceItem::PlantFiber ? 0 : item == ResourceItem::Clay ? 1 : 2;
        ui::Quad(x,
                 y,
                 34 * iconScale,
                 34 * iconScale,
                 {1, 1, 1},
                 alpha,
                 gatherIcon,
                 cell / 3.f,
                 0,
                 (cell + 1) / 3.f,
                 1);
        return;
    }
    if (item == ResourceItem::Resin && resinIcon)
    {
        ui::Quad(x, y, 34 * iconScale, 34 * iconScale, {1, 1, 1}, alpha, resinIcon);
        return;
    }
    if (item == ResourceItem::RoastedBanana || item == ResourceItem::RoastedCoconut)
    {
        ui::Quad(x,
                 y,
                 34 * iconScale,
                 34 * iconScale,
                 {1, 1, 1},
                 alpha,
                 item == ResourceItem::RoastedBanana ? roastedBanana : roastedCoconut);
        return;
    }
    if (IsFacilityKit(item) && item != ResourceItem::GardenKit && item != ResourceItem::CampfireKit &&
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
    if (item == ResourceItem::Wood)
    {
        ui::Quad(x, y, 34 * iconScale, 34 * iconScale, {1, 1, 1}, alpha, woodTexture, .1f, .1f, .9f, .9f);
        return;
    }
    auto rect = [&](float dx, float dy, float w, float h, Color color)
    {
        ui::Quad(x + dx * iconScale, y + dy * iconScale, w * iconScale, h * iconScale, color, alpha);
    };
    Color metal{.65f, .75f, .78f}, wood{.65f, .4f, .2f}, cream{.9f, .83f, .65f};
    switch (item)
    {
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
        rect(14, 12, 6, 22, wood);
        rect(10, 9, 14, 10, {.65f, .51f, .28f});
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

void InventorySlotUI(const Inventory& inventory,
                     int index,
                     float x,
                     float y,
                     GLuint markers,
                     GLuint woodTexture,
                     bool quickbar = false,
                     GLuint homeTexture = 0,
                     GLuint roastedBanana = 0,
                     GLuint roastedCoconut = 0,
                     GLuint resinIcon = 0,
                     GLuint gatherIcon = 0,
                     GLuint craftIcon = 0,
                     GLuint foodIcon = 0)
{
    const auto& slot = inventory.At(index);
    if (!quickbar)
    {
        // Tab slots show only a centered item and its quantity; details stay in the footer.
        if (slot.count > 0)
        {
            // Enlarge around the existing center without moving the quantity label.
            ItemIcon(x + 15.75f,
                     y + 9.75f,
                     slot.item,
                     true,
                     markers,
                     woodTexture,
                     1.25f,
                     homeTexture,
                     roastedBanana,
                     roastedCoconut,
                     resinIcon,
                     gatherIcon,
                     craftIcon,
                     foodIcon);
            Label(x + 65, y + 65, std::to_string(slot.count), 12, {.22f, .13f, .07f});
            FreshnessBar(slot, inventory.Freshness(index), x + 20, y + 60, 38);
        }
        return;
    }

    // Match the parchment center in the cropped quickbar art, not the input cell center.
    ItemIcon(x + 10.75f,
             y + 8.75f,
             slot.item,
             slot.count > 0,
             markers,
             woodTexture,
             1.25f,
             homeTexture,
             roastedBanana,
             roastedCoconut,
             resinIcon,
             gatherIcon,
             craftIcon,
             foodIcon);
    const Color ink{.22f, .13f, .07f};
    if (slot.count == 0)
        return;
    FreshnessBar(slot, inventory.Freshness(index), x + 16, y + 61, 36);
    if (Inventory::StackLimit(slot.item) > 1)
        Label(x + (quickbar ? 57 : 49), y + (quickbar ? 54 : 29), std::to_string(slot.count), 12, ink);
    if (inventory.WornIndex() == index)
        Label(x + 39, y + 14, "착용", 11, ink);
    int maximum = Inventory::MaxDurability(slot.item);
    if (maximum > 0)
    {
        float ratio = std::max(0.f, std::min(1.f, float(slot.durability) / maximum));
        Color color = ratio > .5f    ? Color{.25f, .85f, .3f}
                      : ratio > .25f ? Color{1, .8f, .15f}
                                     : Color{.95f, .2f, .15f};
        const float barY = y + (quickbar ? 55 : 35);
        Card(x + 9, barY, 56, 4, {.06f, .07f, .05f}, 1);
        Card(x + 9, barY, 56 * ratio, 4, color, 1);
    }
}

} // namespace

void Renderer::FirstLevelHUD(const World& world)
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

    const std::string objective = level.Objective();
    constexpr float minimumMissionWidth = 520;
    constexpr float maximumMissionWidth = 630;
    constexpr float missionTextPadding = 90;
    int missionFontSize = 17;
    while (missionFontSize > 8 &&
           text::Measure(objective, missionFontSize) > maximumMissionWidth - missionTextPadding)
    {
        --missionFontSize;
    }
    const float missionWidth = std::max(
        minimumMissionWidth,
        std::min(maximumMissionWidth, float(text::Measure(objective, missionFontSize)) + missionTextPadding));
    // Keep the frame corners fixed while fitting the objective on a single line.
    const float missionX[] = {24, 94, missionWidth, 24 + missionWidth};
    const float missionY[] = {24, 52, 114, 134};
    const float missionU[] = {.02f, .13f, .94f, .985f};
    const float missionV[] = {.1f, .3f, .75f, .85f};
    for (int row = 0; row < 3; ++row)
    {
        for (int column = 0; column < 3; ++column)
        {
            Art(missionUI,
                missionX[column],
                missionY[row],
                missionX[column + 1] - missionX[column],
                missionY[row + 1] - missionY[row],
                missionU[column],
                missionV[row],
                missionU[column + 1],
                missionV[row + 1]);
        }
    }
    const Color missionInk{.22f, .15f, .10f};
    Label(66, 68, "현재 미션", 22, {.35f, .19f, .08f});
    Label(66, 94, objective, missionFontSize, missionInk);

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
                    if (index >= 0)
                    {
                        const int cell = level.cells[index];
                        color = level.SharesBiome() && cell <= 1
                                    ? level.groundColors[index]
                                    : colors[std::min(3, cell)];
                    }
                    else
                    {
                        const auto& chunks = level.infiniteWorld.Chunks();
                        auto chunk = chunks.find(InfiniteWorldManager::Coordinate(center));
                        if (chunk != chunks.end())
                        {
                            color = chunk->second.groundColor;
                            if (chunk->second.lakeRadius > 0 && Distance(center, chunk->second.lakeCenter) < 1.f)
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

    auto marker = [&](Vec3 p, minimap::Icon icon, float size)
    {
        ActorUIScope actor;
        if (!actor.Visible())
            return;

        minimap::Rect rect = minimap::IconRect(icon);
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
                     minimapMarkers,
                     rect.u0,
                     rect.v0,
                     rect.u1,
                     rect.v1);
    };

    // Dedicated art is not available for herbs/loot/seaweed: keep a small neutral resource pip.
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
        if (bag.deathDrop)
        {
            marker(bag.position, minimap::Icon::Goal, 16);
        }
        else
        {
            resourcePip(bag.position);
        }
    }
    auto resourceMarker = [&](const HarvestableObject& resource)
    {
        if (resource.Depleted())
            return;

        switch (resource.Item())
        {
        case ResourceItem::Wood:
            marker(resource.position, minimap::Icon::Wood, 11);
            break;
        case ResourceItem::Stone:
            marker(resource.position, minimap::Icon::Stone, 11);
            break;
        case ResourceItem::Banana:
        case ResourceItem::Coconut:
            marker(resource.position, minimap::Icon::Fruit, 11);
            break;
        default:
            resourcePip(resource.position);
            break;
        }
    };
    for (const auto& resource : level.resources)
        resourceMarker(resource);
    for (const auto& chunk : level.infiniteWorld.Chunks())
        for (const auto& resource : chunk.second.resources)
            resourceMarker(resource.harvest);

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
                marker(npc.position,
                       npc.role == HumanRole::Hunter ? minimap::Icon::Enemy : minimap::Icon::Human,
                       13);
    if (!level.intro.survivalMode || level.welcomeActive || level.errandActive || level.guardActive)
    {
        marker(level.intro.Active() || (level.welcomeActive && !level.welcomeComplete)
                   ? level.TutorialGoal(world.player)
                   : level.GuidePosition(),
               minimap::Icon::Goal,
               16);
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
    marker(world.player, minimap::Icon::Player, 20);
    Art(minimapFrame, minimap::FrameX, minimap::FrameY, minimap::FrameWidth, minimap::FrameHeight);
    const auto& weather = TimeWeatherManager::Instance().State();
    EnvironmentPanel(environmentUI, weather);
    if (!level.intro.Active() && !world.paused && !world.journal && !level.craftingOpen &&
        !level.openStorage && level.humanInteractionTarget.empty())
    {
        const auto forecast = TimeWeatherManager::Instance().Forecast();
        const int hours = std::max(1, int(std::ceil(forecast.daysRemaining * 24)));
        const std::string remaining =
            (hours >= 24 ? std::to_string(hours / 24) + "일 " : "") + std::to_string(hours % 24) + "시간";
        ParchmentFrame(inventoryUI, 665, 181, 343, 78);
        const Color ink = forecast.imminent ? Color{.6f, .24f, .1f} : Color{.25f, .17f, .1f};
        Label(682,
              204,
              std::string(TimeWeatherManager::SeasonName(forecast.season)) + "·" +
                  TimeWeatherManager::WeatherName(forecast.weather) + "까지 " + remaining,
              15,
              ink);
        const auto crop = HomeFacility::SeasonalCrop(forecast.season);
        const std::string forecastDetail =
            "예상 기온 " + std::to_string(int(forecast.minimumTemperature)) + "~" +
            std::to_string(int(forecast.maximumTemperature)) + "°C" +
            (crop != ResourceItem::Count ? std::string(" · 제철 ") + HarvestableObject::Name(crop) + " +1"
                                         : "");
        int detailSize = 13;
        while (detailSize > 10 && text::Measure(forecastDetail, detailSize) > 309)
        {
            --detailSize;
        }
        Label(682, 223, forecastDetail, detailSize, {.3f, .22f, .14f});
        Label(682, 243, TimeWeatherManager::PreparationAdvice(forecast.season), 14, ink);
    }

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
    const auto drawPlayerSlot = [&](int uiIndex, bool panel)
    {
        const auto rect = InventoryBarLayout::Cell(uiIndex, panel, level.inventory.OrdinaryCapacity() > 7);
        const int itemIndex = InventoryBarLayout::ItemIndex(uiIndex);
        const auto& slot = level.inventory.At(itemIndex);
        const bool equipment = InventoryBarLayout::IsEquipment(uiIndex);
        if (panel)
        {
            // Standalone slot artwork includes all four corners and transparent padding.
            Art(inventoryUI, rect.x, rect.y, rect.width, rect.height, .098f, .595f, .239f, .871f);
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
            Art(inventoryUI,
                rect.x - 5,
                rect.y - 5,
                rect.width + 10,
                rect.height + 10,
                .286f,
                .609f,
                .426f,
                .860f);
        }
        if (slot.count <= 0)
            return;
        const float size = std::min(rect.width, rect.height) * .68f;
        ItemIcon(rect.x + (rect.width - size) * .5f,
                 rect.y + (rect.height - size) * .5f,
                 slot.item,
                 true,
                 minimapMarkers,
                 woodItemUI,
                 size / 34.f,
                 spriteWorld.HomeTexture(),
                 roastedBananaUI,
                 roastedCoconutUI,
                 resinItemUI,
                 gatherItemUI,
                 craftItemUI,
                 foodItemUI);
        if (!equipment)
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
        Card(169, 165, 213, 142, {.25f, .14f, .08f}, 1);
        Card(173, 169, 205, 134, {.56f, .39f, .25f}, 1);
        Card(399, panel.y + 50, 3, panel.height - 94, {.27f, .15f, .08f});
        Card(425, expanded ? 394.f : 302.f, 658, 4, {.27f, .15f, .08f});
        const Color profileInk{.98f, .91f, .77f};
        if (portraitVisible)
        {
            Art(portraitColor, 173, 169, 205, 134, 0, 1, 1, 0);
        }
        Label(174,
              325,
              "레벨 " + std::to_string(stats.level) + " / HP " + std::to_string(stats.health) + "/" +
                  std::to_string(stats.MaxHealth()),
              17,
              profileInk);
        Card(174, 332, 205, 8, {.18f, .13f, .08f}, 1);
        Card(174, 332, 205.f * stats.health / stats.MaxHealth(), 8, {.66f, .3f, .22f}, 1);
        int requiredExperience = stats.RequiredExperience();
        float xp = requiredExperience > 0
                       ? std::max(0.f, std::min(1.f, float(stats.experience) / requiredExperience))
                       : 1.f;
        Card(174, 359, 205, 8, {.18f, .13f, .08f}, 1);
        Card(174, 359, 205 * xp, 8, {.44f, .55f, .22f}, 1);
        Label(174,
              354,
              requiredExperience > 0
                  ? "EXP " + std::to_string(stats.experience) + "/" + std::to_string(requiredExperience)
                  : "최대 레벨 달성",
              16,
              profileInk);
        Label(174,
              382,
              "포만 " + std::to_string(int(stats.survival.Fullness())) + " · 체온 " +
                  std::to_string(int(stats.Temperature())) + "°C",
              14,
              profileInk);
        Label(174,
              405,
              "공격력 " + std::to_string(stats.Attack()) + " / 방어 " + std::to_string(stats.Defense()),
              16,
              profileInk);
        for (int i = 0; i < InventoryBarLayout::VisibleSlots(true, expanded); ++i)
        {
            drawPlayerSlot(i, true);
        }
    }

    if (level.noticeTimer > 0 && !world.journal && !(level.intro.Active() && level.intro.speaking))
    {
        if (level.craftingOpen)
        {
            const float noticeX = level.craftingCatalog ? 700.f : 166.f;
            Card(noticeX, 598, 440, 40, {.12f, .2f, .18f});
            Label(noticeX + 16, 624, level.notice, 13);
        }
        else
        {
            Card(24, 520, 1232, 40, {.12f, .2f, .18f});
            Label(44, 546, level.notice, 17);
        }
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
            Card(365, 285, 550, 195, {.08f, .18f, .17f}, 1);
            Label(390, 321, "탐험지 인간 주민 — 교감", 24);
            Label(390,
                  351,
                  "친밀도 " + std::to_string(npc->amity) + "/30" +
                      (npc->rewarded ? " / 보상 수령 완료" : " / 보상: 기후 약초 2개"),
                  18);
            Label(390,
                  382,
                  npc->fear > 0             ? "공포 상태: 잠시 거리를 두어 주세요."
                  : npc->socialCooldown > 0 ? "다음 교감까지 잠시 기다려 주세요."
                                            : "1  교감하기 (친밀도 +10)",
                  17);
            Label(390, 414, "2 / E / ESC  닫기 · 클릭 공격은 친밀도 감소", 16);
            Label(390, 450, "교감 중에도 시간과 사냥꾼은 멈추지 않습니다.", 16);
        }
    }
    if (!world.paused && !world.journal && !level.openStorage)
    {
        const Color ink{.25f, .15f, .08f};
        Art(craftingUI,
            InventoryUILayout::CraftLeft,
            InventoryUILayout::CraftListTop,
            InventoryUILayout::CraftWidth,
            InventoryUILayout::CraftListHeight,
            .06f,
            0,
            .28f,
            1);
        ParchmentFrame(inventoryUI,
                       48,
                       InventoryUILayout::CraftPageTop,
                       76,
                       InventoryUILayout::CraftPageHeight);
        Art(craftingCatalogIcon, 54, InventoryUILayout::CraftPageTop + 4, 64, 64);
        for (int row = 0; row < InventoryUILayout::RecipesPerPage; ++row)
        {
            const int i = level.craftingPage * InventoryUILayout::RecipesPerPage + row;
            if (i >= int(CraftingSystem::Recipes().size()))
            {
                break;
            }
            const auto& recipe = CraftingSystem::Recipes()[i];
            float y = float(InventoryUILayout::RecipeTop + row * InventoryUILayout::RecipeHeight);
            if (level.craftingOpen && level.selectedRecipe == int(i))
            {
                Art(inventoryUI, 54, y - 2, 60, 64, .286f, .609f, .426f, .860f);
            }
            ItemIcon(67,
                     y + 14,
                     recipe.output,
                     level.RecipeUnlocked(int(i)),
                     minimapMarkers,
                     woodItemUI,
                     1,
                     spriteWorld.HomeTexture(),
                     0,
                     0,
                     resinItemUI,
                     gatherItemUI,
                     craftItemUI,
                     foodItemUI);
        }
        if (level.craftingOpen && level.craftingCatalog)
        {
            // Reuse the existing batched UI path; the world remains visible on the right.
            DialoguePanel(InventoryUILayout::CatalogLeft,
                          InventoryUILayout::CatalogTop,
                          InventoryUILayout::CatalogWidth,
                          InventoryUILayout::CatalogHeight,
                          "");
            Label(220, 159, "제작 도감", 24, ink);
            Label(514, 157, "C / ESC 닫기", 13, ink);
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
                    Art(inventoryUI,
                        x - 2,
                        InventoryUILayout::CategoryTop - 2,
                        100,
                        44,
                        .286f,
                        .609f,
                        .426f,
                        .860f);
                }
                ItemIcon(x + 10,
                         InventoryUILayout::CategoryTop + 8,
                         categoryIcons[category],
                         true,
                         minimapMarkers,
                         woodItemUI,
                         .6f,
                         0,
                         0,
                         0,
                         resinItemUI,
                         gatherItemUI,
                         craftItemUI,
                         foodItemUI);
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
                ParchmentFrame(inventoryUI, x, y, 60, 60);
                if (level.selectedRecipe == i)
                {
                    Art(inventoryUI, x - 3, y - 3, 66, 66, .286f, .609f, .426f, .860f);
                }
                ItemIcon(x + 15,
                         y + 8,
                         recipe.output,
                         level.RecipeUnlocked(i),
                         minimapMarkers,
                         woodItemUI,
                         .85f,
                         spriteWorld.HomeTexture(),
                         roastedBananaUI,
                         roastedCoconutUI,
                         resinItemUI,
                         gatherItemUI,
                         craftItemUI,
                         foodItemUI);
                const std::string name = HarvestableObject::Name(recipe.output);
                int size = 13;
                while (size > 1 && text::Measure(name, size) > 56)
                {
                    --size;
                }
                Label(x + (60 - text::Measure(name, size)) * .5f, y + 46, name, size, ink);
                const auto state = level.RecipeAvailability(i, world.player);
                const char* badge = state.status == CraftStatus::Locked             ? "잠금"
                                    : state.status == CraftStatus::MissingMaterials ? "부족"
                                    : state.status == CraftStatus::InventoryFull    ? "가방"
                                    : state.status == CraftStatus::StationRequired  ? "조리대"
                                    : state.Ready()                                 ? "가능"
                                                                                    : "오류";
                Label(x + 18, y + 59, badge, 10, state.Ready() ? Color{.27f, .38f, .12f} : ink);
                ++visible;
            }

            Card(220, 398, 396, 2, {.48f, .31f, .16f}, 1);
            if (level.selectedRecipe >= 0 && level.selectedRecipe < int(CraftingSystem::Recipes().size()))
            {
                const auto& recipe = CraftingSystem::Recipes()[level.selectedRecipe];
                const auto availability = level.RecipeAvailability(level.selectedRecipe, world.player);
                const bool available = availability.Ready();
                Label(220, 430, HarvestableObject::Name(recipe.output), 22, ink);
                int descriptionSize = 14;
                while (descriptionSize > 8 && text::Measure(recipe.description, descriptionSize) > 396)
                {
                    --descriptionSize;
                }
                Label(220, 455, recipe.description, descriptionSize, ink);
                Label(220, 558, "제작 재료  (보유 / 필요)", 14, ink);
                int column = 0;
                for (const auto& ingredient : recipe.Ingredients())
                {
                    if (ingredient.count == 0)
                    {
                        continue;
                    }
                    const float x = 220.f + column++ * 100;
                    const int owned = level.inventory.Count(ingredient.item);
                    ItemIcon(x,
                             569,
                             ingredient.item,
                             true,
                             minimapMarkers,
                             woodItemUI,
                             .75f,
                             0,
                             0,
                             0,
                             resinItemUI,
                             gatherItemUI,
                             craftItemUI,
                             foodItemUI);
                    const std::string material = std::string(HarvestableObject::Name(ingredient.item)) + " " +
                                                 std::to_string(owned) + "/" +
                                                 std::to_string(ingredient.count);
                    int materialSize = 13;
                    while (materialSize > 7 && text::Measure(material, materialSize) > 96)
                    {
                        --materialSize;
                    }
                    Label(x,
                          523,
                          material,
                          materialSize,
                          owned >= ingredient.count ? ink : Color{.7f, .18f, .12f});
                }
                const std::string status = CraftingSystem::StatusText(availability);
                int statusSize = 12;
                while (statusSize > 1 && text::Measure(status, statusSize) > 244)
                {
                    --statusSize;
                }
                Label(220, 538, status, statusSize, ink);
                Label(220,
                      563,
                      available ? "만들기를 누르면 1개 제작" : "재료 수량과 조건을 확인하세요",
                      12,
                      ink);
                ParchmentFrame(inventoryUI,
                               InventoryUILayout::CatalogMakeLeft,
                               InventoryUILayout::CatalogMakeTop,
                               160,
                               38);
                Label(526, 559, "만들기", 20, available ? ink : Color{.55f, .47f, .36f});
            }
            else
            {
                Label(220, 436, "위의 아이템을 선택하세요.", 20, ink);
                Label(220, 467, "소개와 제작 재료를 확인할 수 있습니다.", 16, ink);
            }
        }
        if (level.craftingOpen && !level.craftingCatalog && level.selectedRecipe >= 0 &&
            level.selectedRecipe < int(CraftingSystem::Recipes().size()))
        {
            const auto& recipe = CraftingSystem::Recipes()[level.selectedRecipe];
            const auto availability = level.RecipeAvailability(level.selectedRecipe, world.player);
            const bool available = availability.Ready();
            Art(craftingUI,
                InventoryUILayout::DetailLeft,
                InventoryUILayout::DetailTop,
                InventoryUILayout::DetailWidth,
                InventoryUILayout::DetailHeight,
                .45f,
                0,
                .94f,
                1);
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
            ItemIcon(291,
                     306,
                     recipe.output,
                     true,
                     minimapMarkers,
                     woodItemUI,
                     1.4f,
                     spriteWorld.HomeTexture(),
                     0,
                     0,
                     resinItemUI,
                     gatherItemUI,
                     craftItemUI,
                     foodItemUI);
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
                ItemIcon(contentLeft,
                         y - 14,
                         ingredient.item,
                         true,
                         minimapMarkers,
                         woodItemUI,
                         .75f,
                         0,
                         0,
                         0,
                         resinItemUI,
                         gatherItemUI,
                         craftItemUI,
                         foodItemUI);
                Label(contentLeft + 37,
                      y + 5,
                      std::string(HarvestableObject::Name(ingredient.item)) + " " + std::to_string(owned) +
                          "/" + std::to_string(ingredient.count),
                      16,
                      owned >= ingredient.count ? ink : Color{.7f, .18f, .12f});
            }
            fittedLabel(501, CraftingSystem::StatusText(availability), 14);
            Card(InventoryUILayout::MakeLeft,
                 InventoryUILayout::MakeTop,
                 InventoryUILayout::MakeWidth,
                 InventoryUILayout::MakeHeight,
                 available ? Color{.46f, .55f, .23f} : Color{.52f, .46f, .35f},
                 1);
            Label(InventoryUILayout::MakeLeft +
                      (InventoryUILayout::MakeWidth - text::Measure("만들기", 20)) * .5f,
                  InventoryUILayout::MakeTop + (InventoryUILayout::MakeHeight + 20) * .5f,
                  "만들기",
                  20,
                  available ? Color{1, .96f, .8f} : Color{.82f, .77f, .65f});
            fittedLabel(566, "C / ESC 닫기 · 이동 가능", 12);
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
            Label(244, 264, "보관함", 24, {.25f, .15f, .08f});
            Label(220, 294, "내 가방", 17, {.25f, .15f, .08f});
            Label(540, 294, "보관함 · 12칸 · 신선도 감소 1/2", 15, {.25f, .15f, .08f});
            const auto drawStorageSlot = [&](const ItemSlot& slot, float x, float y, bool worn)
            {
                ParchmentFrame(inventoryUI, x, y, 44, 44);
                ItemIcon(x + 7,
                         y + 3,
                         slot.item,
                         slot.count > 0,
                         minimapMarkers,
                         woodItemUI,
                         .9f,
                         spriteWorld.HomeTexture(),
                         roastedBananaUI,
                         roastedCoconutUI,
                         resinItemUI,
                         gatherItemUI,
                         craftItemUI,
                         foodItemUI);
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
                  "E / ESC 닫기 · 멀어지면 닫힙니다 · 시간은 계속 흐릅니다",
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
    if (!world.paused && !level.intro.Active() && !level.openStorage)
    {
        if (IsFacilityKit(level.pendingPlacement))
        {
            Label(220,
                  582,
                  level.placementValid ? "설치 가능 · 땅 클릭 확정 / ESC 취소"
                                       : "설치 불가 · 마을 빈 땅·거리·통로 확인 / ESC 취소",
                  15,
                  {1, .88f, .57f});
        }
        else if (level.NearFacility(world.player, FacilityKind::Storage))
        {
            Label(220, 582, "E 보관함 열기", 15, {1, .88f, .57f});
        }
        else if (level.NearFacility(world.player, FacilityKind::Garden))
        {
            Label(220, 582, "E 텃밭 성장 확인·수확 / 과일 선택: E 섭취 · Shift+E 심기", 15, {1, .95f, .7f});
        }
        else if (level.NearFacility(world.player, FacilityKind::Campfire))
        {
            Label(220,
                  582,
                  "E 냄비 올리기·회수 / 목재 보충 · 음식 E 섭취 / Shift+E 굽기",
                  15,
                  {1, .88f, .57f});
        }
        else if (level.NearFacility(world.player, FacilityKind::DryingRack))
        {
            Label(220, 582, "E 건조대 걸기·회수 / 음식 선택 중에는 Shift+E", 15, {1, .88f, .57f});
        }
        else if (level.NearFacility(world.player, FacilityKind::Cooking))
        {
            Label(220, 582, "E 조리대 사용", 15, {1, .88f, .57f});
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
        else if (boss.progress < 3)
        {
            const Vec3 home = GrizzlyBoss::Home(level.seed);
            const std::string hint = boss.progress == 2  ? "격파 보상 미수령 · 굴 표식에서 E"
                                     : boss.confirmation ? "E 다시 누르기: 동면 방해/전투 시작"
                                                         : "겨울잠 굴 · 겨울에 표식 근처 E 두 번으로 도전";
            Label(350, 190, hint, 15);
            Label(350,
                  211,
                  "위치 X " + std::to_string(int(home.x)) + " / Z " + std::to_string(int(home.z)) +
                      " · 거리 " + std::to_string(int(Distance(world.player, home))),
                  13);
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
              "E / Space / Enter  확인하고 계속 · H  현재 설명 다시 듣기",
              17,
              dialogueInk);
    }
    if (world.paused)
    {
        Card(0, 0, 1280, 800, {.04f, .08f, .06f}, .75f);
        Card(150, 120, 980, 560, {.12f, .2f, .18f}, .98f);
        Label(184, 166, "휴식 · 조작 안내", 28);
        Label(184, 199, "게임이 일시정지되어 있습니다", 16, {.78f, .83f, .73f});
        Label(184, 243, "기본 조작", 21, {.97f, .8f, .46f});
        const char* controls[] = {"WASD / 땅 클릭     이동 / 지정 위치 도착 후 정지",
                                  "Shift                     달리기",
                                  "대상 클릭              꼬리 채집 / 적 공격",
                                  "E                           대화 · 교감 · 줍기 · 의뢰",
                                  "G / F                     주민 선물 / 숲길 의뢰",
                                  "1~7                       아이템 선택 · 음식은 E 섭취",
                                  "Tab / C                  능력치·가방 / 제작창",
                                  "마우스 휠 / Q         확대·축소 / 회복약 사용",
                                  "E·Space·Enter / H   박박사 안내 확인 / 다시 듣기"};
        for (int i = 0; i < 9; ++i)
            Label(184, 278.f + i * 32, controls[i], 16);
        Label(775, 243, "메뉴", 21, {.97f, .8f, .46f});
        Label(775, 280, "ESC  계속하기", 18);
        Label(775, 324, "N  새 지도 (성장·아이템 유지)", 15);
        Label(775, 366, "R  새 게임 (성장·달력·지도 초기화)", 15);
        Label(775, 408, "T  첫 불빛 의뢰 재시작", 15);
        Label(775, 432, "학습 완료 후 / 지도·성장 유지", 13);
        Label(775, 466, "S  현재 게임 저장", 15);
        Label(775, 496, "L  저장한 게임 불러오기", 15);
        Label(775, 526, "Q  종료 (자동 저장 없음)", 15);
#ifndef NDEBUG
        Label(775, 556, "개발: K 의뢰 완료·재료 37개", 13);
#endif
        if (level.noticeTimer > 0)
        {
            int statusSize = 14;
            while (statusSize > 1 && text::Measure(level.notice, statusSize) > 880)
            {
                --statusSize;
            }
            Label(184, 580, level.notice, statusSize, {.97f, .8f, .46f});
        }
        Label(184, 604, "지도: 파랑 목표 · 빨강 적 · 초록 자원 · 노랑 약초·전리품", 15);
        Label(184, 640, "열린 창은 ESC로 먼저 닫습니다. 조작 안내는 이 메뉴에서 확인하세요.", 14);
    }

    if (level.dragSlot >= 0 && !world.paused)
    {
        const auto& slot = level.inventory.At(level.dragSlot);
        ItemIcon(level.dragUIX - 25,
                 level.dragUIY - 25,
                 slot.item,
                 slot.count > 0,
                 minimapMarkers,
                 woodItemUI,
                 50 / 34.f,
                 spriteWorld.HomeTexture(),
                 roastedBananaUI,
                 roastedCoconutUI,
                 resinItemUI,
                 gatherItemUI,
                 craftItemUI,
                 foodItemUI);
        Label(level.dragUIX + 21, level.dragUIY + 25, std::to_string(slot.count), 13);
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_BLEND);
}
} // namespace tutorial
