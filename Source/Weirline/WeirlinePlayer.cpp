#include "WeirlinePlayer.h"
#include "WeirlineStudy.h"

#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "WeirlineMatch.h"
#include "Net/UnrealNetwork.h"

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
        bBarrier = RoleName == TEXT("barrier") && GetNetMode() == NM_Standalone;
        bSocketTest = RoleName == TEXT("barrels") && GetNetMode() == NM_Standalone;
        bObserve = GetNetMode() == NM_Standalone &&
            (bProbe || FParse::Param(FCommandLine::Get(), TEXT("WLObserve")));
        bClaimAfterRival = RoleName == TEXT("second");
        bContender = RoleName == TEXT("contest") || bClaimAfterRival;
        FParse::Value(FCommandLine::Get(), TEXT("WLVisit="), PageTest);
        FParse::Value(FCommandLine::Get(), TEXT("WLHaul="), HaulTest);
        bWest = RoleName == TEXT("west");
        bRush = RoleName == TEXT("rush");
        bTogether = RoleName == TEXT("advance");
        bEscort = RoleName == TEXT("escort");
        bPorter = RoleName == TEXT("porter");
        bTrialCheck = RoleName == TEXT("direct") || bWest || bTogether || bRush || bEscort || bSocketTest;
        bWatchChanges = bTrialCheck || bPorter || RoleName == TEXT("witness");
        if (RoleName.StartsWith(TEXT("relief-"))) StationRole = RoleName;
        bWalkingTest = (RoleName == TEXT("walk") && GetNetMode() == NM_Standalone) ||
            bTrialCheck || bPorter || bBarrier || !StationRole.IsEmpty();
        FString Folder;
        FGuid RunId;
        if (bWalkingTest && FParse::Value(FCommandLine::Get(), TEXT("WLFrames="), Folder) &&
            FGuid::ParseExact(Folder, EGuidFormats::Digits, RunId))
        {
            bSurvey = FParse::Param(FCommandLine::Get(), TEXT("WLSurvey"));
            ProofFolder = FPaths::ProjectSavedDir() / TEXT("Proof") / RunId.ToString(EGuidFormats::Digits);
        }
#endif
        bool bRemote = WL_PREVIEW != 0;
        bool bLocal = false;
        bool bAutomated = false;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
        bRemote |= FParse::Param(FCommandLine::Get(), TEXT("WLInvite"));
#endif
#if !UE_BUILD_SHIPPING && !WL_PREVIEW
        bLocal = FParse::Param(FCommandLine::Get(), TEXT("WLObserve"));
        bAutomated = bProbe;
#endif
        SetupPad();
        if (Pad.Screen != FWeirlinePad::RouteScreen::InGame) return;
        if (bRemote || (bLocal && GetNetMode() == NM_Standalone))
        {
            Playtest = MakeShared<FWeirlineStudy>(*this, bRemote, bAutomated);
            Playtest->Begin();
        }
    }
}

void AWeirlineController::EndPlay(const EEndPlayReason::Type Reason)
{
    DetachPad();
    if (Playtest) Playtest->End();
    Playtest.Reset();
    Super::EndPlay(Reason);
}

