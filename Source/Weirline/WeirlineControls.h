#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Rules/Controls.h"

struct FWeirlinePad
{
    using Layer = Weirline::Input::Layer;
    using Button = Weirline::Input::Button;
    using Command = Weirline::Input::Command;
    using Stick = Weirline::Input::Stick;
    Weirline::Input::Bindings Map;
    Stick Left, Right, Aim{1.,0.};
    bool bActive = false;
    bool bSprint = false;
    bool bFire = false;
    bool bOpen = false;
    bool bCapture = false;
    bool bReset = false;
    bool bAwaitCenter = false;
    bool bPausedHere = false;
    enum class RouteScreen : uint8 { InGame, Picking, Travelling };
    RouteScreen Screen = RouteScreen::InGame;
    int32 RouteIndex = 0;
    bool bAllowRoutes = false;
    bool bLeave = false;
    int32 Page = 0;
    int32 Row = 0;
    FString Status;
    TOptional<Button> Running;
    uint32 Held = 0;
    FString SettingsFile;
    FDelegateHandle Devices;

    static const FKey& Key(Button Which);
    static TOptional<Button> Identify(const FKey& Key);
    void Load(const FString& File);
    void Save();
    FString Name(Button Which) const;
    FString Label(Layer Scope, Command What) const;
    Stick Walk() const;
    Stick Target() const;
    bool Axis(const FKey& Key, float Value);
    bool Ready();
    int32 Lines() const;
    Command At(int32 Line) const;
    void Choose(Button Which);
};
