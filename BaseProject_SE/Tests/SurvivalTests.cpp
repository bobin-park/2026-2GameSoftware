#include "../SimpleGame/SurvivalComponent.h"
#include <cassert>
#include <limits>

int main()
{
    using namespace tutorial;
    SurvivalComponent whole, stepped;
    assert(whole.Update(600, 100) == 0);
    assert(whole.Fullness() > 9.99 && whole.Fullness() < 10.01);
    const int wholeDamage = whole.Update(70, 100);
    int steppedDamage = 0;
    for (int i = 0; i < 6700; ++i)
    {
        steppedDamage += stepped.Update(.1, 100 - steppedDamage);
    }
    assert(wholeDamage == steppedDamage && wholeDamage == 3);
    whole.Feed(55);
    assert(whole.Fullness() == 55);
    whole.Feed(500);
    assert(whole.Fullness() == 100);
    assert(whole.Update(0, 100) == 0 && whole.Fullness() == 100);
    assert(whole.Update(std::numeric_limits<double>::infinity(), 100) == 0);
    assert(whole.Update(100, 0) == 0 && whole.Fullness() == 100);
    whole.Feed(-10);
    assert(whole.Fullness() == 100);
    whole.Update(1000, 1);
    whole.Reset();
    assert(whole.Fullness() == 100);
}
