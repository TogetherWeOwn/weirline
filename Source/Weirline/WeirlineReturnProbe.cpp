#include "WeirlinePlayer.h"

#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "WeirlineAcoustics.h"
#include "WeirlineMatch.h"
#include "WeirlineYard.h"

void AWeirlineController::ExerciseDeparture()
{
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    const auto& Box = State->Locker();
    const double Now = GetWorld()->GetTimeSeconds();
    if (StepStart < 0) StepStart = Now;
    const double Age = Now - StepStart;
    if (TappedKey.IsValid())
    {
        ExerciseKey(TappedKey,false);
        TappedKey = FKey();
    }
    if (Age > 6. || Box.bFault || Box.Place != ECorePlace::None || State->Read().Revision != 0 ||
        State->Ward().Step != 0 || !State->Watch().Enabled() || State->Watch().Resolve != 2)
    {
        UE_LOG(LogTemp,Error,TEXT("WL new departure failed"));
    }
    else if (!bFittedFilter)
    {
        if (Age < 1.1 || !Box.Clean) return;
        bFittedFilter = true;
        TappedKey = EKeys::B;
        ExerciseKey(TappedKey,true);
        return;
    }
    else if (Age < 1.8 || !Box.Masks.Contains(PlayerState->GetPlayerId())) return;
    else if (!bCapturedPage)
    {
        bCapturedPage = true;
        FScreenshotRequest::RequestScreenshot(ProofFolder/TEXT("home/depart.png"),false,false);
        return;
    }
    else if (FScreenshotRequest::IsScreenshotRequested() || Age < 2.4) return;
    else UE_LOG(LogTemp,Display,TEXT("WL departure equipped serial=%lld"),Box.Sequence);
    bFinished = true;
    UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
}

