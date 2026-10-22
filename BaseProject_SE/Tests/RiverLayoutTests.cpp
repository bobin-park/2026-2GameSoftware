#include "../SimpleGame/RiverLayout.h"
#include <cassert>

int main()
{
    using namespace tutorial;
    unsigned char cells[9] = {0, 0, 0, 0, 2, 0, 0, 0, 0};
    assert(RiverShoreMask(cells, 3, 1, 1) == 15);
    cells[1] = 2;
    assert(RiverShoreMask(cells, 3, 1, 1) == 14);
    assert(RiverShoreMask(cells, 3, 1, 0) == 10);
    assert(RiverShoreMask(cells, 3, 0, 0) == 0);
    assert(RiverShoreMask(nullptr, 3, 1, 1) == 0);
    std::vector<unsigned char> pixels(40 * 40 * 4, 0);
    for (int part = 0; part < 16; ++part)
    {
        for (int y = (part / 4) * 10 + 2; y < (part / 4) * 10 + 8; ++y)
        {
            for (int x = (part % 4) * 10 + 1; x < (part % 4) * 10 + 9; ++x)
            {
                pixels[(y * 40 + x) * 4 + 3] = 255;
            }
        }
    }
    std::array<float, 64> rects{};
    assert(MeasureRiverBanks(pixels, 40, 40, rects));
    assert(rects[0] > 0 && rects[2] > 0);
    assert(rects[60] + rects[62] < 1);
    assert(!MeasureRiverBanks({}, 40, 40, rects));
}
