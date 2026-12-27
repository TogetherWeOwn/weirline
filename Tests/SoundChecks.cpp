#include "Soundscape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <vector>

namespace
{
using namespace Weirline::Sound;

void RequireSound(bool Pass, const char* What)
{
    if (!Pass)
    {
        std::cerr << "FAIL " << What << '\n';
        std::exit(1);
    }
}

using Samples = std::vector<float>;

double Energy(const Samples& Data, std::size_t Channel, std::size_t Start = 0)
{
    double Sum = 0;
    for (std::size_t I = Start * 2 + Channel; I < Data.size(); I += 2)
    {
        Sum += Data[I] * Data[I];
    }
    return Sum;
}

Samples Take(Cue Sound, int Rate = 48000, bool Connected = false, bool Split = false)
{
    Soundscape S(Rate);
    Samples Data(Rate * 2);
    S.Render(Data);
    S.Play(Sound);
    if (Connected) S.SetFlow(1);
    if (Split)
    {
        for (auto Remaining = std::span<float>(Data); !Remaining.empty();)
        {
            const auto Chunk = Remaining.first(std::min<std::size_t>(974, Remaining.size()));
            S.Render(Chunk);
            Remaining = Remaining.subspan(Chunk.size());
        }
    }
    else
    {
        S.Render(Data);
    }
    return Data;
}

void Delivery()
{
    Listener Observer;
    RequireSound(Observer.Change(0, Load::Free) == Effect::Quiet, "arrival");
    RequireSound(Observer.Change(1, Load::Carried) == Effect::Lift, "lift");
    RequireSound(Observer.Change(1, Load::Carried) == Effect::Quiet, "duplicate");
    RequireSound(Observer.Change(2, Load::Free) == Effect::SetDown, "release");
    RequireSound(Observer.Change(1, Load::Carried) == Effect::Quiet, "stale");
    RequireSound(Observer.Change(3, Load::Carried) == Effect::Lift, "recovery");
    RequireSound(Observer.Change(4, Load::Connected) == Effect::Engage, "engagement");
    Listener Arriving;
    RequireSound(Arriving.Change(4, Load::Connected) == Effect::Quiet, "late join");
    Listener Interrupted;
    Interrupted.Change(0, Load::Free);
    RequireSound(Interrupted.Change(3, Load::Carried) == Effect::Quiet, "ambiguous gap");
}

void MaterialAndPosition()
{
    const Samples Background = Take({});
    const Samples Walking = Take({Effect::Step});
    const Samples Loaded = Take({Effect::Burdened});
    const Samples Grate = Take({Effect::Burdened, 1, 0, true});
    RequireSound(Loaded != Walking && Grate != Loaded, "foot surface and weight");
    const auto Lift = Take({Effect::Lift});
    const auto Release = Take({Effect::SetDown});
    const auto Starter = Take({Effect::Engage});
    RequireSound(Lift != Release && Starter != Release, "different handling actions");
    for (const Samples* Signal : {&Walking, &Loaded, &Grate, &Lift, &Release, &Starter})
    {
        RequireSound(Energy(*Signal, 0) > 1.25 * Energy(Background, 0), "foreground over ambience");
    }
    const auto Right = Take(Locate(Effect::Lift, 50, 180));
    const auto Left = Take(Locate(Effect::Lift, 50, -180));
    RequireSound(Energy(Right, 1) > Energy(Right, 0) && Energy(Left, 0) > Energy(Left, 1), "listener side");
    RequireSound(Take(Locate(Effect::Step, 3e3, 0)) == Background, "silent at distance");
    for (const int Rate : {16000, 24000, 44100, 48000, 96000})
    {
        const auto Water = Take({}, Rate);
        const auto Running = Take({}, Rate, true);
        RequireSound(Energy(Running, 0, Rate/2) > Energy(Water, 0, Rate/2) * 2, "heard after fitting");
        RequireSound(Take({Effect::Engage}, Rate, true, true) == Take({Effect::Engage}, Rate, true),
                     "independent of buffer boundaries");
    }
}

void Limits()
{
    Soundscape Mix(48000);
    Mix.Play({Effect::Lift, std::numeric_limits<float>::quiet_NaN()});
    std::array<float, 999> Buffer{};
    for (int I = 0; I < 128; ++I)
    {
        Mix.SetFlow(5.f);
        for (int J = 0; J < 5; ++J)
        {
            Mix.Play({Effect::Engage, 7.f, 1.7f});
        }
        Buffer.back() = 1;
        Mix.Render(Buffer);
        RequireSound(Buffer.back() == 0, "odd sample buffer");
        for (const float Value : Buffer)
        {
            RequireSound(std::isfinite(Value) && std::abs(Value) <= .94f, "bounded output");
        }
    }
}
}

int main()
{
    Delivery();
    MaterialAndPosition();
    Limits();
    std::cout << "PASS live changes, surface, weight, stereo, distance, pump, headroom and buffer sizing\n";
}
