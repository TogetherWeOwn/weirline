#include "WeirlinePlayer.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "WeirlineStudy.h"
#include "WeirlineYard.h"

namespace
{
using FSalvageGear = Weirline::Store::Gear;
using FSalvageOrder = Weirline::Store::Intent;
using FSalvageKey = Weirline::Input::Command;

struct FBenchTask
{
    const TCHAR* Label;
    TOptional<FSalvageOrder> Order;
};

FBenchTask BenchTask(const FDepotView& Box, int32 Id, bool bPlate)
{
    using Order = FSalvageOrder;
    if (Box.bFault) return {TEXT("Locker unavailable"),{}};
    if (Box.Place == ECorePlace::Cache)
        return bPlate ? FBenchTask{TEXT("Take plate"),Order::TakePlate} :
                        FBenchTask{TEXT("Take cartridge"),Order::TakeCore};
    const int32 Unfinished = bPlate ? Box.Bent : Box.Raw;
    const int32 Ready = bPlate ? Box.Plates : Box.Clean;
    const bool bBanked = Box.Place == ECorePlace::Banked;
    if (Unfinished && (bBanked || !Ready))
        return bPlate ? FBenchTask{TEXT("Repair plate"),Order::RefitPlate} :
                        FBenchTask{TEXT("Build filter"),Order::Rebuild};
    if (bBanked && Ready) return {TEXT("Ready for next trip"),{}};
    if (!bBanked && (bPlate ? Box.Armored == Id : Box.Masks.Contains(Id)))
        return {TEXT("Put away"),Order::Remove};
    if (!Ready && (bPlate ? Box.bSpentPlate : Box.bSpentFilter))
    {
        if (!Box.Credits) return {TEXT("Needs 1 credit"),{}};
        return bPlate ? FBenchTask{TEXT("Restore for 1 credit"),Order::ServicePlate} :
                        FBenchTask{TEXT("Restore for 1 credit"),Order::ServiceFilter};
    }
    if (!Ready) return {TEXT("None in stock"),{}};
    if (Box.Armored == Id || Box.Masks.Contains(Id)) return {TEXT("Put other gear away"),{}};
    return bPlate ? FBenchTask{TEXT("Wear plate"),Order::WearPlate} :
                    FBenchTask{TEXT("Wear filter"),Order::Equip};
}

bool OpensOnPlate(const FDepotView& Box, int32 Id)
{
    const bool bPlateOnly = !Box.Raw && !Box.Clean && (Box.Bent || Box.Plates ||
        (Box.bSpentPlate && Box.CanRestore()));
    const bool bShowPlate = Box.Place==ECorePlace::Banked ? Box.bPlate : bPlateOnly;
    return Box.Armored==Id || (!Box.Masks.Contains(Id) && bShowPlate);
}

struct FBenchLayout
{
    const float Scale;
    const float Left;
    const float Top;

    FBenchLayout(float W, float H)
        : Scale(FMath::Min(W/920.f,H/625.f)), Left((W-812*Scale)/2), Top((H-540*Scale)/2) {}

    static constexpr float CardX(bool bPlate) { return bPlate ? 416.f : 28.f; }
    static constexpr float CardY = 117.f, CardW = 368.f, CardH = 279.f;
    static constexpr float ButtonX = 512.f, ButtonY = 450.f, ButtonW = 272.f, ButtonH = 62.f;
};
}

const TCHAR* AWeirlineHUD::LockerHint(const FDepotView& Box, int32 Id)
{
    const auto Task = BenchTask(Box,Id,OpensOnPlate(Box,Id));
    if (Task.Order == FSalvageOrder::RefitPlate || Task.Order == FSalvageOrder::Rebuild)
        return TEXT("  LOCKER   /   REPAIR");
    if (Task.Order == FSalvageOrder::WearPlate || Task.Order == FSalvageOrder::Equip)
        return TEXT("  LOCKER   /   FIT GEAR");
    if (Task.Order == FSalvageOrder::ServicePlate || Task.Order == FSalvageOrder::ServiceFilter)
        return TEXT("  LOCKER   /   RESTORE");
    return Box.Place==ECorePlace::Banked ? TEXT("  OPEN LOCKER") : TEXT("  LOCKER");
}

void AWeirlineController::Inspect(bool bPlate)
{
    Pad.bFire=false;
    Pad.bSprint=false;
    Pad.Running.Reset();
    Pad.bAwaitCenter=true;
    StopSprint();
    if (auto* Runner = Cast<AWeirlineRunner>(GetPawn()))
        Runner->GetCharacterMovement()->StopMovementImmediately();
    InspectGear = bPlate ? FSalvageGear::Plate : FSalvageGear::Filter;
    Message.Reset();
    UE_LOG(LogTemp,Display,TEXT("WL inspect open plate=%d gamepad=%d"),int32(bPlate),int32(Pad.bActive));
}

