#include "WeirlineYard.h"

#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerState.h"
#include "WeirlinePlayer.h"
#include "WeirlineRoutes.h"

void AWeirlineHUD::DrawReturn(const AWeirlineState& State, const AWeirlineController& PC,
                              const AWeirlineYard& Yard, float S)
{
    using Surge = Weirline::Store::Effect;
    using Cmd = Weirline::Input::Command;
    const FString PackKey=PC.Bind(Cmd::Pack,TEXT("B"));
    const FString RefitKey=PC.Bind(Cmd::Refit,TEXT("C"));
    const FString BackKey=PC.Bind(Cmd::Back,TEXT("Q"));
    using Weirline::Store::Whistle;
    using Weirline::Store::Cooling;
    using Weirline::Store::NorthLimit;
    using Weirline::Store::EastLimit;
    const auto& Box = State.Locker();
    const auto Id = PC.PlayerState->GetPlayerId();
    const auto Here = PC.GetPawn()->GetActorLocation();
    const Weirline::Point Pos{FMath::RoundToInt32(Here.X),FMath::RoundToInt32(Here.Y)};
    const bool bAtDepot = Weirline::InReach(Pos,Weirline::Depot);
    const bool bCarrying = Box.Holding(Id);
    const bool bReady = Box.Masks.Contains(Id);
    const bool bOnGround = Box.Place == ECorePlace::Ground;
    const bool bStored = Box.Place == ECorePlace::Banked;
    const bool bSalvage = Weirline::Local::Salvage(*GetWorld());
    const bool bCache = Box.Place == ECorePlace::Cache;
    const float W = Canvas->SizeX, H = Canvas->SizeY;
    const float Mid = W*.5f, Edge = FMath::RoundToFloat(22*S), Base = H - Edge;
    const FLinearColor Black(.009f,.013f,.013f,.96f);
    const auto White = FLinearColor::FromSRGBColor(FColor(245,233,200));
    const auto BrassTone = FLinearColor::FromSRGBColor(FColor(248,188,100));
    const auto Mint = FLinearColor::FromSRGBColor(FColor(145,223,181));
    const auto Heat = FLinearColor::FromSRGBColor(FColor(255,131,84));
    const auto Caption = [&](const FString& Text, float Left, float Top, float Width, FLinearColor Tone)
    {
        DrawRect(Black,Left,Top,Width,34*S);
        DrawRect(Tone,Left,Top,4*S,34*S);
        const float Advance = FMath::Clamp(FMath::FloorToFloat((Width-18*S)/FMath::Max(1,Text.Len())),6.f,
                                            FMath::RoundToFloat(10*S));
        Stencil(Yard,Text,Left + Width*.5f,Top+10*S,Advance,Tone,true);
    };
    if (Box.bFault)
    {
        Caption(TEXT("LOCKER UNAVAILABLE  /  EXIT AND RETRY"),Mid-204*S,Edge,408*S,Heat);
        return;
    }
    if (bSalvage && PC.Health().Injured())
    {
        const double Now = State.GetServerWorldTimeSeconds();
        const FString Help = State.Read().HeldBy(Id) || bCarrying ? BackKey + TEXT("  SET DOWN TO TREAT") :
            PC.SafeAfter() > Now || PC.LoadingUntil() > Now ? FString(TEXT("WAIT TO TREAT")) :
            bAtDepot ? RefitKey + TEXT("  DEPOT CARE") :
            PC.Health().HasWrap() ? RefitKey + TEXT("  USE WRAP") : FString(TEXT("RETURN FOR CARE"));
        Caption(FString(TEXT("LIMP   /   ")) + Help,Edge,Edge+156*S,320*S,Heat);
    }
    if (bSalvage && Box.Place==ECorePlace::None)
    {
        if (bAtDepot && !State.Read().HeldBy(Id))
        {
            const auto Hint = Box.Bent || Box.Raw ? TEXT("  LOCKER   /   REPAIR") :
                Box.Clean || Box.Plates ? TEXT("  LOCKER   /   FIT GEAR") :
                Box.CanRestore() ? TEXT("  LOCKER   /   RESTORE") : TEXT("  LOCKER");
            Caption(PackKey + Hint,Edge,Edge+80*S,283*S,Mint);
        }
        if (bReady || Box.Armored==Id)
            Caption(bReady ? TEXT("FILTER ON   /   1 SURGE") : TEXT("PLATE ON   /   1 HIT"),
                    Edge,Edge+(bAtDepot && !State.Read().HeldBy(Id) ? 118 : 80)*S,263*S,Mint);
        return;
    }
    if (bSalvage && !bStored && (bReady || Box.Armored==Id))
        Caption(bReady ? TEXT("FILTER ON   /   1 SURGE") : TEXT("PLATE ON   /   1 HIT"),
                Edge,Edge+80*S,263*S,Mint);
    if (!bSalvage && bAtDepot && !bCarrying && !State.Read().HeldBy(Id))
    {
        const FString Stock = FString::Printf(TEXT("SHELF   %d USED   %d READY"),Box.Raw,Box.Clean);
        Caption(Stock,Edge,Edge+80*S,283*S,Mint);
        if (!bStored && (bReady || Box.Clean || Box.Raw))
        {
            const FString Wear = bReady ? PackKey+TEXT(" REMOVE FILTER") : Box.Clean ? PackKey+TEXT(" WEAR FILTER") : TEXT("");
            Caption((Box.Raw ? RefitKey+TEXT(" REFIT   ") : FString()) + Wear,Edge,Edge+116*S,283*S,White);
        }
    }
    if (Box.Place == ECorePlace::None)
    {
        if (bReady && !bAtDepot) Caption(TEXT("FILTER ON"),Edge,Edge+80*S,142*S,Mint);
        return;
    }

    const double Clock = State.GetServerWorldTimeSeconds();
    const double Until = Box.Strike - Clock;
    const auto Vent = Surge(Box.Vent);
    const double RecoveryTime = Box.CooldownSeconds();
    const bool bHot = Vent == Surge::Released && Until > -RecoveryTime;
    if (Vent == Surge::Warning || bHot)
    {
        const bool bWide = FMath::Abs(Pos.Y) > EastLimit || Pos.X < -NorthLimit;
        const auto Shade = bHot ? Heat : bWide || bReady ? Mint : BrassTone;
        const double Progress = FMath::Clamp(bHot ? -Until / RecoveryTime : 1. - Until / Whistle,0.,1.);
        const auto Map = [&](double X, double Y, FVector2D& Point)
        {
            return PC.ProjectWorldLocationToScreen(FVector(X,Y,7),Point);
        };
        FVector2D NW, SE;
        if (Map(NorthLimit,-EastLimit,NW) && Map(-NorthLimit,EastLimit,SE))
        {
            const float X = float(NW.X), Y = float(NW.Y);
            const float Span = float(SE.X-NW.X), Rise = float(SE.Y-NW.Y);
            FLinearColor Tint = Shade;
            Tint.A = bHot ? .17f : .07f;
            DrawRect(Tint,X,Y,Span,Rise);
            for (int32 N=0; N<2; ++N)
            {
                const float Side = X + N*Span;
                DrawRect(Shade,Side,Y,2*S,Rise);
                for (float L=0; L<Span-11*S; L+=21*S)
                    DrawLine(X+L,Y+N*Rise+5*S,X+L+9*S,Y+N*Rise-5*S,Shade,3*S);
            }
            if (bHot)
            {
                for (int32 I=0; I<28; ++I)
                {
                    const double Age = FMath::Frac(Progress*1.6 + I*.317);
                    const float X0 = X + Span*float(.08+.84*FMath::Frac(I*.382)) + float(12*S*FMath::Sin(Age*6.+I));
                    const float Y0 = Y + Rise*float(.12+.84*FMath::Frac(I*.219)) - float(Age*90*S);
                    DrawRect(FLinearColor(.77f,.81f,.74f,float(.45*(1.-Age))),X0,Y0,(12+Age*28)*S,8*S);
                }
            }
        }
        const float Left = Mid-168*S;
        const FString Warning = bHot ? (Box.PumpStage()==Cooling::Online ? TEXT("PUMP   /   COOLING CASE") : TEXT("HOT   /   WAIT FOR STEAM")) :
            bWide ? TEXT("SAFE HERE   /   HOLD THIS LINE") :
            bReady ? TEXT("SURGE   /   FILTER ON") : TEXT("SURGE   /   STEP OUTSIDE LINES");
        Caption(Warning,Left,Edge,336*S,Shade);
        DrawRect(Black,Left,Edge+34*S,336*S,6*S);
        DrawRect(Shade,Left,Edge+34*S,float(336*S*(1.-Progress)),6*S);
    }
    else if (Vent != Surge::None && Until > -3.2)
    {
        const TCHAR* Outcome = Vent == Surge::Protected ? (bSalvage ? TEXT("FILTER SPENT   /   CASE SAFE") : TEXT("FILTER SPENT   /   CORE SAFE")) :
            Vent == Surge::Released ? TEXT("STEAM CLEAR") : TEXT("CLEAR OF THE SURGE");
        Caption(Outcome,Mid-158*S,Edge,316*S,Mint);
    }
    else if (bCarrying && Vent == Surge::None)
    {
        Caption(bReady ? TEXT("FILTER STOPS ONE SURGE") : TEXT("STEAM AHEAD   /   SKIRT THE LANE"),
                Mid-178*S,Edge,356*S,bReady ? Mint : BrassTone);
    }

    FString Action;
    if (bStored && bSalvage)
    {
        if (bAtDepot) Caption(PC.Bind(Cmd::Depart,TEXT("N"))+TEXT("  START NEXT TRIP"),Mid-162*S,Base-107*S,324*S,Mint);
        Action = !bAtDepot ? FString(TEXT("RETURN TO DEPOT")) :
            PackKey+(Box.Bent || Box.Raw ? TEXT("  LOCKER   /   REPAIR") :
                     !Box.Clean && !Box.Plates && Box.CanRestore() ? TEXT("  LOCKER   /   RESTORE") :
                     TEXT("  OPEN LOCKER"));
    }
    else if (bStored)
    {
        if (bAtDepot && State.GetNetMode() == NM_Standalone)
            Caption(PC.Bind(Cmd::Depart,TEXT("N"))+(bReady ? TEXT(" RESTART / FILTER STORED") : TEXT(" START NEXT TRIP")),
                    Mid-162*S,Base-135*S,324*S,Mint);
        Action = !bAtDepot ? TEXT("CORE AT DEPOT") : Box.Raw ? RefitKey+TEXT(" REFIT CORE INTO FILTER") :
            bReady ? PackKey+TEXT(" RETURN FILTER") : Box.Clean ? PackKey+TEXT(" WEAR FILTER") : TEXT("CREW HAS FILTER");
    }
    else if (bCarrying || bOnGround || bCache)
    {
        const Weirline::Point Goal = bCarrying ? Weirline::Depot : Weirline::Point{Box.Site.X,Box.Site.Y};
        const bool bClose = Weirline::InReach(Pos,Goal);
        const double Range = FVector::Dist2D(Here,FVector(Goal.X,Goal.Y,0));
        FVector2D Spot;
        if (PC.ProjectWorldLocationToScreen(FVector(Goal.X,Goal.Y,50),Spot))
        {
            const float X = FMath::Clamp(float(Spot.X),Edge+88*S,W-Edge-88*S);
            const float Y = FMath::Clamp(float(Spot.Y)-(bOnGround ? 138.f : 90.f)*S,Edge+153*S,Base-146*S);
            const FName Icon(bSalvage ? TEXT("crate") : TEXT("core"));
            if (!bCarrying && Yard.Picture(Icon))
            {
                DrawRect(Black,X-24*S,Y-48*S,48*S,48*S);
                DrawTexture(Yard.Picture(Icon),X-22*S,Y-46*S,44*S,44*S,0,0,1,1);
            }
            const auto Name = FString::Printf(TEXT("%s  %.1f M"),bCarrying ? TEXT("DEPOT") :
                bCache ? TEXT("CACHE") : bSalvage ? TEXT("CASE") : TEXT("CORE"),Range/100.);
            Caption(Name,X-78*S,Y,156*S,bHot ? Heat : BrassTone);
            const float Dir = Spot.Y < Y ? -1.f : 1.f;
            const float Tip = Dir > 0 ? Y+44*S : Y-(!bCarrying ? 57.f : 10.f)*S;
            for (float Sign : {-1.f,1.f}) DrawLine(X,Tip,X+Sign*8*S,Tip-Dir*7*S,BrassTone,3*S);
        }
        if (bCarrying)
        {
            const FString Toward=PC.Controls().bActive ? TEXT("SOUTH TO DEPOT") : TEXT("S  TO DEPOT");
            Action=(bClose ? PackKey+(bSalvage ? TEXT(" BANK CASE") : TEXT(" BANK CORE")) : Toward)+TEXT("    ")+BackKey+TEXT(" DROP");
        }
        else if (bCache) Action = bClose ? PC.Bind(Cmd::Use,TEXT("E"))+TEXT("  SEARCH CACHE") : FString(TEXT("REACH THE CACHE"));
        else if (bHot) Action = PackKey+TEXT(" TAKE WHEN COOL");
        else if (bSalvage) Action = bClose ? PackKey+TEXT("  RECOVER CASE") : FString(TEXT("REACH THE CASE"));
        else if (bClose) Action = PC.CanVisit() ? PackKey+TEXT(" TAKE CORE   ")+PC.Bind(Cmd::Use,TEXT("E"))+
            TEXT(" CLINIC") : PackKey+TEXT(" RECOVER CORE");
        else Action = TEXT("REACH THE CORE");
    }
    else Action = TEXT("FOLLOW YOUR CREW");
    Caption(Action,Mid-162*S,Base-46*S,324*S,White);
    Caption(bStored ? (State.GetNetMode() == NM_Standalone ? TEXT("SAVED HERE") : TEXT("CREW STOCK")) :
            PC.Health().Injured() ? FString(TEXT("WALK ONLY")) :
            PC.Controls().bActive ? PC.Bind(Cmd::Sprint,TEXT("SHIFT"))+TEXT("  SPRINT") : FString(TEXT("WASD    SHIFT")),
            W-Edge-182*S,Base-46*S,182*S,Mint);
}
