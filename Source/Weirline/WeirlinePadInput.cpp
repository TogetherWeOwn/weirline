#include "WeirlinePlayer.h"

#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "WeirlineMatch.h"
#include "WeirlineStudy.h"
#include "WeirlineRoutes.h"

void AWeirlineController::SetupPad()
{
    FString Folder = FPaths::ProjectSavedDir() / TEXT("Settings");
#if !UE_BUILD_SHIPPING
    bPadTest = bProbe && FParse::Param(FCommandLine::Get(),TEXT("WLPadTest"));
    if (bProbe) Folder = ProofFolder.IsEmpty() ? FString() : ProofFolder / TEXT("Settings");
#endif
    Pad.Load(Folder.IsEmpty() ? FString() : Folder / TEXT("Controller.txt"));
    Pad.bAllowRoutes = Weirline::Local::Selector(*GetWorld());
    Pad.RouteIndex = Weirline::Local::FirstRoute;
    if (Pad.bAllowRoutes && !GetWorld()->URL.GetOption(TEXT("WLRun="),nullptr))
        Pad.Screen = FWeirlinePad::RouteScreen::Picking;
    Pad.Devices = IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddWeakLambda(
        this,[this](EInputDeviceConnectionState Connection,FPlatformUserId,FInputDeviceId)
        {
            if (Connection==EInputDeviceConnectionState::Disconnected) LostPad();
        });
    const auto& URL = GetWorld()->URL;
    if (URL.HasOption(TEXT("WLController")) ||
        (!URL.HasOption(TEXT("WLKeyboard")) && FParse::Param(FCommandLine::Get(),TEXT("WLController"))))
        SelectDevice(true);
}

void AWeirlineController::LostPad()
{
    if (!Pad.bActive && !Pad.bCapture) return;
    FlushPressedKeys();
    Pad.Left = {};
    Pad.Right = {};
    Pad.Status = TEXT("Controller disconnected");
    SelectDevice(false);
    if (Playtest) Playtest->ControllerLost();
}

void AWeirlineController::DetachPad()
{
    if (Pad.Devices.IsValid())
        IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Remove(Pad.Devices);
    Pad.Devices.Reset();
}

Weirline::Input::Layer AWeirlineController::Context() const
{
    using Weirline::Input::Layer;
    if (Room.bInside) return Layer::Clinic;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !State->Relief().Enabled()) return Layer::Field;
    return PlayerState && State->Relief().Out(PlayerState->GetPlayerId()) ? Layer::Lost : Layer::Rescue;
}

FString AWeirlineController::Bind(Weirline::Input::Command What, const TCHAR* Keyboard) const
{
    return Pad.bActive ? Pad.Label(Context(),What) : FString(Keyboard);
}

void AWeirlineController::StopPadSprint()
{
    if (Pad.bSprint && GetPawn()) StopSprint();
    Pad.bSprint=false;
    Pad.Running.Reset();
}

void AWeirlineController::FlushPressedKeys()
{
    if (!Playtest || Playtest->Playing()) InspectGear.Reset();
    StopPadSprint();
    Pad.bFire=false;
    Pad.Held=0;
    Pad.bLeave=false;
    Pad.bCapture=false;
    Pad.bReset=false;
    Pad.bAwaitCenter=true;
    Super::FlushPressedKeys();
}

void AWeirlineController::SelectDevice(bool bGamepad)
{
    if (Pad.bActive == bGamepad) return;
    if (!bGamepad)
    {
        StopPadSprint();
        Pad.bFire = false;
    }
    else if (GetPawn())
    {
        const auto Direction = GetControlRotation().Vector();
        Pad.Aim = {Direction.X,Direction.Y};
    }
    Pad.bActive = bGamepad;
    CurrentMouseCursor = bGamepad ? EMouseCursor::None : EMouseCursor::Crosshairs;
}

bool AWeirlineController::InputKey(const FInputKeyEventArgs& Params)
{
    const FKey& Value = Params.Key;
    if (Pad.Screen==FWeirlinePad::RouteScreen::Travelling) return true;
    if (Playtest && !Playtest->Playing()) return false;
    if (Pad.Screen==FWeirlinePad::RouteScreen::Picking && !Pad.bOpen && !Value.IsGamepadKey())
    {
        using Button = Weirline::Input::Button;
        if (Params.Event!=IE_Pressed) return true;
        SelectDevice(false);
        if (Value==EKeys::F1) PressPad(Button::Menu,true);
        else
        {
            if (Value==EKeys::Up || Value==EKeys::W) ChooseRoute(Button::Up);
            if (Value==EKeys::Down || Value==EKeys::S) ChooseRoute(Button::Down);
            if (Value==EKeys::Enter || Value==EKeys::E) ChooseRoute(Button::South);
            if (Value==EKeys::Escape) ChooseRoute(Button::East);
        }
        Pad.Held=0;
        return true;
    }
    if (Value.IsGamepadKey())
    {
        if (Params.Event==IE_Axis && Pad.Axis(Value,Params.AmountDepressed))
        {
#if !UE_BUILD_SHIPPING
            if (bPadTest) ++DeliveredPadInputs;
#endif
            if (Pad.Ready() && !Room.bInside && (Pad.Walk().Active() || Pad.Target().Active()))
                SelectDevice(true);
            return true;
        }
        if (const auto Button=FWeirlinePad::Identify(Value))
        {
            if (Params.Event==IE_Pressed) SelectDevice(true);
            if (Params.Event==IE_Pressed || Params.Event==IE_Released)
            {
#if !UE_BUILD_SHIPPING
                if (bPadTest) ++DeliveredPadInputs;
#endif
                PressPad(*Button,Params.Event==IE_Pressed);
            }
            return true;
        }
    }
    if (Pad.bOpen)
    {
        if (Params.Event==IE_Pressed)
        {
            using Weirline::Input::Button;
            SelectDevice(false);
            if (Value==EKeys::Escape || Value==EKeys::F1) PressPad(Button::Menu,true);
            else if (!Pad.bCapture && Value==EKeys::Y) PressPad(Button::North,true);
            else if (!Pad.bCapture)
            {
                if (Value==EKeys::Up) PressPad(Button::Up,true);
                else if (Value==EKeys::Down) PressPad(Button::Down,true);
                else if (Value==EKeys::Left) PressPad(Button::Left,true);
                else if (Value==EKeys::Right) PressPad(Button::Right,true);
                else if (Value==EKeys::Enter) PressPad(Button::South,true);
                else if (Value==EKeys::BackSpace) PressPad(Button::West,true);
            }
            Pad.Held=0;
        }
        return true;
    }
    if (Value==EKeys::F1 && Params.Event==IE_Pressed)
    {
        SelectDevice(false);
        PressPad(Weirline::Input::Button::Menu,true);
        Pad.Held=0;
        return true;
    }
    if (!Value.IsGamepadKey() && (Params.Event==IE_Pressed ||
        ((Value==EKeys::MouseX || Value==EKeys::MouseY) && FMath::Abs(Params.AmountDepressed)>.25f)))
        SelectDevice(false);
    if (Inspecting() && (Params.Event==IE_Pressed || Params.Event==IE_Repeat))
    {
        if (Params.Event==IE_Pressed) InspectKey(Value);
        return true;
    }
    return Super::InputKey(Params);
}

