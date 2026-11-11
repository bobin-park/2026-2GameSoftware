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
    static constexpr int Width = 1000, Height = 156;
    static constexpr int Left = (1280 - Width) / 2, Top = 795 - Height;
    static constexpr int ExtraRowStep = 88;
    static constexpr float PanelRowStep = 92.f;

    static InventoryCellRect PanelBounds(bool expanded)
    {
        return {124.f, 115.f, 1032.f, 332.f + (expanded ? PanelRowStep : 0.f)};
    }

    static int SourceLeft(int index)
    {
        if (index >= 11)
            index -= 11;
        const int positions[] = {149, 332, 511, 684, 857, 1026, 1194, 1400, 1560, 1720, 1885};
        return positions[index];
    }

    static int SourceWidth(int index)
    {
        if (index >= 11)
            index -= 11;
        const int widths[] = {157, 152, 146, 147, 145, 142, 142, 146, 145, 145, 145};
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
        if (panel)
        {
            if (IsEquipment(index))
            {
                const int column = index - Inventory::PlayerSlots;
                return {526.f + column * 128.f, 322.f + (expanded ? PanelRowStep : 0.f), 82.f, 82.f};
            }
            const int slot = ItemIndex(index);
            return {425.f + slot % 7 * 96.f, 190.f + slot / 7 * PanelRowStep, 82.f, 82.f};
        }
        return {Left + SourceLeft(index) * (Width / 2172.f),
                Top + 100 * (Height / 340.f) - (index >= 11 ? ExtraRowStep : 0),
                SourceWidth(index) * (Width / 2172.f),
                170 * (Height / 340.f)};
    }

    static int Hit(float x, float y, bool panel = false, bool expanded = false)
    {
        for (int i = 0; i < (expanded ? 17 : 11); ++i)
            if (Cell(i, panel, expanded).Contains(x, y))
                return i;
        return -1;
    }
};
} // namespace tutorial
