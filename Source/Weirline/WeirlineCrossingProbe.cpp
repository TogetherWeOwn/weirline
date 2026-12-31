#include "WeirlinePlayer.h"

#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "WeirlineAcoustics.h"
#include "WeirlineMatch.h"
#include "WeirlineYard.h"
#include "WeirlineRoutes.h"

void AWeirlineController::ExercisePorter()
{
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    const APawn* Runner = GetPawn();
    if (!State || !Runner || !State->Watch().Enabled() || bFinished) return;
    const auto& V = State->Read();
    const double Now = GetWorld()->GetTimeSeconds();
    if (TappedKey.IsValid())
    {
        ExerciseKey(TappedKey, false);
        TappedKey = FKey();
    }
    if (State->PlayerArray.Num()<2) return;
    if (TestStart < 0) TestStart = Now;
    if (V.Revision==0 && !bSentTake && Now-TestStart>1.3)
    {
        bSentTake = true;
        TappedKey = EKeys::E;
        ExerciseKey(TappedKey,true);
    }
    if (V.Phase==EMotorPhase::Fitted)
    {
        bFinished = true;
        UE_LOG(LogTemp, Display, TEXT("WL porter complete rounds=%d"), Ammo);
        return;
    }
    if (!V.HeldBy(PlayerState->GetPlayerId())) return;
    if (!bStartedWalk && State->Watch().Resolve==1)
    {
        UE_LOG(LogTemp, Display, TEXT("WL porter moving remaining=%d"), State->Watch().Resolve);
        bStartedWalk = true;
        ExerciseKey(EKeys::W,true);
    }
    if (bStartedWalk && Halted < 0 && Runner->GetActorLocation().X >= 835.)
    {
        ExerciseKey(EKeys::W,false);
        Halted = Now;
    }
    if (Halted >= 0 && Now-Halted>.44 && !bSentInstall)
    {
        bSentInstall = true;
        TappedKey = EKeys::E;
        ExerciseKey(TappedKey,true);
    }
}