void AWeirlineController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::W, IE_Pressed, this, &AWeirlineController::ToDesk);
    InputComponent->BindKey(EKeys::A, IE_Pressed, this, &AWeirlineController::ToCot);
    InputComponent->BindKey(EKeys::S, IE_Pressed, this, &AWeirlineController::ToLanding);
    InputComponent->BindKey(EKeys::D, IE_Pressed, this, &AWeirlineController::ToTaps);
    InputComponent->BindKey(EKeys::F8, IE_Pressed, this, &AWeirlineController::MarkPoint);
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AWeirlineController::Fire);
    InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AWeirlineController::Reload);
    InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AWeirlineController::Use);
    InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AWeirlineController::Drop);
    InputComponent->BindKey(EKeys::H, IE_Pressed, this, &AWeirlineController::Treat);
    InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AWeirlineController::Haul);
    InputComponent->BindKey(EKeys::N, IE_Pressed, this, &AWeirlineController::NextTrip);
    InputComponent->BindKey(EKeys::C, IE_Pressed, this, &AWeirlineController::Refit);
    InputComponent->BindKey(EKeys::B, IE_Pressed, this, &AWeirlineController::OpenPack);
    InputComponent->BindKey(EKeys::One, IE_Pressed, this, &AWeirlineController::ReturnToDepot);
    InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AWeirlineController::ReturnToClinic);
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
    if (Pad.Screen != FWeirlinePad::RouteScreen::InGame)
    {
#if !UE_BUILD_SHIPPING
        if (bPadTest && Pad.Screen == FWeirlinePad::RouteScreen::Picking) ExerciseMenu();
#endif
        return;
    }
    if (Pad.bOpen || (Playtest && !Playtest->Playing())) return;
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
    if (Room.bInside) UpdateRoom(DeltaSeconds);
    const bool bStick = Pad.Ready() && Pad.bActive && !Room.bInside;
    const auto Move = bStick ? Weirline::Input::Planar(Pad.Walk(),Weirline::Foreshortening) : Weirline::Input::Stick{};
    const double X = Room.bInside ? 0 : int32(IsInputKeyDown(EKeys::W)) - int32(IsInputKeyDown(EKeys::S));
    const double Y = Room.bInside ? 0 : int32(IsInputKeyDown(EKeys::D)) - int32(IsInputKeyDown(EKeys::A));
    const FVector Travel = (X!=0 || Y!=0) ? FVector(X,Y,0).GetSafeNormal() : FVector(Move.X,Move.Y,0);
    Runner->AddMovementInput(Travel.GetSafeNormal(),Travel.Size());
    if (bStick) PadLook(*Runner);

    bool bRecord = Playtest.IsValid();
    bool bAutomated = false;
#if !UE_BUILD_SHIPPING
    bRecord |= bObserve;
    bAutomated = bProbe;
#endif
    if (bRecord)
    {
        const bool bMark = bMarkPoint;
        bMarkPoint = false;
        Runner->ObserveMovement(Weirline::Input::Axis(Travel.X),Weirline::Input::Axis(Travel.Y),
                                bMark,bAutomated,Playtest.Get());
        if (Playtest) Playtest->Frame(DeltaSeconds, bMark);
        if (bMark && !Playtest)
        {
            Message = TEXT("Spot marked");
            MessageUntil = GetWorld()->GetTimeSeconds() + 1.4;
        }
    }
#if !UE_BUILD_SHIPPING
    if (bWalkingTest)
    {
        ExerciseProbe();
        return;
    }
#endif

    if (Room.bInside || Pad.bActive) return;
    float MouseX, MouseY;
    if (GetMousePosition(MouseX, MouseY))
    {
        LookAtPoint(*Runner, MouseX, MouseY);
    }
}

void AWeirlineController::LookAtPoint(AWeirlineRunner& Runner, float X, float Y)
{
    FVector Aim;
    if (AimPoint(X, Y, Aim))
    {
        const auto Direction = Aim - Runner.GetActorLocation();
        SetControlRotation(FRotator(0, Direction.Rotation().Yaw, 0));
        Runner.SetLookOffset(FVector(Direction.X,Direction.Y,0) * .18);
    }
}

bool AWeirlineController::AimPoint(float X, float Y, FVector& Aim) const
{
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    FVector Eye, Ray;
    if (GetPawn() && DeprojectScreenPositionToWorld(X, Y, Eye, Ray) && Ray.Z < -0.01)
    {
        const double Height = State && State->Watch().Enabled() ?
            Weirline::Crossing::FocusHeight : GetPawn()->GetActorLocation().Z;
        Aim = Eye + Ray * ((Height - Eye.Z) / Ray.Z);
        return !Aim.ContainsNaN();
    }
    return false;
}

void AWeirlineController::ZoomIn()
{
    if (Room.bInside) return;
    if (auto* Runner = Cast<AWeirlineRunner>(GetPawn()))
    {
        Runner->Zoom(-120);
    }
}

void AWeirlineController::ZoomOut()
{
    if (Room.bInside) return;
    if (auto* Runner = Cast<AWeirlineRunner>(GetPawn()))
    {
        Runner->Zoom(120);
    }
}

