#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "Rules/Crossing.h"
#include "Rules/Recovery.h"
#include "Rules/Round.h"
#include "Rules/Depot.h"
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

UENUM()
enum class ERescueStage : uint8 { Inactive, Down, Treated, Lost, Returned };

UENUM()
enum class EPackPlace : uint8 { Attached, Ground, Held, Stored };

USTRUCT()
struct FReliefView
{
    GENERATED_BODY()

    UPROPERTY()
    int64 Revision = 0;
    UPROPERTY()
    ERescueStage Stage = ERescueStage::Inactive;
    UPROPERTY()
    int32 Patient = INDEX_NONE;
    UPROPERTY()
    FIntPoint Site = FIntPoint::ZeroValue;
    UPROPERTY()
    int32 Tow = INDEX_NONE;
    UPROPERTY()
    bool bOpen = false;
    UPROPERTY()
    bool bRestarted = false;
    UPROPERTY()
    EPackPlace Bag = EPackPlace::Attached;
    UPROPERTY()
    FIntPoint BagSite = FIntPoint::ZeroValue;
    UPROPERTY()
    int32 Holder = INDEX_NONE;
    UPROPERTY()
    double ChangedAt = 0;
    UPROPERTY()
    uint8 LastAction = 255;

    bool Enabled() const { return Stage != ERescueStage::Inactive; }
    bool Lost() const { return Stage == ERescueStage::Lost || Stage == ERescueStage::Returned; }
    bool Out(int32 Id) const { return Id == Patient && (Stage == ERescueStage::Down || (Lost() && !bRestarted)); }
    bool HasBag(int32 Id) const { return Id == Holder && Bag == EPackPlace::Held; }
    bool Carrying(int32 Id) const { return Id >= 0 && (Tow == Id || HasBag(Id)); }
    bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bSuccess);
};

template<>
struct TStructOpsTypeTraits<FReliefView> : TStructOpsTypeTraitsBase2<FReliefView>
{
    enum { WithNetSerializer = true };
};

USTRUCT()
struct FWardView
{
    GENERATED_BODY()

    UPROPERTY()
    uint8 Step = 0;

    UPROPERTY()
    bool bLoose = false;

    UPROPERTY()
    uint8 Source = 0;

    UPROPERTY()
    uint8 Decision = 0;

    UPROPERTY()
    int32 Last = INDEX_NONE;

    Weirline::Ward::Phase Phase() const { return static_cast<Weirline::Ward::Phase>(Step); }
    bool NetSerialize(FArchive& Ar, UPackageMap*, bool& bSuccess);
};

template<>
struct TStructOpsTypeTraits<FWardView> : TStructOpsTypeTraitsBase2<FWardView>
{
    enum { WithNetSerializer = true };
};

class FDepotJournal;

UENUM()
enum class ECorePlace : uint8 { None, Ground, Held, Banked, Cache };

USTRUCT()
struct FDepotView
{
    GENERATED_BODY()

    UPROPERTY()
    int64 Revision = 0;
    UPROPERTY()
    int64 Sequence = 0;
    UPROPERTY()
    ECorePlace Place = ECorePlace::None;
    UPROPERTY()
    int32 Carrier = INDEX_NONE;
    UPROPERTY()
    FIntPoint Site = FIntPoint::ZeroValue;
    UPROPERTY()
    int32 Raw = 0;
    UPROPERTY()
    int32 Clean = 0;
    UPROPERTY()
    TArray<int32> Masks;
    UPROPERTY()
    int32 Bent = 0;
    UPROPERTY()
    int32 Plates = 0;
    UPROPERTY()
    int32 Armored = INDEX_NONE;
    UPROPERTY()
    bool bPlate = false;
    UPROPERTY()
    uint8 CoolingStage = 0;
    UPROPERTY()
    int64 Credits = 0;
    UPROPERTY()
    bool bPlateOrder = false;
    UPROPERTY()
    bool bSpentPlate = false;
    UPROPERTY()
    bool bSpentFilter = false;

