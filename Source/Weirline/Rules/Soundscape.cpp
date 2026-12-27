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

float Pulse(float T, float Rise, float Fall)
{
    return T <= 0 || T > 12 * Fall ? 0 : std::min(T / Rise, 1.f) * std::exp(-T / Fall);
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
    Active->Grain.Seed = Shuffle.Seed;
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
            const float Heel = Heavy ? 74.f : 98.f;
            const float Thud = std::sin(Turn * (Heel + 68.f * std::exp(-52.f * T)) * T);
            const float Scuff = Pulse(T, .004f, .029f) + .57f * Pulse(T - .064f, .013f, .037f);
            float Step = (.53f * Soil + .049f * Dust) * Scuff;
            Step += (Heavy ? .235f : .162f) * Thud * Pulse(T, .0028f, .033f);
            Step += .043f * Ring(T - .02f, 182.f, .022f);
            if (Event.OnGrate)
            {
                Step += .133f * Ring(T - .003f, 365.f, .039f) + .057f * Ring(T, 984.f, .063f);
                Step += .026f * Ring(T - .046f, 2021.f, .027f);
            }
            if (Heavy)
            {
                Step += .072f * (Soil + .4f * Dust) * Pulse(T - .084f, .017f, .077f);
                Step += .041f * Ring(T - .093f, 1054.f, .026f) + .026f * Ring(T - .108f, 1786.f, .032f);
            }
            if (T > .48f) Event.What = Effect::Quiet;
            return Step;
        }
        case Effect::Lift:
        {
            const float Catch = T - .19f;
            float S = (.42f * Soil + .057f * Dust) * (Pulse(T, .053f, .089f) + .52f * Pulse(T - .108f, .017f, .06f));
            S += .145f * Ring(T - .013f, 124.f, .04f);
            S += .132f * Ring(Catch, 519.f, .043f) + .069f * Ring(Catch, 1614.f, .029f);
            S += .09f * Ring(Catch - .028f, 781.f, .039f) + .13f * N * Pulse(Catch, .001f, .009f);
            if (T > .7f) Event.What = Effect::Quiet;
            return S;
        }
        case Effect::SetDown:
        case Effect::Engage:
        {
            const float Hit = T - .032f;
            float S = (.8f * Soil + .12f * Dust) * Pulse(Hit, .001f, .038f);
            S += .24f * Ring(Hit, 73.f, .074f) + .13f * Ring(Hit, 143.f, .057f);
            S += .086f * Ring(Hit, 513.f, .099f) + .077f * Ring(Hit - .093f, 253.f, .045f);
            S += .043f * Ring(Hit - .097f, 1619.f, .067f);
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
