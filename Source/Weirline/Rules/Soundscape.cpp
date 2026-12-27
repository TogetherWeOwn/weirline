#include "Soundscape.h"

#include <algorithm>
#include <cmath>

namespace Weirline::Sound
{
namespace
{
constexpr float Turn = 6.28318530718f;

float Bound(float Value, float Min, float Max)
{
    return std::isfinite(Value) ? std::clamp(Value, Min, Max) : 0.f;
}

float Pulse(float T, float Attack, float Fall)
{
    return T <= 0 || T > 12 * Fall ? 0 : std::min(T / Attack, 1.f) * std::exp(-T / Fall);
}

float Ring(float Time, float Hz, float Decay)
{
    return Pulse(Time, .0008f, Decay) * std::sin(Turn * Hz * Time);
}

float Safe(float X)
{
    return .94f * X / std::sqrt(1 + X * X);
}
}

Effect Listener::Change(std::int64_t Revision, Load Phase)
{
    if (Revision <= Last)
    {
        return Effect::Quiet;
    }
    const bool Next = Last >= 0 && Revision - Last == 1;
    Last = Revision;
    if (!Next)
    {
        return Effect::Quiet;
    }
    switch (Phase)
    {
        case Load::Free: return Effect::SetDown;
        case Load::Carried: return Effect::Lift;
        case Load::Connected: return Effect::Engage;
    }
    return Effect::Quiet;
}

Cue Locate(Effect What, double ForwardCm, double RightCm)
{
    const double Range = std::hypot(ForwardCm, RightCm);
    if (!std::isfinite(Range) || Range >= 2800.)
    {
        return {Effect::Quiet, 0, 0};
    }
    const double Level = std::min(1., (2800. - Range) / 400.) / (1. + Range * Range / 480000.);
    return {What, static_cast<float>(Level), static_cast<float>(.93 * RightCm / (Range + 120.))};
}

Soundscape::Soundscape(int SampleRate) : Period(1.f / std::clamp(SampleRate, 16000, 192000)) {}

float Soundscape::Noise::Next()
{
    Seed ^= Seed << 13;
    Seed ^= Seed >> 17;
    Seed ^= Seed << 5;
    return static_cast<float>(Seed >> 8) * (1.f / 8388608.f) - 1.f;
}

float Soundscape::Filter::Follow(float Target, float Amount)
{
    State += std::min(1.f, Amount) * (Target - State);
    return State;
}

void Soundscape::Play(Cue Event)
{
    if (Event.What == Effect::Quiet || !(Event.Level > 0))
    {
        return;
    }
    Event.Level = Bound(Event.Level, 0, 1);
    Event.Pan = Bound(Event.Pan, -.96f, .96f);
    Voice* Active = &Voices.front();
    for (auto& V : Voices)
    {
        if (V.Event.What == Effect::Quiet)
        {
            Active = &V;
            break;
        }
        if (V.Age > Active->Age)
        {
            Active = &V;
        }
    }
    *Active = {};
    Active->Event = Event;
    const bool Foot = Event.What == Effect::Step || Event.What == Effect::Burdened;
    Active->Speed = 1.f + Shuffle.Next() * (Foot ? .095f : .024f);
    if (Foot)
    {
        Active->Force = .935f + .152f * Shuffle.Next();
        Active->Roll = .067f + .029f * Shuffle.Next();
        Active->Drag = .53f + .40f * Shuffle.Next();
        Active->Buckle = std::max(0.f, Shuffle.Next() - .22f);
    }
    Active->Grain.Seed = Shuffle.Seed * 2654435761u;
}

float Soundscape::Voice::Sample(float TimeStep)
{
    const float T = Age;
    Age += TimeStep * Speed;
    const float N = Grain.Next();
    const float Soil = Low.Follow(N, 2880.f * TimeStep);
    const float Dust = N - High.Follow(N, 16100.f * TimeStep);
    switch (Event.What)
    {
        case Effect::Step:
        case Effect::Burdened:
        {
            const bool Heavy = Event.What == Effect::Burdened;
            const float Press = Heavy ? 1.08f : .80f;
            const float Toe = T - Roll;
            const float Rub = Leather.Follow(N, 8500.f * TimeStep) - Soil;
            const float Pad = Sole.Follow(N, 1040.f * TimeStep);
            const float Shoe = .91f * Pad + .36f * Soil + .071f * Rub + .012f * Dust;
            const float Fall = Heavy ? .040f : .034f;
            float Step = Press * Force * Shoe * Pulse(T, .0045f, Fall);
            Step += Press * Force * (.151f * Ring(T, Heavy ? 78.f : 98.f, .028f) +
                    .093f * Ring(T - .003f, 142.f, .014f) + .061f * Rub * Pulse(T, .009f, .046f));
            Step += (.41f * Soil + .138f * Rub + .014f * Dust) * Drag * Pulse(Toe, .016f, .057f);
            Step += (.087f * Rub + .013f * Dust) * Pulse(Toe - .027f * Force, .002f, .019f);
            if (Event.OnGrate)
            {
                Step += Force * (.124f * Ring(T - .003f, 352.f, .046f) + .087f * Ring(T, 467.f, .056f));
                Step += .039f * Ring(T, 1196.f, .021f) + .036f * Ring(Toe, 725.f, .019f);
                Step += .19f * N * (Pulse(T, .0005f, .007f) + Drag * Pulse(Toe, .001f, .006f));
            }
            else
            {
                const float Grit = .155f * Rub + .044f * Dust;
                Step += Grit * Drag * (Pulse(T - .011f * Force, .0007f, .006f)
                        + .67f * Pulse(Toe - .014f, .0005f, .003f)
                        + .83f * Pulse(Toe - .044f * Drag, .0008f, .008f));
            }
            if (Heavy)
            {
                const float Snap = Toe - .028f * Force;
                Step += (.15f * Soil + .025f * Rub + .008f * Dust) * Pulse(Toe, .021f, .081f);
                Step += .016f * Ring(Snap + .009f, 313.f, .019f);
                Step += Buckle * (.086f * N * Pulse(Snap, .0006f, .004f) +
                        .05f * Ring(Snap, 814.f, .008f) + .028f * Ring(Snap, 1973.f, .011f) +
                        .031f * Ring(Snap - .012f, 1387.f, .005f));
            }
            const float Slip = Toe - .021f;
            Step += Drag * (.27f * Pad + .076f * Soil + .022f * Rub) * Pulse(Slip, .038f, .059f);
            if (T > .48f) Event.What = Effect::Quiet;
            return Step;
        }
        case Effect::Lift:
        {
            const float Catch = T - .177f;
            const float ReturnClick = Catch - .031f;
            float S = (.46f * Soil + .03f * Dust) * (Pulse(T, .041f, .089f) + .68f * Pulse(T - .108f, .017f, .06f));
            S += .123f * Ring(T - .013f, 124.f, .028f);
            S += (.6f * Soil + .14f * Dust) * Pulse(Catch, .0006f, .013f);
            S += .106f * Ring(Catch, 305.f, .021f) + .052f * Ring(Catch, 975.f, .016f);
            S += .041f * Ring(Catch, 2231.f, .014f) + .126f * N * Pulse(ReturnClick, .0005f, .006f);
            S += .095f * Ring(ReturnClick, 428.f, .014f) + .047f * Ring(ReturnClick, 1564.f, .008f);
            S += (.25f * Soil + .019f * Dust) * Pulse(ReturnClick - .031f, .028f, .069f);
            if (T > .7f) Event.What = Effect::Quiet;
            return S;
        }
        case Effect::SetDown:
        case Effect::Engage:
        {
            const float Hit = T - .032f;
            float S = (.8f * Soil + .12f * Dust) * Pulse(Hit, .001f, .038f);
            S += .24f * Ring(Hit, 73.f, .074f) + .13f * Ring(Hit, 143.f, .057f);
            S += .055f * Ring(Hit, 513.f, .041f) + .075f * Ring(Hit - .083f, 253.f, .024f);
            S += .52f * Soil * Pulse(Hit - .017f, .004f, .082f);
            S += (.137f * Dust + .38f * Soil) * Pulse(Hit - .083f, .0008f, .012f);
            S += .038f * Ring(Hit - .097f, 1619.f, .017f);
            S += (.27f * Soil + .03f * Dust) * Pulse(Hit - .122f, .018f, .047f);
            S += .037f * Ring(Hit - .141f, 478.f, .017f) + .018f * Ring(Hit - .149f, 1041.f, .009f);
            if (Event.What == Effect::Engage)
            {
                const float Snap = T - .24f;
                S += .26f * N * Pulse(Snap, .001f, .014f) + .13f * Ring(Snap, 462.f, .061f);
                S += .11f * Ring(Snap - .054f, 211.f, .055f);
                const float Kick = T - .327f;
                S += .42f * Soil * Pulse(Kick, .023f, .24f);
                S += .16f * Pulse(Kick, .081f, .235f) * std::sin(Turn * Kick * (34.f + 41.f * Kick));
                S += .092f * (Soil + .29f * Dust) * Pulse(Kick - .253f, .065f, .273f);
            }
            if (T > 1.65f) Event.What = Effect::Quiet;
            return S;
        }
        case Effect::Quiet: return 0;
    }
    return 0;
}

float Soundscape::Bank::Sample(float Time, float TimeStep)
{
    const float N = Wind.Next();
    const float Low = Bass.Follow(N, 610 * TimeStep);
    const float Hiss = Rush.Follow(N, 4700 * TimeStep);
    const float High = N - Reeds.Follow(N, 19800 * TimeStep);
    const float Swell = .54f + .27f * std::sin(Turn * Time * (25.f / 128.f)) +
                       .18f * std::sin(Turn * Time * (7.f / 128.f));
    if (Wind.Next() > 1.f - 3.8f * TimeStep)
    {
        BubbleHz = 380.f + 165.f * Wind.Next();
        Amplitude = .0052f + .0034f * Wind.Next();
        Ripple = 0;
        Bubble = 0;
    }
    float Drop = 0;
    if (Amplitude > 0 && Ripple < .22f)
    {
        Ripple += TimeStep;
        Bubble += TimeStep * Turn * BubbleHz * (1.f + 3.45f * Ripple);
        Drop = Amplitude * std::sin(Bubble) * Pulse(Ripple, .003f, .035f);
    }
    const float Wash = .106f * Low + .031f * Hiss + .003f * High;
    const float Air = .015f * (Hiss - Grit.Follow(Hiss, 2900 * TimeStep));
    return Wash * (.29f + .64f * Swell) + Air * (1.f - Swell) + Drop;
}

void Soundscape::SetFlow(float Proximity)
{
    Goal = Bound(Proximity, 0, 1);
}

float Soundscape::Pump(float Dt)
{
    const float Scale = Flow.Follow(Goal, 4.f * Dt);
    if (Scale < .00001f)
    {
        Flow.State = 0;
        return 0;
    }
    const float N = Drive.Next();
    const float Rattle = Housing.Follow(N, 1900.f * Dt);
    const float Hiss = Spray.Follow(N, 6900.f * Dt) - Rattle;
    Rotation += (29.3f + Rattle * 1.6f) * Dt;
    if (Rotation >= 1.f) Rotation -= 1.f;
    const float Phase = Rotation * Turn;
    const float Pressure = .035f * std::sin(Phase * 2.f) + .021f * std::sin(Phase * 5.f);
    return Scale * (Pressure + .133f * Rattle + .036f * Hiss * (1.f + .43f * std::sin(Phase)));
}

void Soundscape::Render(std::span<float> Stereo)
{
    if (Stereo.size() % 2) Stereo.back() = 0;
    for (std::size_t I = 0; I + 1 < Stereo.size(); I += 2)
    {
        const float Time = static_cast<float>(Age);
        const float Water = Canal.Sample(Time, Period);
        const float Air = Drain.Sample(Time + 1.6f, Period);
        const float Motor = Pump(Period);
        float Left = Water + .46f * Air + Motor;
        float Right = .56f * Water + .9f * Air + Motor;
        for (auto& V : Voices)
        {
            if (V.Event.What == Effect::Quiet) continue;
            const float S = V.Sample(Period) * V.Event.Level;
            Left += S * (1.f - std::max(0.f, V.Event.Pan));
            Right += S * (1.f + std::min(0.f, V.Event.Pan));
        }
        Fader = std::min(1.f, Fader + 6.f * Period);
        Stereo[I] = Fader * Safe(Left);
        Stereo[I + 1] = Fader * Safe(Right);
        Age += Period;
        if (Age >= 128.) Age -= 128.;
    }
}
}
