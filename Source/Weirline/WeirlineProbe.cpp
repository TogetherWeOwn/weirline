#include "WeirlinePlayer.h"

#if !UE_BUILD_SHIPPING
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "InputKeyEventArgs.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "WeirlineAcoustics.h"
#include "WeirlineMatch.h"
#include "WeirlineYard.h"
#include "WeirlineStudy.h"

void AWeirlineController::ExerciseProbe()
{
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !PlayerState || State->Read().Revision < 0)
    {
        return;
    }
    const auto& V = State->Read();
    const int32 LocalId = PlayerState->GetPlayerId();
    const double Now = GetWorld()->GetTimeSeconds();
    if (LastView != V.Revision)
    {
        LastView = V.Revision;
        SinceChange = Now;
        UE_LOG(LogTemp, Display, TEXT("WL view self=%d rev=%lld phase=%d player=%d x=%d y=%d"),
               LocalId, V.Revision, int32(V.Phase), V.PlayerId, V.Site.X, V.Site.Y);
    }
    if (bSocketTest)
    {
        ExerciseBarrels();
        return;
    }
    if (bBarrier)
    {
        ExerciseBarrier(Now - SinceChange);
        return;
    }
    if (!StationRole.IsEmpty())
    {
        ExerciseRelief();
        return;
    }
    if (bWatchChanges)
    {
        const auto& Stock = State->Locker();
        if (Stock.Enabled() && (SeenDepot != Stock.Revision || SeenVent != Stock.Vent))
        {
            SeenDepot = Stock.Revision;
            SeenVent = Stock.Vent;
            UE_LOG(LogTemp,Display,TEXT("WL shelf rev=%lld serial=%lld place=%d carrier=%d raw=%d clean=%d worn=%d vent=%d"),
                SeenDepot,Stock.Sequence,int32(Stock.Place),Stock.Carrier,Stock.Raw,Stock.Clean,Stock.Masks.Num(),SeenVent);
        }
        const auto& R = State->Ward();
        if (LastPage != R.Step)
        {
            LastPage = R.Step;
            UE_LOG(LogTemp, Display, TEXT("WL viewed step=%d actor=%d cap=%d source=%d decision=%d"),
                LastPage, R.Last, int32(R.bLoose), int32(R.Source), int32(R.Decision));
        }
        const auto& Trial = State->Watch();
        if (LastResolve != Trial.Resolve || LastThreat != Trial.Traveler)
        {
            LastResolve = Trial.Resolve;
            LastThreat = Trial.Traveler;
            UE_LOG(LogTemp, Display, TEXT("WL observe self=%d remaining=%d traveler=%d"),
                   LocalId, LastResolve, LastThreat);
        }
        if (bTrialCheck) ExerciseCrossing();
        if (bPorter) ExercisePorter();
        return;
    }
    if (bWalkingTest)
    {
        ExerciseSolo();
        return;
    }
    if (!bContender)
    {
        return;
    }
    const bool bMayClaim = !bClaimAfterRival || V.Revision == 1;
    if (!bSentTake && bMayClaim && V.Revision <= 1 && State->PlayerArray.Num() >= 2 && Now - SinceChange > .30)
    {
        bSentTake = true;
        ServerOrder(uint8(Weirline::Action::Take), 0);
    }
    else if (!bSentRecovery && V.Revision == 2 && Now - SinceChange > .4)
    {
        const FVector Here = GetPawn()->GetActorLocation();
        const FVector Delta(V.Site.X - Here.X, V.Site.Y - Here.Y, 0);
        if (Delta.SizeSquared() > FMath::Square(90.0))
        {
            GetPawn()->AddMovementInput(Delta.GetSafeNormal());
        }
        else
        {
            bSentRecovery = true;
            Use();
        }
    }
    else if (V.Revision == 3 && V.HeldBy(LocalId) && !bSentInstall)
    {
        const FVector Here = GetPawn()->GetActorLocation();
        const FVector Delta(Weirline::Pump.X - Here.X, Weirline::Pump.Y - Here.Y, 0);
        if (Delta.SizeSquared() > FMath::Square(95.0))
        {
            GetPawn()->AddMovementInput(Delta.GetSafeNormal());
        }
        else
        {
            bSentInstall = true;
            Use();
        }
    }
    else if (V.Revision == 4 && bSentInstall && !bFinished && Now - SinceChange > .5)
    {
        bFinished = true;
        ServerOrder(uint8(Weirline::Action::Install), 3);
    }
}

