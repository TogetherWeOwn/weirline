#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Rules/FieldKit.h"
#include "WeirlinePlayer.generated.h"

class UCameraComponent;
class UProceduralMeshComponent;

UCLASS()
class AWeirlineRunner : public ACharacter
{
    GENERATED_BODY()

public:
    AWeirlineRunner();
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    void SetSprint(bool bActive);
    void Zoom(float Amount);
    void SetLookOffset(FVector Offset);

private:
    UPROPERTY()
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Outfit;

    Weirline::Pose LastLegs{-1, -1, false};
    Weirline::Pose LastBody{-1, -1, false};
    double Steps = 0;

    UPROPERTY(Replicated)
    bool bSprinting = false;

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
    FString Response() const;

private:
    void LookAtPoint(AWeirlineRunner& Runner, float X, float Y);
    void Use();
    void Drop();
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
    void ExerciseProbe();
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
