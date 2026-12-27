#include "WeirlineControls.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const FKey& FWeirlinePad::Key(Button Which)
{
    static const FKey Keys[] = {
        EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right,
        EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top,
        EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightTrigger,
        EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
        EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftTrigger,
        EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick,
        EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right
    };
    static_assert(UE_ARRAY_COUNT(Keys)==Weirline::Input::Slots);
    return Keys[int(Which)];
}

TOptional<FWeirlinePad::Button> FWeirlinePad::Identify(const FKey& Value)
{
    for (int32 I=0; I<Weirline::Input::Slots; ++I)
        if (Key(Button(I)) == Value) return Button(I);
    return {};
}

void FWeirlinePad::Load(const FString& File)
{
    SettingsFile = File;
    FString Data;
    if (!File.IsEmpty() && FPaths::FileExists(File))
    {
        if (IFileManager::Get().FileSize(*File) <= 256 && FFileHelper::LoadFileToString(Data,*File))
        {
            if (const auto Read = Weirline::Input::Bindings::Decode(TCHAR_TO_UTF8(*Data)))
            {
                Map = *Read;
                return;
            }
        }
        Status = TEXT("Cannot read layout. Using defaults.");
    }
}

void FWeirlinePad::Save()
{
    if (SettingsFile.IsEmpty()) return;
    const FString Pending = SettingsFile + TEXT(".tmp");
    const auto Bytes = Map.Encode();
    const FString Data = UTF8_TO_TCHAR(Bytes.c_str());
    auto& Files = IFileManager::Get();
    FString Readback;
    if (Data.IsEmpty() || !Files.MakeDirectory(*FPaths::GetPath(SettingsFile),true) ||
        !FFileHelper::SaveStringToFile(Data,*Pending,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ||
        !FFileHelper::LoadFileToString(Readback,*Pending) || Data!=Readback ||
        !Files.Move(*SettingsFile,*Pending,true,false,false,true))
        Status = TEXT("Layout active for this run only. Save failed.");
    else Status = TEXT("Saved on this device");
}

FString FWeirlinePad::Name(Button Which) const
{
    return UTF8_TO_TCHAR(Weirline::Input::Glyph(Which,Map.Shapes));
}

FString FWeirlinePad::Label(Layer Scope, Command What) const
{
    const auto Bound = Map.Find(Scope,What);
    return Bound ? Name(*Bound) : TEXT("?");
}

FWeirlinePad::Stick FWeirlinePad::Walk() const
{
    return Weirline::Input::Trim(Map.SwapSticks ? Right : Left,Map.WalkDead);
}

FWeirlinePad::Stick FWeirlinePad::Target() const
{
    Stick Value = Weirline::Input::Trim(Map.SwapSticks ? Left : Right,Map.AimDead);
    if (Map.ReverseAimY) Value.Y = -Value.Y;
    return Value;
}

bool FWeirlinePad::Axis(const FKey& Value, float Level)
{
    if (Value == EKeys::Gamepad_LeftX) Left.X = Level;
    else if (Value == EKeys::Gamepad_LeftY) Left.Y = Level;
    else if (Value == EKeys::Gamepad_RightX) Right.X = Level;
    // FSceneViewport flips the physical right Y before sending an axis to the controller.
    else if (Value == EKeys::Gamepad_RightY) Right.Y = -Level;
    else return false;
    return true;
}

bool FWeirlinePad::Ready()
{
    if (bAwaitCenter && !Walk().Active() && !Target().Active()) bAwaitCenter = false;
    return !bAwaitCenter && !bOpen;
}

int32 FWeirlinePad::Lines() const
{
    if (Page == Weirline::Input::LayerCount) return 7;
    int32 Count = 0;
    for (int32 I=0; I<int(Command::Options); ++I)
        if (Map.Find(Layer(Page),Command(I))) ++Count;
    return Count;
}

FWeirlinePad::Command FWeirlinePad::At(int32 Line) const
{
    if (Page < Weirline::Input::LayerCount)
        for (int32 I=0; I<int(Command::Options); ++I)
            if (Map.Find(Layer(Page),Command(I)) && Line-- == 0) return Command(I);
    return Command::Idle;
}

void FWeirlinePad::Choose(Button Which)
{
    using namespace Weirline::Input;
    if (bCapture)
    {
        bCapture = false;
        if (Which!=Button::Menu && Map.Assign(Layer(Page),At(Row),Which)) Save();
        return;
    }
    if (bReset)
    {
        bReset = false;
        if (Which == Button::South)
        {
            Map = {};
            Save();
        }
        return;
    }
    if (Which==Button::Menu || Which==Button::East)
    {
        bOpen = false;
        bAwaitCenter = true;
        return;
    }
    if (Which==Button::Left || Which==Button::Right)
    {
        Page = (Page+(Which==Button::Right ? 1 : LayerCount))%(LayerCount+1);
        Row = 0;
    }
    const int32 Count = Lines();
    if (Which==Button::Down) Row=(Row+1)%Count;
    if (Which==Button::Up) Row=(Row+Count-1)%Count;
    if (Page!=LayerCount)
    {
        bCapture = Which==Button::South;
        return;
    }
    if (Which!=Button::South && Which!=Button::West) return;
    const int32 Step = Which==Button::South ? 1 : -1;
    switch (Row)
    {
    case 0: Map.WalkDead = FMath::Clamp(Map.WalkDead+Step,DeadMin,DeadMax); break;
    case 1: Map.AimDead = FMath::Clamp(Map.AimDead+Step,DeadMin,DeadMax); break;
    case 2: Map.SwapSticks = !Map.SwapSticks; break;
    case 3: Map.ReverseAimY = !Map.ReverseAimY; break;
    case 4: Map.ToggleSprint = !Map.ToggleSprint; break;
    case 5: Map.Shapes = !Map.Shapes; break;
    case 6: bReset = true; return;
    default: return;
    }
    Save();
}