void AWeirlineController::ExerciseCrossing()
{
    using namespace Weirline::Crossing;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    auto* Runner = Cast<AWeirlineRunner>(GetPawn());
    if (bFinished || !State || !Runner) return;
    const auto& V = State->Read();
    const bool bSalvage = Weirline::Local::Salvage(*GetWorld());
    if (bSalvage && SalvageDrive != ESalvageDrive::Outside) return ExerciseSalvage();
    if (HaulTest && GetWorld()->URL.HasOption(TEXT("WLNext")))
    {
        ExerciseDeparture();
        return;
    }
    if (bHauling) return ExerciseReturn();
    if (PageIndex >= 0) return ExerciseWard();
    const auto& Guard = State->Watch();
    const double Now = GetWorld()->GetTimeSeconds();
    const double Age = Now - StepStart;
    const auto Here = Runner->GetActorLocation();
    const int32 LocalId = PlayerState->GetPlayerId();
    const auto* Yard = State->GetYard();
    const auto Quit = [this]()
    {
        bFinished = true;
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
    };
    if (TestStart < 0 || (Drive==EDrive::WaitForLift && V.Revision==0))
    {
        TestStart = Now;
        StepStart = Now;
    }
    if (Now - TestStart > 36. || (StepStart >= 0 && Age > 9.))
    {
        UE_LOG(LogTemp, Error, TEXT("WL trial stalled step=%d x=%d y=%d rev=%lld remain=%d ammo=%d"),
            int32(Drive),FMath::RoundToInt32(Here.X),FMath::RoundToInt32(Here.Y),V.Revision,Guard.Resolve,Ammo);
        Quit();
        return;
    }
    if (!Guard.Enabled() || !Yard || !Yard->Flashes() || ProofFolder.IsEmpty()) return;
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
    const auto Step = [&](EDrive Next)
    {
        Drive = Next;
        StepStart = Now;
    };
    const auto Photo = [&](const TCHAR* Name)
    {
        UE_LOG(LogTemp, Display, TEXT("WL plate name=%s x=%d y=%d ammo=%d remaining=%d rev=%lld"),
            Name,FMath::RoundToInt32(Here.X),FMath::RoundToInt32(Here.Y),Ammo,Guard.Resolve,V.Revision);
        FScreenshotRequest::RequestScreenshot(ProofFolder / (FString(Name)+TEXT(".png")),false,false);
    };
    const auto Align = [&](int32 X, int32 Y)
    {
        if (ProjectWorldLocationToScreen(FVector(X,Y,FocusHeight), ProbeCursor))
        {
            if (bPadTest) ExerciseAim(FVector(X,Y,FocusHeight));
            else LookAtPoint(*Runner,float(ProbeCursor.X),float(ProbeCursor.Y));
        }
    };
    const auto Click = [&](int32 X, int32 Y, EDrive Next)
    {
        Align(X,Y);
        int32 W = 0, H = 0;
        GetViewportSize(W,H);
        if (ProbeCursor.X < 0 || ProbeCursor.Y < 0 || ProbeCursor.X >= W || ProbeCursor.Y >= H)
        {
            UE_LOG(LogTemp, Error, TEXT("WL trial target outside view"));
            Quit();
            return;
        }
        UE_LOG(LogTemp, Display, TEXT("WL pointer px=%d py=%d width=%d height=%d"),
            FMath::RoundToInt32(ProbeCursor.X),FMath::RoundToInt32(ProbeCursor.Y),W,H);
        Tap(EKeys::LeftMouseButton);
        Step(Next);
    };
    if (FScreenshotRequest::IsScreenshotRequested()) return;
    const double ServerNow = State->GetServerWorldTimeSeconds();
    const auto Kit = Rifle.Setup();
    switch (Drive)
    {
    case EDrive::Pad:
        if (HaulTest == 2 && !State->Locker().Masks.Contains(LocalId))
        {
            if (Now-TestStart < 1.1 || bFittedFilter || !State->Locker().Enabled()) return;
            bFittedFilter = true;
            UE_LOG(LogTemp, Display, TEXT("WL start gear"));
            Tap(EKeys::B);
            return;
        }
        if (bEscort)
        {
            if (Now-TestStart < .55) return;
            Photo(TEXT("arrival"));
            Step(EDrive::WaitForLift);
            break;
        }
        if (Now-TestStart < 2.5 || (bTogether && State->PlayerArray.Num()<2)) return;
        Photo(TEXT("arrival"));
        Tap(EKeys::E);
        Step(EDrive::Lift);
        break;
    case EDrive::WaitForLift:
        if (V.Revision!=1 || V.Phase!=EMotorPhase::Held || V.HeldBy(LocalId) || Now-SinceChange<.5) return;
        Photo(TEXT("porter"));
        ExerciseKey(EKeys::W,true);
        Step(EDrive::DrawFire);
        break;
    case EDrive::DrawFire:
        if (Here.X < -556.) return;
        ExerciseKey(EKeys::W,false);
        Step(EDrive::Cover);
        break;
    case EDrive::Cover:
        Align(Lookout.X,Lookout.Y);
        if (Guard.Traveler==LocalId && RequestedFrame<1)
        {
            Photo(TEXT("decoy"));
            RequestedFrame=1;
        }
        if (Guard.Traveler==LocalId && Age>.2) Click(Lookout.X,Lookout.Y,EDrive::FollowUp);
        break;
    case EDrive::FollowUp:
        Align(Lookout.X,Lookout.Y);
        if (Guard.Resolve==1 && RequestedFrame<2)
        {
            Photo(TEXT("pause"));
            RequestedFrame=2;
        }
        if (Guard.Resolve==1 && Age>.60) Click(Lookout.X,Lookout.Y,EDrive::CatchUp);
        break;
    case EDrive::CatchUp:
        if (Guard.Resolve!=0) return;
        if (Age>.35 && !bStartedWalk)
        {
            Photo(TEXT("clear"));
            bStartedWalk = true;
            ExerciseKey(EKeys::W,true);
        }
        if (Here.X<580.) return;
        ExerciseKey(EKeys::W,false);
        Step(EDrive::AtPump);
        break;
    case EDrive::AtPump:
        if (Age>.5 && RequestedFrame<3)
        {
            Photo(TEXT("together"));
            RequestedFrame=3;
        }
        if (V.Phase==EMotorPhase::Fitted) Step(EDrive::Delivery);
        break;
    case EDrive::Lift:
        if (!V.HeldBy(LocalId) || Age<=.52) return;
        if (!bRush) Click(-530,-92,EDrive::Busy);
        else
        {
            ExerciseKey(EKeys::LeftShift,true);
            Step(EDrive::Still);
        }
        break;
    case EDrive::Still:
        if (Age<.8) return;
        Photo(TEXT("loaded"));
        ExerciseKey(EKeys::W,true);
        Step(EDrive::Running);
        break;
    case EDrive::Running:
        UE_LOG(LogTemp, Display, TEXT("WL stride time=%d x=%d y=%d speed=%d wind=%d locked=%d shift=%d rate=%d"),
            FMath::RoundToInt32(1000.*Age), FMath::RoundToInt32(Here.X), FMath::RoundToInt32(Here.Y),
            FMath::RoundToInt32(Runner->GetVelocity().Size2D()), int32(Runner->Reserve()),
            int32(Runner->Winded()), int32(Runner->SprintHeld()), int32(V.Rate()));
        if (Age>=.9 && RequestedFrame<1)
        {
            Photo(TEXT("stride"));
            RequestedFrame=1;
        }
        if (Age>=2.2 && RequestedFrame<2)
        {
            Photo(TEXT("reserve"));
            RequestedFrame=2;
        }
        if (Age>=2.45 && RequestedFrame<3)
        {
            ExerciseKey(EKeys::LeftShift,false);
            RequestedFrame=3;
        }
        if (Age>=3.55 && RequestedFrame<4)
        {
            Photo(TEXT("walking"));
            RequestedFrame=4;
        }
        if (Age>=4.1 && RequestedFrame<5)
        {
            ExerciseKey(EKeys::LeftShift,true);
            RequestedFrame=5;
        }
        if (Here.X < 825.) return;
        ExerciseKey(EKeys::W,false);
        ExerciseKey(EKeys::LeftShift,false);
        Photo(TEXT("finish"));
        Step(EDrive::Arrival);
        break;
    case EDrive::Busy:
        if (Age<.42 || Response().IsEmpty()) return;
        Photo(TEXT("loaded"));
        ExerciseKey(EKeys::W,true);
        if (bWest) ExerciseKey(EKeys::LeftShift,true);
        Step(bWest ? EDrive::Turn : EDrive::Direct);
        break;
    case EDrive::Direct:
        if (Here.X < -456.) return;
        ExerciseKey(EKeys::W,false);
        Step(EDrive::InView);
        break;
    case EDrive::InView:
        if (Guard.Traveler==LocalId && Guard.FireAt-ServerNow < .32)
        {
            Photo(TEXT("lock"));
            Step(EDrive::WaitForReturn);
        }
        break;
    case EDrive::WaitForReturn:
        if (bSalvage && !bSawProtection && V.HeldBy(LocalId) && State->Locker().Armored!=LocalId &&
            Response().StartsWith(TEXT("PLATE SPENT")))
        {
            if (Care.Injured()) return;
            bSawProtection=true;
            Photo(TEXT("stopped"));
            UE_LOG(LogTemp,Display,TEXT("WL kept motor after hit rev=%lld"),V.Revision);
            return;
        }
        if (V.Revision==2 && V.Phase==EMotorPhase::Ground && Staggered > ServerNow)
        {
            Photo(TEXT("stagger"));
            Step(EDrive::Recover);
        }
        break;
    case EDrive::Recover:
        Align(-430,-490);
        if (ServerNow>=Staggered) Click(-430,-490,EDrive::Blocked);
        break;
    case EDrive::Blocked:
        if (Ammo==Kit.Rounds-1 && Age>.14 && RequestedFrame<1)
        {
            Photo(TEXT("sandbags"));
            RequestedFrame=1;
        }
        if (Age>.24) Align(Lookout.X,Lookout.Y);
        if (Age>.67 && Ammo==Kit.Rounds-1) Click(Lookout.X,Lookout.Y,EDrive::First);
        break;
    case EDrive::First:
        Align(Lookout.X,Lookout.Y);
        if (Guard.Resolve==1 && RequestedFrame<2)
        {
            Photo(TEXT("interrupt"));
            RequestedFrame=2;
        }
        if (Guard.Resolve==1 && Age>.54) Click(Lookout.X,Lookout.Y,EDrive::Second);
        break;
    case EDrive::Second:
        if (Guard.Resolve==0 && Age>.28 && RequestedFrame<3)
        {
            Photo(TEXT("retreat"));
            RequestedFrame=3;
        }
        if (Age>.62) Align(-850,480);
        if (Age>1.10 && Guard.Resolve==0)
            Click(-850,480,Rifle.ShortKit() ? EDrive::Empty : EDrive::Shelf);
        break;
    case EDrive::Shelf:
        if (Ammo==1 && Age>.18 && RequestedFrame<4)
        {
            Photo(TEXT("timber"));
            RequestedFrame=4;
        }
        if (Age>.24) Align(170,-125);
        if (Age>.74 && Ammo==1) Click(170,-125,EDrive::Wide);
        break;
    case EDrive::Wide:
        if (!Ammo && Age>.18 && RequestedFrame<5)
        {
            Photo(TEXT("wide"));
            RequestedFrame=5;
        }
        if (!Ammo && Age>.6) Click(170,-125,EDrive::Empty);
        break;
    case EDrive::Empty:
        if (Age>.47)
        {
            Photo(TEXT("empty"));
            Tap(EKeys::R);
            Step(EDrive::Change);
        }
        break;
    case EDrive::Change:
        if (Changing>ServerNow && Age>.41 && RequestedFrame<6)
        {
            Photo(TEXT("reload"));
            RequestedFrame=6;
        }
        if (Ammo==Kit.Rounds && Changing==0 && Age>Kit.Reload)
        {
            if (bSalvage && FParse::Param(FCommandLine::Get(),TEXT("WLFieldCare")))
            {
                ExerciseKey(EKeys::LeftShift,true);
                Step(EDrive::TestLimp);
                return;
            }
            Tap(EKeys::E);
            Step(EDrive::Fetch);
        }
        break;
    case EDrive::TestLimp:
        if (Age<.25 || !Care.Injured() || !Care.HasWrap() || !Runner->SprintHeld() ||
            Runner->GetCharacterMovement()->MaxWalkSpeed != Weirline::WalkSpeed) return;
        Photo(GetWorld()->URL.HasOption(TEXT("WLNext")) ? TEXT("next-wound") : TEXT("wound"));
        Step(EDrive::ApplyWrap);
        break;
    case EDrive::ApplyWrap:
        Tap(EKeys::C);
        Step(EDrive::TestSprint);
        break;
    case EDrive::TestSprint:
        if (Age<.3 || Care.Injured() || Care.HasWrap() || !Runner->SprintHeld() ||
            Runner->GetCharacterMovement()->MaxWalkSpeed != Weirline::SprintSpeed) return;
        Photo(GetWorld()->URL.HasOption(TEXT("WLNext")) ? TEXT("next-treated") : TEXT("treated"));
        ExerciseKey(EKeys::LeftShift,false);
        if (bPadTest && Pad.Map.ToggleSprint) Tap(EKeys::LeftShift);
        Step(EDrive::ResumeCarry);
        break;
    case EDrive::ResumeCarry:
        if (Runner->SprintHeld() || Age<.2) return;
        Tap(EKeys::E);
        Step(EDrive::Fetch);
        break;
    case EDrive::Fetch:
        if (V.HeldBy(LocalId) && Age>.44)
        {
            ExerciseKey(EKeys::W,true);
            Step(EDrive::Carry);
        }
        break;
    case EDrive::Carry:
        if (Here.X < 850) return;
        ExerciseKey(EKeys::W,false);
        Step(EDrive::Arrival);
        break;
    case EDrive::Turn:
        if (Here.X < -388) return;
        ExerciseKey(EKeys::A,true);
        Photo(TEXT("break"));
        Step(EDrive::Slip);
        break;
    case EDrive::Slip:
        if (Here.X < -244) return;
        ExerciseKey(EKeys::W,false);
        Step(EDrive::Screened);
        break;
    case EDrive::Screened:
        if (Here.Y > -503) return;
        ExerciseKey(EKeys::A,false);
        Step(EDrive::Hidden);
        break;
    case EDrive::Hidden:
        if (Age < .63) return;
        Photo(TEXT("shelter"));
        ExerciseKey(EKeys::W,true);
        Step(EDrive::Flank);
        break;
    case EDrive::Flank:
        if (Here.X > 10 && RequestedFrame<1)
        {
            Photo(TEXT("west"));
            RequestedFrame=1;
        }
        if (Here.X < 838) return;
        ExerciseKey(EKeys::W,false);
        ExerciseKey(EKeys::D,true);
        Step(EDrive::Rejoin);
        break;
    case EDrive::Rejoin:
        if (Here.Y < -104) return;
        ExerciseKey(EKeys::D,false);
        ExerciseKey(EKeys::LeftShift,false);
        Photo(TEXT("rejoin"));
        Step(EDrive::Arrival);
        break;
    case EDrive::Arrival:
        if (Age < .18) return;
        Tap(EKeys::E);
        Step(EDrive::Delivery);
        break;
    case EDrive::Delivery:
        if (V.Phase!=EMotorPhase::Fitted) return;
        if (Age>.8 && RequestedFrame<7)
        {
            Photo(TEXT("flow"));
            RequestedFrame=7;
        }
        if (Age<2.6) return;
        if (FParse::Param(FCommandLine::Get(),TEXT("WLCheckMix")))
        {
            auto* Sounds = Yard->FindComponentByClass<UWeirlineAcoustics>();
            if (!Sounds || !Sounds->SaveTake(ProofFolder))
                UE_LOG(LogTemp, Error, TEXT("WL trial sound missing"));
        }
        if (bSalvage)
        {
            SalvageDrive = ESalvageDrive::Cache;
            StepStart = Now;
            return;
        }
        if (PageTest > 0)
        {
            UE_LOG(LogTemp, Display, TEXT("WL start round=%d"), PageTest);
            PageIndex = 0;
            StepStart = Now;
            return;
        }
        UE_LOG(LogTemp, Display, TEXT("WL crossing complete path=%s"),
            bWest ? TEXT("west") : bTogether ? TEXT("advance") : bRush ? TEXT("rush") :
            bEscort ? TEXT("escort") : TEXT("direct"));
        Quit();
        break;
    }
}
#endif
