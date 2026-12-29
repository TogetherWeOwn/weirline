#include "ReachMode.h"

#include "Engine/World.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ReachHUD.h"

namespace R=Weirline::Reach;
namespace
{
FString ReachOptions()
{
    return FPaths::ProjectSavedDir()/TEXT("Reach/controls.ini");
}
}
AReachController::AReachController()
{
    bShowMouseCursor=true;
    DefaultMouseCursor=EMouseCursor::Crosshairs;
}
void AReachController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController()) return;
    ReloadSettings();
    SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    DeviceHandle=IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddWeakLambda(
        this,[this](EInputDeviceConnectionState Connection,FPlatformUserId,FInputDeviceId)
        {
            if(Connection==EInputDeviceConnectionState::Disconnected)
            {
                FlushPressedKeys();
                SetPad(false);
            }
        });
#if !UE_BUILD_SHIPPING
    BeginDrive();
#endif
}
void AReachController::EndPlay(const EEndPlayReason::Type Reason)
{
    if(DeviceHandle.IsValid())
        IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Remove(DeviceHandle);
    Super::EndPlay(Reason);
}
void AReachController::FlushPressedKeys()
{
    Held.Reset();
    AxisX=AxisY=LookX=LookY=LT=RT=0;
    bSprinting=false;
    bFireLock=false;
    Super::FlushPressedKeys();
}
void AReachController::SetPad(bool bUsePad)
{
    if(bUsePad==bPad) return;
    bPad=bUsePad;
    bShowMouseCursor=!bPad;
    bSprinting=false;
    if(!bPad) AxisX=AxisY=LookX=LookY=LT=RT=0;
}
R::Preferences AReachController::Settings() const
{
    return {bMirror,bToggleSprint,bAutoAim,bSilence,
        FMath::RoundToInt(PadDead*100.f),FMath::RoundToInt(Scale*100.f)};
}
void AReachController::ReloadSettings()
{
    FString Text;
    if(!FFileHelper::LoadFileToString(Text,*ReachOptions())) return;
    TArray<FString> Fields;
    const int32 Count=Text.ParseIntoArray(Fields,TEXT(","),false);
    if((Count==8 && Fields[0]==TEXT("W2")) || (Count==9 && Fields[0]==TEXT("W3")))
    {
        WardrobeChoice=FMath::Clamp(FCString::Atoi(*Fields[7]),-1,R::Wardrobe-1);
        if(Count==9) PreferredKit=FMath::Clamp(FCString::Atoi(*Fields[8]),-1,(1<<18)-1);
    }
    else if(Count!=7 || Fields[0]!=TEXT("W1")) return;
    bMirror=Fields[1]==TEXT("1");
    bToggleSprint=Fields[2]==TEXT("1");
    bAutoAim=Fields[3]==TEXT("1");
    bSilence=Fields[4]==TEXT("1");
    PadDead=FMath::Clamp(FCString::Atoi(*Fields[5]),10,35)*.01f;
    Scale=FMath::Clamp(FCString::Atoi(*Fields[6]),75,145)*.01f;
}
void AReachController::SaveSettings() const
{
    const auto Set=Settings();
    FString File=ReachOptions();
    const FString Text=FString::Printf(TEXT("W3,%d,%d,%d,%d,%d,%d,%d,%d"),int(Set.mirror),int(Set.sprint),
        int(Set.assist),int(Set.silence),Set.dead,Set.zoom,WardrobeChoice,PreferredKit);
    auto& Files=IFileManager::Get();
    const FString Temp=File+TEXT(".tmp");
    if(!Files.MakeDirectory(*FPaths::GetPath(File),true) ||
       !FFileHelper::SaveStringToFile(Text,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ||
       !Files.Move(*File,*Temp,true,false,false,true))
        UE_LOG(LogTemp,Warning,TEXT("Reach settings could not be saved"));
}
R::Menu AReachController::CurrentMenu() const
{
    const auto* View=Snapshot();
    return View ? R::menu(LocalLand,*View,CrewId,Pane,Settings()) : R::Menu{};
}
void AReachController::Select(int32 Amount)
{
    const auto Sheet=CurrentMenu();
    const int32 Count=int32(Sheet.rows.size());
    if(!Count) return;
    Choice=(FMath::Clamp(Choice,0,Count-1)+Amount%Count+Count)%Count;
    Confirm=-1;
}
void AReachController::SwitchPane(int32 Direction)
{
    const auto Sheet=CurrentMenu();
    const int32 Count=int32(Sheet.tabs.size());
    if(Count<2) return;
    Pane=(Pane+Direction+Count)%Count;
    Choice=0;
    Confirm=-1;
}
void AReachController::Choose(int32 Side)
{
    const auto Sheet=CurrentMenu();
    if(Sheet.rows.empty()) return;
    Choice=FMath::Clamp(Choice,0,int32(Sheet.rows.size())-1);
    const auto& Row=Sheet.rows[Choice];
    const R::Option& Op=Side?Row.secondary:Row.primary;
    if(Op.kind==R::Local::None) return;
    const int32 Key=Side+2*Choice;
    if(Op.confirm && (Confirm!=Key || ConfirmTime<=0 || ConfirmedOption!=Op))
    {
        Confirm=Key;
        ConfirmedOption=Op;
        ConfirmTime=3;
        return;
    }
    Confirm=-1;
    switch(Op.kind)
    {
    case R::Local::Action:
        Send(Op.button,Op.arg);
        if(Op.button==R::Button::Outfit)
        {
            WardrobeChoice=Op.arg;
            SaveSettings();
        }
        return;
    case R::Local::Pin:case R::Local::TrackContract:case R::Local::TrackRecipe:case R::Local::TrackField:
        RouteFocus=RouteFocus.matches(Op)?R::Focus{}:R::Focus{Op.kind,Op.arg};
        Send(R::Button::Close);
        return;
    case R::Local::Swap: bMirror=!bMirror;FlushPressedKeys();break;
    case R::Local::Sprint: bToggleSprint=!bToggleSprint;bSprinting=false;break;
    case R::Local::Assist: bAutoAim=!bAutoAim;break;
    case R::Local::Deadzone: PadDead=PadDead>.29f?.11f:PadDead+.04f;break;
    case R::Local::Zoom: Scale=Scale>=1.38f?.8f:Scale+.1f;break;
    case R::Local::Audio: bSilence=!bSilence;break;
    case R::Local::Quit:
        UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
        return;
    default:return;
    }
    SaveSettings();
}
bool AReachController::Trigger(const FKey& Key)
{
    const auto* P=Self();
    if(!P) return false;
    const bool Accept=Key==EKeys::Gamepad_FaceButton_Bottom || Key==EKeys::Enter || Key==EKeys::SpaceBar;
    const bool Back=Key==EKeys::Gamepad_FaceButton_Right || Key==EKeys::Escape;
    const bool Other=Key==EKeys::Gamepad_FaceButton_Left || Key==EKeys::R;
    if(P->hp<=0)
    {
        if(Accept || Key==EKeys::E) Send(R::Button::Recall);
        else if(Other) Send(R::Button::Recall,1);
        return true;
    }
    if(Key==EKeys::F1 || Key==EKeys::Gamepad_Special_Right) {Send(R::Button::Guide);return true;}
    if(Key==EKeys::Tab || Key==EKeys::I || Key==EKeys::Gamepad_FaceButton_Top) {Send(R::Button::Bag);return true;}
    if(Key==EKeys::M || Key==EKeys::Gamepad_Special_Left || (Key==EKeys::Gamepad_DPad_Up && P->panel==R::Page::Field))
    {Send(R::Button::Map);return true;}
    if(P->panel!=R::Page::Field)
    {
        if(Back) Send(R::Button::Close);
        else if(Accept) Choose(0);
        else if(Other) Choose(1);
        else if(Key==EKeys::Up || Key==EKeys::W || Key==EKeys::Gamepad_DPad_Up || Key==EKeys::MouseScrollUp) Select(-1);
        else if(Key==EKeys::Down || Key==EKeys::S || Key==EKeys::Gamepad_DPad_Down || Key==EKeys::MouseScrollDown) Select(1);
        else if(Key==EKeys::Left || Key==EKeys::Q || Key==EKeys::A || Key==EKeys::Gamepad_LeftShoulder || Key==EKeys::Gamepad_DPad_Left) SwitchPane(-1);
        else if(Key==EKeys::Right || Key==EKeys::E || Key==EKeys::D || Key==EKeys::Gamepad_RightShoulder || Key==EKeys::Gamepad_DPad_Right) SwitchPane(1);
        else if(Key==EKeys::LeftMouseButton || Key==EKeys::RightMouseButton)
        {
            bFireLock=true;
            if(auto* Panel=Cast<AReachHUD>(GetHUD())) Panel->Pick(Key==EKeys::RightMouseButton,false);
        }
        return true;
    }
    if(Back) Send(P->task!=R::Task::Free || P->reload>0?R::Button::Close:R::Button::Guide);
    else if(Accept || Key==EKeys::E || Key==EKeys::F) Send(R::Button::Use);
    else if(Other)
    {
        const bool Aid=R::patient(*Snapshot(),LocalLand,CrewId)>=0 && R::carriedBy(*Snapshot(),CrewId)<0 &&
            R::wounded(*Snapshot(),CrewId)<0;
        Send(Aid?R::Button::Lift:R::Button::Reload);
    }
    else if(Key==EKeys::C || Key==EKeys::Gamepad_DPad_Left || Key==EKeys::Gamepad_LeftShoulder) Send(R::Button::Treat);
    else if(Key==EKeys::V || Key==EKeys::Gamepad_RightThumbstick || Key==EKeys::Gamepad_RightShoulder) Send(R::Button::Melee);
    else if(Key==EKeys::LeftShift || Key==EKeys::Gamepad_LeftThumbstick)
    {
        if(bToggleSprint) bSprinting=!bSprinting;
    }
    else if(Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown ||
            Key==EKeys::Gamepad_DPad_Right || Key==EKeys::Gamepad_DPad_Down)
    {
        const float Diff=(Key==EKeys::MouseScrollUp || Key==EKeys::Gamepad_DPad_Right)?.1f:-.1f;
        Scale=FMath::Clamp(Scale+Diff,.8f,1.4f);
        SaveSettings();
    }
    else return false;
    return true;
}
bool AReachController::InputKey(const FInputKeyEventArgs& Params)
{
    const auto& Key=Params.Key;
    if(Key.IsGamepadKey() && Params.Event==IE_Axis)
    {
        float Level=FMath::Clamp(float(Params.AmountDepressed),-1.f,1.f);
        if(Key==EKeys::Gamepad_LeftX) AxisX=Level;
        else if(Key==EKeys::Gamepad_LeftY) AxisY=-Level;
        else if(Key==EKeys::Gamepad_RightX) LookX=Level;
        else if(Key==EKeys::Gamepad_RightY) LookY=Level;
        else if(Key==EKeys::Gamepad_LeftTriggerAxis) LT=Level;
        else if(Key==EKeys::Gamepad_RightTriggerAxis) RT=Level;
        else return Super::InputKey(Params);
        if(FMath::Abs(Level)>PadDead) SetPad(true);
        return true;
    }
    if(Params.Event==IE_Released)
    {
        Held.Remove(Key);
        if(Key==EKeys::LeftMouseButton || Key==EKeys::RightMouseButton) bFireLock=false;
    }
    if(Params.Event==IE_Pressed || Params.Event==IE_DoubleClick)
    {
        SetPad(Key.IsGamepadKey());
        Held.Add(Key);
        if(Trigger(Key)) return true;
    }
    if(Params.Event==IE_Repeat && Self() && Self()->panel!=R::Page::Field &&
       (Key==EKeys::Gamepad_DPad_Up || Key==EKeys::Gamepad_DPad_Down ||
        Key==EKeys::Up || Key==EKeys::Down)) return Trigger(Key);
    return Super::InputKey(Params);
}
R::Input AReachController::Directions()
{
    const auto* View=Snapshot();
    if(!View) return {};
    const auto& P=View->crew[CrewId];
    if(P.panel!=R::Page::Field || P.hp<=0) return {};
    auto Is=[&](FKey Key){return Held.Contains(Key);};
    R::Input In;
    R::Vec Aim{};
    if(bPad)
    {
        R::Vec Left{AxisX,AxisY},Right{LookX,LookY};
        if(bMirror) Swap(Left,Right);
        if(Left.size()>PadDead)
            In.move=Left.unit()*FMath::Clamp((Left.size()-PadDead)/(1.f-PadDead),0.f,1.f);
        if(Right.size()>PadDead) StickAim=R::Vec{Right.x,Right.y/.72f}.unit();
        else if(In.move.size()>.3f && LT<.18f && RT<.18f) StickAim=In.move.unit();
        Aim=StickAim;
        In.fire=RT>.24f || Is(EKeys::Gamepad_RightTrigger);
        In.focus=LT>.24f || Is(EKeys::Gamepad_LeftTrigger);
        if(bAutoAim)
        {
            float Best=In.focus?.968f:.982f;
            for(const auto& Enemy:View->threats)
            {
                const auto Diff=Enemy.at-P.at;
                if(Enemy.hp<=0 || Diff.size()>R::weapon(P.gun).range*1.2f || !LocalLand.visible(P.at,Enemy.at)) continue;
                float Match=Diff.unit().dot(StickAim);
                if(Match>Best) {Best=Match;Aim=Diff.unit();}
            }
        }
        In.sprint=bToggleSprint?bSprinting:Is(EKeys::Gamepad_LeftThumbstick);
    }
    else
    {
        In.move={float(Is(EKeys::D))-float(Is(EKeys::A)),float(Is(EKeys::S))-float(Is(EKeys::W))};
        if(bCursorKnown)
            if(auto* Panel=Cast<AReachHUD>(GetHUD())) Aim=Panel->MouseAim(PointerX,PointerY);
        In.fire=!bFireLock && Is(EKeys::LeftMouseButton);
        In.focus=!bFireLock && Is(EKeys::RightMouseButton);
        In.sprint=bToggleSprint?bSprinting:Is(EKeys::LeftShift);
    }
    In.aim=Aim;
    return In;
}
void AReachController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if(!IsLocalController() || !Self()) return;
    if(auto* Panel=Cast<AReachHUD>(GetHUD())) Panel->PrepareView(DeltaSeconds);
    const int32 CurrentKit=((Self()->gun-R::Carbine)<<16)|Self()->removed;
    if(!bClothed)
    {
        bClothed=true;
        ObservedKit=CurrentKit;
        if(WardrobeChoice>=0 && WardrobeChoice!=Self()->outfit) Send(R::Button::Outfit,WardrobeChoice);
        if(PreferredKit>=0 && PreferredKit!=CurrentKit) Send(R::Button::LoadKit,PreferredKit);
    }
    else if(CurrentKit!=ObservedKit)
    {
        PreferredKit=ObservedKit=CurrentKit;
        SaveSettings();
    }
    const auto Page=Self()->panel;
    if(RouteFocus.method!=R::Local::None && !RouteFocus.active(*Snapshot())) RouteFocus={};
    if(Page!=LastPage)
    {
        LastPage=Page;
        Pane=Choice=0;
        Confirm=-1;
        bSprinting=false;
        CurrentMouseCursor=Page==R::Page::Field?EMouseCursor::Crosshairs:EMouseCursor::Default;
    }
    ConfirmTime-=DeltaSeconds;
    if(ConfirmTime<=0) Confirm=-1;
    float X=0,Y=0;
    if(GetMousePosition(X,Y))
    {
        const bool Moved=bCursorKnown && FMath::Abs(X-PointerX)+FMath::Abs(Y-PointerY)>1.f;
        PointerX=X;PointerY=Y;bCursorKnown=true;
        if(Moved)
        {
            SetPad(false);
            if(Page!=R::Page::Field)
                if(auto* Panel=Cast<AReachHUD>(GetHUD())) Panel->Pick(false,true);
        }
    }
#if !UE_BUILD_SHIPPING
    if(Drive) {AdvanceDrive(DeltaSeconds); return;}
#endif
    Pending+=DeltaSeconds;
    if(HasAuthority() || Pending>=R::Tick)
    {
        Pending=0;
        Transmit(Directions());
    }
}
