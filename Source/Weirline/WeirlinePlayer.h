#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Rules/FieldKit.h"
#include "Rules/Crossing.h"
#include "Rules/Depot.h"
#include "WeirlineRound.h"
#include "WeirlineControls.h"
#include "WeirlinePlayer.generated.h"

class UCameraComponent;
class UProceduralMeshComponent;
class FWeirlineStudy;

UCLASS()
class AWeirlineRunner : public ACharacter
{
    GENERATED_BODY()

public:
    AWeirlineRunner();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void SetSprint(bool bActive);
    uint8 Reserve() const { return Wind; }
    bool Winded() const { return bWinded; }
    bool SprintHeld() const { return bSprinting; }
    bool BarrelTip(FVector& World) const;
    void Zoom(float Amount);
    void SetLookOffset(FVector Offset);
    virtual void MoveBlockedBy(const FHitResult& Impact) override;
    void ObserveMovement(int32 North, int32 East, bool bMark, bool bScripted, FWeirlineStudy* Study);

private:
    int32 BlockedBy = INDEX_NONE;
    FIntPoint ContactPoint = FIntPoint::ZeroValue;
    double NextSample = 0;
    bool bTracing = false;

    UPROPERTY()
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Outfit;

    Weirline::Pose LastLegs{-1, -1, false};
    Weirline::Pose LastBody{-1, -1, false};
    bool bLastCore = false;
    double Steps = 0;

    UPROPERTY(Replicated)
    bool bSprinting = false;

    Weirline::Breath Effort;

    UPROPERTY(Replicated)
    uint8 Wind = 100;

    UPROPERTY(Replicated)
    bool bWinded = false;

    float AimWidth = 2500.f;
    float Width = 2500.f;
    FVector AimOffset = FVector::ZeroVector;
    FVector LookOffset = FVector::ZeroVector;
};

UCLASS()
class AWeirlineController : public APlayerController
{
    GENERATED_BODY()

public:
    AWeirlineController();
    virtual void OnUnPossess() override;
    virtual void PlayerTick(float DeltaSeconds) override;
    virtual void SetupInputComponent() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    FWeirlineStudy* Study() const { return Playtest.Get(); }
    FString Response() const;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    const FWardVisit& Visit() const { return Room; }
    bool CanVisit() const;
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    virtual void FlushPressedKeys() override;
    const FWeirlinePad& Controls() const { return Pad; }
    Weirline::Input::Layer Context() const;
    FString Bind(Weirline::Input::Command What, const TCHAR* Keyboard) const;
    FVector SightPoint() const;
    bool CanFitMagazine() const;
    Weirline::Crossing::Tuning WeaponSetup() const { return Rifle.Setup(); }
    bool ShortMagazine() const { return Rifle.ShortKit(); }
    int32 Rounds() const { return Ammo; }
    double LoadingUntil() const { return Changing; }
    double SafeAfter() const { return Staggered; }
    const Weirline::Crossing::FirstAid& Health() const { return Care; }
    bool Inspecting() const { return InspectGear.IsSet(); }
    bool PlateFocused() const { return InspectGear == Weirline::Store::Gear::Plate; }

private:
    friend class AWeirlineGameMode;
    friend class FWeirlineStudy;
    FWeirlinePad Pad;
    void SetupPad();
    void LostPad();
    void DetachPad();
    void SelectDevice(bool bGamepad);
    void PressPad(Weirline::Input::Button Which, bool bDown);
    void ChooseRoute(Weirline::Input::Button Which);
    void OpenRoute(const FString& Options);
#if !UE_BUILD_SHIPPING
    int32 StartStep = 0;
    void ExerciseMenu();
    bool SendPadEvent(const FKey& Key, EInputEvent Kind, float Value);
#endif
    void PadLook(AWeirlineRunner& Runner);
    void StopPadSprint();
#if !UE_BUILD_SHIPPING
    bool bPadTest = false;
    TMap<FKey,FKey> SimulatedKeys;
    uint32 DeliveredPadInputs = 0;
    bool DriveHeld(const FKey& Key) const;
    void ExerciseAim(FVector At);
    void GamepadKey(const FKey& Button, bool bDown);
#endif
    TSharedPtr<FWeirlineStudy> Playtest;
    bool bMarkPoint = false;
    void MarkPoint() { bMarkPoint = true; }
    FWardVisit Room;
    double NextPage = 0.;
    void TurnPage(FWardVisit::Input Key);
    void UpdateRoom(float DeltaSeconds);
    void ToDesk();
    void ToLanding();
    void ToCot();
    void ToTaps();
    void GoTo(Weirline::Ward::Stop Stop);

    UFUNCTION(Server, Reliable)
    void ServerWard(uint8 Seen, uint8 Intent);

    void Fire();
    void Reload();
    bool AimPoint(float X, float Y, FVector& Aim) const;
    void Snapshot();

    UFUNCTION(Server, Reliable)
    void ServerTrigger(FIntPoint Aim, bool bChange);

    UFUNCTION(Client, Reliable)
    void ClientHint(uint8 Result);

    UPROPERTY(Replicated)
    int32 Ammo = 5;

    UPROPERTY(Replicated)
    double Changing = 0;

    UPROPERTY(Replicated)
    double Staggered = 0;

    Weirline::Crossing::Carbine Rifle;
    Weirline::Crossing::FirstAid Care;
    double NextTrigger = 0;
    double NextReload = 0;

