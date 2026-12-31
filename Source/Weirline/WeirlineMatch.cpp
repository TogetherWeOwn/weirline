#include "WeirlineMatch.h"
#include "WeirlineStudy.h"
#include "WeirlineRoutes.h"

#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "WeirlinePlayer.h"
#include "WeirlineYard.h"

namespace
{
Weirline::Point PositionOf(const APawn* Pawn)
{
    if (IsValid(Pawn))
    {
        const FVector P = Pawn->GetActorLocation();
        if (!P.ContainsNaN() && FMath::Abs(P.X) < 2000.0 && FMath::Abs(P.Y) < 1300.0 &&
            P.Z > 0.0 && P.Z < 200.0)
        {
            return {FMath::RoundToInt32(P.X), FMath::RoundToInt32(P.Y)};
        }
    }
    return {-2000, -2000};
}
}

bool FMotorView::NetSerialize(FArchive& Ar, UPackageMap*, bool& bSuccess)
{
    uint8 RawPhase = static_cast<uint8>(Phase);
    Ar << Revision << RawPhase << PlayerId << Site.X << Site.Y << PaceId;
    Phase = static_cast<EMotorPhase>(RawPhase);
    bSuccess = !Ar.IsError() && RawPhase <= static_cast<uint8>(EMotorPhase::Fitted) &&
               PaceId <= uint8(Weirline::Pace::Short);
    return bSuccess;
}

void AWeirlineState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AWeirlineState, Round);
    DOREPLIFETIME(AWeirlineState, DepotView);
    DOREPLIFETIME(AWeirlineState, Motor);
    DOREPLIFETIME(AWeirlineState, Watcher);
    DOREPLIFETIME(AWeirlineState, Station);
}

void AWeirlineState::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if (GetWorld()->IsGameWorld())
    {
        FActorSpawnParameters Spawn;
        Spawn.Name = TEXT("WeirlineYard");
        Yard = GetWorld()->SpawnActor<AWeirlineYard>(Spawn);
    }
}

AWeirlineYard* AWeirlineState::GetYard() const
{
    return Yard;
}

void AWeirlineState::Publish(const Weirline::State& Current, Weirline::Pace Mode)
{
    check(HasAuthority());
    FMotorView Next;
    Next.Revision = Current.Version.Value;
    Next.PaceId = uint8(Mode);
    if (const auto* Ground = std::get_if<Weirline::AtRest>(&Current.Cargo))
    {
        Next.Site = FIntPoint(Ground->Where.X, Ground->Where.Y);
    }
    else if (const auto* Held = std::get_if<Weirline::InTransit>(&Current.Cargo))
    {
        Next.Phase = EMotorPhase::Held;
        Next.PlayerId = Held->Carrier.Id;
    }
    else
    {
        Next.Phase = EMotorPhase::Fitted;
        Next.PlayerId = std::get<Weirline::Installed>(Current.Cargo).DeliveredBy.Id;
        Next.Site = FIntPoint(Weirline::Pump.X, Weirline::Pump.Y);
    }
    Motor = Next;
    ForceNetUpdate();
}

AWeirlineGameMode::AWeirlineGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    GameStateClass = AWeirlineState::StaticClass();
    PlayerControllerClass = AWeirlineController::StaticClass();
    DefaultPawnClass = AWeirlineRunner::StaticClass();
    HUDClass = AWeirlineHUD::StaticClass();
}

