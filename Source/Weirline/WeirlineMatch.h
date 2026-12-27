#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "Rules/Run.h"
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
    bool bBurden = true;

    bool HeldBy(int32 Id) const { return Phase == EMotorPhase::Held && PlayerId == Id; }
    bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bSuccess);
};

template<>
struct TStructOpsTypeTraits<FMotorView> : TStructOpsTypeTraitsBase2<FMotorView>
{
    enum { WithNetSerializer = true };
};

UCLASS()
class AWeirlineState : public AGameStateBase
{
    GENERATED_BODY()

public:
    const FMotorView& Read() const { return Motor; }
    AWeirlineYard* GetYard() const;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual void PostInitializeComponents() override;

private:
    friend class AWeirlineGameMode;
    void Publish(const Weirline::State& Current, bool bBurden);

    UPROPERTY()
    TObjectPtr<AWeirlineYard> Yard;

    UPROPERTY(Replicated)
    FMotorView Motor;
};

UCLASS()
class AWeirlineGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AWeirlineGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
    virtual void InitGameState() override;
    virtual AActor* FindPlayerStart_Implementation(AController* Player, const FString& IncomingName) override;
    virtual void Logout(AController* Exiting) override;
    Weirline::Result Interact(APlayerController& Sender, Weirline::Request Order);
    void Detach(AController& Sender);

private:
    void Publish(const TCHAR* Reason);
    UPROPERTY()
    TArray<TObjectPtr<APlayerStart>> PadStarts;

    Weirline::Run Match;
    bool bBurden = true;
};
