#include "WeirlinePlayer.h"

#if !UE_BUILD_SHIPPING
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"

bool AWeirlineController::SendPadEvent(const FKey& Key, EInputEvent Kind, float Value)
{
    if (!bPadTest || !FSlateApplication::IsInitialized()) return false;
    auto& App=FSlateApplication::Get();
    const FInputDeviceId Device=IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
    if (Kind==IE_Axis)
        return App.ProcessAnalogInputEvent(FAnalogInputEvent(Key,FModifierKeysState(),Device,false,0,0,Value,0));
    const FKeyEvent Button(Key,FModifierKeysState(),Device,false,0,0,0);
    if (Kind==IE_Pressed) return App.ProcessKeyDownEvent(Button);
    return App.ProcessKeyUpEvent(Button);
}

bool AWeirlineController::DriveHeld(const FKey& Value) const
{
    return bPadTest ? SimulatedKeys.Contains(Value) : IsInputKeyDown(Value);
}

void AWeirlineController::ExerciseAim(FVector At)
{
    const FVector Offset = At-GetPawn()->GetActorLocation();
    const auto Direction = FVector2D(Offset.Y,Offset.X*Weirline::Foreshortening).GetSafeNormal();
    const auto& X=Pad.Map.SwapSticks ? EKeys::Gamepad_LeftX : EKeys::Gamepad_RightX;
    const auto& Y=Pad.Map.SwapSticks ? EKeys::Gamepad_LeftY : EKeys::Gamepad_RightY;
    const bool bX=SendPadEvent(X,IE_Axis,Direction.X);
    const bool bY=SendPadEvent(Y,IE_Axis,Pad.Map.ReverseAimY ? -Direction.Y : Direction.Y);
    const auto Actual=Pad.Target();
    if (!bX || !bY || (FVector2D(Actual.X,Actual.Y)-Direction).SizeSquared()>1.e-6)
    {
        UE_LOG(LogTemp,Error,TEXT("WL aim failed screen=%.3f,%.3f stick=%.3f,%.3f routed=%d,%d"),
            Direction.X,Direction.Y,Actual.X,Actual.Y,int32(bX),int32(bY));
    }
}

void AWeirlineController::GamepadKey(const FKey& Logical, bool bDown)
{
    const auto Locate=[&]() -> FKey
    {
        if (!Room.bInside)
        {
            if (Logical==EKeys::W || Logical==EKeys::S)
                return Pad.Map.SwapSticks ? EKeys::Gamepad_RightY : EKeys::Gamepad_LeftY;
            if (Logical==EKeys::A || Logical==EKeys::D)
                return Pad.Map.SwapSticks ? EKeys::Gamepad_RightX : EKeys::Gamepad_LeftX;
        }
        using Command=Weirline::Input::Command;
        Command What=Command::Idle;
#define WL_COMMAND(Name, Key, Handler) if (Logical==EKeys::Key) What=Command::Name;
#include "Rules/Commands.inl"
#undef WL_COMMAND
        if (const auto Found=Pad.Map.Find(Context(),What)) return FWeirlinePad::Key(*Found);
        return {};
    };
    const FKey Physical=bDown ? Locate() : SimulatedKeys.FindRef(Logical);
    if (!Physical.IsValid())
    {
        UE_LOG(LogTemp,Error,TEXT("WL missing simulated gamepad key for %s"),*Logical.ToString());
        return;
    }
    if (bDown) SimulatedKeys.Add(Logical,Physical);
    else SimulatedKeys.Remove(Logical);
    const bool bStick=Physical==EKeys::Gamepad_LeftX || Physical==EKeys::Gamepad_LeftY ||
        Physical==EKeys::Gamepad_RightX || Physical==EKeys::Gamepad_RightY;
    const float Value=!bDown ? 0.f : bStick && (Logical==EKeys::S || Logical==EKeys::A) ? -1.f : 1.f;
    const auto Event=bStick ? IE_Axis : bDown ? IE_Pressed : IE_Released;
    const uint32 Before = DeliveredPadInputs;
    const bool bRouted = SendPadEvent(Physical,Event,Value);
    const uint32 Delivered = DeliveredPadInputs - Before;
    const bool bConsumed = bRouted && Delivered == 1;
    if (!bConsumed)
    {
        UE_LOG(LogTemp,Error,TEXT("WL gamepad key=%s routed=%d delivered=%u"),
            *Physical.ToString(),int32(bRouted),Delivered);
    }
    UE_LOG(LogTemp,Display,TEXT("WL padedge action=%s key=%s value=%d consumed=%d"),
        *Logical.ToString(),*Physical.ToString(),int32(Value),int32(bConsumed));
    if (Logical==EKeys::LeftMouseButton && !bDown)
    {
        SendPadEvent(Pad.Map.SwapSticks ? EKeys::Gamepad_LeftX : EKeys::Gamepad_RightX,IE_Axis,0.f);
        SendPadEvent(Pad.Map.SwapSticks ? EKeys::Gamepad_LeftY : EKeys::Gamepad_RightY,IE_Axis,0.f);
    }
}
#endif