bool AWeirlineController::FrameReady()
{
    if (ProofFolder.IsEmpty())
    {
        return true;
    }
    if (FScreenshotRequest::IsScreenshotRequested())
    {
        return false;
    }
    if (RequestedFrame == LastView)
    {
        return true;
    }
    RequestedFrame = LastView;
    const auto File = ProofFolder / FString::Printf(TEXT("yard-%lld.png"), LastView);
    FScreenshotRequest::RequestScreenshot(File, false, false);
    return false;
}

bool AWeirlineController::SurveyReady(double Now)
{
    if (!bSurvey || SurveyIndex >= (LastView == 0 ? 8 : 16))
    {
        return true;
    }
    const FKey Wheel = LastView == 0 ? EKeys::MouseScrollUp : EKeys::MouseScrollDown;
    if (AimSince < 0.)
    {
        AimSince = Now;
        if (SurveyIndex % 8 == 0)
        {
            InputKey(FInputKeyEventArgs::CreateSimulated(Wheel, IE_Pressed, 1.f));
            InputKey(FInputKeyEventArgs::CreateSimulated(Wheel, IE_Released, 0.f));
        }
    }
    int32 W, H;
    GetViewportSize(W, H);
    const double Angle = FMath::DegreesToRadians(double(135 + 45 * SurveyIndex));
    const double East = FMath::Sin(Angle);
    const double Up = FMath::Cos(Angle);
    auto* Runner = CastChecked<AWeirlineRunner>(GetPawn());
    LookAtPoint(*Runner, W * (.5 + .26 * East), H * .5 - .26 * W * Weirline::Foreshortening * Up);
    if (Now - AimSince < .65)
    {
        return false;
    }
    const auto At = Runner->GetActorLocation();
    FVector2D Pixel, Right, North;
    if (!ProjectWorldLocationToScreen(At, Pixel) ||
        !ProjectWorldLocationToScreen(At + FVector(0,100,0), Right) ||
        !ProjectWorldLocationToScreen(At + FVector(100,0,0), North) || Right.X <= Pixel.X)
    {
        UE_LOG(LogTemp, Error, TEXT("WL could not project the survey points"));
        bSurvey = false;
        return false;
    }
    const auto& V = GetWorld()->GetGameState<AWeirlineState>()->Read();
    const double Bearing = FMath::RadiansToDegrees(FMath::Atan2(North.X - Pixel.X, Pixel.Y - North.Y));
    const double Lead = (W * .5 - Pixel.X) * East - (H * .5 - Pixel.Y) * Up / Weirline::Foreshortening;
    UE_LOG(LogTemp, Display, TEXT("WL look index=%d loaded=%d heading=%d north=%d width=%d lead=%d px=%d py=%d"),
        SurveyIndex, int32(V.HeldBy(PlayerState->GetPlayerId())), FMath::RoundToInt32(Runner->GetActorRotation().Yaw),
        FMath::RoundToInt32(Bearing), FMath::RoundToInt32(100. * W / (Right.X - Pixel.X)),
        FMath::RoundToInt32(1000. * Lead / W), FMath::RoundToInt32(Pixel.X), FMath::RoundToInt32(Pixel.Y));
    const auto File = ProofFolder / FString::Printf(TEXT("look-%d.png"), SurveyIndex++);
    FScreenshotRequest::RequestScreenshot(File, false, false);
    AimSince = -1;
    return false;
}

