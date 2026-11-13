#pragma once
#include "HarvestableObject.h"

namespace tutorial
{
struct InventoryCellRect
{
    float x, y, width, height;

    bool Contains(float px, float py) const
    {
        return px >= x && py >= y && px < x + width && py < y + height;
    }
};

struct InventoryBarLayout
{
    static constexpr int Width = 920, Height = 100;
    static constexpr int Left = (1280 - Width) / 2, Top = 795 - Height;
    static constexpr int AtlasWidth = 2172, AtlasHeight = 724;
    static constexpr int CropLeft = 95, CropRight = 2080, CropTop = 254, CropBottom = 470;
    static constexpr int SlotTop = 278, SlotBottom = 446;
    static constexpr float PanelRowStep = 92.f;

    static InventoryCellRect BarBounds()
    {
        return {float(Left), float(Top), float(Width), float(Height)};
    }

    static int VisibleSlots(bool panel, bool expanded)
    {
        return (panel && expanded ? Inventory::BagSlots : Inventory::PlayerSlots) + Inventory::EquipmentSlots;
    }

    static InventoryCellRect PanelBounds(bool expanded)
    {
        constexpr float width = 1032.f;
        const float height = 332.f + (expanded ? PanelRowStep : 0.f);
        return {(1280.f - width) * .5f, (800.f - height) * .5f, width, height};
    }

    static int SourceLeft(int index)
    {
        if (index >= 11)
            index -= 11;
        const int positions[] = {126, 314, 493, 670, 849, 1025, 1201, 1393, 1570, 1739, 1907};
        return positions[index];
    }

    static int SourceWidth(int index)
    {
        if (index >= 11)
            index -= 11;
        const int widths[] = {166, 157, 155, 157, 155, 154, 156, 156, 148, 146, 148};
        return widths[index];
    }

    static int ItemIndex(int uiIndex)
    {
        if (uiIndex >= 11)
            return uiIndex - 4;
        return uiIndex < Inventory::PlayerSlots ? uiIndex
                                                : Inventory::EquipmentIndex(uiIndex - Inventory::PlayerSlots);
    }

    static bool IsEquipment(int index)
    {
        return index >= 7 && index < 11;
    }

    static InventoryCellRect Cell(int index, bool panel = false, bool expanded = false)
    {
        if (index < 0 || index >= VisibleSlots(panel, expanded))
        {
            return {};
        }
        if (panel)
        {
            const auto bounds = PanelBounds(expanded);
            if (IsEquipment(index))
            {
                const int column = index - Inventory::PlayerSlots;
                return {bounds.x + 402.f + column * 128.f,
                        bounds.y + 207.f + (expanded ? PanelRowStep : 0.f), 82.f, 82.f};
            }
            const int slot = ItemIndex(index);
            return {bounds.x + 301.f + slot % 7 * 96.f,
                    bounds.y + 75.f + slot / 7 * PanelRowStep, 82.f, 82.f};
        }
        const float sx = float(Width) / (CropRight - CropLeft);
        const float sy = float(Height) / (CropBottom - CropTop);
        return {Left + (SourceLeft(index) - CropLeft) * sx,
                Top + (SlotTop - CropTop) * sy,
                SourceWidth(index) * sx,
                (SlotBottom - SlotTop) * sy};
    }

    static int Hit(float x, float y, bool panel = false, bool expanded = false)
    {
        for (int i = 0; i < VisibleSlots(panel, expanded); ++i)
            if (Cell(i, panel, expanded).Contains(x, y))
                return i;
        return -1;
    }
};
} // namespace tutorial
