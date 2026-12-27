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
    const bool bX=SendPadEvent(EKeys::Gamepad_RightX,IE_Axis,Direction.X);
    const bool bY=SendPadEvent(EKeys::Gamepad_RightY,IE_Axis,Direction.Y);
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
        if (Logical==EKeys::W) return Room.bInside ? EKeys::Gamepad_DPad_Up : EKeys::Gamepad_LeftY;
        if (Logical==EKeys::S) return Room.bInside ? EKeys::Gamepad_DPad_Down : EKeys::Gamepad_LeftY;
        if (Logical==EKeys::A) return Room.bInside ? EKeys::Gamepad_DPad_Left : EKeys::Gamepad_LeftX;
        if (Logical==EKeys::D) return Room.bInside ? EKeys::Gamepad_DPad_Right : EKeys::Gamepad_LeftX;
        if (Logical==EKeys::E) return EKeys::Gamepad_FaceButton_Bottom;
        if (Logical==EKeys::Q) return EKeys::Gamepad_FaceButton_Right;
        if (Logical==EKeys::One || Logical==EKeys::R) return EKeys::Gamepad_FaceButton_Left;
        if (Logical==EKeys::Two || Logical==EKeys::B) return EKeys::Gamepad_FaceButton_Top;
        if (Logical==EKeys::H || Logical==EKeys::C) return EKeys::Gamepad_DPad_Left;
        if (Logical==EKeys::F || Logical==EKeys::N) return EKeys::Gamepad_DPad_Right;
        if (Logical==EKeys::F8) return EKeys::Gamepad_Special_Left;
        if (Logical==EKeys::LeftShift) return EKeys::Gamepad_LeftShoulder;
        if (Logical==EKeys::LeftMouseButton) return EKeys::Gamepad_RightTrigger;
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
    const bool bStick=Physical==EKeys::Gamepad_LeftX || Physical==EKeys::Gamepad_LeftY;
    const float Value=!bDown ? 0.f : bStick && (Logical==EKeys::S || Logical==EKeys::A) ? -1.f : 1.f;
    const auto Event=bStick ? IE_Axis : bDown ? IE_Pressed : IE_Released;
    const bool bConsumed=SendPadEvent(Physical,Event,Value);
    UE_LOG(LogTemp,Display,TEXT("WL padedge action=%s key=%s value=%d consumed=%d"),
        *Logical.ToString(),*Physical.ToString(),int32(Value),int32(bConsumed));
    if (Physical==EKeys::Gamepad_RightTrigger && !bDown)
    {
        SendPadEvent(EKeys::Gamepad_RightX,IE_Axis,0.f);
        SendPadEvent(EKeys::Gamepad_RightY,IE_Axis,0.f);
    }
}
#endif
