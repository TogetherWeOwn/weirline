#include "Run.h"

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

int Speed(bool Carrying, bool Sprinting, bool Burden)
{
    if (!Sprinting)
    {
        return WalkSpeed;
    }
    return Burden && Carrying ? CarrySprintSpeed : SprintSpeed;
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
        const auto* Site = std::get_if<AtRest>(&Current.Cargo);
        if (!Site)
        {
            return Result::Occupied;
        }
        if (!InReach(Here, Site->Where))
        {
            return Result::OutOfReach;
        }
        Commit(InTransit{Who, Site->Where});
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