void AWeirlineGameMode::InitGame(const FString& MapName, const FString& Options, FString& Error)
{
    Super::InitGame(MapName, Options, Error);
    bCrossing = UGameplayStatics::ParseOption(Options, TEXT("Sluice")) == TEXT("1");
    StationMode = UGameplayStatics::ParseOption(Options, TEXT("Station"));
    if (!StationMode.IsEmpty() && (bCrossing || (StationMode != TEXT("aid") &&
        StationMode != TEXT("protected") && StationMode != TEXT("contested"))))
    {
        Error = TEXT("Choose one station exercise");
        return;
    }
    const FString Rate = UGameplayStatics::ParseOption(Options, TEXT("Pace"));
    const bool bFree = UGameplayStatics::ParseOption(Options, TEXT("Burden")) == TEXT("0");
    if (Rate.IsEmpty()) CarryMode = bFree ? Weirline::Pace::Free : Weirline::Pace::Legacy;
    else if (!bFree && Rate == TEXT("full")) CarryMode = Weirline::Pace::Full;
    else if (!bFree && Rate == TEXT("short")) CarryMode = Weirline::Pace::Short;
    else
    {
        Error = TEXT("Invalid carry setting");
        return;
    }
    for (const int X : {-92, 92})
    {
        for (const int Y : {-92, 92})
        {
            const FVector Start(Weirline::Depot.X + X, Weirline::Depot.Y + Y, 110);
            if (auto* Pad = GetWorld()->SpawnActor<APlayerStart>(Start, FRotator::ZeroRotator))
            {
                PadStarts.Add(Pad);
            }
        }
    }
}

AActor* AWeirlineGameMode::FindPlayerStart_Implementation(AController* Player, const FString& IncomingName)
{
    UClass* PawnClass = GetDefaultPawnClassForController(Player);
    auto* Pawn = PawnClass ? PawnClass->GetDefaultObject<APawn>() : nullptr;
    if (Pawn)
    {
        for (APlayerStart* Pad : PadStarts)
        {
            if (IsValid(Pad) && !GetWorld()->EncroachingBlockingGeometry(Pawn, Pad->GetActorLocation(), Pad->GetActorRotation()))
            {
                return Pad;
            }
        }
    }
    return nullptr;
}

void AWeirlineGameMode::InitGameState()
{
    Super::InitGameState();
    Publish(TEXT("start"));
    if (bCrossing) PublishWatch();
    if (bCrossing) StartJourney();
}

void AWeirlineGameMode::Publish(const TCHAR* Reason)
{
    auto* View = GetGameState<AWeirlineState>();
    check(View);
    if (bCrossing && std::holds_alternative<Weirline::Installed>(Match.Read().Cargo))
    {
        Lookout.Withdraw();
        PublishWatch();
        if (Book && Weirline::Local::Salvage(*GetWorld()) && Home.OpenCache(Match.Read())) PublishDepot();
    }
    View->Publish(Match.Read(), CarryMode);
    const auto& V = View->Read();
    UE_LOG(LogTemp, Display, TEXT("WL state rev=%lld phase=%d player=%d x=%d y=%d event=%s"),
           V.Revision, int32(V.Phase), V.PlayerId, V.Site.X, V.Site.Y, Reason);
}

Weirline::Result AWeirlineGameMode::Interact(APlayerController& Sender, Weirline::Request Order)
{
    if (!StationMode.IsEmpty() && Match.ReadCase().Version.Value == 0) return Weirline::Result::Invalid;
    const auto* Identity = Sender.GetPlayerState<APlayerState>();
    const APawn* Pawn = Sender.GetPawn();
    if (!IsValid(Identity) || !IsValid(Pawn) || Pawn->GetController() != &Sender)
    {
        return Weirline::Result::Invalid;
    }
    const auto Here = PositionOf(Pawn);
    const Weirline::Player Who{Identity->GetPlayerId()};
    const auto Outcome = Match.Apply(Who, Here, Order);
    if (const auto* PC = Cast<AWeirlineController>(&Sender); PC && PC->Study())
        PC->Study()->Record(1, {int32(Order.Intent), Here.X, Here.Y, int32(Outcome)});
    UE_LOG(LogTemp, Display, TEXT("WL order player=%d action=%d seen=%lld x=%d y=%d result=%d"),
           Who.Id, int32(Order.Intent), Order.Seen.Value, Here.X, Here.Y, int32(Outcome));
    if (Outcome == Weirline::Result::Applied)
    {
        Publish(TEXT("order"));
    }
    return Outcome;
}

