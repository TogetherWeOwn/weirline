#include "WeirlineMatch.h"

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
    Ar << Revision << RawPhase << PlayerId << Site.X << Site.Y << bBurden;
    Phase = static_cast<EMotorPhase>(RawPhase);
    bSuccess = !Ar.IsError() && RawPhase <= static_cast<uint8>(EMotorPhase::Fitted);
    return bSuccess;
}

void AWeirlineState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AWeirlineState, Motor);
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

void AWeirlineState::Publish(const Weirline::State& Current, bool bBurden)
{
    check(HasAuthority());
    FMotorView Next;
    Next.Revision = Current.Version.Value;
    Next.bBurden = bBurden;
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
    GameStateClass = AWeirlineState::StaticClass();
    PlayerControllerClass = AWeirlineController::StaticClass();
    DefaultPawnClass = AWeirlineRunner::StaticClass();
    HUDClass = AWeirlineHUD::StaticClass();
}

void AWeirlineGameMode::InitGame(const FString& MapName, const FString& Options, FString& Error)
{
    Super::InitGame(MapName, Options, Error);
    bBurden = UGameplayStatics::ParseOption(Options, TEXT("Burden")) != TEXT("0");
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
}

void AWeirlineGameMode::Publish(const TCHAR* Reason)
{
    auto* View = GetGameState<AWeirlineState>();
    check(View);
    View->Publish(Match.Read(), bBurden);
    const auto& V = View->Read();
    UE_LOG(LogTemp, Display, TEXT("WL state rev=%lld phase=%d player=%d x=%d y=%d event=%s"),
           V.Revision, int32(V.Phase), V.PlayerId, V.Site.X, V.Site.Y, Reason);
}

Weirline::Result AWeirlineGameMode::Interact(APlayerController& Sender, Weirline::Request Order)
{
    const auto* Identity = Sender.GetPlayerState<APlayerState>();
    const APawn* Pawn = Sender.GetPawn();
    if (!IsValid(Identity) || !IsValid(Pawn) || Pawn->GetController() != &Sender)
    {
        return Weirline::Result::Invalid;
    }
    const auto Here = PositionOf(Pawn);
    const Weirline::Player Who{Identity->GetPlayerId()};
    const auto Outcome = Match.Apply(Who, Here, Order);
    UE_LOG(LogTemp, Display, TEXT("WL order player=%d action=%d seen=%lld x=%d y=%d result=%d"),
           Who.Id, int32(Order.Intent), Order.Seen.Value, Here.X, Here.Y, int32(Outcome));
    if (Outcome == Weirline::Result::Applied)
    {
        Publish(TEXT("order"));
    }
    return Outcome;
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
    if (Match.Release(Who, Here))
    {
        UE_LOG(LogTemp, Display, TEXT("WL release player=%d x=%d y=%d"), Who.Id, Here.X, Here.Y);
        Publish(TEXT("release"));
    }
}

void AWeirlineGameMode::Logout(AController* Exiting)
{
    if (Exiting)
    {
        Detach(*Exiting);
    }
    Super::Logout(Exiting);
}
