#include "WeirlinePlayer.h"

#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "WeirlineMatch.h"
#include "WeirlineAcoustics.h"
#include "WeirlineYard.h"

void AWeirlineController::ExerciseSalvage()
{
    using Step = ESalvageDrive;
    using Pulse = Weirline::Store::Effect;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    const auto& Box = State->Locker();
    const auto* Args = FCommandLine::Get();
    const bool bSecond = GetWorld()->URL.HasOption(TEXT("WLNext")) || FParse::Param(Args,TEXT("WLResumeKit"));
    const bool bFirstPlate = FParse::Param(Args,TEXT("WLPlate"));
    const bool bSelectPlate = bSecond != bFirstPlate;
    const bool bWide = FParse::Param(Args,TEXT("WLWideReturn"));
    const bool bClick = !bPadTest && FParse::Param(Args,TEXT("WLClickKit"));
    const double Now = GetWorld()->GetTimeSeconds();
    if (StepStart < 0.) StepStart=Now;
    const double Age = Now-StepStart;
    const int32 Id = PlayerState->GetPlayerId();
    const auto Here = GetPawn()->GetActorLocation();
    const int32 X=FMath::RoundToInt32(Here.X), Y=FMath::RoundToInt32(Here.Y);
    const auto Quit=[this]()
    {
        bFinished=true;
        UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
    };
    if (TappedKey.IsValid())
    {
        ExerciseKey(TappedKey,false);
        TappedKey=FKey();
    }
    if (Age>10. || SalvagePresses>24 || Box.bFault || Room.bInside)
    {
        UE_LOG(LogTemp,Error,TEXT("WL salvage stopped step=%d x=%d y=%d rev=%lld place=%d vent=%d panel=%d"),
            int32(SalvageDrive),X,Y,Box.Revision,int32(Box.Place),int32(Box.Vent),int32(Inspecting()));
        return Quit();
    }
    if (FScreenshotRequest::IsScreenshotRequested() || Age<.12) return;
    const auto Next=[&](Step Value)
    {
        StepStart=Now;
        SalvageDrive=Value;
    };
    const auto Tap=[&](const FKey& Key, Step Value)
    {
        ++SalvagePresses;
        TappedKey=Key;
        ExerciseKey(Key,true);
        Next(Value);
    };
    const auto Frame=[&](const TCHAR* Name)
    {
        const FString Label=(bSecond ? FString(TEXT("next-")) : FString(TEXT("first-")))+Name;
        UE_LOG(LogTemp,Display,TEXT("WL salvage frame=%s case=%d plate=%d serial=%lld vent=%d x=%d y=%d gamepad=%d"),
               *Label,int32(Box.Place),int32(Box.bPlate),Box.Sequence,int32(Box.Vent),X,Y,int32(Pad.bActive));
        FScreenshotRequest::RequestScreenshot(ProofFolder/(Label+TEXT(".png")),false,false);
    };
    const auto Click=[&](double X, double Y, Step TargetStep)
    {
        int32 W=0, H=0;
        GetViewportSize(W,H);
        ProbeCursor=FVector2D(W*X,H*Y);
        UE_LOG(LogTemp,Display,TEXT("WL click kit x=%d y=%d"),int32(ProbeCursor.X),int32(ProbeCursor.Y));
        Tap(EKeys::LeftMouseButton,TargetStep);
    };
    switch (SalvageDrive)
    {
    case Step::Start:
        if (!Box.Enabled() || Age<1. || ProofFolder.IsEmpty()) return;
        UE_LOG(LogTemp,Display,TEXT("WL pump stage=%d cooldown=%.2f"),int32(Box.CoolingStage),Box.CooldownSeconds());
        if (!bSecond)
        {
            if (FParse::Param(Args,TEXT("WLShortKit"))) return Tap(EKeys::B,Step::SelectKit);
            Next(Step::Outside);
            return;
        }
        if (!(bFirstPlate ? Box.Plates : Box.Clean)) return;
        Tap(EKeys::B,Step::Rack);
        break;
    case Step::SelectKit:
        if (!CanFitMagazine() || Age<.3) return;
        Tap(EKeys::R,Step::CheckKit);
        break;
    case Step::CheckKit:
        if (!ShortMagazine() || Ammo!=3 || Age<.3) return;
        Frame(TEXT("short"));
        Next(Step::ShutKit);
        break;
    case Step::ShutKit:
        if (Inspecting()) return Tap(EKeys::Q,Step::ShutKit);
        Next(Step::Outside);
        break;
    case Step::Rack:
        if (!Inspecting() || Age<.3) return;
        if (bFirstPlate!=PlateFocused()) return Tap(bFirstPlate ? EKeys::N : EKeys::C,Step::Rack);
        Frame(TEXT("locker"));
        Next(Step::Wear);
        break;
    case Step::Wear:
        if (Inspecting()) return Tap(EKeys::E,Step::Wear);
        if (bFirstPlate ? Box.Armored!=Id : !Box.Masks.Contains(Id)) return;
        Frame(TEXT("worn"));
        UE_LOG(LogTemp,Display,TEXT("WL equipped plate=%d serial=%lld"),int32(bFirstPlate),Box.Sequence);
        Next(Step::Outside);
        break;
    case Step::Outside:
        break;
    case Step::Cache:
        if (Box.Place!=ECorePlace::Cache) return;
        Tap(EKeys::E,Step::Cancel);
        break;
    case Step::Cancel:
        if (!Inspecting() || Age<.3) return;
        Tap(EKeys::Q,Step::Again);
        break;
    case Step::Again:
        if (Inspecting() || Box.Place!=ECorePlace::Cache) return;
        UE_LOG(LogTemp,Display,TEXT("WL selection cancelled serial=%lld"),Box.Sequence);
        Tap(EKeys::E,Step::Select);
        break;
    case Step::Select:
        if (!Inspecting()) return;
        if (bClick) return Click(bSelectPlate ? .68 : .32,.47,Step::Confirm);
        Tap(bSelectPlate ? EKeys::N : EKeys::C,Step::Confirm);
        break;
    case Step::Confirm:
        if (!Inspecting() || PlateFocused()!=bSelectPlate || Age<.3) return;
        Frame(TEXT("choice"));
        Next(Step::Note);
        break;
    case Step::Note:
        if (Playtest && FParse::Param(Args,TEXT("WLMarkKit")))
        {
            ExerciseKey(EKeys::F8,true);
            ExerciseKey(EKeys::F8,false);
        }
        Next(Step::Drop);
        break;
    case Step::Drop:
        if (Inspecting())
        {
            if (PlateFocused()!=bSelectPlate || Box.Place!=ECorePlace::Cache) return;
            if (bClick) return Click(.72,.82,Step::Drop);
            return Tap(EKeys::E,Step::Drop);
        }
        if (!Box.Holding(Id) || Box.bPlate!=bSelectPlate) return;
        Tap(EKeys::Q,Step::Recover);
        break;
    case Step::Recover:
        if (Box.Place!=ECorePlace::Ground || Box.bPlate!=bSelectPlate) return;
        Frame(TEXT("setdown"));
        Next(Step::Carry);
        break;
    case Step::Carry:
        if (!Box.Holding(Id)) return Tap(EKeys::B,Step::Carry);
        if (Box.bPlate!=bSelectPlate) return;
        if (bWide) ExerciseKey(EKeys::A,true);
        else ExerciseKey(EKeys::S,true);
        Next(bWide ? Step::Skirt : Step::Approach);
        break;
    case Step::Skirt:
        if (Y > -204) return;
        ExerciseKey(EKeys::A,false);
        ExerciseKey(EKeys::S,true);
        Next(Step::Approach);
        break;
    case Step::Approach:
        if (Pulse(Box.Vent)!=Pulse::Warning || X>318) return;
        Frame(TEXT("warning"));
        Next(Step::Cross);
        break;
    case Step::Cross:
        if (Pulse(Box.Vent)==Pulse::Warning) return;
        if (bWide || (bSecond && !bFirstPlate))
        {
            if (!Box.Holding(Id) || Pulse(Box.Vent)!=(bWide ? Pulse::Missed : Pulse::Protected)) return;
            Frame(bWide ? TEXT("clear") : TEXT("protected"));
            Next(Step::Walk);
            return;
        }
        if (Box.Place!=ECorePlace::Ground || Pulse(Box.Vent)!=Pulse::Released) return;
        ExerciseKey(EKeys::S,false);
        Frame(TEXT("spill"));
        Next(Step::Hot);
        break;
    case Step::Hot:
        Tap(EKeys::B,Step::Cool);
        break;
    case Step::Cool:
        if (!bHotRefused || Box.Place!=ECorePlace::Ground ||
            State->GetServerWorldTimeSeconds() < Box.Strike+Box.CooldownSeconds()+.22) return;
        Tap(EKeys::B,Step::Take);
        break;
    case Step::Take:
        if (!Box.Holding(Id)) return;
        UE_LOG(LogTemp,Display,TEXT("WL case recovered after=%.3f"),State->GetServerWorldTimeSeconds()-Box.Strike);
        ExerciseKey(EKeys::S,true);
        Next(Step::Walk);
        break;
    case Step::Walk:
        if (!Box.Holding(Id) || X>(bWide ? -658 : -854)) return;
        ExerciseKey(EKeys::S,false);
        if (bWide) ExerciseKey(EKeys::D,true);
        Next(bWide ? Step::Rejoin : Step::Bank);
        break;
    case Step::Rejoin:
        if (Y < -90) return;
        ExerciseKey(EKeys::D,false);
        ExerciseKey(EKeys::S,true);
        Next(Step::Bank);
        break;
    case Step::Bank:
        if (bWide && DriveHeld(EKeys::S))
        {
            if (X > -854) return;
            ExerciseKey(EKeys::S,false);
            StepStart=Now;
            return;
        }
        if (!Box.Holding(Id) || Age<.46 || !Weirline::InReach({X,Y},Weirline::Depot)) return;
        Tap(EKeys::B,Step::Refit);
        break;
    case Step::Refit:
        if (!Inspecting() || Box.Place!=ECorePlace::Banked || PlateFocused()!=bSelectPlate || Age<.3 ||
            !(bSelectPlate ? Box.Bent : Box.Raw)) return;
        Frame(TEXT("banked"));
        Next(Step::Save);
        break;
    case Step::Save:
        if (bSelectPlate ? Box.Bent : Box.Raw) return Tap(EKeys::E,Step::Save);
        if (!(bSelectPlate ? Box.Plates : Box.Clean) || Age<.35) return;
        Frame(TEXT("ready"));
        Next(FParse::Param(Args,TEXT("WLServicePlate")) ? Step::Service : Step::Finish);
        break;
    case Step::Service:
        if (!Inspecting() || Box.Credits != 1 || !Box.bPlateOrder || !Box.bSpentPlate || Box.Plates) return;
        if (!PlateFocused()) return Tap(EKeys::N,Step::Service);
        if (Age<.35) return;
        Frame(TEXT("trade"));
        Next(Step::Spend);
        break;
    case Step::Spend:
        Tap(EKeys::E,Step::Restored);
        break;
    case Step::Restored:
        if (!Inspecting() || Box.Credits || Box.Plates != 1 || !Box.bPlateOrder || Age<.35) return;
        Frame(TEXT("restored"));
        Next(Step::Finish);
        break;
    case Step::Finish:
        if (Inspecting()) return Tap(EKeys::Q,Step::Finish);
        if (Age<.5) return;
        if (bSecond && bFirstPlate && !bSawProtection && !bWest) return;
        if (FParse::Param(Args,TEXT("WLCheckMix")))
        {
            auto* Sounds = State->GetYard()->FindComponentByClass<UWeirlineAcoustics>();
            if (!Sounds || !Sounds->SaveTake(ProofFolder / (bSecond ? TEXT("return2") : TEXT("return1"))))
                UE_LOG(LogTemp,Error,TEXT("WL salvage sound missing"));
        }
        UE_LOG(LogTemp,Display,TEXT("WL salvage complete trip=%d plate=%d serial=%lld vent=%d pad=%d"),
            bSecond ? 2 : 1,int32(bSelectPlate),Box.Sequence,int32(Box.Vent),int32(bPadTest));
        if (bSecond || !FParse::Param(Args,TEXT("WLRepeat"))) return Quit();
        bFinished=true;
        ExerciseKey(EKeys::N,true);
        return;
    }
}
#endif
