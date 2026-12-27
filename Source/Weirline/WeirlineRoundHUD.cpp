#include "WeirlineYard.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "WeirlinePlayer.h"
#include "WeirlineStudy.h"

namespace
{
using namespace Weirline::Ward;

const TCHAR* WardCaption(const FWardView& R, const FWardVisit& V)
{
    const auto Stage = R.Phase();
    if (Stage == Phase::Finished) return R.Decision == uint8(Outcome::Reserve) ? TEXT("Reserve") : TEXT("Audit");
    switch (V.Place)
    {
    case Stop::Landing:
        if (Stage == Phase::Dry) return TEXT("Arrival");
        if (Stage == Phase::Filed) return TEXT("Lock");
        if (Stage == Phase::Dawn) return TEXT("Morning");
        return TEXT("Dock");
    case Stop::Taps:
        if (Stage == Phase::Dry) return TEXT("Off");
        if (Stage == Phase::Running) return TEXT("On");
        if (Stage == Phase::Full) return TEXT("Full");
        if (Stage == Phase::Compared) return TEXT("Listen");
        if (R.Source == uint8(Lead::Pipe)) return TEXT("Pipe");
        return TEXT("Taps");
    case Stop::Cot:
        if (Stage == Phase::Full) return TEXT("Tag");
        if (Stage == Phase::Served || Stage == Phase::Filed) return R.bLoose ? TEXT("Easy") : TEXT("Tight");
        if (Stage == Phase::Compared) return R.bLoose ? TEXT("Drunk") : TEXT("Untouched");
        if (R.Source == uint8(Lead::Cup)) return TEXT("Cup");
        return TEXT("Cot");
    case Stop::Desk:
        if (Stage == Phase::Served) return TEXT("Sign");
        if (Stage == Phase::Filed) return TEXT("Signed");
        if (Stage == Phase::Dawn) return TEXT("Read");
        if (Stage == Phase::Compared) return TEXT("Mismatch");
        if (Stage == Phase::Evidence) return R.Source == uint8(Lead::Cup) ? TEXT("FoundCup") : TEXT("FoundPipe");
        return TEXT("Desk");
    }
    return TEXT("Arrival");
}

const TCHAR* WardPlace(Stop Where)
{
    switch (Where)
    {
    case Stop::Taps: return TEXT("TAPS");
    case Stop::Cot: return TEXT("COT 03");
    case Stop::Desk: return TEXT("DESK");
    default: return TEXT("LANDING");
    }
}

FString WardKeys(const FWardVisit& V, Phase At)
{
    if (V.Moving()) return FString(TEXT("TO THE ")) + WardPlace(V.Place);
    const auto Next = Task(At);
    if (!Next) return TEXT("E   RETURN TO YARD");
    if (V.Choice(At))
    {
        if (At == Phase::Full) return TEXT("1   LEAVE LOOSE|2   SEAL THE CAP");
        if (At == Phase::Compared) return TEXT("1   CHECK TAPS|2   CHECK COT 03");
        return TEXT("1   SET A CUP ASIDE|2   ASK FOR A RECOUNT");
    }
    if (!V.AtTask(At)) return FString(TEXT("E   GO TO ")) + WardPlace(Next->Where);
    switch (At)
    {
    case Phase::Dry: return TEXT("E   TURN THE WHEEL");
    case Phase::Running: return TEXT("E   FILL THE FLASK");
    case Phase::Served: return TEXT("E   SIGN FOR COT 03");
    case Phase::Filed: return TEXT("E   LOCK UP UNTIL DAWN");
    case Phase::Dawn: return TEXT("E   COMPARE THE STUBS");
    case Phase::Compared: return V.Place == Stop::Taps ? TEXT("E   FOLLOW THE PIPE") : TEXT("E   LIFT THE BLANKET");
    default: return {};
    }
}
}

