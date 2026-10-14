#include "../SimpleGame/SpriteWalkSheet.h"
#include <cassert>

int main()
{
    assert(tutorial::AdvanceWalkSheet(1.f, 0, 2.5f) == 1.f);
    assert(tutorial::AdvanceWalkSheet(1.f, 5.f, 2.5f) == 1.f);
    assert(std::abs(tutorial::AdvanceWalkSheet(0, .625f, 2.5f) - 1.5707963f) < .0001f);
    assert(tutorial::AdvanceWalkSheet(6.f, .625f, 2.5f) < 6.2831853f);
    std::vector<unsigned char> image(80 * 40 * 4, 0);
    for (int row = 0; row < 2; ++row)
        for (int col = 0; col < 4; ++col)
            for (int y = row * 20 + 3; y < row * 20 + 18; ++y)
                for (int x = col * 20 + 5; x < col * 20 + 15; ++x)
                    image[(y * 80 + x) * 4 + 3] = 255;
    std::array<tutorial::WalkFrameRegion, 8> frames;
    assert(tutorial::MeasureWalkSheet(image, 80, 40, frames));
    assert(frames[0].left == 5 && frames[0].bottom == 18);
    assert(frames[7].left == 65 && frames[7].bottom == 38);
    assert(!tutorial::MeasureWalkSheet({}, 80, 40, frames));
    image.assign(image.size(), 0);
    assert(!tutorial::MeasureWalkSheet(image, 80, 40, frames));
    assert(tutorial::WalkSheetFrame(0, 1.f) == 0);
    assert(tutorial::WalkSheetFrame(0, -.5f) == 8);
    assert(tutorial::WalkSheetFrame(0, 3.f) == 4);
    assert(tutorial::WalkSheetFrame(0, -2.f) == 12);
    assert(tutorial::WalkSheetFrame(1.7f, 1.f) == 1);
}
