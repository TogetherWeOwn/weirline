#include "WeirlinePlayer.h"

#if !UE_BUILD_SHIPPING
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

void AWeirlineController::ExerciseSolo()
{
    const double Now = GetWorld()->GetTimeSeconds();
    const auto Key = [this](const FKey& Button, bool bDown)
    {
        UE_LOG(LogTemp, Display, TEXT("WL key name=%s state=%s"),
               *Button.GetFName().ToString(), bDown ? TEXT("down") : TEXT("up"));
        InputKey(FInputKeyEventArgs::CreateSimulated(Button, bDown ? IE_Pressed : IE_Released,
                                                     bDown ? 1.f : 0.f));
    };
    if (TappedKey.IsValid())
    {
        Key(TappedKey, false);
        TappedKey = FKey();
    }
    const auto Tap = [this, &Key](const FKey& Button)
    {
        TappedKey = Button;
        Key(Button, true);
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
        if (!bSentTake && (ProofFolder.IsEmpty() || Age > 3) && FrameReady())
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
                Key(EKeys::LeftShift, true);
                Key(EKeys::W, true);
                bStartedSprint = true;
            }
            PeakSpeed = FMath::Max(PeakSpeed, Speed);
            if (Here.X < -430)
            {
                return;
            }
            Key(EKeys::W, false);
            Key(EKeys::LeftShift, false);
            Halted = Now;
            UE_LOG(LogTemp, Display, TEXT("WL sprint speed=%d"), FMath::RoundToInt32(PeakSpeed));
            PeakSpeed = 0;
        }
        if (Now - Halted < .45 || !FrameReady())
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
            Key(EKeys::W, true);
            bStartedWalk = true;
        }
        PeakSpeed = FMath::Max(PeakSpeed, Speed);
        if (!bSentInstall && Here.X >= Weirline::Pump.X - 95)
        {
            Key(EKeys::W, false);
            UE_LOG(LogTemp, Display, TEXT("WL walk speed=%d"), FMath::RoundToInt32(PeakSpeed));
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