void AWeirlineController::SalvagePack(const FDepotView& Box, bool bAtItem)
{
    const int32 Id = PlayerState->GetPlayerId();
    if (Box.Holding(Id))
    {
        RequestCore(uint8(FSalvageOrder::Deposit));
        if (Box.Place==ECorePlace::Banked) Inspect(Box.bPlate);
        return;
    }
    if (bAtItem) return RequestCore(uint8(FSalvageOrder::Lift));
    const auto P = GetPawn()->GetActorLocation();
    if (!Weirline::InReach({FMath::RoundToInt32(P.X),FMath::RoundToInt32(P.Y)},Weirline::Depot)) return;
    if (GetWorld()->GetGameState<AWeirlineState>()->Read().HeldBy(Id)) return;
    Inspect(OpensOnPlate(Box,Id));
}

bool AWeirlineController::CanFitMagazine() const
{
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !Inspecting() || !GetPawn() || !Rifle.CanSwitch() || State->Read().Revision != 0) return false;
    const auto& Box = State->Locker();
    const auto P = GetPawn()->GetActorLocation();
    return !Box.bFault && Box.PumpStage() == Weirline::Store::Cooling::Online &&
           Box.Place == ECorePlace::None &&
           Weirline::InReach({FMath::RoundToInt32(P.X),FMath::RoundToInt32(P.Y)},Weirline::Depot);
}

void AWeirlineController::HandleInspection(Weirline::Input::Command Key)
{
    using Cmd = FSalvageKey;
    if (Key == Cmd::Feedback && Playtest) return MarkPoint();
    if (Key == Cmd::Back || Key == Cmd::Pack)
    {
        InspectGear.Reset();
        Pad.bAwaitCenter=true;
        return;
    }
    if (Key == Cmd::Reload && CanFitMagazine() && Rifle.SwitchKit()) return Snapshot();
    if (Key == Cmd::Refit) InspectGear=FSalvageGear::Filter;
    if (Key == Cmd::Depart) InspectGear=FSalvageGear::Plate;
    if (Key != Cmd::Use) return;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !PlayerState) return;
    const auto& Box = State->Locker();
    const auto Task = BenchTask(Box,PlayerState->GetPlayerId(),PlateFocused());
    if (!Task.Order.IsSet()) return;
    const int64 Before = Box.Revision;
    RequestCore(uint8(Task.Order.GetValue()));
    if (Box.Revision != Before && (Box.Place==ECorePlace::Held ||
        Task.Order == FSalvageOrder::WearPlate || Task.Order == FSalvageOrder::Equip))
    {
        InspectGear.Reset();
        Pad.bAwaitCenter=true;
    }
}

void AWeirlineController::InspectKey(const FKey& Key)
{
    using Cmd = FSalvageKey;
    if (Key==EKeys::R) return HandleInspection(Cmd::Reload);
    if (Key==EKeys::F8) return HandleInspection(Cmd::Feedback);
    if (Key==EKeys::Q || Key==EKeys::B || Key==EKeys::Escape) return HandleInspection(Cmd::Back);
    if (Key==EKeys::Left || Key==EKeys::C || Key==EKeys::MouseScrollUp) return HandleInspection(Cmd::Refit);
    if (Key==EKeys::Right || Key==EKeys::N || Key==EKeys::MouseScrollDown) return HandleInspection(Cmd::Depart);
    if (Key==EKeys::E || Key==EKeys::Enter) return HandleInspection(Cmd::Use);
    if (Key!=EKeys::LeftMouseButton) return;
    int32 W=0, H=0;
    float X=0, Y=0;
    GetViewportSize(W,H);
    bool bHasMouse=GetMousePosition(X,Y);
#if !UE_BUILD_SHIPPING
    if (bTrialCheck)
    {
        X=float(ProbeCursor.X);
        Y=float(ProbeCursor.Y);
        bHasMouse=true;
    }
#endif
    if (W<=0 || H<=0 || !bHasMouse) return;
    const FBenchLayout L(W,H);
    X=(X-L.Left)/L.Scale;
    Y=(Y-L.Top)/L.Scale;
    if (X>=28 && X<784 && Y>=399 && Y<425) return HandleInspection(Cmd::Reload);
    if (Y>=L.CardY && Y<L.CardY+L.CardH)
        for (bool bPlate : {false,true})
            if (X>=L.CardX(bPlate) && X<L.CardX(bPlate)+L.CardW)
                return HandleInspection(bPlate ? Cmd::Depart : Cmd::Refit);
    if (X>=L.ButtonX && X<L.ButtonX+L.ButtonW && Y>=L.ButtonY && Y<L.ButtonY+L.ButtonH)
        return HandleInspection(Cmd::Use);
    if (X>=28 && X<186 && Y>=462 && Y<514) HandleInspection(Cmd::Back);
}

