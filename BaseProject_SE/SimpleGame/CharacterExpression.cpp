#include "stdafx.h"
#include "CharacterExpression.h"
#include <algorithm>
#include <cmath>

namespace tutorial
{
double CharacterExpression::RandomInterval()
{
    random ^= random << 13;
    random ^= random >> 17;
    random ^= random << 5;
    return 2.4 + (random & 0xffff) / 65535.0 * 2.2;
}

void CharacterExpression::Update(double time,
                                 unsigned sceneRevision,
                                 bool paused,
                                 bool dead,
                                 bool hurt,
                                 bool happy)
{
    if (!std::isfinite(time))
    {
        return;
    }
    const double dt = time - lastTime;
    const bool reset = lastTime < 0 || sceneRevision != revision || dt < 0 || (!paused && dt > .5);
    if (reset)
    {
        clock = 0;
        blinkStart = -1;
        blink = 0;
        random = 0x793a5bc1 ^ (sceneRevision * 2654435761u);
        if (!random)
        {
            random = 1;
        }
        nextBlink = RandomInterval();
    }
    else if (!paused)
    {
        clock += std::max(0.0, dt);
    }
    const auto nextFace = dead    ? CharacterFace::Death
                          : hurt  ? CharacterFace::Hit
                          : happy ? CharacterFace::Happy
                                  : CharacterFace::Neutral;
    const bool wasCritical = face == CharacterFace::Death || face == CharacterFace::Hit;
    face = nextFace;
    if (dead || hurt)
    {
        blink = 0;
        blinkStart = -1;
        nextBlink = clock + 2.4;
    }
    else
    {
        if (wasCritical)
        {
            nextBlink = clock + RandomInterval();
        }
        if (!paused && blinkStart < 0 && clock >= nextBlink)
        {
            blinkStart = clock;
        }
        if (blinkStart >= 0)
        {
            const double age = clock - blinkStart;
            if (age >= .17)
            {
                blinkStart = -1;
                blink = 0;
                nextBlink = clock + RandomInterval();
            }
            else
            {
                const float phase = float(age < .06 ? age / .06 : age < .09 ? 1 : (.17 - age) / .08);
                const float t = std::max(0.f, std::min(1.f, phase));
                blink = t * t * (3 - 2 * t);
            }
        }
    }
    lastTime = time;
    revision = sceneRevision;
}
} // namespace tutorial
