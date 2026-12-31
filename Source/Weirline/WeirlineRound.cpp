#include "WeirlineRound.h"

#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "WeirlinePlayer.h"
#include "WeirlineRoutes.h"
#include "WeirlineYard.h"

using namespace Weirline::Ward;

FVector2D FWardVisit::Anchor(Stop Where)
{
    switch (Where)
    {
    case Stop::Taps: return {1093.,400.};
    case Stop::Cot: return {658.,500.};
    case Stop::Desk: return {899.,500.};
    default: return {864.,748.};
    }
}

void FWardVisit::Travel(Stop To)
{
    if (Moving()) return;
    bDetail = false;
    if (Place == To)
    {
        bDetail = true;
        return;
    }
    const FVector2D End = Anchor(To);
    const auto Via = [this](FVector2D Point)
    {
        if (Point != (Path.IsEmpty() ? Feet : Path.Last())) Path.Add(Point);
    };
    Via({Feet.X,533.});
    Via({End.X,533.});
    Via(End);
    Stride = 0.;
    Place = To;
}

bool FWardVisit::Advance(double Seconds)
{
    double Distance = 385. * Seconds;
    const int32 Beat = int32(Stride / 58.);
    while (Distance > 0. && Moving())
    {
        const auto Line = Path[0] - Feet;
        const double Length = Line.Size();
        if (Length > 0.)
        {
            bLeft = Line.X < 0;
            Direction = FMath::RoundToInt32(FMath::Atan2(FMath::Abs(Line.X),Line.Y) * 4. / UE_DOUBLE_PI);
            Stride += FMath::Min(Distance, Length);
        }
        if (Length > Distance)
        {
            Feet += Line * (Distance / Length);
            break;
        }
        Distance -= Length;
        Feet = Path[0];
        Path.RemoveAt(0);
        if (!Moving()) bDetail = true;
    }
    Cel = Moving() ? 1 + int32(Stride / 14.5) % 8 : 0;
    return Beat < int32(Stride / 58.);
}

bool FWardVisit::AtTask(Phase Stage) const
{
    const auto Options = Task(Stage);
    return bDetail && Options && (Place == Options->Where ||
        (Options->Second && Place == Destination(*Options->Second)));
}

bool FWardVisit::Choice(Phase Stage) const
{
    if (Stage == Phase::Compared) return !AtTask(Stage);
    const auto Options = Task(Stage);
    return AtTask(Stage) && Options->Second.has_value();
}

bool AWeirlineController::CanVisit() const
{
    if (Weirline::Local::Salvage(*GetWorld())) return false;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || State->Read().Phase != EMotorPhase::Fitted || !State->Watch().Enabled() ||
        State->Relief().Enabled() || !GetPawn() || !State->GetYard() || !State->GetYard()->HasRound()) return false;
    if (PlayerState && State->Locker().Holding(PlayerState->GetPlayerId())) return false;
    const FVector Here = GetPawn()->GetActorLocation();
    return Weirline::InReach({FMath::RoundToInt32(Here.X),FMath::RoundToInt32(Here.Y)}, Weirline::Pump);
}

void AWeirlineController::ToDesk() { GoTo(Stop::Desk); }
void AWeirlineController::ToLanding() { GoTo(Stop::Landing); }
void AWeirlineController::ToCot() { GoTo(Stop::Cot); }
void AWeirlineController::ToTaps() { GoTo(Stop::Taps); }

void AWeirlineController::GoTo(Stop Dest)
{
    if (Room.bInside && !Room.Moving() && GetWorld()->GetTimeSeconds() >= NextPage) Room.Travel(Dest);
}

void AWeirlineController::TurnPage(FWardVisit::Input Key)
{
    if (!CanVisit() || Room.Moving() || GetWorld()->GetTimeSeconds() < NextPage) return;
    const Phase At = GetWorld()->GetGameState<AWeirlineState>()->Ward().Phase();
    if (At != Room.Observed) return;
    const auto Next = Task(At);
    if (!Next)
    {
        if (Key == FWardVisit::Input::Use) Room = FWardVisit{};
        return;
    }
    const bool bSelection = Key != FWardVisit::Input::Use;
    if (Room.Choice(At) != bSelection) return;
    const bool bSecond = Key == FWardVisit::Input::Second ||
        (At == Phase::Compared && Room.AtTask(At) && Room.Place == Stop::Cot);
    const auto What = bSecond ? Next->Second.value() : Next->First;
    if (!Room.AtTask(At))
    {
        Room.Travel(Destination(What));
        return;
    }
    NextPage = GetWorld()->GetTimeSeconds() + .25;
    ServerWard(uint8(At), uint8(What));
}

void AWeirlineController::ServerWard_Implementation(uint8 Seen, uint8 Intent)
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AWeirlineGameMode>()) Mode->Visit(*this, Seen, Intent);
}

void AWeirlineController::UpdateRoom(float DeltaSeconds)
{
    if (!CanVisit())
    {
        Room = FWardVisit{};
        return;
    }
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    const auto& R = State->Ward();
    const auto* Yard = State->GetYard();
    if (Room.Advance(DeltaSeconds)) Yard->Sound(EWardCue::Boot);
    if (Room.Observed == R.Phase()) return;
    Room.Observed = R.Phase();
    NextPage = GetWorld()->GetTimeSeconds() + .32;
    EWardCue Cue = EWardCue::Paper;
    switch (Room.Observed)
    {
    case Phase::Running: Cue = EWardCue::Turn; break;
    case Phase::Full: Cue = EWardCue::Fill; break;
    case Phase::Served: Cue = EWardCue::Cap; break;
    case Phase::Filed: Cue = EWardCue::Tally; break;
    case Phase::Dawn: Cue = EWardCue::Latch; break;
    case Phase::Evidence: Cue = R.Source == uint8(Lead::Pipe) ? EWardCue::Tally : EWardCue::Cup; break;
    case Phase::Finished: Cue = R.Decision == uint8(Outcome::Reserve) ? EWardCue::Cup : EWardCue::Paper; break;
    default: break;
    }
    Yard->Sound(Cue);
}
