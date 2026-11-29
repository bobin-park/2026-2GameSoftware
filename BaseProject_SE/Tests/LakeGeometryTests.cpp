#include "../SimpleGame/LakeGeometry.h"
#include <cassert>
#include <cmath>
using namespace tutorial;

int main()
{
    LakeGeometry::Cells cells{};
    assert(LakeGeometry::Build(cells, 42).empty());
    cells[12 * GeneratedWorld::Side + 12] = 2;
    const auto original = cells;
    assert(LakeGeometry::Field(cells, 42, 0, 0) > 0);
    assert(LakeGeometry::Field(cells, 42, 1.95f, 1.95f) < 0);
    const auto a = LakeGeometry::Build(cells, 42);
    const auto b = LakeGeometry::Build(cells, 42);
    const auto c = LakeGeometry::Build(cells, 43);
    assert(!a.empty() && a.size() % 3 == 0 && a.size() == b.size());
    assert(cells == original);
    bool water = false, bank = false, changed = a.size() != c.size();
    bool moss = false;
    bool exposedSoil = false;
    for (size_t i = 0; i < a.size(); ++i)
    {
        const auto& v = a[i];
        assert(v.position.x == b[i].position.x && v.position.y == b[i].position.y &&
               v.position.z == b[i].position.z);
        assert(std::isfinite(v.position.x) && std::isfinite(v.position.y) && std::isfinite(v.position.z));
        assert(std::abs(v.position.x) <= 2.5f && std::abs(v.position.z) <= 2.5f);
        assert(v.normal.y > 0);
        if (v.color.b > v.color.r)
        {
            water = true;
            assert(std::abs(v.position.x) < 2 && std::abs(v.position.z) < 2);
            assert(v.position.y < -.06f);
        }
        else
        {
            bank = true;
            moss |= v.color.g > v.color.r + .06f;
            exposedSoil |= v.color.r > v.color.g;
        }
        if (i < c.size() && (v.position.x != c[i].position.x || v.position.z != c[i].position.z))
            changed = true;
    }
    assert(water && bank && changed && moss && exposedSoil);
    cells[0] = 2;
    assert(!LakeGeometry::Build(cells, 42).empty());
}
