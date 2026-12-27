#include "WeirlinePlayer.h"

#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"
#include "WeirlineAcoustics.h"
#include "WeirlineMatch.h"
#include "WeirlineYard.h"

void AWeirlineController::ExerciseWard()
{
    using namespace Weirline::Ward;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    const auto& R = State->Ward();
    const double Now = GetWorld()->GetTimeSeconds();
    const double Age = Now - StepStart;
    if (TappedKey.IsValid())
    {
        ExerciseKey(TappedKey, false);
        TappedKey = FKey();
    }
    const auto Quit = [this]()
    {
        bFinished = true;
        UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
    };
    if (Age > 6. || !CanVisit())
    {
        UE_LOG(LogTemp,Error,TEXT("WL round stopped at card=%d step=%d inside=%d"), PageIndex, int32(R.Step), int32(Room.bInside));
        return Quit();
    }
    if (FScreenshotRequest::IsScreenshotRequested()) return;
    const auto Photo = [&](const TCHAR* Name)
    {
        FScreenshotRequest::RequestScreenshot(ProofFolder / TEXT("ward") / (FString(Name)+TEXT(".png")),false,false);
    };
    if (Room.Moving())
    {
        if (!bWalkingPhoto && Age > .52)
        {
            Photo(TEXT("walk"));
            bWalkingPhoto = true;
        }
        return;
    }
    const bool bFirst = PageTest == 1;
    const FKey Choice = bFirst ? EKeys::One : EKeys::Two;
    const FKey Clue = bFirst ? EKeys::Two : EKeys::One;
    struct FBeat { int32 Step; const TCHAR* Name; FKey Key; };
    const FBeat Beats[] = {
        {0,nullptr,EKeys::E}, {0,TEXT("arrival"),EKeys::D}, {0,TEXT("line"),EKeys::E},
        {1,TEXT("water"),EKeys::E}, {2,TEXT("flask"),EKeys::A}, {2,TEXT("tag"),EKeys::E},
        {2,nullptr,Choice}, {3,TEXT("bed"),EKeys::Q}, {3,nullptr,EKeys::E},
        {3,nullptr,EKeys::W}, {3,TEXT("book"),EKeys::E}, {4,TEXT("signed"),EKeys::S},
        {4,TEXT("door"),EKeys::E}, {5,TEXT("morning"),EKeys::E}, {5,TEXT("dial"),EKeys::E},
        {6,TEXT("count"),Clue}, {6,TEXT("source"),EKeys::E}, {7,TEXT("found"),EKeys::E},
        {7,TEXT("choice"),Choice}, {8,TEXT("result"),EKeys::E}, {8,nullptr,EKeys::E},
        {8,nullptr,EKeys::E}, {8,TEXT("yard"),FKey()}
    };
    const auto& Beat = Beats[PageIndex];
    const bool bInside = PageIndex != 0 && PageIndex != 8 && PageIndex != 20 && Beat.Key.IsValid();
    if (Room.bInside != bInside || R.Step != Beat.Step || Age < .49 || Now < NextPage) return;
    if (!bCapturedPage && Beat.Name)
    {
        bCapturedPage = true;
        UE_LOG(LogTemp, Display, TEXT("WL card name=%s step=%d stop=%d"), Beat.Name, int32(R.Step), int32(Room.Place));
        Photo(Beat.Name);
        return;
    }
    if (!Beat.Key.IsValid())
    {
        auto* Audio = State->GetYard()->FindComponentByClass<UWeirlineAcoustics>();
        if (!Audio || !Audio->SaveTake(ProofFolder / TEXT("ward")))
            UE_LOG(LogTemp, Error, TEXT("WL clinic sound missing"));
        if (HaulTest > 0)
        {
            UE_LOG(LogTemp, Display, TEXT("WL start home=%d"),HaulTest);
            bHauling = true;
            StepStart = Now;
            return;
        }
        UE_LOG(LogTemp, Display, TEXT("WL crossing complete path=%s"),
            bWest ? TEXT("west") : bTogether ? TEXT("advance") : TEXT("direct"));
        return Quit();
    }
    TappedKey = Beat.Key;
    ExerciseKey(TappedKey, true);
    bCapturedPage = false;
    ++PageIndex;
    StepStart = Now;
}
#endif
