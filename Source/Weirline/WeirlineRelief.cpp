#include "WeirlineMatch.h"

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "WeirlinePlayer.h"
#include "WeirlineRoutes.h"

bool FReliefView::NetSerialize(FArchive& Ar, UPackageMap*, bool& bSuccess)
{
    uint8 Step = uint8(Stage), Slot = uint8(Bag);
    Ar << Revision << Step << Patient << Site.X << Site.Y << Tow << bOpen << bRestarted
       << Slot << BagSite.X << BagSite.Y << Holder << ChangedAt << LastAction;
    Stage = ERescueStage(Step);
    Bag = EPackPlace(Slot);
    bSuccess = !Ar.IsError() && Step <= uint8(ERescueStage::Returned) && Slot <= uint8(EPackPlace::Stored);
    return bSuccess;
}

namespace
{
FIntPoint YardPoint(Weirline::Point P) { return {P.X, P.Y}; }

void SetOrigin(FReliefView& Out, const auto& Body)
{
    if (const auto* Held = std::get_if<Weirline::InTransit>(&Body))
    {
        Out.Tow = Held->Carrier.Id;
        Out.Site = YardPoint(Held->Origin);
    }
    else if (const auto* Ground = std::get_if<Weirline::AtRest>(&Body)) Out.Site = YardPoint(Ground->Where);
    else Out.Site = YardPoint(Weirline::Pump);
}
}

void AWeirlineGameMode::StartExercise()
{
    using namespace Weirline::Recovery;
    int32 Id = INDEX_NONE;
    if (GetNetMode() == NM_Standalone)
    {
        // Stand-in for a second courier. Never used on a network connection.
        Id = MAX_int32;
    }
    else
    {
        for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            const auto* PC = It->Get();
            if (!PC || !PC->GetPawn() || !PC->PlayerState) continue;
            Id = PC->PlayerState->GetPlayerId();
            break;
        }
    }
    if (Id < 0 || !Match.Injure({Id}, {-506,0})) return;
    UE_LOG(LogTemp, Display, TEXT("WL exercise patient=%d station=%s"), Id, *StationMode);
    if (StationMode != TEXT("aid"))
    {
        Match.RecordLoss(StationMode == TEXT("contested") ? Region::Contested : Region::Protected);
    }
    PublishRelief(255);
}

void AWeirlineGameMode::PublishRelief(uint8 Action)
{
    using namespace Weirline::Recovery;
    const auto& Record = Match.ReadCase();
    auto* View = GetGameState<AWeirlineState>();
    FReliefView Next;
    Next.Revision = Record.Version.Value;
    Next.ChangedAt = GetWorld()->GetTimeSeconds();
    Next.LastAction = Action;
    if (const auto* Downed = std::get_if<Down>(&Record.Subject))
    {
        Next.Stage = ERescueStage::Down;
        Next.Patient = Downed->Patient.Id;
        SetOrigin(Next, Downed->Position);
    }
    else if (const auto* Well = std::get_if<Treated>(&Record.Subject))
    {
        Next.Stage = ERescueStage::Treated;
        Next.Patient = Well->Patient.Id;
        Next.Site = YardPoint(Well->Where);
    }
    else if (const auto* Dead = std::get_if<Loss>(&Record.Subject))
    {
        Next.Stage = std::holds_alternative<CheckedIn>(Dead->Body) ? ERescueStage::Returned : ERescueStage::Lost;
        Next.Patient = Dead->Owner.Id;
        Next.bRestarted = Dead->Restart.has_value();
        Next.bOpen = Dead->Rules == Region::Contested;
        SetOrigin(Next, Dead->Body);
        Next.BagSite = Next.Site;
        if (const auto* Dropped = std::get_if<Weirline::AtRest>(&Dead->Pack))
        {
            Next.Bag = EPackPlace::Ground;
            Next.BagSite = YardPoint(Dropped->Where);
        }
        else if (const auto* Held = std::get_if<Weirline::InTransit>(&Dead->Pack))
        {
            Next.Bag = EPackPlace::Held;
            Next.Holder = Held->Carrier.Id;
            Next.BagSite = YardPoint(Held->Origin);
        }
        else if (const auto* Stored = std::get_if<Deposited>(&Dead->Pack))
        {
            Next.Bag = EPackPlace::Stored;
            Next.Holder = Stored->Recipient.Id;
            Next.BagSite = YardPoint(Weirline::Pump);
        }
    }
    const bool bNewLife = Next.bRestarted && !View->Station.bRestarted;
    View->Station = Next;
    View->ForceNetUpdate();
    if (Action == 255 || Next.Stage == ERescueStage::Treated || bNewLife) PlacePatient();
    UE_LOG(LogTemp, Display,
        TEXT("WL station rev=%lld stage=%d patient=%d tow=%d x=%d y=%d open=%d up=%d pack=%d holder=%d bx=%d by=%d action=%d"),
        Next.Revision, int32(Next.Stage), Next.Patient, Next.Tow, Next.Site.X, Next.Site.Y,
        int32(Next.bOpen), int32(Next.bRestarted), int32(Next.Bag), Next.Holder,
        Next.BagSite.X, Next.BagSite.Y, int32(Action));
}

