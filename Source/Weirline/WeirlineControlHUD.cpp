#include "WeirlineYard.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "WeirlinePlayer.h"

void AWeirlineHUD::DrawStickAim(const AWeirlineController& PC)
{
    if (!PC.Controls().bActive || !PC.GetPawn()) return;
    auto Origin = PC.GetPawn()->GetActorLocation();
    Origin.Z = Weirline::Crossing::FocusHeight;
    FVector2D From, To;
    if (!PC.ProjectWorldLocationToScreen(Origin,From) || !PC.ProjectWorldLocationToScreen(PC.SightPoint(),To)) return;
    const auto Line = (To-From).GetSafeNormal();
    const float ShortSide = float(FMath::Min(Canvas->SizeX,Canvas->SizeY));
    const auto Center = From + Line*(ShortSide*.155);
    const float S = FMath::Max(.87f,ShortSide/800.f);
    const auto Glow = FLinearColor::FromSRGBColor(FColor(254,219,140));
    for (const FVector2D Axis : {FVector2D(1,0),FVector2D(-1,0),FVector2D(0,1),FVector2D(0,-1)})
    {
        const auto A = Center+Axis*(4.*S);
        const auto B = Center+Axis*(10.*S);
        DrawLine(A.X,A.Y,B.X,B.Y,FLinearColor::Black,4*S);
        DrawLine(A.X,A.Y,B.X,B.Y,Glow,2*S);
    }
    DrawRect(FLinearColor::Black,Center.X-2*S,Center.Y-2*S,4*S,4*S);
    DrawRect(Glow,Center.X-S,Center.Y-S,2*S,2*S);
}

void AWeirlineHUD::DrawControls(const AWeirlineController& PC)
{
    using namespace Weirline::Input;
    const auto& P = PC.Controls();
    const auto& Config = P.Map;
    const float W = Canvas->SizeX, H = Canvas->SizeY;
    const float S = FMath::Min(W/840.f,H/640.f);
    const float X = (W-784*S)*.5f, Y = (H-600*S)*.5f;
    const auto Base = FLinearColor::FromSRGBColor(FColor(13,25,26));
    const auto Ground = FLinearColor::FromSRGBColor(FColor(24,44,43));
    const auto Text = FLinearColor::FromSRGBColor(FColor(245,233,200));
    const auto Jade = FLinearColor::FromSRGBColor(FColor(142,222,196));
    const auto Orange = FLinearColor::FromSRGBColor(FColor(253,191,100));
    const auto Line = [&](const FString& Caption,float Left,float Top,float Width,float Height,FLinearColor Tone)
    {
        auto* Font=GEngine->GetLargeFont();
        float Span=0, Cap=0;
        GetTextSize(Caption,Span,Cap,Font,1);
        const float Zoom=FMath::Min(Width/FMath::Max(1.f,Span),Height/FMath::Max(1.f,Cap));
        DrawText(Caption,Tone,X+Left*S,Y+Top*S,Font,S*Zoom);
    };
    DrawRect(FLinearColor(0,0,0,.68f),0,0,W,H);
    DrawRect(Base,X,Y,784*S,600*S);
    DrawRect(Jade,X,Y,784*S,3*S);
    Line(TEXT("Controller"),25,15,330,38,Text);
    Line(P.bPausedHere ? TEXT("PAUSED") : TEXT("PLAY CONTINUES"),535,24,222,22,Orange);
    const TCHAR* Pages[]={TEXT("Yard"),TEXT("Clinic"),TEXT("Rescue"),TEXT("Return"),TEXT("Settings")};
    for (int32 I=0; I<UE_ARRAY_COUNT(Pages); ++I)
    {
        DrawRect(P.Page==I ? Jade : Ground,X+(25+I*147)*S,Y+67*S,143*S,39*S);
        Line(Pages[I],40+147*I,73,125,26,P.Page==I ? Base : Text);
    }
    const bool bPrefs=P.Page==LayerCount;
    if (bPrefs) Line(TEXT("Settings apply across all four layouts."),25,119,700,22,Jade);
    else if (P.Page==int(Layer::Clinic))
        Line(TEXT("Use a direction to visit a station or follow the next prompt."),25,119,714,22,Jade);
    else Line(Config.SwapSticks ? TEXT("Right stick   Move        Left stick   Aim") :
             TEXT("Left stick   Move        Right stick   Aim"),25,119,714,22,Jade);
    const TCHAR* Prefs[]={TEXT("Move dead zone"),TEXT("Aim dead zone"),TEXT("Swap sticks"),
                          TEXT("Invert aim Y"),TEXT("Sprint"),TEXT("Symbols"),TEXT("Reset all layouts")};
    for (int32 I=0; I<P.Lines(); ++I)
    {
        const float Top=151.f+I*30.f;
        const bool bSelected=I==P.Row;
        FString Title, Binding;
        if (bPrefs)
        {
            Title=Prefs[I];
            switch (I)
            {
            case 0: Binding=FString::Printf(TEXT("%d%%"),Config.WalkDead); break;
            case 1: Binding=FString::Printf(TEXT("%d%%"),Config.AimDead); break;
            case 2: Binding=Config.SwapSticks ? TEXT("Yes") : TEXT("No"); break;
            case 3: Binding=Config.ReverseAimY ? TEXT("Yes") : TEXT("No"); break;
            case 4: Binding=Config.ToggleSprint ? TEXT("Toggle") : TEXT("Hold"); break;
            case 5: Binding=Config.Shapes ? TEXT("Shapes") : TEXT("Letters"); break;
            case 6: Binding=P.bReset ? TEXT("Confirm") : TEXT("Restore defaults"); break;
            default: break;
            }
        }
        else
        {
            Title=UTF8_TO_TCHAR(Describe(P.At(I),Layer(P.Page)));
            Binding=P.bCapture && bSelected ? TEXT("Press a button") : P.Label(Layer(P.Page),P.At(I));
        }
        if (bSelected || !(I%2)) DrawRect(bSelected ? Orange : Ground,X+25*S,Y+Top*S,731*S,29*S);
        Line(Title,40,Top+2,413,24,bSelected ? Base : Text);
        Line(Binding,526,Top+2,214,24,bSelected ? Base : Jade);
    }
    const FString Accept=P.Name(Button::South);
    const FString Return=P.Name(Button::East);
    if (P.bCapture)
        Line(P.Name(Button::Menu)+TEXT("   Cancel     A used button swaps both actions."),25,502,734,23,Orange);
    else if (P.bLeave)
        Line(Accept+TEXT("   End trip and return to routes?     Any other button cancels"),25,502,734,23,Orange);
    else if (P.bReset)
        Line(Accept+TEXT("   Reset everything       Any other button cancels"),25,502,734,23,Orange);
    else
    {
        if (P.Status.IsEmpty() && P.bAllowRoutes && P.Screen==FWeirlinePad::RouteScreen::InGame)
            Line(P.Name(Button::North)+TEXT("   Return to routes     Unfinished trips are lost"),25,502,724,22,Orange);
        else Line(P.Status,25,502,724,22,Jade);
        Line(TEXT("D-pad left / right    Change page          Up / down    Select"),25,534,730,22,Text);
        Line((bPrefs ? Accept+TEXT(" / ")+P.Name(Button::West)+TEXT("   Change") : Accept+TEXT("   Rebind"))+
            TEXT("          ")+Return+TEXT("   Resume          ")+P.Name(Button::Menu)+TEXT("   Close"),25,562,725,22,Text);
    }
}
