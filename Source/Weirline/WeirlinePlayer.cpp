#include "WeirlinePlayer.h"

#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "WeirlineMatch.h"

AWeirlineController::AWeirlineController()
{
    bShowMouseCursor = true;
    DefaultMouseCursor = EMouseCursor::Crosshairs;
}

void AWeirlineController::BeginPlay()
{
    Super::BeginPlay();
    if (IsLocalController())
    {
        SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
#if !UE_BUILD_SHIPPING
        FString RoleName;
        bProbe = FParse::Value(FCommandLine::Get(), TEXT("WLProbe="), RoleName);
        bClaimAfterRival = RoleName == TEXT("second");
        bContender = RoleName == TEXT("contest") || bClaimAfterRival;
        bWalkingTest = RoleName == TEXT("walk") && GetNetMode() == NM_Standalone;
        FString Folder;
        FGuid RunId;
        if (bWalkingTest && FParse::Value(FCommandLine::Get(), TEXT("WLFrames="), Folder) &&
            FGuid::ParseExact(Folder, EGuidFormats::Digits, RunId))
        {
            bSurvey = FParse::Param(FCommandLine::Get(), TEXT("WLSurvey"));
            ProofFolder = FPaths::ProjectSavedDir() / TEXT("Proof") / RunId.ToString(EGuidFormats::Digits);
        }
#endif
    }
}

void AWeirlineController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AWeirlineController::Use);
    InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AWeirlineController::Drop);
    InputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &AWeirlineController::StartSprint);
    InputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &AWeirlineController::StopSprint);
    InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AWeirlineController::ZoomIn);
    InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AWeirlineController::ZoomOut);
}

void AWeirlineController::OnUnPossess()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AWeirlineGameMode>())
    {
        Mode->Detach(*this);
    }
    Super::OnUnPossess();
}

void AWeirlineController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    auto* Runner = Cast<AWeirlineRunner>(GetPawn());
    if (!IsLocalController() || !Runner)
    {
        return;
    }
#if !UE_BUILD_SHIPPING
    if (bProbe && !bWalkingTest)
    {
        ExerciseProbe();
        return;
    }
#endif
    const double X = int32(IsInputKeyDown(EKeys::W)) - int32(IsInputKeyDown(EKeys::S));
    const double Y = int32(IsInputKeyDown(EKeys::D)) - int32(IsInputKeyDown(EKeys::A));
    Runner->AddMovementInput(FVector(X, Y, 0).GetSafeNormal());

#if !UE_BUILD_SHIPPING
    if (bWalkingTest)
    {
        ExerciseProbe();
        return;
    }
#endif

    float MouseX, MouseY;
    if (GetMousePosition(MouseX, MouseY))
    {
        LookAtPoint(*Runner, MouseX, MouseY);
    }
}

void AWeirlineController::LookAtPoint(AWeirlineRunner& Runner, float X, float Y)
{
    FVector Eye, Ray;
    if (DeprojectScreenPositionToWorld(X, Y, Eye, Ray) && Ray.Z < -0.01)
    {
        const FVector Origin = Runner.GetActorLocation();
        const FVector Aim = Eye + Ray * ((Origin.Z - Eye.Z) / Ray.Z) - Origin;
        SetControlRotation(FRotator(0, Aim.Rotation().Yaw, 0));
        Runner.SetLookOffset(Aim * .18);
    }
}

void AWeirlineController::ZoomIn()
{
    if (auto* Runner = Cast<AWeirlineRunner>(GetPawn()))
    {
        Runner->Zoom(-120);
    }
}

void AWeirlineController::ZoomOut()
{
    if (auto* Runner = Cast<AWeirlineRunner>(GetPawn()))
    {
        Runner->Zoom(120);
    }
}

void AWeirlineController::StartSprint()
{
    ServerSprint(true);
}

void AWeirlineController::StopSprint()
{
    ServerSprint(false);
}

void AWeirlineController::ServerSprint_Implementation(bool bActive)
{
    if (auto* Runner = Cast<AWeirlineRunner>(GetPawn()))
    {
        Runner->SetSprint(bActive);
    }
}

void AWeirlineController::Use()
{
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (State && PlayerState && State->Read().Revision >= 0)
    {
        const auto& V = State->Read();
        const auto Action = V.HeldBy(PlayerState->GetPlayerId()) ? Weirline::Action::Install : Weirline::Action::Take;
        ServerOrder(uint8(Action), V.Revision);
    }
}

void AWeirlineController::Drop()
{
    if (const auto* State = GetWorld()->GetGameState<AWeirlineState>())
    {
        ServerOrder(uint8(Weirline::Action::Drop), State->Read().Revision);
    }
}

void AWeirlineController::ServerOrder_Implementation(uint8 Intent, int64 Seen)
{
    auto* Mode = GetWorld()->GetAuthGameMode<AWeirlineGameMode>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (!Mode || Now < NextOrder)
    {
        return;
    }
    NextOrder = Now + .125;
    const auto Result = Mode->Interact(*this, {static_cast<Weirline::Action>(Intent), {Seen}});
    ClientResponse(uint8(Result));
}

void AWeirlineController::ClientResponse_Implementation(uint8 Outcome)
{
    switch (static_cast<Weirline::Result>(Outcome))
    {
    case Weirline::Result::Applied: Message.Reset(); break;
    case Weirline::Result::Stale: Message = TEXT("The motor moved. Try again."); break;
    case Weirline::Result::OutOfReach: Message = TEXT("Move closer."); break;
    case Weirline::Result::Occupied: Message = TEXT("Someone else has the motor."); break;
    case Weirline::Result::NotCarrier: Message = TEXT("You are not carrying the motor."); break;
    case Weirline::Result::Complete: Message = TEXT("The pump is running."); break;
    case Weirline::Result::Invalid: Message = TEXT("Cannot do that here."); break;
    }
    MessageUntil = GetWorld()->GetTimeSeconds() + 1.5;
#if !UE_BUILD_SHIPPING
    if (bProbe)
    {
        UE_LOG(LogTemp, Display, TEXT("WL reply result=%d"), int32(Outcome));
    }
#endif
}

FString AWeirlineController::Response() const
{
    return GetWorld()->GetTimeSeconds() < MessageUntil ? Message : FString();
}
