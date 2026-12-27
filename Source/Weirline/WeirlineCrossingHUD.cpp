#include "WeirlineYard.h"

#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "WeirlinePlayer.h"

FString AWeirlineHUD::DrawCrossing(const AWeirlineState& State, const AWeirlineController& PC,
                                  const AWeirlineYard& Yard, float S)
{
    using namespace Weirline::Crossing;
    if (!Yard.Flashes()) return TEXT("RESTORE THE SLUICE KIT");
    const auto& Watch = State.Watch();
    const double Now = GetWorld()->GetTimeSeconds();
    const double Clock = State.GetServerWorldTimeSeconds();
    const int32 Self = PC.PlayerState->GetPlayerId();
    const FLinearColor Amber = FLinearColor::FromSRGBColor(FColor(255,210,108));
    const FLinearColor Burnt = FLinearColor::FromSRGBColor(FColor(255,107,79));
    const auto ProjectAt = [&PC](FIntPoint P,double Z)
    {
        FVector2D Result;
        if (PC.ProjectWorldLocationToScreen(FVector(P.X,P.Y,Z),Result)) return Result;
        return FVector2D(-9999,-9999);
    };
    const auto Stroke = [this,S](FVector2D A,FVector2D B,FLinearColor Tone,float Weight)
    {
        DrawLine(float(A.X),float(A.Y),float(B.X),float(B.Y),Tone,FMath::Max(1.f,Weight*S));
    };
    const auto Arc = [&Stroke,S](FVector2D P,double Radius,float Span,FLinearColor Color)
    {
        const auto Axis = [P,Radius,S](int32 I)
        {
            const double Angle = I*(2.0*PI/36.) - PI*.5;
            return P + FVector2D(FMath::Cos(Angle),FMath::Sin(Angle)) * (Radius*S);
        };
        for (int32 I=0; I<36; ++I)
        {
            if (I % 9 == 0) continue;
            Stroke(Axis(I),Axis(I+1),FLinearColor(.002f,.004f,.003f,.70f),4.f);
            if (I <= Span*36.f) Stroke(Axis(I),Axis(I+1),Color,2.1f);
        }
    };
    if (Watch.Traveler != INDEX_NONE && Watch.Resolve > 0)
    {
        const auto Tip = ProjectAt({Lookout.X,Lookout.Y}, 314);
        const double Left = Watch.FireAt - Clock;
        const bool bSet = Left <= HoldSeconds;
        const auto Tone = bSet ? Burnt : Amber;
        const auto A = Tip + FVector2D(0,7*S);
        for (int Sign : {-1,1})
        {
            const auto B = Tip + FVector2D(Sign*11*S,-2*S);
            Stroke(B,A,FLinearColor::Black,6);
            Stroke(B,A,Tone,3.8f);
        }
        if (Watch.Traveler == Self)
        {
            const auto Mark = ProjectAt(Watch.Focus, 7.);
            const float Fraction = float(FMath::Clamp(1.-Left/NoticeSeconds, 0., 1.));
            Arc(Mark, bSet ? 23. : 28.,Fraction,Tone);
            if (bSet)
            {
                const auto Start = ProjectAt({Lookout.X,Lookout.Y}, FocusHeight);
                const auto Goal = ProjectAt(Watch.Focus,FocusHeight);
                for (int I=2; I<20; I+=2)
                {
                    Stroke(Start+(Goal-Start)*(I*.05),Start+(Goal-Start)*((I+1)*.05),
                           FLinearColor(Tone.R,Tone.G,Tone.B,.54f),1.45f);
                }
            }
        }
    }

    FString Result;
    for (const auto& Past : Yard.Marks())
    {
        const auto& E = Past.Event;
        const bool bMine = E.SourceId == Self;
        const double Age = Now - Past.Time;
        if (Age < 0 || Age > .78) continue;
        if (bMine && E.Kind == uint8(Answer::Empty) && !PC.Rounds() && PC.LoadingUntil() <= Clock)
            Result = TEXT("EMPTY   ")+PC.Bind(Weirline::Input::Command::Reload,TEXT("R"))+TEXT(" TO RELOAD");
        if (E.Kind != uint8(Answer::Shot)) continue;
        const auto Hit = Contact(E.Surface);
        const auto Start = ProjectAt(E.From,FocusHeight);
        const auto End = ProjectAt(E.To, Hit == Contact::Coat ? FocusHeight :
            E.bBlocked ? 105 : 6);
        const auto Burst = [&](FVector2D P,Contact Row,double Elapsed,float Duration,float Size,float Angle)
        {
            if (Elapsed < 0 || Elapsed >= Duration) return;
            const int32 Frame = FMath::Clamp(int32(6*Elapsed/Duration),0,5);
            const float R = Size*S;
            DrawTexture(Yard.Flashes(),float(P.X)-R*.5f,float(P.Y)-R*.5f,R,R,
                (Frame*96+.5f)/576.f,(int32(Row)*96+.5f)/576.f,95.f/576.f,95.f/576.f,
                FLinearColor::White,BLEND_Translucent,1,false,Angle,FVector2D(.5,.5));
        };
        FVector Tip;
        FVector2D Muzzle;
        if (Age < .113 && Yard.BarrelTip(State,E.SourceId,Tip) &&
            PC.ProjectWorldLocationToScreen(Tip,Muzzle))
        {
            const auto Line = End - Muzzle;
            const bool bAhead = FVector2D::DotProduct(Line, End - Start) > 0;
            const auto Axis = bAhead ? Line : End - Start;
            const float Angle = float(FMath::RadiansToDegrees(FMath::Atan2(Axis.Y,Axis.X)));
            Burst(Muzzle,Contact::Flash,Age,.113f,72,Angle);
            if (Age < .094 && bAhead)
            {
                const auto Trace = E.SourceId == INDEX_NONE ? Burnt : Amber;
                Stroke(Muzzle,End,FLinearColor(Trace.R,Trace.G,Trace.B,float(.72*(1-Age/.094))),1.65f);
            }
        }
        const float Distance = float(FVector2D(E.To.X-E.From.X,E.To.Y-E.From.Y).Size());
        const float Arrival = FMath::Clamp(.033f + Distance*.000032f,.036f,.09f);
        Burst(End,Hit,Age-Arrival,.226f,Hit==Contact::Coat ? 92 : 72,0);
        if (bMine)
        {
            if (Age < .40 && (Hit == Contact::Coat || E.bBlocked))
            {
                const auto DrawStroke = [&](FVector2D A, FVector2D B, FLinearColor Tone)
                {
                    Stroke(End + A*S, End + B*S, FLinearColor::Black, 6);
                    Stroke(End + A*S, End + B*S, Tone, 3);
                };
                if (Hit == Contact::Coat)
                {
                    const double Gap = 9. + 8. * FMath::Max(0., 1. - Age/.12);
                    for (int X : {-1,1})
                        for (int Y : {-1,1})
                        {
                            const FVector2D Ray(X,Y);
                            DrawStroke(Ray*Gap, Ray*(Gap+9.), FLinearColor::White);
                        }
                }
                else
                {
                    const auto Along = (End - Start).GetSafeNormal();
                    const FVector2D Across(-Along.Y, Along.X);
                    for (int Side : {-1,1})
                        DrawStroke(Across*(Side*6.), Across*(Side*20.), Amber);
                }
            }
            if (Hit == Contact::Coat) Result = Watch.Resolve == 0 ? TEXT("HIT   LOOKOUT RETREATED") : TEXT("LOOKOUT HIT");
            else if (!E.bBlocked) Result = TEXT("WIDE");
            else if (Hit == Contact::Steel) Result = TEXT("BLOCKED BY METAL");
            else if (Hit == Contact::Wood) Result = TEXT("BLOCKED BY TIMBER");
            else
            {
                switch (BankAt({E.To.X, E.To.Y}))
                {
                case Bank::Stores: Result = TEXT("BLOCKED BY SUPPLIES"); break;
                case Bank::Sandbags: Result = TEXT("BLOCKED BY SANDBAGS"); break;
                case Bank::Pipes: Result = TEXT("BLOCKED BY PIPES"); break;
                default: Result = TEXT("SHOT BLOCKED"); break;
                }
            }
        }
        if (E.StruckId == Self && Age < .32)
        {
            const float Alpha = float(1.-Age/.32);
            const auto Hurt = FLinearColor(Burnt.R,Burnt.G,Burnt.B,Alpha*.46f);
            DrawRect(Hurt,0,0,float(Canvas->SizeX),9*S);
            DrawRect(Hurt,0,float(Canvas->SizeY)-9*S,float(Canvas->SizeX),9*S);
        }
    }
    if (PC.SafeAfter()>Clock) return TEXT("HIT   TAKE COVER");
    return Result;
}
