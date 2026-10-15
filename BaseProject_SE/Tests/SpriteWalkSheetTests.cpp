#include "../SimpleGame/SpriteWalkSheet.h"
#include <cassert>

static_assert(tutorial::WalkClipForCell(5) == 3, "Bear must use bear sheet");
static_assert(tutorial::WalkClipForCell(6) == 4, "Fox must use fox sheet");
static_assert(tutorial::WalkClipForCell(8) == 6, "Human boy/enemy must use hunter sheet");
static_assert(tutorial::WalkClipForCell(9) == 7, "Civilian must use traveler sheet");
static_assert(tutorial::WalkClipForCell(10) == 0, "Scenery must not animate");
static_assert(tutorial::WalkClipForCell(16) == 8, "Monkey player must use monkey sheet");
static_assert(tutorial::WalkClipForCell(0) == 1, "Giraffe resident must retain giraffe sheet");

int main()
{
    std::array<tutorial::WalkFrameRegion, 8> idleBoxes;
    for (int i = 0; i < 8; ++i)
    {
        const int ox = (i % 4) * 20, oy = (i / 4) * 20;
        idleBoxes[i] = {ox + 3, oy + 2, ox + 15, oy + (i < 4 ? 18 : 15) - i % 2};
    }
    const auto authoredIdle = idleBoxes;
    tutorial::AlignIdleSheet(idleBoxes, 80, 40);
    for (int i = 0; i < 8; ++i)
    {
        assert(idleBoxes[i].bottom == authoredIdle[i].bottom);
        assert(idleBoxes[i].bottom - idleBoxes[i].top == (i < 4 ? 16 : 13));
    }
    assert(tutorial::IdleSheetFrame(.1f, 1.f) == 0);
    assert(tutorial::IdleSheetFrame(.2f, 1.f) == 1);
    assert(tutorial::IdleSheetFrame(.4f, 1.f) == 2);
    assert(tutorial::IdleSheetFrame(.6f, 1.f) == 3);
    assert(tutorial::IdleSheetFrame(.8f, 1.f) == 0);
    const float npcPhase = tutorial::AdvanceNpcWalk(0, .003f, .1f, 1.65f, true);
    assert(std::abs(npcPhase - .9424778f) < .0001f);
    assert(tutorial::WalkSheetFrame(tutorial::AdvanceNpcWalk(npcPhase, .003f, .1f, 1.65f, true), 1.f) == 1);
    assert(tutorial::AdvanceNpcWalk(1, .003f, .1f, 1.65f, false) == 1);
    assert(tutorial::AdvanceNpcWalk(1, 0, 0, 1.65f, true) == 1);
    assert(tutorial::AdvanceNpcWalk(1, 4, .1f, 1.65f, true) == 1);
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
