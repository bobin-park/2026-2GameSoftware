#pragma once
#include <cstdint>

namespace tutorial
{
enum class CharacterFace
{
    Neutral,
    Happy,
    Hit,
    Death
};

// Cosmetic only. Game success/failure is supplied by resolved gameplay state.
class CharacterExpression
{
public:
    static constexpr unsigned FaceMaterial = 2;
    void Update(double time, unsigned revision, bool paused, bool dead, bool hurt, bool happy);

    CharacterFace Face() const
    {
        return face;
    }

    float Blink() const
    {
        return blink;
    }

private:
    double RandomInterval();
    double lastTime = -1, clock = 0, nextBlink = 3, blinkStart = -1;
    unsigned revision = 0;
    std::uint32_t random = 0x793a5bc1;
    CharacterFace face = CharacterFace::Neutral;
    float blink = 0;
};
} // namespace tutorial