void AWeirlineController::ExerciseReturn()
{
    using Phase = EHomeDrive;
    using Pulse = Weirline::Store::Effect;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    const auto& Box = State->Locker();
    const double Now = GetWorld()->GetTimeSeconds();
    const double Age = Now - StepStart;
    const auto Here = GetPawn()->GetActorLocation();
    const int32 X = FMath::RoundToInt32(Here.X), Y = FMath::RoundToInt32(Here.Y);
    const int32 Id = PlayerState->GetPlayerId();
    const bool bLoaded = Box.Holding(Id);
    const bool bEquipped = Box.Masks.Contains(Id);
    const bool bDetour = HaulTest == 3;
    if (TappedKey.IsValid())
    {
        ExerciseKey(TappedKey,false);
        TappedKey = FKey();
    }
    const auto Quit = [this]()
    {
        bFinished = true;
        UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
    };
    if (Age > 10. || Box.bFault || Room.bInside)
    {
        UE_LOG(LogTemp,Error,TEXT("WL home stopped step=%d x=%d y=%d rev=%lld place=%d vent=%d"),
            int32(HomeDrive),X,Y,Box.Revision,int32(Box.Place),int32(Box.Vent));
        return Quit();
    }
    if (FScreenshotRequest::IsScreenshotRequested() || ReturnFrame.IsValid()) return;
    const auto Step = [&](Phase Next)
    {
        HomeDrive = Next;
        StepStart = Now;
    };
    const auto Press = [&](FKey Key, Phase Next)
    {
        TappedKey = Key;
        ExerciseKey(Key,true);
        Step(Next);
    };
    const auto Snap = [&](const TCHAR* Name)
    {
        UE_LOG(LogTemp, Display, TEXT("WL return frame=%s"),Name);
        const FString Receipt = FString::Printf(TEXT("WL haul name=%s x=%d y=%d serial=%lld place=%d vent=%d"),
            Name,X,Y,Box.Sequence,int32(Box.Place),int32(Box.Vent));
        ReturnFrame = FScreenshotRequest::OnScreenshotRequestProcessed().AddWeakLambda(this,[this,Receipt]()
        {
            UE_LOG(LogTemp,Display,TEXT("%s"),*Receipt);
            const auto Handle = ReturnFrame;
            ReturnFrame.Reset();
            FScreenshotRequest::OnScreenshotRequestProcessed().Remove(Handle);
        });
        FScreenshotRequest::RequestScreenshot(ProofFolder / TEXT("home") / (FString(Name)+TEXT(".png")),false,false);
    };
    const auto SeeThenPress = [&](const TCHAR* Name, FKey Key, Phase Next)
    {
        if (!bCapturedReturn)
        {
            Snap(Name);
            bCapturedReturn = true;
            return;
        }
        bCapturedReturn = false;
        Press(Key,Next);
    };
    switch (HomeDrive)
    {
    case Phase::Collect:
        if (Box.Place != ECorePlace::Ground || Age < .36) return;
        SeeThenPress(TEXT("find"),EKeys::B,Phase::Lift);
        break;
    case Phase::Lift:
        if (!bLoaded || Age < .45) return;
        SeeThenPress(TEXT("loaded"),EKeys::Q,Phase::SetDown);
        break;
    case Phase::SetDown:
        if (Box.Place != ECorePlace::Ground || Age < .45) return;
        SeeThenPress(TEXT("setdown"),EKeys::B,Phase::Reclaim);
        break;
    case Phase::Reclaim:
        if (!bLoaded || Age < .45) return;
        Press(EKeys::C,Phase::HeadOut);
        break;
    case Phase::HeadOut:
        if (!bLoaded || Age < .53 || Response() != TEXT("GET CLOSER")) return;
        if (bDetour) ExerciseKey(EKeys::A,true);
        else ExerciseKey(EKeys::S,true);
        Step(bDetour ? Phase::Skirt : Phase::Approach);
        break;
    case Phase::Skirt:
        if (Y > -204) return;
        ExerciseKey(EKeys::A,false);
        ExerciseKey(EKeys::S,true);
        Step(Phase::Approach);
        break;
    case Phase::Approach:
        if (Pulse(Box.Vent) != Pulse::Warning || X > 318) return;
        Snap(TEXT("warning"));
        Step(Phase::Cross);
        break;
    case Phase::Cross:
        if (Pulse(Box.Vent) == Pulse::Warning) return;
        if (HaulTest == 1)
        {
            if (Pulse(Box.Vent) != Pulse::Released || Box.Place != ECorePlace::Ground) return;
            ExerciseKey(EKeys::S,false);
            Step(Phase::Hot);
            return;
        }
        if (!bLoaded || Pulse(Box.Vent) != (bDetour ? Pulse::Missed : Pulse::Protected)) return;
        Snap(TEXT("clear"));
        Step(Phase::Walk);
        break;
    case Phase::Hot:
        if (Age < .22) return;
        SeeThenPress(TEXT("burst"),EKeys::B,Phase::Retry);
        break;
    case Phase::Retry:
        if (Age < .37 || !bHotRefused || !Response().IsEmpty() || Box.Place != ECorePlace::Ground) return;
        Step(Phase::Recover);
        break;
    case Phase::Recover:
        if (State->GetServerWorldTimeSeconds() < Box.Strike+Weirline::Store::VentSeconds+.38) return;
        SeeThenPress(TEXT("cool"),EKeys::B,Phase::Walk);
        break;
    case Phase::Walk:
        if (!bLoaded) return;
        if (HaulTest == 1 && !DriveHeld(EKeys::S)) ExerciseKey(EKeys::S,true);
        if (bDetour && X <= -658)
        {
            ExerciseKey(EKeys::S,false);
            ExerciseKey(EKeys::D,true);
            Step(Phase::Rejoin);
        }
        else if (!bDetour && X <= -854)
        {
            ExerciseKey(EKeys::S,false);
            Step(Phase::Bank);
        }
        break;
    case Phase::Rejoin:
        if (Y < -90) return;
        ExerciseKey(EKeys::D,false);
        ExerciseKey(EKeys::S,true);
        Step(Phase::Bank);
        break;
    case Phase::Bank:
        if (bDetour && DriveHeld(EKeys::S))
        {
            if (X > -854) return;
            ExerciseKey(EKeys::S,false);
            StepStart = Now;
            return;
        }
        if (!bLoaded || Age < .61 || !Weirline::InReach({X,Y},Weirline::Depot)) return;
        SeeThenPress(TEXT("depot"),EKeys::B,Phase::Refit);
        break;
    case Phase::Refit:
        if (Box.Place != ECorePlace::Banked || Box.Raw < 1 || Age < .67) return;
        SeeThenPress(TEXT("banked"),EKeys::C,Phase::Wear);
        break;
    case Phase::Wear:
        if (Box.Raw || !Box.Clean || Age < .67) return;
        SeeThenPress(TEXT("rebuilt"),EKeys::B,Phase::Remove);
        break;
    case Phase::Remove:
        if (!bEquipped || Age < .67) return;
        SeeThenPress(TEXT("worn"),EKeys::B,Phase::Finish);
        break;
    case Phase::Finish:
        if (bEquipped || !Box.Clean || Age < .95) return;
        auto* Audio = State->GetYard()->FindComponentByClass<UWeirlineAcoustics>();
        if (!Audio || !Audio->SaveTake(ProofFolder / TEXT("home")))
            UE_LOG(LogTemp,Error,TEXT("WL return sound missing"));
        if (FParse::Param(FCommandLine::Get(),TEXT("WLRepeat")))
        {
            bFinished = true;
            UE_LOG(LogTemp,Display,TEXT("WL crossing complete path=direct"));
            ExerciseKey(EKeys::N,true);
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("WL crossing complete path=%s"),
            bWest ? TEXT("west") : bTogether ? TEXT("advance") : TEXT("direct"));
        return Quit();
    }
}
#endif