    Weirline::Store::Cooling PumpStage() const { return Weirline::Store::Cooling(CoolingStage); }
    double CooldownSeconds() const { return Weirline::Store::Cooldown(PumpStage()); }

    UPROPERTY()
    double Strike = 0;
    UPROPERTY()
    uint8 Vent = 0;
    UPROPERTY()
    bool bFault = false;

    bool Enabled() const { return Revision > 0; }
    bool Holding(int32 Id) const { return Place == ECorePlace::Held && Carrier == Id; }
    bool CanRestore() const { return Credits > 0 && (bSpentPlate || bSpentFilter); }
    bool NetSerialize(FArchive& Ar, UPackageMap*, bool& bSuccess);
};

template<>
struct TStructOpsTypeTraits<FDepotView> : TStructOpsTypeTraitsBase2<FDepotView>
{
    enum { WithNetSerializer = true };
};

class AWeirlineController;

UCLASS()
class AWeirlineState : public AGameStateBase
{
    GENERATED_BODY()

public:
    const FDepotView& Locker() const { return DepotView; }
    const FWardView& Ward() const { return Round; }
    const FMotorView& Read() const { return Motor; }
    const FWatchView& Watch() const { return Watcher; }
    const FReliefView& Relief() const { return Station; }
    AWeirlineYard* GetYard() const;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    virtual void PostInitializeComponents() override;

private:
    friend class AWeirlineGameMode;
    void Publish(const Weirline::State& Current, Weirline::Pace Mode);

    UPROPERTY()
    TObjectPtr<AWeirlineYard> Yard;

    UPROPERTY(Replicated)
    FDepotView DepotView;

    UPROPERTY(Replicated)
    FWardView Round;

    UPROPERTY(Replicated)
    FMotorView Motor;

    UPROPERTY(Replicated)
    FWatchView Watcher;

    UPROPERTY(Replicated)
    FReliefView Station;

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
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    void Trigger(AWeirlineController& Sender, FIntPoint Aim, bool bChange);
    virtual AActor* FindPlayerStart_Implementation(AController* Player, const FString& IncomingName) override;
    virtual void Logout(AController* Exiting) override;
    Weirline::Result Interact(APlayerController& Sender, Weirline::Request Order);
    Weirline::Recovery::Reply Assist(AWeirlineController& Sender, Weirline::Recovery::Order Request);
    Weirline::Store::Response HandleCore(AWeirlineController& Sender, uint8 Intent, int64 Seen);
    void Visit(AWeirlineController& Sender, uint8 Seen, uint8 Intent);
    void Detach(AController& Sender);

private:
    void Publish(const TCHAR* Reason);
    void StartExercise();
    void PublishRelief(uint8 Action);
    void PlacePatient();
    FString StationMode;
    UPROPERTY()
    TArray<TObjectPtr<APlayerStart>> PadStarts;

    void Broadcast(FCrossingEvent Event);
    void PublishWatch();
    void HandleReturn(const Weirline::Crossing::Retort& Shot);

    int32 Serial = 0;
    bool bCrossing = false;
    Weirline::Crossing::Sentry Lookout;
    void Recall(Weirline::Player Who, Weirline::Point Here);
    Weirline::Store::Response DepotOrder(Weirline::Player Who, Weirline::Point Here, uint8 Intent, int64 Seen);
    void StartJourney();
    void PublishDepot();
    void AdvanceDepot(Weirline::Player Who, Weirline::Point Here, double Now);
    bool AbsorbHit(Weirline::Player Who);
    void LeaveDepot(AController& Sender);
    TSharedPtr<FDepotJournal> Book;
    Weirline::Store::Journey Home;

    Weirline::Ward::Round Shift;
    Weirline::Recovery::Exercise Match;
    Weirline::Pace CarryMode = Weirline::Pace::Legacy;
};
