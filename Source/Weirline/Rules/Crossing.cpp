#include "Crossing.h"
#include "WeirlineSite.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace Weirline::Crossing
{
namespace
{
constexpr int SightDistance = 945;
constexpr int Reach = 1480;
constexpr int Width = 39;
constexpr double LineHeight = 103.;
constexpr double Delay = 1.24;
constexpr double Degrees = 3.14159265358979323846 / 180.;

Contact Surface(std::size_t Index)
{
    static_assert(SiteLayout == 0x44e6bf98u, "Revisit the trial surfaces when the yard changes.");
    if (Index == 1 || (Index >= 17 && Index <= 22)) return Contact::Wood;
    if (Index >= 13 && Index <= 15) return Contact::Silt;
    return Contact::Steel;
}

bool Clip(double At, double Along, double Radius, double& First, double& Last)
{
    if (std::abs(Along) < 1.e-9) return std::abs(At) <= Radius;
    const auto A = (-Radius - At) / Along;
    const auto B = (Radius - At) / Along;
    First = std::max(First, std::min(A, B));
    Last = std::min(Last, std::max(A, B));
    return First <= Last;
}

bool Passes(const Footprint& Piece, Point P, double Dx, double Dy, double& First, double Last)
{
    const double Cos = std::cos(Piece.Yaw * Degrees);
    const double Sin = std::sin(Piece.Yaw * Degrees);
    const double X = P.X - Piece.North;
    const double Y = P.Y - Piece.East;
    return Clip(X * Cos + Y * Sin, Dx * Cos + Dy * Sin, Piece.Depth * .5, First, Last) &&
           Clip(Y * Cos - X * Sin, Dy * Cos - Dx * Sin, Piece.Width * .5, First, Last);
}
}

Bank BankAt(Point Impact)
{
    // A rounded hit can sit just outside the original footprint.
    constexpr Bank Kinds[] = {Bank::Stores, Bank::Sandbags, Bank::Pipes};
    for (std::size_t I = 0; I < std::size(Kinds); ++I)
    {
        auto Piece = Site[13 + I];
        Piece.Depth += 2.;
        Piece.Width += 2.;
        double First = 0.;
        if (Passes(Piece, Impact, 0., 0., First, 0.)) return Kinds[I];
    }
    return Bank::Unknown;
}

std::optional<Strike> Sight(Point Origin, Point Aim, std::optional<Point> Target)
{
    if (!InYard(Origin) || (Target && !InYard(*Target)) || Aim == Origin ||
        Aim.X < -6000 || Aim.X > 6000 || Aim.Y < -6000 || Aim.Y > 6000) return {};
    const double X = Aim.X - Origin.X;
    const double Y = Aim.Y - Origin.Y;
    const double Norm = std::hypot(X,Y);
    const double Dx = X / Norm;
    const double Dy = Y / Norm;
    double First = 0;
    double Last = Reach;
    Clip(Origin.X,Dx,1500.,First,Last);
    Clip(Origin.Y,Dy,920.,First,Last);
    Contact Hit = Last < Reach ? Contact::Water : Contact::Silt;
    bool Blocked = false;
    for (std::size_t I = 0; I < std::size(Site); ++I)
    {
        if (Site[I].Height < LineHeight) continue;
        double NearEdge = 0.;
        if (Passes(Site[I], Origin, Dx, Dy, NearEdge, Last))
        {
            Hit = Surface(I);
            Last = NearEdge;
            Blocked = true;
        }
    }
    if (Target)
    {
        const double North = Target->X - Origin.X;
        const double East = Target->Y - Origin.Y;
        const double Along = Dx * North + Dy * East;
        const double Across = Dx * East - Dy * North;
        if (Along >= 0. && Along < Last && std::abs(Across) <= Width)
        {
            return Strike{*Target, Contact::Coat, false};
        }
    }
    return Strike{{int(std::round(Origin.X + Dx*Last)), int(std::round(Origin.Y + Dy*Last))}, Hit, Blocked};
}

bool Exposed(Point Here)
{
    if (!InYard(Here)) return false;
    if (Here == Lookout) return true;
    if (std::hypot(Here.X - Lookout.X, Here.Y - Lookout.Y) > SightDistance) return false;
    const auto Seen = Sight(Lookout, Here, Here);
    return Seen && Seen->On == Contact::Coat;
}

std::optional<Retort> Sentry::Advance(double Now, std::span<const Traveler> Seen)
{
    if (Resolve == 0 || Now < RestUntil) return {};
    if (Tell)
    {
        const auto Found = std::find_if(Seen.begin(), Seen.end(), [this](const Traveler& Other) {
            return Other.Who == Tell->Who;
        });
        if (Found == Seen.end() || !InYard(Found->Where))
        {
            Tell.reset();
            return {};
        }
        if (Now >= Tell->FireAt)
        {
            const Point Toward = Tell->Mark == Lookout ? Point{Lookout.X-1, Lookout.Y} : Tell->Mark;
            const auto StrikeAt = Sight(Lookout, Toward, Found->Where);
            Tell.reset();
            RestUntil = Now + Delay;
            if (StrikeAt) return Retort{Found->Who, *StrikeAt};
        }
        else if (Now < Tell->FireAt - HoldSeconds)
        {
            if (Exposed(Found->Where)) Tell->Mark = Found->Where;
            else Tell.reset();
        }
        return {};
    }
    double Nearest = SightDistance + 1.;
    for (const auto& Other : Seen)
    {
        if (Other.Who.Id < 0 || !Exposed(Other.Where)) continue;
        const auto Distance = std::hypot(Other.Where.X - Lookout.X, Other.Where.Y - Lookout.Y);
        if (Distance < Nearest || (Distance == Nearest && Tell && Other.Who.Id < Tell->Who.Id))
        {
            Tell = Warning{Other.Who, Other.Where, Now + NoticeSeconds};
            Nearest = Distance;
        }
    }
    return {};
}

std::optional<Strike> Sentry::Shoot(double Now, Point Here, Point Aim)
{
    const auto Line = Sight(Here, Aim, Resolve ? std::optional{Lookout} : std::nullopt);
    if (Line && Line->On == Contact::Coat)
    {
        --Resolve;
        Tell.reset();
        RestUntil = Now + .75;
    }
    return Line;
}

void Sentry::Leave(Player Who)
{
    if (Tell && Tell->Who == Who) Tell.reset();
}

void Sentry::Withdraw()
{
    Tell.reset();
    Resolve = 0;
}

Treatment FirstAid::Treat(Point Here, bool Carrying)
{
    if (!Injured()) return Treatment::Healthy;
    if (Carrying) return Treatment::Hands;
    if (InReach(Here, Depot))
    {
        Status = Condition::Ready;
        return Treatment::Supplied;
    }
    if (!HasWrap()) return Treatment::Return;
    Status = Condition::Dressed;
    return Treatment::Dressed;
}

bool Carbine::SwitchKit()
{
    if (!CanSwitch()) return false;
    Short = !Short;
    Remaining = Setup().Rounds;
    return true;
}

void Carbine::Advance(double Now)
{
    if (ReloadAt > 0 && Now >= ReloadAt)
    {
        ReloadAt = 0;
        Remaining = Setup().Rounds;
    }
}

Answer Carbine::Trigger(double Now, bool Carrying, bool Reload)
{
    Advance(Now);
    if (!CanLift(Now) || (!Reload && Now < Next)) return Answer::Wait;
    if (Carrying) return Answer::Hands;
    if (Reload)
    {
        if (Remaining == Setup().Rounds) return Answer::Full;
        ReloadAt = std::max(Now,Next) + Setup().Reload;
        return Answer::Reload;
    }
    Next = Now + Setup().Interval;
    if (!Remaining) return Answer::Empty;
    --Remaining;
    return Answer::Shot;
}

bool Carbine::CanLift(double Now) const
{
    return Now >= HitUntil && Now >= ReloadAt;
}

void Carbine::Stagger(double Now)
{
    Advance(Now);
    ReloadAt = 0;
    HitUntil = Now + RecoverySeconds;
}
}
