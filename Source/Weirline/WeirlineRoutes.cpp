#include "WeirlineRoutes.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "WeirlinePlayer.h"
#if !UE_BUILD_SHIPPING
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#endif

namespace Weirline::Local
{
bool Selector(const UWorld& World)
{
#if UE_BUILD_SHIPPING || WL_PREVIEW
    return false;
#else
    const auto* Args=FCommandLine::Get();
    return World.GetNetMode()==NM_Standalone && FParse::Param(Args,TEXT("WLRouteMenu")) &&
        !FParse::Param(Args,TEXT("WLInvite")) && !FParse::Param(Args,TEXT("WLSluice")) &&
        !FParse::Param(Args,TEXT("WLHome")) && !FParse::Param(Args,TEXT("WLStation"));
#endif
}

bool Salvage(const UWorld& World)
{
    return Selector(World) && WithLookout(World) &&
        FCString::Strcmp(World.URL.GetOption(TEXT("WLRun="),TEXT("")),TEXT("salvage"))==0;
}

bool Returning(const UWorld& World)
{
    return Salvage(World) || FParse::Param(FCommandLine::Get(),TEXT("WLHome")) ||
        (Selector(World) && FCString::Strcmp(World.URL.GetOption(TEXT("WLRun="),TEXT("")),TEXT("home"))==0);
}

bool WithLookout(const UWorld& World)
{
    return FParse::Param(FCommandLine::Get(),TEXT("WLSluice")) ||
        (Selector(World) && FCString::Strcmp(World.URL.GetOption(TEXT("Sluice="),TEXT("")),TEXT("1"))==0);
}
}

void AWeirlineController::OpenRoute(const FString& Options)
{
    if (Pad.Screen==FWeirlinePad::RouteScreen::Travelling || GetNetMode()!=NM_Standalone) return;
    if (Pad.bPausedHere) SetPause(false);
    Pad.bOpen=false;
    Pad.bPausedHere=false;
    Pad.Screen=FWeirlinePad::RouteScreen::Travelling;
    FlushPressedKeys();
    FString Travel=Options;
    if (!Travel.IsEmpty()) Travel+=TEXT("?");
    Travel+=Pad.bActive ? TEXT("WLController") : TEXT("WLKeyboard");
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,Travel);
}

void AWeirlineController::ChooseRoute(Weirline::Input::Button Which)
{
    using Weirline::Input::Button;
    using namespace Weirline::Local;
    constexpr int32 Count=UE_ARRAY_COUNT(Routes);
    if (Which==Button::Up) Pad.RouteIndex=(Pad.RouteIndex+Count-1)%Count;
    if (Which==Button::Down) Pad.RouteIndex=(Pad.RouteIndex+1)%Count;
    if (Which==Button::East) UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
    if (Which==Button::South)
    {
        UE_LOG(LogTemp,Display,TEXT("WL select index=%d gamepad=%d"),Pad.RouteIndex,int32(Pad.bActive));
        OpenRoute(Routes[Pad.RouteIndex].Options);
    }
}

#if !UE_BUILD_SHIPPING
void AWeirlineController::ExerciseMenu()
{
    if (GetWorld()->GetTimeSeconds()<.6 || ProofFolder.IsEmpty() || FScreenshotRequest::IsScreenshotRequested()) return;
    int32 Index=-1;
    if (!FParse::Value(FCommandLine::Get(),TEXT("WLRouteTest="),Index) ||
        Index<0 || Index>=int32(UE_ARRAY_COUNT(Weirline::Local::Routes))) return;
    const auto Tap=[this](const FKey& Key)
    {
        if (!bPadTest)
        {
            const FKey Board = Key==EKeys::Gamepad_DPad_Up ? EKeys::Up :
                               Key==EKeys::Gamepad_DPad_Down ? EKeys::Down : EKeys::Enter;
            InputKey(FInputKeyEventArgs::CreateSimulated(Board,IE_Pressed,1.f));
            InputKey(FInputKeyEventArgs::CreateSimulated(Board,IE_Released,0.f));
            return;
        }
        if (!SendPadEvent(Key,IE_Pressed,1.f) || !SendPadEvent(Key,IE_Released,0.f))
        {
            UE_LOG(LogTemp,Error,TEXT("WL route menu missed %s"),*Key.ToString());
        }
    };
    const int32 Count = UE_ARRAY_COUNT(Weirline::Local::Routes);
    const int32 Moves = (Index+Count-Weirline::Local::FirstRoute)%Count;
    if (StartStep==0) Tap(EKeys::Gamepad_DPad_Up);
    else if (StartStep<=Moves+1) Tap(EKeys::Gamepad_DPad_Down);
    else if (StartStep==Moves+2) FScreenshotRequest::RequestScreenshot(ProofFolder/TEXT("routes.png"),false,false);
    else Tap(EKeys::Gamepad_FaceButton_Bottom);
    ++StartStep;
}
#endif