Weirline::Store::Response AWeirlineGameMode::HandleCore(AWeirlineController& Sender, uint8 Intent, int64 Seen)
{
    const auto* Identity = Sender.GetPlayerState<APlayerState>();
    const APawn* Body = Sender.GetPawn();
    using Weirline::Store::Response;
    if (!Book || !IsValid(Identity) || !IsValid(Body) || Body->GetController() != &Sender)
        return Response::Unavailable;
    const auto Who = Weirline::Player{Identity->GetPlayerId()};
    if (Weirline::Carries(Match.Read(), Who)) return Response::Occupied;
    return DepotOrder(Who, PositionOf(Body), Intent, Seen);
}

void AWeirlineGameMode::LeaveDepot(AController& Sender)
{
    const auto* Identity = Sender.GetPlayerState<APlayerState>();
    if (Book && IsValid(Identity)) Recall({Identity->GetPlayerId()}, PositionOf(Sender.GetPawn()));
}

Weirline::Recovery::Reply AWeirlineGameMode::Assist(AWeirlineController& Sender,
                                                   Weirline::Recovery::Order Request)
{
    using namespace Weirline::Recovery;
    const auto* Identity = Sender.GetPlayerState<APlayerState>();
    const APawn* Body = Sender.GetPawn();
    if (StationMode.IsEmpty() || !IsValid(Identity) || !IsValid(Body) || Body->GetController() != &Sender)
        return Reply::Invalid;
    // The local exercise admits one cooperative crew. Bag access still follows the loss.
    const Weirline::Recovery::Actor Person{{Identity->GetPlayerId()}, PositionOf(Body), Relation::Partner};
    const Reply Outcome = Match.Act(Person, Request);
    UE_LOG(LogTemp, Display, TEXT("WL assist player=%d intent=%d seen=%lld x=%d y=%d result=%d"),
        Person.Who.Id, int32(Request.Action), Request.Seen.Value, Person.Here.X, Person.Here.Y, int32(Outcome));
    if (Outcome == Reply::Applied) PublishRelief(uint8(Request.Action));
    return Outcome;
}

bool FWardView::NetSerialize(FArchive& Ar, UPackageMap*, bool& bSuccess)
{
    Ar << Step << bLoose << Source << Decision << Last;
    bSuccess = !Ar.IsError() && Step <= uint8(Weirline::Ward::Phase::Finished) &&
        Source <= uint8(Weirline::Ward::Lead::Cup) && Decision <= uint8(Weirline::Ward::Outcome::Recount);
    return bSuccess;
}

void AWeirlineGameMode::Visit(AWeirlineController& Sender, uint8 Seen, uint8 Intent)
{
    using namespace Weirline::Ward;
    const auto* Identity = Sender.GetPlayerState<APlayerState>();
    const APawn* Body = Sender.GetPawn();
    if (!bCrossing || Weirline::Local::Salvage(*GetWorld()) || !StationMode.IsEmpty() || !IsValid(Identity) || !IsValid(Body) ||
        Body->GetController() != &Sender) return;
    const auto ReplyCode = Shift.Apply(Match.Read(), {Identity->GetPlayerId()}, PositionOf(Body),
                                        Phase(Seen), Action(Intent));
    const auto& R = Shift.Read();
    UE_LOG(LogTemp, Display, TEXT("WL ward player=%d seen=%u action=%u reply=%d phase=%d loose=%d lead=%d result=%d"),
        Identity->GetPlayerId(), uint32(Seen), uint32(Intent), int32(ReplyCode), int32(R.At), int32(R.Loose),
        int32(R.Source), int32(R.Decision));
    if (ReplyCode != Reply::Accepted) return;
    auto* View = GetGameState<AWeirlineState>();
    auto& Round = View->Round;
    Round.Step = uint8(R.At);
    Round.bLoose = R.Loose;
    Round.Source = uint8(R.Source);
    Round.Decision = uint8(R.Decision);
    Round.Last = R.Last.Id;
    if (Book && Home.Issue(R)) PublishDepot();
    View->ForceNetUpdate();
}