void AWeirlineGameMode::PlacePatient()
{
    const auto& V = GetGameState<AWeirlineState>()->Relief();
    for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const auto* PC = It->Get();
        if (!PC || !PC->PlayerState || PC->PlayerState->GetPlayerId() != V.Patient) continue;
        auto* Runner = Cast<AWeirlineRunner>(PC->GetPawn());
        if (!Runner) return;
        const bool bOut = V.Out(V.Patient);
        FIntPoint Site = V.Site;
        if (V.bRestarted)
        {
            const auto& Record = std::get<Weirline::Recovery::Loss>(Match.ReadCase().Subject);
            Site = YardPoint(*Record.Restart);
        }
        auto* Travel = Runner->GetCharacterMovement();
        Travel->StopMovementImmediately();
        Travel->DisableMovement();
        Runner->SetActorEnableCollision(false);
        Runner->SetActorHiddenInGame(bOut);
        Runner->SetActorLocation(FVector(Site.X, Site.Y, 105.), false, nullptr, ETeleportType::TeleportPhysics);
        if (!bOut)
        {
            Runner->SetActorEnableCollision(true);
            Travel->SetMovementMode(MOVE_Walking);
        }
        Runner->ForceNetUpdate();
        return;
    }
}

void AWeirlineController::Treat()
{
    RequestAid(uint8(Weirline::Recovery::Intent::Treat));
}

void AWeirlineController::ReturnToDepot()
{
    if (Room.bInside) return TurnPage(FWardVisit::Input::First);
    RequestAid(uint8(Weirline::Recovery::Intent::ReturnToDepot));
}

void AWeirlineController::ReturnToClinic()
{
    if (Room.bInside) return TurnPage(FWardVisit::Input::Second);
    RequestAid(uint8(Weirline::Recovery::Intent::ReturnToClinic));
}

void AWeirlineController::Haul()
{
    using Weirline::Recovery::Intent;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !PlayerState) return;
    RequestAid(uint8(State->Relief().Tow == PlayerState->GetPlayerId() ? Intent::Admit : Intent::Haul));
}

void AWeirlineController::OpenPack()
{
    using Weirline::Recovery::Intent;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !PlayerState) return;
    if (State->Locker().Enabled())
    {
        if (Room.bInside || !GetPawn()) return;
        using Request = Weirline::Store::Intent;
        const auto& Box = State->Locker();
        const int32 Id = PlayerState->GetPlayerId();
        const FVector P = GetPawn()->GetActorLocation();
        const bool bAtItem = Box.Place == ECorePlace::Ground &&
            Weirline::InReach({FMath::RoundToInt32(P.X),FMath::RoundToInt32(P.Y)}, {Box.Site.X,Box.Site.Y});
        if (Weirline::Local::Salvage(*GetWorld())) return SalvagePack(Box,bAtItem);
        RequestCore(uint8(Box.Holding(Id) ? Request::Deposit : bAtItem ? Request::Lift :
                          Box.Masks.Contains(Id) ? Request::Remove : Request::Equip));
        return;
    }
    RequestAid(uint8(State->Relief().HasBag(PlayerState->GetPlayerId()) ? Intent::Deposit : Intent::TakePack));
}

void AWeirlineController::RequestAid(uint8 Intent)
{
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (State && State->Relief().Enabled()) ServerAid(Intent, State->Relief().Revision);
}

void AWeirlineController::ServerAid_Implementation(uint8 Intent, int64 Seen)
{
    auto* Mode = GetWorld()->GetAuthGameMode<AWeirlineGameMode>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (!Mode || Now < NextOrder) return;
    NextOrder = Now + .125;
    const auto Result = Mode->Assist(*this, {Weirline::Recovery::Intent(Intent), {Seen}});
    ClientAid(uint8(Result));
}

void AWeirlineController::ClientAid_Implementation(uint8 Outcome)
{
    using Weirline::Recovery::Reply;
    switch (Reply(Outcome))
    {
    case Reply::Applied: Message.Reset(); break;
    case Reply::Stale: Message = TEXT("Status changed. Check again."); break;
    case Reply::Denied: Message = TEXT("Sealed for the owner."); break;
    case Reply::Occupied: Message = TEXT("Set down your load first."); break;
    case Reply::TooFar: Message = TEXT("Move closer."); break;
    case Reply::Unable: Message = TEXT("You need help."); break;
    case Reply::Unavailable: Message = TEXT("Unavailable."); break;
    case Reply::Invalid: Message = TEXT("Cannot do that here."); break;
    }
    MessageUntil = GetWorld()->GetTimeSeconds() + 1.4;
#if !UE_BUILD_SHIPPING
    if (bProbe) UE_LOG(LogTemp, Display, TEXT("WL aidreply result=%d"), int32(Outcome));
#endif
}
