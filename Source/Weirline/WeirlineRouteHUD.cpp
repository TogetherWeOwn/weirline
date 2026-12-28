#include "WeirlineYard.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "WeirlinePlayer.h"
#include "WeirlineRoutes.h"

void AWeirlineHUD::DrawRoutes(const AWeirlineController& PC)
{
    using namespace Weirline::Local;
    using Button = Weirline::Input::Button;
    const auto& P = PC.Controls();
    const auto& Trip = Routes[P.RouteIndex];
    const auto* Yard = GetWorld()->GetGameState<AWeirlineState>()->GetYard();
    const float W=Canvas->SizeX, H=Canvas->SizeY;
    const float S=FMath::Min(W/800.f,H/600.f);
    const float Margin=28*S, Split=300*S, Foot=H-104*S;
    const auto Paper=FLinearColor::FromSRGBColor(FColor(247,237,204));
    const auto Mint=FLinearColor::FromSRGBColor(FColor(154,222,193));
    const auto Brass=FLinearColor::FromSRGBColor(FColor(255,189,102));
    const auto Ink=FLinearColor::FromSRGBColor(FColor(16,26,27));
    const auto Plate=FLinearColor(Ink.R,Ink.G,Ink.B,.955f);
    const bool bLoading=P.Screen==FWeirlinePad::RouteScreen::Travelling;
    const auto Label=[&](const FString& Caption,float Left,float Top,float Width,float Height,FLinearColor Tone)
    {
        auto* Font=GEngine->GetLargeFont();
        float Span=0, Cap=0;
        GetTextSize(Caption,Span,Cap,Font,1);
        const float Zoom=FMath::Min(Width/FMath::Max(1.f,Span),Height*S/FMath::Max(1.f,Cap));
        DrawText(Caption,Tone,Left,Top,Font,Zoom);
    };
    DrawRect(Plate,0,0,Split,H);
    DrawRect(Ink,0,Foot,W,H-Foot);
    DrawRect(Brass,0,0,Split,4*S);
    DrawRect(Brass,0,Foot,W,S);
    if (Yard && Yard->HasArt())
    {
        Stencil(*Yard,TEXT("WEIRLINE"),Margin,39*S,30*S,Paper);
        Stencil(*Yard,TEXT("DEPOT   /   LOCAL PLAY"),Margin,92*S,10*S,Mint);
    }
    else Label(TEXT("Weirline"),Margin,38*S,239*S,44,Paper);
    constexpr int32 Count = UE_ARRAY_COUNT(Routes);
    const float Top=126*S;
    const float Pitch=(Foot-184*S)/Count;
    for (int32 Row=0; Row<Count; ++Row)
    {
        const int32 I=(FirstRoute+Row)%Count;
        const float Y=Top+Row*Pitch;
        const bool bActive=P.RouteIndex==I;
        if (bActive) DrawRect(Brass,Margin-8*S,Y,Split-2*Margin+16*S,46*S);
        Label(FString::Printf(TEXT("%02d"),Row+1),Margin,Y+13*S,28*S,19,bActive ? Ink : Mint);
        Label(Routes[I].Name,Margin+46*S,Y+8*S,186*S,28,bActive ? Ink : Paper);
        if (bActive && !bLoading)
            for (int32 Stripe=0; Stripe<3; ++Stripe)
                DrawLine(Split-(46-6*Stripe)*S,Y+32*S,Split-(38-6*Stripe)*S,Y+14*S,Ink,2*S);
    }
    Label(TEXT("Separate local lockers"),Margin,Foot-44*S,250*S,18,Mint);
    const float Start=Split+Margin;
    DrawRect(Plate,Split+12*S,Foot-93*S,W-Split-12*S,93*S);
    Label(bLoading ? TEXT("Opening route...") : Trip.Title,Start,Foot-83*S,W-Start-Margin,32,Paper);
    Label(Trip.Note,Start,Foot-43*S,W-Start-Margin,23,Mint);
    if (Yard && Yard->HasArt())
    {
        DrawRect(Plate,W-192*S,20*S,170*S,38*S);
        Stencil(*Yard,Trip.Tag,W-107*S,32*S,11*S,Brass,true);
    }
    const auto Key=[&](Button B,const TCHAR* Value) { return P.bActive ? P.Name(B) : FString(Value); };
    if (!bLoading)
    {
        Label(P.bActive ? TEXT("D-pad    Select route") : TEXT("Up / Down    Select route"),Margin,Foot+18*S,240*S,23,Paper);
        Label(Key(Button::South,TEXT("Enter"))+TEXT("    Play"),Start,Foot+18*S,154*S,23,Brass);
        Label(Key(Button::Menu,TEXT("F1"))+TEXT("    Controls"),Start+156*S,Foot+18*S,185*S,23,Paper);
        Label(Key(Button::East,TEXT("Esc"))+TEXT("    Exit"),W-123*S,Foot+18*S,112*S,23,Paper);
        const FString Lift=PC.Bind(Weirline::Input::Command::Use,TEXT("E"));
        const FString Fire=PC.Bind(Weirline::Input::Command::Fire,TEXT("Click"));
        const FString Move=P.bActive ? (P.Map.SwapSticks ? TEXT("Right stick   Move    Left stick   Aim") :
                                                            TEXT("Left stick   Move    Right stick   Aim")) : TEXT("WASD    Move    Mouse    Aim");
        Label(Move+TEXT("        ")+Lift+TEXT("   Lift or fit        ")+Fire+TEXT("   Fire"),Margin,Foot+59*S,W-2*Margin,20,Mint);
    }
}
