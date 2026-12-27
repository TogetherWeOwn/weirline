#pragma once

#include "CoreMinimal.h"
#include "Rules/Round.h"

struct FWardPage
{
    FString Title;
    FString Copy;
};

struct FWardVisit
{
    using Stop = Weirline::Ward::Stop;
    using Phase = Weirline::Ward::Phase;
    enum class Input : uint8 { Use, First, Second };
    bool bInside = false;
    bool bDetail = false;
    Stop Place = Stop::Landing;
    Phase Observed = Phase::Dry;
    FVector2D Feet{864.,748.};
    int32 Direction = 4;
    int32 Cel = 0;
    bool bLeft = false;
    bool Moving() const { return !Path.IsEmpty(); }
    void Travel(Stop To);
    bool Advance(double Seconds);
    bool AtTask(Phase Stage) const;
    bool Choice(Phase Stage) const;
    static FVector2D Anchor(Stop Where);

private:
    TArray<FVector2D> Path;
    double Stride = 0.;
};

enum class EWardCue : uint8
{
    Turn, Fill, Cap, Tally, Latch, Paper, Cup, Boot,
    Pressure, Release, Membrane, Shelter, Bench, Strap, Count
};
