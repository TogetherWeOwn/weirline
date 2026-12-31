#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace Weirline::Sound
{
enum class Effect : std::uint8_t { Quiet, Step, Burdened, Lift, SetDown, Engage };
enum class Load : std::uint8_t { Free, Carried, Connected };

struct Cue
{
    Effect What = Effect::Quiet;
    float Level = 1;
    float Pan = 0;
    bool OnGrate = false;
};

struct Listener
{
    std::int64_t Last = -1;
    Effect Change(std::int64_t Revision, Load Phase);
};

Cue Locate(Effect What, double ForwardCm, double RightCm);

class Soundscape
{
public:
    explicit Soundscape(int SampleRate);
    void Play(Cue Event);
    void SetFlow(float Proximity);
    void Render(std::span<float> Stereo);

private:
    struct Noise
    {
        std::uint32_t Seed;
        float Next();
    };

    struct Filter
    {
        float State = 0;
        float Follow(float Target, float Amount);
    };

    struct Voice
    {
        Cue Event;
        Noise Grain{};
        Filter Low;
        Filter High;
        Filter Leather;
        Filter Sole;
        float Age = 0;
        float Force = 1;
        float Roll = .06f;
        float Drag = .5f;
        float Buckle = 0;
        float Speed = 1;
        float Sample(float Period);
    };

    struct Bank
    {
        Noise Wind;
        Filter Bass;
        Filter Rush;
        Filter Reeds;
        Filter Grit;
        float Ripple = 0;
        float Bubble = 0;
        float BubbleHz = 0;
        float Amplitude = 0;
        float Sample(float Time, float Period);
    };

    float Pump(float Period);
    std::array<Voice, 16> Voices{};
    Noise Shuffle{284917u};
    Noise Drive{753345u};
    Bank Canal{{10803u}, {}, {}, {}, {}};
    Bank Drain{{43345u}, {}, {}, {}, {}};
    Filter Flow;
    Filter Housing;
    Filter Spray;
    float Goal = 0;
    float Rotation = 0;
    double Age = 0;
    float Fader = 0;
    float Period;
};
}