void AWeirlineController::PressPad(Weirline::Input::Button Which, bool bDown)
{
    using namespace Weirline::Input;
    const uint32 Bit = 1u << int(Which);
    if (!bDown)
    {
        Pad.Held &= ~Bit;
        if (Pad.Running.IsSet() && Pad.Running.GetValue()==Which && !Pad.Map.ToggleSprint) StopPadSprint();
        return;
    }
    if (Pad.Held & Bit) return;
    Pad.Held |= Bit;
    if (Pad.bOpen)
    {
        if (Pad.bLeave)
        {
            Pad.bLeave=false;
            if (Which==Button::South) OpenRoute(TEXT(""));
            return;
        }
        if (Which==Button::North && Pad.bAllowRoutes &&
            Pad.Screen==FWeirlinePad::RouteScreen::InGame && !Pad.bReset && !Pad.bCapture)
        {
            Pad.bLeave=true;
            return;
        }
        Pad.Choose(Which);
        if (!Pad.bOpen)
        {
            if (Pad.bPausedHere) SetPause(false);
            Pad.bPausedHere=false;
        }
        return;
    }
    const auto Intent = Pad.Map.Read(Context(),Which);
    if (Intent == Command::Options)
    {
        FlushPressedKeys();
        Pad.Held |= Bit;
        Pad.bOpen = true;
        Pad.Page=int(Context());
        Pad.Row=0;
        Pad.Status.Reset();
        Pad.bPausedHere=GetNetMode()==NM_Standalone && !UGameplayStatics::IsGamePaused(this) && SetPause(true);
        return;
    }
    if (Pad.Screen==FWeirlinePad::RouteScreen::Picking) return ChooseRoute(Which);
    if (!GetPawn()) return;
    if (Inspecting()) return HandleInspection(Intent);
    if (Intent==Command::Fire)
    {
        if (Pad.Ready()) Pad.bFire=true;
        return;
    }
    if (Intent==Command::Sprint)
    {
        if (Pad.bSprint) StopPadSprint();
        else
        {
            Pad.Running=Which;
            Pad.bSprint=true;
            StartSprint();
        }
        return;
    }
    if (Intent==Command::Use || Intent==Command::Back) Pad.bFire=false;
    if (Intent==Command::Feedback && !Playtest) return;
    switch (Intent)
    {
#define WL_COMMAND(Name, Key, Handler) case Command::Name: Handler(); break;
#include "Rules/Commands.inl"
#undef WL_COMMAND
    case Command::Options:
    case Command::Idle: break;
    }
}

FVector AWeirlineController::SightPoint() const
{
    const auto Here=GetPawn()->GetActorLocation();
    return FVector(Here.X+Pad.Aim.X*1000.,Here.Y+Pad.Aim.Y*1000.,Weirline::Crossing::FocusHeight);
}

void AWeirlineController::PadLook(AWeirlineRunner& Runner)
{
    const auto Stick = Weirline::Input::Planar(Pad.Target(),Weirline::Foreshortening);
    if (Stick.Active())
    {
        const auto Direction = FVector(Stick.X,Stick.Y,0).GetSafeNormal();
        Pad.Aim = {Direction.X,Direction.Y};
    }
    const FVector Bearing(Pad.Aim.X,Pad.Aim.Y,0);
    SetControlRotation(FRotator(0,Bearing.Rotation().Yaw,0));
    Runner.SetLookOffset(Bearing*128.);
    if (Pad.bFire)
    {
        Pad.bFire=false;
        const auto* State=GetWorld()->GetGameState<AWeirlineState>();
        if (State && State->Watch().Enabled())
        {
            const FVector Aim=SightPoint();
#if !UE_BUILD_SHIPPING
            if (bPadTest)
                UE_LOG(LogTemp,Display,TEXT("WL stickshot north=%d east=%d"),FMath::RoundToInt32(Pad.Aim.X*1000),FMath::RoundToInt32(Pad.Aim.Y*1000));
#endif
            ServerTrigger({FMath::RoundToInt32(Aim.X),FMath::RoundToInt32(Aim.Y)},false);
        }
    }
}