void AWeirlineGameMode::Detach(AController& Sender)
{
    const auto* Identity = Sender.GetPlayerState<APlayerState>();
    if (!IsValid(Identity))
    {
        return;
    }
    const Weirline::Player Who{Identity->GetPlayerId()};
    const auto Here = PositionOf(Sender.GetPawn());
    if (bCrossing) Lookout.Leave(Who);
    const auto Before = Match.ReadCase().Version;
    if (Match.Release(Who, Here))
    {
        if (Before != Match.ReadCase().Version)
        {
            UE_LOG(LogTemp, Display, TEXT("WL letgo player=%d x=%d y=%d"), Who.Id, Here.X, Here.Y);
            PublishRelief(uint8(Weirline::Recovery::Intent::SetDown));
            return;
        }
        UE_LOG(LogTemp, Display, TEXT("WL release player=%d x=%d y=%d"), Who.Id, Here.X, Here.Y);
        Publish(TEXT("release"));
    }
}

void AWeirlineGameMode::Logout(AController* Exiting)
{
    if (Exiting)
    {
        Detach(*Exiting);
        LeaveDepot(*Exiting);
    }
    Super::Logout(Exiting);
}

void AWeirlineState::ShowEvent_Implementation(FCrossingEvent Event)
{
    if (GetNetMode() != NM_DedicatedServer && Yard)
    {
        Yard->See(Event);
    }
}

namespace
{
FIntPoint Grid(Weirline::Point P)
{
    return FIntPoint(P.X, P.Y);
}

FCrossingEvent Report(Weirline::Crossing::Answer Kind, Weirline::Point From,
                      std::optional<Weirline::Crossing::Strike> Contact = {})
{
    FCrossingEvent Event;
    Event.Kind = uint8(Kind);
    Event.From = Grid(From);
    Event.To = Contact ? Grid(Contact->End) : Event.From;
    if (Contact)
    {
        Event.Surface = uint8(Contact->On);
        Event.bBlocked = Contact->Blocked;
    }
    return Event;
}
}

void AWeirlineGameMode::Broadcast(FCrossingEvent Event)
{
    Event.Serial = ++Serial;
    if (GetNetMode() == NM_Standalone)
    {
        if (const auto* PC = Cast<AWeirlineController>(GetWorld()->GetFirstPlayerController()); PC && PC->Study())
        {
            PC->Study()->Record(2, {Event.Kind, int32(Event.SourceId >= 0), int32(Event.StruckId >= 0),
                Event.From.X, Event.From.Y, Event.To.X, Event.To.Y, Event.Surface,
                int32(Event.bBlocked), Lookout.Remaining()});
        }
    }
    UE_LOG(LogTemp, Display, TEXT("WL crossing seq=%d kind=%d source=%d struck=%d from=%d,%d to=%d,%d surface=%d cover=%d remaining=%d"),
        Serial, Event.Kind, Event.SourceId, Event.StruckId, Event.From.X, Event.From.Y,
        Event.To.X, Event.To.Y, Event.Surface, int32(Event.bBlocked), Lookout.Remaining());
    GetGameState<AWeirlineState>()->ShowEvent(Event);
}

void AWeirlineGameMode::PublishWatch()
{
    auto* View = GetGameState<AWeirlineState>();
    FWatchView Next;
    Next.Resolve = Lookout.Remaining();
    if (const auto& Warning = Lookout.Foreshadow())
    {
        Next.Traveler = Warning->Who.Id;
        Next.FireAt = Warning->FireAt;
        Next.Focus = Grid(Warning->Mark);
    }
    const auto& Last = View->Watcher;
    const bool bUrgent = Last.Traveler != Next.Traveler || Last.Resolve != Next.Resolve;
    View->Watcher = Next;
    if (bUrgent)
    {
        UE_LOG(LogTemp, Display, TEXT("WL watch remaining=%d traveler=%d"), Next.Resolve, Next.Traveler);
        View->ForceNetUpdate();
    }
}