void AWeirlineController::CaptureStrafe()
{
    const APawn* Runner = GetPawn();
    FVector2D Pixel;
    if (ProjectWorldLocationToScreen(Runner->GetActorLocation(), Pixel))
    {
        const auto Velocity = Runner->GetVelocity();
        UE_LOG(LogTemp, Display, TEXT("WL strafe heading=%d moving=%d speed=%d px=%d py=%d"),
            FMath::RoundToInt32(Runner->GetActorRotation().Yaw), FMath::RoundToInt32(Velocity.Rotation().Yaw),
            FMath::RoundToInt32(Velocity.Size2D()), FMath::RoundToInt32(Pixel.X), FMath::RoundToInt32(Pixel.Y));
        FScreenshotRequest::RequestScreenshot(ProofFolder / TEXT("strafe.png"), false, false);
        bCapturedStrafe = true;
    }
}

void AWeirlineController::ExerciseKey(const FKey& Button, bool bDown)
{
    UE_LOG(LogTemp, Display, TEXT("WL key name=%s state=%s"),
           *Button.GetFName().ToString(), bDown ? TEXT("down") : TEXT("up"));
    if (bPadTest) return GamepadKey(Button,bDown);
    InputKey(FInputKeyEventArgs::CreateSimulated(Button, bDown ? IE_Pressed : IE_Released,
                                                 bDown ? 1.f : 0.f));
}

static void ProbeLanes(const AWeirlineRunner& Runner)
{
    const auto* Capsule = Runner.GetCapsuleComponent();
    const double Z = Capsule->GetScaledCapsuleHalfHeight() + 2.;
    const auto CheckLane = [&](const TCHAR* Name, FVector From, FVector To)
    {
        FHitResult Hit;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(WeirlineWalk), false, &Runner);
        const bool bBlocked = Runner.GetWorld()->SweepSingleByChannel(Hit, From, To,
            FQuat::Identity, Capsule->GetCollisionObjectType(), Capsule->GetCollisionShape(), Query);
        UE_LOG(LogTemp, Display, TEXT("WL lane name=%s hit=%s cm=%.1f"),
            Name, bBlocked ? *GetNameSafe(Hit.GetComponent()) : TEXT("clear"), Hit.Distance);
    };
    CheckLane(TEXT("west"), {-155, 385, Z}, {-155, 531, Z});
    CheckLane(TEXT("turn"), {-155, 531, Z}, {-47, 531, Z});
    CheckLane(TEXT("across"), {-47, 531, Z}, {-47, 676, Z});
    CheckLane(TEXT("shed"), {-945, 89, Z}, {-1079, 343, Z});
    CheckLane(TEXT("tank"), {-155, 450, Z}, {-155, 683, Z});
    CheckLane(TEXT("sacks"), {-899, 62, Z}, {-1146, 302, Z});
    CheckLane(TEXT("relay"), {-120, 375, Z}, {170, 375, Z});
}

