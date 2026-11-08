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
    static constexpr int Left = 16, Top = 600, Width = 1248, Height = 195;

    static int SourceLeft(int index)
    {
        const int positions[] = {149, 332, 511, 684, 857, 1026, 1194, 1400, 1560, 1720, 1885};
        return positions[index];
    }

    static int SourceWidth(int index)
    {
        const int widths[] = {157, 152, 146, 147, 145, 142, 142, 146, 145, 145, 145};
        return widths[index];
    }

    static int ItemIndex(int uiIndex)
    {
        return uiIndex < Inventory::PlayerSlots ? uiIndex
                                                : Inventory::EquipmentIndex(uiIndex - Inventory::PlayerSlots);
    }

    static InventoryCellRect Cell(int index, bool panel = false)
    {
        if (panel)
        {
            const bool equipment = index >= Inventory::PlayerSlots;
            const int column = equipment ? index - Inventory::PlayerSlots : index % 4;
            return {530.f + column * 130.f, equipment ? 405.f : 165.f + index / 4 * 110.f, 100, 100};
        }
        return {Left + SourceLeft(index) * (Width / 2172.f),
                Top + 100 * (Height / 340.f),
                SourceWidth(index) * (Width / 2172.f),
                170 * (Height / 340.f)};
    }

    static int Hit(float x, float y, bool panel = false)
    {
        for (int i = 0; i < Inventory::PlayerSlots + Inventory::EquipmentSlots; ++i)
            if (Cell(i, panel).Contains(x, y))
                return i;
        return -1;
    }
};
} // namespace tutorial