void AWeirlineGameMode::Trigger(AWeirlineController& Sender, FIntPoint Aim, bool bChange)
{
    using namespace Weirline::Crossing;
    const auto* Identity = Sender.GetPlayerState<APlayerState>();
    const APawn* Body = Sender.GetPawn();
    if (!bCrossing || !IsValid(Identity) || !IsValid(Body) || Body->GetController() != &Sender ||
        std::holds_alternative<Weirline::Installed>(Match.Read().Cargo)) return;
    const auto Here = PositionOf(Body);
    const Weirline::Point Mark{Aim.X,Aim.Y};
    if (!Weirline::InYard(Here) || (!bChange && !Sight(Here,Mark,{}))) return;

    const auto Now = GetWorld()->GetTimeSeconds();
    const Weirline::Player Who{Identity->GetPlayerId()};
    const Answer Result = Sender.Rifle.Trigger(Now, Weirline::Carries(Match.Read(), Who), bChange);
    Sender.Snapshot();
    if (Result == Answer::Wait || Result == Answer::Hands || Result == Answer::Full)
    {
        Sender.ClientHint(uint8(Result));
        return;
    }
    auto Event = Report(Result, Here, Result == Answer::Shot ? Lookout.Shoot(Now, Here, Mark) : std::nullopt);
    Event.SourceId = Who.Id;
    PublishWatch();
    Broadcast(Event);
}

void AWeirlineGameMode::HandleReturn(const Weirline::Crossing::Retort& Shot)
{
    using namespace Weirline::Crossing;
    auto Event = Report(Answer::Shot, Weirline::Crossing::Lookout, Shot.Contacted);
    if (Shot.Contacted.On == Contact::Coat)
    {
        for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            auto* PC = Cast<AWeirlineController>(It->Get());
            if (!PC || !PC->PlayerState || PC->PlayerState->GetPlayerId() != Shot.Who.Id) continue;
            if (AbsorbHit(Shot.Who))
            {
                Event.Surface = uint8(Contact::Steel);
                Event.bBlocked = true;
                PC->Message = TEXT("PLATE SPENT   /   HIT STOPPED");
                PC->MessageUntil = GetWorld()->GetTimeSeconds() + 1.65;
                UE_LOG(LogTemp,Display,TEXT("WL plate stopped hit actor=%d"),Shot.Who.Id);
                break;
            }
            Event.StruckId = Shot.Who.Id;
            if (Weirline::Local::Salvage(*GetWorld())) PC->Care.Hit();
            PC->Rifle.Stagger(GetWorld()->GetTimeSeconds());
            PC->Snapshot();
            Detach(*PC);
            break;
        }
    }
    Broadcast(Event);
}

void AWeirlineGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!StationMode.IsEmpty() && GameState && GetWorld()->HasBegunPlay())
    {
        if (Match.ReadCase().Version.Value == 0) StartExercise();
        return;
    }
    if (!bCrossing || !GameState || !GetWorld()->HasBegunPlay()) return;
    using namespace Weirline::Crossing;
    const double Now = GetWorld()->GetTimeSeconds();
    TArray<Traveler, TInlineAllocator<4>> Team;
    for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        auto* PC = Cast<AWeirlineController>(It->Get());
        if (!PC || !PC->GetPawn() || !PC->PlayerState) continue;
        PC->Rifle.Advance(Now);
        PC->Snapshot();
        Team.Add(Traveler{{PC->PlayerState->GetPlayerId()}, PositionOf(PC->GetPawn())});
        if (Book) AdvanceDepot(Team.Last().Who, Team.Last().Where, Now);
    }
    const bool bWatching = Lookout.Foreshadow().has_value();
    const auto Shot = Lookout.Advance(Now, {Team.GetData(), std::size_t(Team.Num())});
    if (Shot) HandleReturn(*Shot);
    if (!bWatching && Lookout.Foreshadow())
    {
        auto Event = Report(Answer::Ready, Weirline::Crossing::Lookout);
        Event.To = Grid(Lookout.Foreshadow()->Mark);
        Broadcast(Event);
    }
    PublishWatch();
}