void AWeirlineController::ExerciseBarrels()
{
    auto* Runner = Cast<AWeirlineRunner>(GetPawn());
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!Runner || !State || !State->GetYard() || !State->GetYard()->HasArt()) return;
    const double Now = GetWorld()->GetTimeSeconds();
    if (TappedKey.IsValid())
    {
        if (TappedKey == EKeys::LeftMouseButton)
        {
            const auto& Events = State->GetYard()->Marks();
            if (Events.IsEmpty() || Events.Last().Time < LastProbeShot ||
                Events.Last().Event.Kind != uint8(Weirline::Crossing::Answer::Shot) ||
                Now - Events.Last().Time >= .094)
            {
                UE_LOG(LogTemp,Error,TEXT("WL missing shot window %d"), SocketStep-1);
            }
            else
            {
                const auto File = ProofFolder / FString::Printf(TEXT("flash-%02d.png"), SocketStep-1);
                FScreenshotRequest::RequestScreenshot(File,false,false);
            }
        }
        ExerciseKey(TappedKey, false);
        TappedKey = FKey();
    }
    if (LastProbeShot >= 0. && Now - LastProbeShot < .3) return;
    if (SocketStep >= 16 || ProofFolder.IsEmpty() || Now > 35)
    {
        UE_LOG(LogTemp, Display, TEXT("WL barrel end shots=%d"),SocketStep);
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
        return;
    }
    if (!Ammo)
    {
        if (Changing <= 0 && ReloadAfterShot != SocketStep)
        {
            ReloadAfterShot = SocketStep;
            TappedKey = EKeys::R;
            ExerciseKey(TappedKey, true);
        }
        return;
    }
    const double Heading = 45. * (SocketStep % 8);
    const auto Position = Runner->GetActorLocation();
    const FVector Aim = FVector(Position.X, Position.Y, Weirline::Crossing::FocusHeight) +
        FRotator(0,Heading,0).Vector() * 260.;
    if (!ProjectWorldLocationToScreen(Aim, ProbeCursor)) return;
    if (bPadTest)
    {
        ExerciseAim(Aim);
        if (SocketStep == 8 && ZoomPresses < 10)
        {
            TappedKey = EKeys::MouseScrollUp;
            ExerciseKey(TappedKey,true);
            ++ZoomPresses;
            return;
        }
    }
    else LookAtPoint(*Runner,float(ProbeCursor.X),float(ProbeCursor.Y));
    if (AimSince < 0.)
    {
        if (SocketStep == 8 && !bPadTest) Runner->Zoom(-1200);
        AimSince = Now;
        return;
    }
    const double Wait = (SocketStep == 0 || SocketStep == 8) ? .85 : .39;
    if (Now - AimSince < Wait || FScreenshotRequest::IsScreenshotRequested()) return;
    FVector Tip;
    FVector2D SocketPixel;
    if (!Runner->BarrelTip(Tip) || !ProjectWorldLocationToScreen(Tip,SocketPixel)) return;
    if (FMath::Abs(FMath::FindDeltaAngleDegrees(Runner->GetActorRotation().Yaw, Heading)) > 1.) return;
    if (RequestedFrame != SocketStep)
    {
        if (bPadTest)
        {
            FVector2D Start, End;
            if (!ProjectWorldLocationToScreen(FVector(Position.X,Position.Y,Weirline::Crossing::FocusHeight),Start) ||
                !ProjectWorldLocationToScreen(SightPoint(),End)) return;
            UE_LOG(LogTemp,Display,TEXT("WL sight id=%d start=%.3f,%.3f end=%.3f,%.3f"),
                SocketStep,Start.X,Start.Y,End.X,End.Y);
        }
        RequestedFrame = SocketStep;
        if (SocketStep == 0) ProbeLanes(*Runner);
        const auto File = ProofFolder / FString::Printf(TEXT("before-%02d.png"), SocketStep);
        FScreenshotRequest::RequestScreenshot(File,false,false);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("WL barrel id=%d angle=%d px=%.2f py=%.2f"),
        SocketStep, int32(Heading), SocketPixel.X, SocketPixel.Y);
    TappedKey = EKeys::LeftMouseButton;
    ExerciseKey(TappedKey,true);
    LastProbeShot = Now;
    AimSince = -1.;
    ++SocketStep;
}

void AWeirlineController::ExerciseBarrier(double Age)
{
    // Start at rest, walk into the pump, mark it, back out, then stand still.
    constexpr double Times[] = {.55, 8.6, 8.8, 9.0, 10.1, 10.8};
    if (BarrierStep == 1 && !DriveHeld(EKeys::W))
    {
        ExerciseKey(EKeys::W, true);
    }
    if (BarrierStep >= 6 || Age < Times[BarrierStep]) return;
    switch (BarrierStep++)
    {
        case 0: ExerciseKey(EKeys::W, true); break;
        case 1: ExerciseKey(EKeys::F8, true); break;
        case 2: ExerciseKey(EKeys::F8, false); break;
        case 3: ExerciseKey(EKeys::W, false); ExerciseKey(EKeys::S, true); break;
        case 4: ExerciseKey(EKeys::S, false); break;
        case 5:
            if (Playtest) Playtest->FinishDrive();
            else UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
            break;
    }
}