void AWeirlineHUD::DrawRound(const FWardView& Round, const AWeirlineController& PC, const AWeirlineYard& Yard)
{
    using namespace Weirline::Ward;
    const auto& Visit = PC.Visit();
    const Phase At = Round.Phase();
    const bool bDawn = At >= Phase::Dawn;
    const bool bDone = At == Phase::Finished;
    const bool bDetail = Visit.bDetail && Visit.Place != Stop::Landing && !bDone;
    const float W = Canvas->SizeX, H = Canvas->SizeY;
    const float S = FMath::Min(W / 1280.f, H / 800.f);
    const float U = FMath::Max(.72f,S);
    const auto Tint = [](int32 R, int32 G, int32 B) { return FLinearColor::FromSRGBColor(FColor(R,G,B)); };
    const auto Ink = Tint(13,25,26);
    const auto Board = Tint(24,41,40);
    const auto Paper = Tint(247,237,206);
    const auto Water = Tint(143,221,202);
    const auto Brass = Tint(248,191,102);
    const auto Rule = Tint(63,87,81);
    const auto Accent = bDawn ? Water : Brass;
    const float Pad = FMath::RoundToFloat(32*S);
    const float Bar = FMath::RoundToFloat(59*U);
    const float Foot = H - FMath::RoundToFloat(54*U);
    const float Panel = FMath::RoundToFloat(W * .59f);
    const auto Label = [&](const FString& Text, float X, float Y, float Size, FLinearColor Color, bool Center = false)
    {
        Stencil(Yard,Text,X,Y,FMath::Max(6.f,FMath::RoundToFloat(Size*U)),Color,Center);
    };
    const auto Image = [&](FName Key, float X, float Y, float DX, float DY)
    {
        DrawTexture(Yard.Picture(Key),X,Y,DX,DY,0,0,1,1);
    };
    const auto Frame = [&](FName Key, float Left, float Top, float Width, float Height)
    {
        const auto* Art = Yard.Picture(Key);
        const float Zoom = FMath::Min(Width/Art->GetSizeX(), Height/Art->GetSizeY());
        const float DX = Art->GetSizeX()*Zoom;
        const float DY = Art->GetSizeY()*Zoom;
        const float X = Left + (Width-DX)*.5f, Y = Top + (Height-DY)*.5f;
        DrawRect(Rule,X-1,Y-1,DX+2,DY+2);
        Image(Key,X,Y,DX,DY);
        return FVector4f(X,Y,DX,DY);
    };
    const auto Print = [&](const FString& Copy, float X, float Y, float Width)
    {
        auto* Font = GEngine->GetLargeFont();
        float Sample = 0, Height = 0;
        GetTextSize(TEXT("Test"), Sample,Height,Font,1);
        const float Scale = FMath::Max(18.f,26.f*S)/FMath::Max(1.f,Height);
        TArray<FString> Words;
        Copy.ParseIntoArrayWS(Words);
        FString Line;
        const float Leading = Height*Scale*1.22f;
        for (const auto& Word : Words)
        {
            const auto Trial = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
            float Span = 0, Cap = 0;
            GetTextSize(Trial,Span,Cap,Font,Scale);
            if (Span > Width && !Line.IsEmpty())
            {
                DrawText(Line,Paper,X,Y,Font,Scale);
                Y += Leading;
                Line = Word;
            }
            else Line = Trial;
        }
        DrawText(Line,Paper,X,Y,Font,Scale);
    };
    DrawRect(Ink,0,0,W,H);
    const bool bWalking = Visit.Moving();
    const auto* Page = Yard.Page(WardCaption(Round,Visit));
    const auto Flask = !Round.bLoose ? TEXT("tight") : bDawn ? TEXT("drunk") : TEXT("loose");
    const auto Room = bDawn ? TEXT("Rise") : At == Phase::Dry ? TEXT("Dry") : TEXT("Flow");
    const float Bottom = Foot - (bWalking ? 0.f : 148*U);
    if (!bDetail)
    {
        const auto Box = Frame(Room,0,Bar,W,Bottom-Bar);
        const float K = Box.Z/1728.f;
        const float X = Box.X + float(Visit.Feet.X)*K, Y = Box.Y + float(Visit.Feet.Y)*K;
        const int32 Row = Visit.Direction + (At == Phase::Full ? 5 : 0);
        const float Size = 156*K;
        DrawRect(FLinearColor(0,0,0,.4f),X-30*K,Y-6*K,60*K,12*K);
        DrawTexture(Yard.Picture(TEXT("porter")),X-Size*.5f,Y-Size*.895f,Size,Size,
                    (Visit.Cel+int32(Visit.bLeft))/9.f,Row/10.f,(Visit.bLeft ? -1.f : 1.f)/9.f,.1f);
        if (At >= Phase::Served) Image(Flask,Box.X+658*K,Box.Y+384*K,41*K,41*K);
        if (bDone && Round.Decision == uint8(Outcome::Reserve))
        {
            DrawLine(Box.X+925*K,Box.Y+872*K,Box.X+1060*K,Box.Y+969*K,Brass,2*K);
            Image(TEXT("cup"),Box.X+1035*K,Box.Y+943*K,55*K,55*K);
        }
        if (!bDone)
        {
            const auto Objective = Task(At)->Where;
            const auto A = FWardVisit::Anchor(bWalking ? Visit.Place : Objective);
            const float MX = Box.X + float(A.X)*K, MY = Box.Y + float(A.Y)*K;
            DrawLine(MX-17*K,MY+12*K,MX,MY+24*K,Accent,4*U);
            DrawLine(MX+17*K,MY+12*K,MX,MY+24*K,Accent,4*U);
        }
    }
    else
    {
        const auto Photo = Visit.Place == Stop::Desk ? (bDawn ? TEXT("New") : TEXT("Book")) :
            Visit.Place == Stop::Cot ? TEXT("Beds") : At == Phase::Dry ? TEXT("Off") : TEXT("On");
        const auto Box = Frame(Photo,Pad,Bar+Pad,Panel-2*Pad,Foot-Bar-2*Pad);
        if (Visit.Place == Stop::Cot)
        {
            const float K = Box.Z/832.f;
            const auto Prop = At >= Phase::Served ? Flask : TEXT("tag");
            Image(Prop,Box.X+661*K,Box.Y+352*K,57*K,57*K);
            if (bDawn)
            {
                for (int32 I=0; I <= int32(Round.bLoose); ++I)
                {
                    const float X = Box.X+(531+I*15)*K, Y = Box.Y+(389+I*7)*K;
                    for (int32 J=0; J<16; ++J)
                    {
                        const float A = J*UE_PI/8, B = (J+1)*UE_PI/8;
                        DrawLine(X+11*K*FMath::Cos(A),Y+6*K*FMath::Sin(A),X+11*K*FMath::Cos(B),
                                 Y+6*K*FMath::Sin(B),Paper,1.3f*K);
                    }
                }
            }
            if (Round.Source == uint8(Lead::Cup)) Image(TEXT("cup"),Box.X+588*K,Box.Y+363*K,56*K,56*K);
        }
        DrawRect(Board,Panel,Bar,W-Panel,Foot-Bar);
    }

    DrawRect(Rule,Pad,Bar-1,W-2*Pad,1);
    DrawRect(Rule,Pad,Foot,W-2*Pad,1);
    Label(TEXT("CLINIC   /   03"),Pad,20*U,13,Paper);
    Label(bDawn ? TEXT("FIRST LIGHT") : TEXT("NIGHT ROUND"),W*.5f,21*U,11,Accent,true);
    for (int32 I = 0; I < 8; ++I)
        DrawRect(I<int32(At) ? Accent : Rule,W-Pad-(8-I)*19*U,25*U,15*U,6*U);
    using Cmd=Weirline::Input::Command;
    const FString Stops=PC.Bind(Cmd::Cot,TEXT("A"))+TEXT(" COT   ")+PC.Bind(Cmd::Desk,TEXT("W"))+TEXT(" DESK   ")+
        PC.Bind(Cmd::Taps,TEXT("D"))+TEXT(" TAPS   ")+PC.Bind(Cmd::Landing,TEXT("S"))+TEXT(" LANDING");
    Label(Stops,Pad,Foot+20*U,10,Paper);
    if (PC.Study() && PC.Study()->Playing())
        Label(PC.Bind(Cmd::Feedback,TEXT("F8"))+TEXT(" NOTE"),W-Pad-275*U,Foot+20*U,10,Water);
    Label(PC.Bind(Cmd::Back,TEXT("Q"))+TEXT(" YARD"),W-Pad-118*U,Foot+20*U,11,Accent);
    if (bWalking) return;

    const float Left = bDetail ? Panel+Pad : Pad;
    const float Base = bDetail ? Bar+(Foot-Bar)*.18f : Bottom+17*U;
    const float Span = bDetail ? W-Panel-2*Pad : W*.59f-2*Pad;
    if (bDetail)
    {
        Label(WardPlace(Visit.Place),Left,Base,11,Accent);
        Image(At == Phase::Filed ? TEXT("key") : At == Phase::Evidence ?
            (Round.Source == uint8(Lead::Cup) ? TEXT("cup") : TEXT("tag")) :
            At == Phase::Full ? TEXT("tight") : At < Phase::Full ? TEXT("flask") : TEXT("tag"),
            W-Pad-91*U,Bar+22*U,86*U,86*U);
    }
    const float Title = bDetail ? Base+46*U : Base;
    const float Advance = FMath::Min(22*U,Span/FMath::Max(1,Page->Title.Len()));
    Stencil(Yard,Page->Title.ToUpper(),Left,Title,FMath::FloorToFloat(Advance),bDetail ? Paper : Accent);
    Print(Page->Copy,Left,Title+41*U,Span);
    TArray<FString> Prompts;
    WardKeys(Visit,At).ParseIntoArray(Prompts,TEXT("|"),true);
    float Y = Foot - (bDetail ? 62*U : 13*U) - 60*U*Prompts.Num();
    if (Prompts.Num() == 1 && !bDetail) Y -= 30*U;
    const float KeyX = bDetail ? Left : Panel+Pad;
    for (const auto& Line : Prompts)
    {
        DrawRect(bDetail ? Ink : Board,KeyX,Y,W-KeyX-Pad,53*U);
        const auto What=Line[0]=='1' ? Cmd::First : Line[0]=='2' ? Cmd::Second : Cmd::Use;
        const FString Key=PC.Bind(What,*Line.Left(1));
        const float Badge=FMath::Max(53.f,13.f*Key.Len()+12.f);
        DrawRect(Accent,KeyX,Y,Badge*U,53*U);
        Label(Key,KeyX+Badge*.5f*U,Y+16*U,Key.Len()>2 ? 12 : 17,Ink,true);
        Label(Line.Mid(4),KeyX+(Badge+16)*U,Y+18*U,13,Paper);
        Y += 60*U;
    }
}
