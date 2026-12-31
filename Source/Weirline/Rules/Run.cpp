#include "Run.h"

#include <algorithm>
#include <cmath>

namespace Weirline
{
bool InYard(Point P)
{
    return P.X >= -1500 && P.X <= 1500 && P.Y >= -920 && P.Y <= 920;
}

bool InReach(Point A, Point B)
{
    if (!InYard(A) || !InYard(B))
    {
        return false;
    }
    const auto DX = A.X - B.X;
    const auto DY = A.Y - B.Y;
    return DX * DX + DY * DY <= ReachCm * ReachCm;
}

bool Carries(const State& Current, Player Who)
{
    const auto* Transit = std::get_if<InTransit>(&Current.Cargo);
    return Transit && Transit->Carrier == Who;
}

int Speed(bool Carrying, bool Sprinting, Pace Mode)
{
    if (!Sprinting)
    {
        return WalkSpeed;
    }
    return Mode == Pace::Legacy && Carrying ? CarrySprintSpeed : SprintSpeed;
}

void Breath::Advance(double Seconds, Pace Mode, bool Carrying, bool Moving, bool SprintHeld, bool CanSprint)
{
    if (!Timed(Mode) || !std::isfinite(Seconds) || Seconds <= 0.) return;
    if (Moving && SprintHeld && CanSprint && !Resting)
    {
        const double Duration = Carrying && Mode == Pace::Short ? 1.7 : 4.8;
        Energy -= Seconds / Duration;
        Coast = .35;
        if (Energy <= 1.e-7)
        {
            Energy = 0.;
            Resting = true;
        }
        return;
    }

    const double Delay = std::min(Coast, Seconds);
    Coast -= Delay;
    Energy = std::min(1., Energy + (Seconds - Delay) / 4.5);
    if (!SprintHeld && Energy >= .25) Resting = false;
}

std::uint8_t Breath::Percent() const
{
    return static_cast<std::uint8_t>(std::round(100. * Energy));
}

void Run::Commit(Motor Next)
{
    Current.Cargo = Next;
    ++Current.Version.Value;
}

Result Run::Apply(Player Who, Point Here, Request Order)
{
    if (Who.Id < 0 || !InYard(Here))
    {
        return Result::Invalid;
    }
    if (Order.Seen != Current.Version)
    {
        return Result::Stale;
    }
    if (std::holds_alternative<Installed>(Current.Cargo))
    {
        return Result::Complete;
    }

    switch (Order.Intent)
    {
    case Action::Take:
    {
        const auto* RestingMotor = std::get_if<AtRest>(&Current.Cargo);
        if (!RestingMotor)
        {
            return Result::Occupied;
        }
        if (!InReach(Here, RestingMotor->Where))
        {
            return Result::OutOfReach;
        }
        Commit(InTransit{Who, RestingMotor->Where});
        return Result::Applied;
    }
    case Action::Drop:
        if (!Carries(Current, Who))
        {
            return Result::NotCarrier;
        }
        Commit(AtRest{Here});
        return Result::Applied;
    case Action::Install:
        if (!Carries(Current, Who))
        {
            return Result::NotCarrier;
        }
        if (!InReach(Here, Pump))
        {
            return Result::OutOfReach;
        }
        Commit(Installed{Who});
        return Result::Applied;
    }
    return Result::Invalid;
}

bool Run::Release(Player Who, Point LastKnown)
{
    if (!Carries(Current, Who))
    {
        return false;
    }
    const auto Origin = std::get<InTransit>(Current.Cargo).Origin;
    Commit(AtRest{InYard(LastKnown) ? LastKnown : Origin});
    return true;
}
}