    void LookAtPoint(AWeirlineRunner& Runner, float X, float Y);
    void Use();
    void Drop();
    void Haul();
    void Treat();
    void Refit();
    void NextTrip();
    void RequestCore(uint8 Intent);
    TOptional<Weirline::Store::Gear> InspectGear;
    void Inspect(bool bPlate);
    void HandleInspection(Weirline::Input::Command Key);
    void InspectKey(const FKey& Key);
    void SalvagePack(const struct FDepotView& Box, bool bAtItem);
    UFUNCTION(Server, Reliable)
    void ServerCore(uint8 Intent, int64 Seen);
    UFUNCTION(Client, Reliable)
    void ClientCore(uint8 ResponseCode);

    void OpenPack();
    void ReturnToDepot();
    void ReturnToClinic();
    void RequestAid(uint8 Intent);

    UFUNCTION(Server, Reliable)
    void ServerAid(uint8 Intent, int64 Seen);

    UFUNCTION(Client, Reliable)
    void ClientAid(uint8 Reply);

    void ZoomIn();
    void ZoomOut();
    void StartSprint();
    void StopSprint();

    UFUNCTION(Server, Reliable)
    void ServerOrder(uint8 Intent, int64 Seen);

    UFUNCTION(Server, Reliable)
    void ServerSprint(bool bActive);

    UFUNCTION(Client, Reliable)
    void ClientResponse(uint8 Outcome);

    double NextOrder = 0;
    double MessageUntil = 0;
    FString Message;

#if !UE_BUILD_SHIPPING
    enum class EDrive : uint8
    {
        Pad, Lift, Busy, Direct, InView, WaitForReturn, Recover,
        Blocked, First, Second, Shelf, Wide, Empty, Change, Fetch, Carry,
        Turn, Slip, Screened, Hidden, Flank, Rejoin, Still, Running, Arrival, Delivery,
        WaitForLift, DrawFire, Cover, FollowUp, CatchUp, AtPump, TestLimp, ApplyWrap, TestSprint, ResumeCarry
    };
    enum class EHomeDrive : uint8
    {
        Collect, Lift, SetDown, Reclaim, HeadOut, Skirt, Approach, Cross,
        Hot, Retry, Recover, Walk, Rejoin, Bank, Refit, Wear, Remove, Finish
    };
    void ExerciseReturn();
    void ExerciseDeparture();
    EHomeDrive HomeDrive = EHomeDrive::Collect;
    FDelegateHandle ReturnFrame;
    bool bCapturedReturn = false;
    bool bHotRefused = false;
    int32 HaulTest = 0;
    int64 SeenDepot = 0;
    int32 SeenVent = -1;
    bool bFittedFilter = false;
    bool bHauling = false;
    void ExerciseWard();
    int32 PageTest = 0;
    int32 PageIndex = -1;
    int32 LastPage = -1;
    bool bCapturedPage = false;
    bool bWalkingPhoto = false;
    void ExerciseCrossing();
    enum class ESalvageDrive : uint8
    {
        Start, Rack, Wear, SelectKit, CheckKit, ShutKit, Outside, Cache, Cancel, Again, Select, Confirm, Note, Drop, Recover, Carry,
        Skirt, Approach, Cross, Hot, Cool, Take, Walk, Rejoin, Bank, Refit, Save, Service, Spend, Restored, Finish
    };
    ESalvageDrive SalvageDrive = ESalvageDrive::Start;
    bool bSawProtection = false;
    int32 SalvagePresses = 0;
    void ExerciseSalvage();
    void ExerciseBarrier(double Age);
    void ExerciseBarrels();
    bool bSocketTest = false;
    int32 SocketStep = 0;
    int32 ZoomPresses = 0;
    double LastProbeShot = -1.;
    int32 ReloadAfterShot = -1;
    bool bBarrier = false;
    bool bObserve = false;
    int32 BarrierStep = 0;
    void ExercisePorter();
    void ExerciseKey(const FKey& Button, bool bDown);
    bool bTrialCheck = false;
    bool bWest = false;
    bool bRush = false;
    bool bEscort = false;
    bool bPorter = false;
    bool bTogether = false;
    bool bWatchChanges = false;
    int32 LastResolve = -2;
    int32 LastThreat = -2;
    EDrive Drive = EDrive::Pad;
    double StepStart = -1.;
    double TestStart = -1.;
    FVector2D ProbeCursor = FVector2D::ZeroVector;

    void ExerciseProbe();
    void ExerciseRelief();
    FString StationRole;
    enum class ERescueDrive : uint8
    {
        Pad, Loaded, Occupied, Walking, Beside, Seal, Raise, Moving, Down, Reattach,
        Outside, AtDesk, Inside, Pack, Dropped, Take, Stow, Recovering, Finish
    };
    ERescueDrive Route = ERescueDrive::Pad;
    int64 SeenStation = 0;
    void ExerciseSolo();
    bool FrameReady();
    bool SurveyReady(double Now);
    void CaptureStrafe();
    bool bSurvey = false;
    bool bCapturedStrafe = false;
    int32 SurveyIndex = 0;
    double AimSince = -1;
    FKey TappedKey;
    FString ProofFolder;
    int64 RequestedFrame = -1;
    double Halted = -1;
    double PeakSpeed = 0;
    bool bWalkingTest = false;
    bool bTriedEarly = false;
    bool bStartedSprint = false;
    bool bStartedWalk = false;
    bool bSentDrop = false;
    bool bProbe = false;
    bool bContender = false;
    bool bClaimAfterRival = false;
    bool bSentTake = false;
    bool bSentRecovery = false;
    bool bSentInstall = false;
    bool bFinished = false;
    int64 LastView = -1;
    double SinceChange = 0;
#endif
};