void AWeirlineController::ExerciseSolo()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (TappedKey.IsValid())
    {
        ExerciseKey(TappedKey, false);
        TappedKey = FKey();
    }
    const auto Tap = [this](const FKey& Button)
    {
        TappedKey = Button;
        ExerciseKey(Button, true);
    };
    const double Age = Now - SinceChange;
    if (Age < .55 || bFinished)
    {
        return;
    }
    if (LastView == 0 && bSentTake && !Response().IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("WL first lift failed at the loading pad"));
        bFinished = true;
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
        return;
    }
    const auto Here = GetPawn()->GetActorLocation();
    const auto Speed = GetPawn()->GetVelocity().Size2D();
    switch (LastView)
    {
    case 0:
        if (!bSentTake && (ProofFolder.IsEmpty() || Age > 3) && FrameReady() && SurveyReady(Now))
        {
            bSentTake = true;
            Tap(EKeys::E);
        }
        break;

    case 1:
        if (Halted < 0)
        {
            if (!bStartedSprint)
            {
                ExerciseKey(EKeys::LeftShift, true);
                ExerciseKey(EKeys::W, true);
                bStartedSprint = true;
            }
            PeakSpeed = FMath::Max(PeakSpeed, Speed);
            if (bSurvey && !bCapturedStrafe && Speed >= 350 && Here.X < -500)
            {
                CaptureStrafe();
            }
            if (Here.X < -430)
            {
                return;
            }
            ExerciseKey(EKeys::W, false);
            ExerciseKey(EKeys::LeftShift, false);
            Halted = Now;
            UE_LOG(LogTemp, Display, TEXT("WL sprint speed=%d"), FMath::RoundToInt32(PeakSpeed));
            PeakSpeed = 0;
        }
        if (Now - Halted < .45 || !FrameReady() || !SurveyReady(Now))
        {
            return;
        }
        if (!bTriedEarly)
        {
            bTriedEarly = true;
            Halted = Now;
            Tap(EKeys::E);
        }
        else if (!bSentDrop)
        {
            bSentDrop = true;
            Tap(EKeys::Q);
        }
        break;

    case 2:
        if (!bSentRecovery && FrameReady())
        {
            bSentRecovery = true;
            Tap(EKeys::E);
        }
        break;

    case 3:
    {
        if (!bStartedWalk)
        {
            ExerciseKey(EKeys::W, true);
            Halted = -1;
            bStartedWalk = true;
        }
        PeakSpeed = FMath::Max(PeakSpeed, Speed);
        if (Halted < 0 && Here.X >= Weirline::Pump.X - 95)
        {
            ExerciseKey(EKeys::W, false);
            UE_LOG(LogTemp, Display, TEXT("WL walk speed=%d"), FMath::RoundToInt32(PeakSpeed));
            Halted = Now;
        }
        if (Halted >= 0 && !bSentInstall && Now - Halted >= .45 && FrameReady())
        {
            bSentInstall = true;
            Tap(EKeys::E);
        }
        break;
    }

    case 4:
        if (FrameReady())
        {
            if (FParse::Param(FCommandLine::Get(), TEXT("WLCheckMix")))
            {
                if (Age < 3.)
                {
                    return;
                }
                const auto* Yard = GetWorld()->GetGameState<AWeirlineState>()->GetYard();
                const auto* Audio = Yard ? Yard->FindComponentByClass<UWeirlineAcoustics>() : nullptr;
                if (!Audio || !Audio->SaveTake(ProofFolder))
                {
                    UE_LOG(LogTemp, Error, TEXT("WL could not save the yard generator output"));
                }
            }
            bFinished = true;
            UE_LOG(LogTemp, Display, TEXT("WL walk complete"));
            UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
        }
        break;
    }
}
#endif
