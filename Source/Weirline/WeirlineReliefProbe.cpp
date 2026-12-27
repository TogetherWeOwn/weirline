#include "WeirlinePlayer.h"

#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"
#include "WeirlineAcoustics.h"
#include "WeirlineMatch.h"
#include "WeirlineYard.h"

void AWeirlineController::ExerciseRelief()
{
    using Step = ERescueDrive;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !GetPawn() || !PlayerState || !State->Relief().Enabled()) return;
    const auto& R = State->Relief();
    const auto& V = State->Read();
    const int32 Id = PlayerState->GetPlayerId();
    if (R.Revision != SeenStation)
    {
        SeenStation = R.Revision;
        UE_LOG(LogTemp, Display,
            TEXT("WL triage self=%d rev=%lld stage=%d patient=%d tow=%d x=%d y=%d open=%d up=%d pack=%d holder=%d bx=%d by=%d action=%d"),
            Id, R.Revision, int32(R.Stage), R.Patient, R.Tow, R.Site.X, R.Site.Y,
            int32(R.bOpen), int32(R.bRestarted), int32(R.Bag), R.Holder,
            R.BagSite.X, R.BagSite.Y, int32(R.LastAction));
    }
    if (bFinished || StationRole == TEXT("relief-watch")) return;
    const auto* Yard = State->GetYard();
    const auto Here = GetPawn()->GetActorLocation();
    const double Now = GetWorld()->GetTimeSeconds();
    if (TestStart < 0) TestStart = StepStart = Now;
    const double Age = Now - StepStart;
    const auto Next = [&](Step To) { Route = To; StepStart = Now; };
    if (TappedKey.IsValid())
    {
        ExerciseKey(TappedKey, false);
        TappedKey = FKey();
    }
    const auto Tap = [&](const FKey& Key, Step To)
    {
        TappedKey = Key;
        ExerciseKey(Key, true);
        Next(To);
    };
    const auto Photo = [&](const TCHAR* Name)
    {
        if (ProofFolder.IsEmpty()) return;
        UE_LOG(LogTemp, Display, TEXT("WL scene name=%s x=%d y=%d rev=%lld motor=%lld"),
            Name,FMath::RoundToInt32(Here.X),FMath::RoundToInt32(Here.Y),R.Revision,V.Revision);
        FScreenshotRequest::RequestScreenshot(ProofFolder / (FString(Name)+TEXT(".png")),false,false);
    };
    if (StationRole == TEXT("relief-owner"))
    {
        switch (Route)
        {
        case Step::Pad:
            if (Age > .6)
            {
                Photo(TEXT("waiting"));
                if (bPadTest)
                {
                    // This invalid request has no control while the patient is down.
                    RequestAid(uint8(Weirline::Recovery::Intent::Haul));
                    Next(Step::Beside);
                }
                else Tap(EKeys::F,Step::Beside);
            }
            break;
        case Step::Beside:
            if (R.Stage == ERescueStage::Treated)
            {
                ExerciseKey(EKeys::D,true);
                Next(Step::Walking);
            }
            else if (R.Stage == ERescueStage::Returned && (!R.bOpen || R.Bag == EPackPlace::Stored))
                Next(Step::Inside);
            break;
        case Step::Walking:
            if (Here.Y > 100)
            {
                ExerciseKey(EKeys::D,false);
                Next(Step::Finish);
            }
            break;
        case Step::Inside:
            if (Age > (R.bOpen ? .6 : 1.65)) Tap(EKeys::Two,Step::Pack);
            break;
        case Step::Pack:
            if (Age > .7 && R.bRestarted && Here.X > 765)
            {
                Photo(TEXT("return"));
                Tap(EKeys::B,R.bOpen ? Step::Finish : Step::Stow);
            }
            break;
        case Step::Stow:
            if (Age > .6 && R.HasBag(Id)) Tap(EKeys::B,Step::Finish);
            break;
        case Step::Finish:
            if (Age > .65 && (!R.Lost() || R.Bag == EPackPlace::Stored))
            {
                bFinished = true;
                UE_LOG(LogTemp,Display,TEXT("WL owner active x=%d y=%d rev=%lld"),
                    FMath::RoundToInt32(Here.X),FMath::RoundToInt32(Here.Y),R.Revision);
            }
            break;
        default: break;
        }
        return;
    }

    const bool bBreak = StationRole == TEXT("relief-break");
    if (Age > 10. || Now-TestStart > 31.)
    {
        UE_LOG(LogTemp, Error, TEXT("WL relief stalled step=%d x=%d y=%d rev=%lld"),
            int32(Route),FMath::RoundToInt32(Here.X),FMath::RoundToInt32(Here.Y),R.Revision);
        bFinished = true;
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
        return;
    }
    if (!bBreak && (!Yard || !Yard->Gear() || ProofFolder.IsEmpty())) return;
    switch (Route)
    {
    case Step::Pad:
        if (Age < .8) break;
        if (bBreak)
        {
            ExerciseKey(EKeys::W,true);
            Next(Step::Walking);
        }
        else
        {
            Photo(TEXT("call"));
            Tap(EKeys::E,Step::Loaded);
        }
        break;
    case Step::Loaded:
        if (Age > .6 && V.HeldBy(Id)) Tap(EKeys::F,Step::Occupied);
        break;
    case Step::Occupied:
        if (Age < .65) break;
        Photo(TEXT("busy"));
        Tap(EKeys::Q,Step::Walking);
        break;
    case Step::Walking:
        if (!bBreak && V.Revision < 2) break;
        if (!bBreak && !bStartedWalk)
        {
            bStartedWalk = true;
            ExerciseKey(EKeys::W,true);
        }
        if (Here.X < R.Site.X-105.) break;
        ExerciseKey(EKeys::W,false);
        Next(Step::Beside);
        break;
    case Step::Beside:
        if (Age < .64) break;
        Photo(TEXT("patient"));
        if (StationRole == TEXT("relief-treat")) Tap(EKeys::H,Step::Recovering);
        else if (R.Lost() && !R.bOpen && !bBreak) Tap(EKeys::B,Step::Seal);
        else Tap(EKeys::F,Step::Raise);
        break;
    case Step::Seal:
        if (Age < .74) break;
        Photo(TEXT("seal"));
        Tap(EKeys::F,Step::Raise);
        break;
    case Step::Raise:
        if (Age < .6 || R.Tow != Id) break;
        if (!bBreak) Tap(EKeys::E,Step::Moving);
        else Next(Step::Moving);
        ExerciseKey(EKeys::W,true);
        break;
    case Step::Moving:
        if (Here.X < (bBreak ? -160. : 210.)) break;
        ExerciseKey(EKeys::W,false);
        if (bBreak)
        {
            bFinished = true;
            UE_LOG(LogTemp, Display, TEXT("WL line interrupted"));
            return;
        }
        Photo(TEXT("towing"));
        Next(Step::Down);
        break;
    case Step::Down:
        if (Age > .45) Tap(EKeys::Q,Step::Reattach);
        break;
    case Step::Reattach:
        if (Age < .7 || R.Tow != INDEX_NONE) break;
        Photo(TEXT("rest"));
        Tap(EKeys::F,Step::Outside);
        break;
    case Step::Outside:
        if (Age < .55 || R.Tow != Id) break;
        ExerciseKey(EKeys::W,true);
        Next(Step::AtDesk);
        break;
    case Step::AtDesk:
        if (Here.X < 839.) break;
        ExerciseKey(EKeys::W,false);
        Next(Step::Inside);
        break;
    case Step::Inside:
        if (Age < .55) break;
        Photo(TEXT("clinic"));
        Tap(EKeys::F,R.Lost() ? Step::Pack : Step::Recovering);
        break;
    case Step::Pack:
        if (Age < .69 || R.Stage != ERescueStage::Returned) break;
        Photo(TEXT("returned"));
        Tap(EKeys::B,R.bOpen ? Step::Dropped : Step::Finish);
        break;
    case Step::Dropped:
        if (Age < .65 || !R.HasBag(Id)) break;
        Photo(TEXT("carried"));
        Tap(EKeys::Q,Step::Take);
        break;
    case Step::Take:
        if (Age < .6 || R.Bag != EPackPlace::Ground) break;
        Photo(TEXT("loose"));
        Tap(EKeys::B,Step::Stow);
        break;
    case Step::Stow:
        if (Age < .65 || !R.HasBag(Id)) break;
        Tap(EKeys::B,Step::Finish);
        break;
    case Step::Recovering:
        if (Age < .7 || R.Stage != ERescueStage::Treated) break;
        Photo(TEXT("tended"));
        Next(Step::Finish);
        break;
    case Step::Finish:
        if (!bSentInstall && Age > (R.Lost() ? .85 : 1.95))
        {
            Photo(TEXT("outcome"));
            bSentInstall = true;
        }
        if (Age < 2.45 || (GetNetMode() != NM_Standalone && R.Lost() &&
            (!R.bRestarted || R.Bag != EPackPlace::Stored || Age < 4.9))) break;
        if (auto* Sounds = Yard->FindComponentByClass<UWeirlineAcoustics>(); !Sounds || !Sounds->SaveTake(ProofFolder))
            UE_LOG(LogTemp, Error, TEXT("WL relief sound missing"));
        UE_LOG(LogTemp, Display, TEXT("WL relief complete role=%s rev=%lld"), *StationRole,R.Revision);
        bFinished = true;
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
        break;
    }
}
#endif