void AWeirlineHUD::DrawSalvage(const FDepotView& Box, const AWeirlineController& PC, const AWeirlineYard& Yard)
{
    using Cmd = FSalvageKey;
    const bool bCache = Box.Place==ECorePlace::Cache;
    const bool bBanked = Box.Place==ECorePlace::Banked;
    const int32 Id = PC.PlayerState->GetPlayerId();
    const float W=Canvas->SizeX, H=Canvas->SizeY;
    const FBenchLayout L(W,H);
    const float S=L.Scale;
    const auto Ink=FLinearColor::FromSRGBColor(FColor(14,26,29));
    const auto Field=FLinearColor::FromSRGBColor(FColor(25,42,45));
    const auto Line=FLinearColor::FromSRGBColor(FColor(55,80,81));
    const auto Paper=FLinearColor::FromSRGBColor(FColor(252,239,209));
    const auto Mint=FLinearColor::FromSRGBColor(FColor(150,225,199));
    const auto Brass=FLinearColor::FromSRGBColor(FColor(255,190,97));
    const auto Dim=FLinearColor::FromSRGBColor(FColor(160,184,184));
    const auto Bar=[&](float X,float Y,float Span,float Rise,FLinearColor Tone)
    {
        DrawRect(Tone,L.Left+X*S,L.Top+Y*S,Span*S,Rise*S);
    };
    const auto Label=[&](const FString& Text,float X,float Y,float Width,float Height,FLinearColor Tone,bool bCenter=false)
    {
        auto* Font=GEngine->GetLargeFont();
        float Span=0, Rise=0;
        GetTextSize(Text,Span,Rise,Font,1);
        const float Zoom=FMath::Min(Width/FMath::Max(1.f,Span),Height/FMath::Max(1.f,Rise));
        if (bCenter) X+=(Width-Zoom*Span)*.5f;
        DrawText(Text,Tone,L.Left+X*S,L.Top+(Y+(Height-Zoom*Rise)*.5f)*S,Font,Zoom*S);
    };
    const auto Icon=[&](const TCHAR* Name,float X,float Y,float Size)
    {
        if (auto* Texture=Yard.Picture(FName(Name)))
            DrawTexture(Texture,L.Left+X*S,L.Top+Y*S,Size*S,Size*S,0,0,1,1);
    };
    DrawRect(FLinearColor(.003f,.006f,.009f,.62f),0,0,W,H);
    Bar(0,0,812,540,Ink);
    Bar(0,0,812,4,Brass);
    Stencil(Yard,bCache ? TEXT("INTAKE   /   SALVAGE") : TEXT("DEPOT   /   WORKBENCH"),
            L.Left+28*S,L.Top+24*S,10*S,Mint);
    Label(bCache ? TEXT("Which part will you carry?") : bBanked ? TEXT("Case saved at the depot") :
          TEXT("Choose your protection"),28,48,610,44,Paper);
    Icon(TEXT("crate"),697,13,88);
    using Cooling = Weirline::Store::Cooling;
    const auto Stage = Box.PumpStage();
    const bool bOnline = Stage == Cooling::Online;
    const FString Goal = bOnline ? FString::Printf(TEXT("Pump online    /    %lld %s"),Box.Credits,
        Box.Credits == 1 ? TEXT("credit") : TEXT("credits")) :
        Stage == Cooling::NeedsFilter ? TEXT("Cooling pump    /    Build a filter to finish") :
        Stage == Cooling::NeedsPlate ? TEXT("Cooling pump    /    Repair a plate to finish") :
        TEXT("Cooling pump    /    Build a filter and repair a plate");
    Bar(28,96,34,7,Stage == Cooling::Idle ? Line : Mint);
    Bar(66,96,34,7,bOnline ? Mint : Line);
    Label(Goal,114,89,554,21,bOnline ? Mint : Brass);
    if (PC.Study()) Label(PC.Study()->Prompt(),471,19,207,21,Dim,true);
    for (bool bPlate : {false,true})
    {
        const float X=L.CardX(bPlate), Y=L.CardY;
        const bool bFocus=bPlate==PC.PlateFocused();
        const auto Tone=bFocus ? Brass : Dim;
        const int32 Parts=bPlate ? Box.Bent : Box.Raw, Ready=bPlate ? Box.Plates : Box.Clean;
        const bool bWorn=bPlate ? Box.Armored==Id : Box.Masks.Contains(Id);
        Bar(X,Y,L.CardW,L.CardH,bFocus ? Brass : Line);
        Bar(X+2,Y+2,L.CardW-4,L.CardH-4,Field);
        Bar(X+2,Y+2,L.CardW-4,38,bFocus ? Brass : Field);
        const auto Nav=bPlate ? PC.Bind(Cmd::Depart,TEXT("Right")) : PC.Bind(Cmd::Refit,TEXT("Left"));
        const FString Head=bCache ? (bPlate ? TEXT("Dented plate") : TEXT("Used cartridge")) :
                                    (bPlate ? TEXT("Armor plate") : TEXT("Steam filter"));
        Label(Nav, X+14,Y+8,78,24,bFocus ? Ink : Dim);
        Label(Head,X+74,Y+6,220,27,bFocus ? Ink : Paper,true);
        if (bFocus)
            for (int32 I=0; I<3; ++I)
                DrawLine(L.Left+(X+323+7*I)*S,L.Top+(Y+29)*S,L.Left+(X+331+7*I)*S,L.Top+(Y+12)*S,Ink,2*S);
        Icon(bPlate ? TEXT("plate") : TEXT("filter"),X+122,Y+46,124);
        Label(bPlate ? TEXT("Stops one lookout hit") : TEXT("Stops one steam surge"),
              X+12,Y+172,344,26,Paper,true);
        const bool bWanted = bOnline && bCache && Box.bPlateOrder == bPlate;
        const bool bSpent = !bCache && !Parts && !Ready && !bWorn && (bPlate ? Box.bSpentPlate : Box.bSpentFilter);
        const TCHAR* Detail = bWanted ? TEXT("Supply order    /    +1 credit at depot") :
            bSpent ? TEXT("Spent    /    Restore for 1 credit") :
            bPlate ? TEXT("Keep moving with the motor.") : TEXT("Cross straight back with the case.");
        Label(Detail,X+14,Y+203,340,20,bWanted ? Brass : bSpent ? Mint : Dim,true);
        Bar(X+16,Y+235,336,1,Line);
        const auto Count=FString::Printf(TEXT("%s%d %s    /    %d ready%s"),
            bCache ? TEXT("At depot    ") : TEXT(""),Parts,Parts==1 ? TEXT("part") : TEXT("parts"),
            Ready,bWorn ? TEXT("    /    Worn") : TEXT(""));
        Label(Count,X+12,Y+243,344,22,bWorn ? Mint : Tone,true);
    }
    const auto Task=BenchTask(Box,Id,PC.PlateFocused());
    const FString Info=bOnline && bCache ? TEXT("Keep either part. Bank the requested part for a repair credit.") :
        bOnline && bBanked ? TEXT("Cases cool faster. Restore used gear with credits or save them.") :
        bOnline ? (Box.bPlateOrder ? TEXT("Supply order    /    Bring back a dented plate for 1 credit.") :
                                     TEXT("Supply order    /    Bring back a used cartridge for 1 credit.")) :
        bCache ? TEXT("One slot. Bank the part at the depot and repair it for the next trip.") :
        bBanked ? (Box.Bent || Box.Raw ? TEXT("Repair a part now or keep it in the locker for later.") :
                  TEXT("Close the bench. On your next trip, open the locker before lifting the motor.")) :
        TEXT("Wear one item. Unused gear returns to the locker after the trip.");
    const bool bFit = PC.CanFitMagazine();
    if (bFit)
    {
        const FString Toggle = PC.Bind(Cmd::Reload,TEXT("R")) + TEXT("   Change magazine");
        Bar(28,399,756,26,Field);
        Label(PC.ShortMagazine() ? TEXT("Short    /    3 rounds    /    Quick fire and reload") :
                                  TEXT("Standard    /    5 rounds    /    More shots per reload"),38,401,494,21,Paper);
        Label(Toggle,543,401,229,21,Brass,true);
    }
    Label(Box.bFault ? FString(TEXT("Save failed. Leave the route and retry.")) : Info,28,bFit ? 427 : 407,
          756,bFit ? 20 : 24,Box.bFault ? Brass : Mint);
    Bar(28,462,158,52,Field);
    Label(PC.Bind(Cmd::Back,TEXT("Q"))+TEXT("   Close"),35,473,144,28,Paper,true);
    const auto Hint=PC.Bind(Cmd::Refit,TEXT("Left"))+TEXT(" / ")+PC.Bind(Cmd::Depart,TEXT("Right"))+TEXT("    Select");
    Label(Hint,203,473,288,25,Dim,true);
    const bool bCanAct=Task.Order.IsSet();
    Bar(L.ButtonX,L.ButtonY,L.ButtonW,L.ButtonH,bCanAct ? Brass : Field);
    const auto Action=bCanAct ? PC.Bind(Cmd::Use,TEXT("E"))+TEXT("    ")+Task.Label : FString(Task.Label);
    Label(Action,L.ButtonX+12,L.ButtonY+14,L.ButtonW-24,34,bCanAct ? Ink : Mint,true);
}
