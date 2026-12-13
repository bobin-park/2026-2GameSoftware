#include "../SimpleGame/SurvivalComponent.h"
#include <cassert>
#include <limits>

int main()
{
    using namespace tutorial;
    SurvivalComponent whole, stepped;
    assert(whole.Update(480, 100) == 0);
    assert(whole.Fullness() == 40);
    const int wholeDamage = whole.Update(263, 100);
    int steppedDamage = 0;
    for (int i = 0; i < 7430; ++i)
    {
        steppedDamage += stepped.Update(.1, 100 - steppedDamage);
    }
    assert(wholeDamage == steppedDamage && wholeDamage == 5);
    SurvivalComponent simultaneous;
    assert(simultaneous.Update(739, 100) == 0);
    assert(simultaneous.Update(20, 100, false, 100, true) == 0);
    assert(simultaneous.Update(19, 100) == 0);
    assert(simultaneous.Update(1, 100) == 5);
    SurvivalComponent fed;
    assert(fed.Update(10, 95, false, 100) == -5);
    whole.Feed(55);
    assert(whole.Fullness() == 62.125);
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