void AWeirlineController::StartSprint()
{
    if (Room.bInside) return;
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
    if (Room.bInside) return TurnPage(FWardVisit::Input::Use);
    if (CanVisit())
    {
        Pad.bSprint = false;
        Pad.Running.Reset();
        StopSprint();
        Room = FWardVisit{};
        Room.bInside = true;
        Room.Observed = GetWorld()->GetGameState<AWeirlineState>()->Ward().Phase();
        NextPage = GetWorld()->GetTimeSeconds() + .2;
        return;
    }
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
    if (Room.bInside)
    {
        Room = FWardVisit{};
        Pad.bAwaitCenter = true;
        return;
    }
    if (const auto* State = GetWorld()->GetGameState<AWeirlineState>())
    {
        if (PlayerState && State->Locker().Holding(PlayerState->GetPlayerId()))
            return RequestCore(uint8(Weirline::Store::Intent::Lower));
        if (PlayerState && State->Relief().Carrying(PlayerState->GetPlayerId()))
            RequestAid(uint8(Weirline::Recovery::Intent::SetDown));
        else ServerOrder(uint8(Weirline::Action::Drop), State->Read().Revision);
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
    if (!Rifle.CanLift(Now) && Intent != uint8(Weirline::Action::Drop))
    {
        ClientHint(uint8(Weirline::Crossing::Answer::Wait));
        return;
    }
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
    case Weirline::Result::Occupied: Message = TEXT("Cannot lift the motor."); break;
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

void AWeirlineController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AWeirlineController, Ammo);
    DOREPLIFETIME(AWeirlineController, Changing);
    DOREPLIFETIME(AWeirlineController, Staggered);
}

void AWeirlineController::Snapshot()
{
    if (Ammo == Rifle.Count() && Changing == Rifle.Loading() && Staggered == Rifle.Stunned()) return;
    Ammo = Rifle.Count();
    Changing = Rifle.Loading();
    Staggered = Rifle.Stunned();
    if (Playtest) Playtest->Record(3, {Ammo, int32(Changing > 0),
        int32(Staggered > GetWorld()->GetTimeSeconds())});
    UE_LOG(LogTemp, Display, TEXT("WL kit player=%d rounds=%d loading=%d shaken=%d"),
        PlayerState ? PlayerState->GetPlayerId() : INDEX_NONE, Ammo,
        int32(Changing > 0), int32(Staggered > GetWorld()->GetTimeSeconds()));
    ForceNetUpdate();
}

void AWeirlineController::Fire()
{
    if (Room.bInside) return;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !State->Watch().Enabled()) return;
    float X, Y;
    FVector Aim;
    bool bPointer = GetMousePosition(X, Y);
#if !UE_BUILD_SHIPPING
    if (bTrialCheck)
    {
        X = float(ProbeCursor.X);
        Y = float(ProbeCursor.Y);
        bPointer = true;
    }
#endif
    if (bPointer && AimPoint(X, Y, Aim))
    {
        ServerTrigger(FIntPoint(FMath::RoundToInt32(Aim.X), FMath::RoundToInt32(Aim.Y)), false);
    }
}

void AWeirlineController::Reload()
{
    if (Room.bInside) return;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (State && State->Watch().Enabled()) ServerTrigger(FIntPoint::ZeroValue, true);
}

void AWeirlineController::ServerTrigger_Implementation(FIntPoint Aim, bool bChange)
{
    auto* Mode = GetWorld()->GetAuthGameMode<AWeirlineGameMode>();
    const double Now = GetWorld()->GetTimeSeconds();
    if (!Mode || Now < NextTrigger) return;
    NextTrigger = Now + .125;
    Mode->Trigger(*this, Aim, bChange);
}

void AWeirlineController::ClientHint_Implementation(uint8 Result)
{
    using Weirline::Crossing::Answer;
    switch (Answer(Result))
    {
    case Answer::Hands: Message = Bind(Weirline::Input::Command::Back,TEXT("Q")) + TEXT("  SET DOWN TO FIRE"); break;
    case Answer::Full: Message = TEXT("ALREADY FULL"); break;
    default: return;
    }
    MessageUntil = GetWorld()->GetTimeSeconds() + .94;
    UE_LOG(LogTemp, Display, TEXT("WL hint kind=%d"), Result);
}
