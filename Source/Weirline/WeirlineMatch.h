#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "Rules/Crossing.h"
#include "WeirlineMatch.generated.h"

class APlayerStart;
class AWeirlineYard;

UENUM()
enum class EMotorPhase : uint8
{
    Ground,
    Held,
    Fitted
};

USTRUCT()
struct FMotorView
{
    GENERATED_BODY()

    UPROPERTY()
    int64 Revision = -1;

    UPROPERTY()
    EMotorPhase Phase = EMotorPhase::Ground;

    UPROPERTY()
    int32 PlayerId = INDEX_NONE;

    UPROPERTY()
    FIntPoint Site = FIntPoint::ZeroValue;

    UPROPERTY()
    uint8 PaceId = uint8(Weirline::Pace::Legacy);

    Weirline::Pace Rate() const { return static_cast<Weirline::Pace>(PaceId); }
    bool HeldBy(int32 Id) const { return Phase == EMotorPhase::Held && PlayerId == Id; }
    bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bSuccess);
};

template<>
struct TStructOpsTypeTraits<FMotorView> : TStructOpsTypeTraitsBase2<FMotorView>
{
    enum { WithNetSerializer = true };
};

USTRUCT()
struct FWatchView
{
    GENERATED_BODY()

    UPROPERTY()
    int32 Resolve = -1;

    UPROPERTY()
    int32 Traveler = INDEX_NONE;

    UPROPERTY()
    FIntPoint Focus = FIntPoint::ZeroValue;

    UPROPERTY()
    double FireAt = 0;

    bool Enabled() const { return Resolve >= 0; }
};

USTRUCT()
struct FCrossingEvent
{
    GENERATED_BODY()

    UPROPERTY()
    int32 Serial = 0;

    UPROPERTY()
    int32 SourceId = INDEX_NONE;

    UPROPERTY()
    int32 StruckId = INDEX_NONE;

    UPROPERTY()
    FIntPoint From = FIntPoint::ZeroValue;

    UPROPERTY()
    FIntPoint To = FIntPoint::ZeroValue;

    UPROPERTY()
    uint8 Kind = 0;

    UPROPERTY()
    uint8 Surface = 0;

    UPROPERTY()
    bool bBlocked = false;
};

class AWeirlineController;

UCLASS()
class AWeirlineState : public AGameStateBase
{
    GENERATED_BODY()

public:
    const FMotorView& Read() const { return Motor; }
    const FWatchView& Watch() const { return Watcher; }
    AWeirlineYard* GetYard() const;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual void PostInitializeComponents() override;

private:
    friend class AWeirlineGameMode;
    void Publish(const Weirline::State& Current, Weirline::Pace Mode);

    UPROPERTY()
    TObjectPtr<AWeirlineYard> Yard;

    UPROPERTY(Replicated)
    FMotorView Motor;

    UPROPERTY(Replicated)
    FWatchView Watcher;

    UFUNCTION(NetMulticast, Reliable)
    void ShowEvent(FCrossingEvent Event);
};

UCLASS()
class AWeirlineGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AWeirlineGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
    virtual void InitGameState() override;
    virtual void Tick(float DeltaSeconds) override;
    void Trigger(AWeirlineController& Sender, FIntPoint Aim, bool bChange);
    virtual AActor* FindPlayerStart_Implementation(AController* Player, const FString& IncomingName) override;
    virtual void Logout(AController* Exiting) override;
    Weirline::Result Interact(APlayerController& Sender, Weirline::Request Order);
    void Detach(AController& Sender);

private:
    void Publish(const TCHAR* Reason);
    UPROPERTY()
    TArray<TObjectPtr<APlayerStart>> PadStarts;

    void Broadcast(FCrossingEvent Event);
    void PublishWatch();
    void HandleReturn(const Weirline::Crossing::Retort& Shot);

    int32 Serial = 0;
    bool bCrossing = false;
    Weirline::Crossing::Sentry Lookout;
    Weirline::Run Match;
    Weirline::Pace CarryMode = Weirline::Pace::Legacy;
};
