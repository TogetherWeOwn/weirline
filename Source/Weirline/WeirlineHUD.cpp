#include "WeirlineYard.h"

#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "WeirlineMatch.h"
#include "WeirlinePlayer.h"
#include "WeirlineStudy.h"
#include "WeirlineRoutes.h"

namespace
{
struct FStationPrompt
{
    const TCHAR* Task = nullptr;
    const TCHAR* Record = nullptr;
    FString Action;
    const TCHAR* Mark = nullptr;
    FIntPoint Goal{};
    int32 Icon = 1;
};

FStationPrompt StationPrompt(const FReliefView& R, int32 Id, const FVector& Here, bool bLoaded, double Now,
                             const AWeirlineController& PC)
{
    using Cmd = Weirline::Input::Command;
    FStationPrompt P;
    if (!R.Enabled()) return P;
    const bool bOwner = Id == R.Patient;
    const bool bPack = R.HasBag(Id);
    const bool bHome = R.Stage == ERescueStage::Returned;
    const bool bFresh = Now - R.ChangedAt < 3.;
    const bool bWaiting = R.Tow != INDEX_NONE;
    const bool bCanTake = (bOwner || R.bOpen) &&
        (R.Bag == EPackPlace::Ground || (R.Bag == EPackPlace::Attached && !bWaiting));
    const auto Near = [&Here](FIntPoint At)
    {
        return FVector::Dist2D(Here, FVector(At.X,At.Y,0)) <= Weirline::ReachCm;
    };
    P.Record = R.Stage == ERescueStage::Treated ? TEXT("CLINIC   /   03") :
        bWaiting ? TEXT("IN TRANSIT") : TEXT("AID NEEDED");
    if (R.Lost())
    {
        P.Icon = 2;
        if (R.Bag == EPackPlace::Stored) P.Record = R.Holder == Id ? TEXT("PACK BANKED") : TEXT("PACK CLAIMED");
        else if (R.Bag == EPackPlace::Held) P.Record = bPack ? TEXT("PACK IN HAND") : TEXT("PACK TAKEN");
        else P.Record = R.bOpen ? TEXT("PACK OPEN") : bOwner ? TEXT("YOUR PACK") : TEXT("PACK SEALED");
    }
    if (bLoaded) return P;
    if (R.Out(Id))
    {
        P.Task = R.Lost() ? TEXT("CHOOSE RETURN") : bWaiting ? TEXT("BEING TOWED") : TEXT("AWAITING AID");
        P.Action = R.Lost() ? PC.Bind(Cmd::First,TEXT("1"))+TEXT("  DEPOT    ")+
            PC.Bind(Cmd::Second,TEXT("2"))+TEXT("  CLINIC") : TEXT("WAIT FOR YOUR CREW");
    }
    else if (R.Carrying(Id))
    {
        P.Icon = bPack ? 0 : 3;
        P.Task = bPack ? TEXT("BANK THE PACK") : TEXT("TOW TO CLINIC");
        P.Goal = {Weirline::Pump.X, Weirline::Pump.Y};
        P.Mark = TEXT("CLINIC");
        if (Near(P.Goal))
            P.Action = bPack ? PC.Bind(Cmd::Pack,TEXT("B"))+TEXT(" BANK   ") : PC.Bind(Cmd::Tow,TEXT("F"))+TEXT(" ADMIT   ");
        P.Action += PC.Bind(Cmd::Back,TEXT("Q"))+TEXT(" SET DOWN");
    }
    else if (R.Stage == ERescueStage::Treated)
    {
        if (bFresh) P.Task = TEXT("COURIER SAFE");
    }
    else if (R.Lost() && bCanTake && (bHome || bOwner || bWaiting || Near(R.BagSite)))
    {
        P.Icon = 0;
        P.Task = bHome && bFresh ? TEXT("BODY RETURNED") : TEXT("RECOVER PACK");
        P.Goal = R.BagSite;
        P.Mark = TEXT("PACK");
        if (Near(P.Goal))
        {
            if (!bHome && !bOwner && !bWaiting && Near(R.Site)) P.Action=PC.Bind(Cmd::Tow,TEXT("F"))+TEXT(" TOW   ");
            P.Action+=PC.Bind(Cmd::Pack,TEXT("B"))+TEXT(" TAKE PACK");
        }
    }
    else if (bHome)
    {
        if (bFresh) P.Task = R.Bag == EPackPlace::Stored ? TEXT("CASE CLOSED") : TEXT("BODY RETURNED");
    }
    else if (!bWaiting && !bOwner)
    {
        P.Goal = R.Site;
        P.Mark = R.Lost() ? TEXT("BODY") : TEXT("COURIER");
        P.Task = R.Lost() ? TEXT("RETURN BODY") : Near(R.Site) ? TEXT("TREAT OR TOW") : TEXT("REACH COURIER");
        if (Near(P.Goal)) P.Action = R.Lost() ? PC.Bind(Cmd::Tow,TEXT("F"))+TEXT(" TOW TO CLINIC") :
            PC.Bind(Cmd::Treat,TEXT("H"))+TEXT(" TREAT   ")+PC.Bind(Cmd::Tow,TEXT("F"))+TEXT(" TOW");
    }
    return P;
}
}

void AWeirlineHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    auto* Controller = Cast<AWeirlineController>(GetOwningPlayerController());
    if (!Canvas || !State || !Controller || !Controller->GetPawn() || !Controller->PlayerState)
    {
        return;
    }
    using Cmd = Weirline::Input::Command;
    const auto& Controls = Controller->Controls();
    if (Controls.bOpen) return DrawControls(*Controller);
    if (Controls.Screen != FWeirlinePad::RouteScreen::InGame) return DrawRoutes(*Controller);
    const auto* Yard = State->GetYard();
    if (!Yard || !Yard->HasArt())
    {
        DrawText(TEXT("Intake art unavailable. Restore the local workshop kit."), FLinearColor::White, 24, 24);
        return;
    }
    using Weirline::Sheet;
    const auto& V = State->Read();
    const int32 Id = Controller->PlayerState->GetPlayerId();
    const auto& R = State->Relief();
    if (R.Enabled() && !Yard->Gear())
    {
        DrawText(TEXT("Restore the local station art and join with --station."), FLinearColor::White, 24, 24);
        return;
    }
    if (Controller->Visit().bInside && Yard->HasRound())
    {
        DrawRound(State->Ward(), *Controller, *Yard);
        return;
    }
    const bool bLoaded = V.HeldBy(Id);
    const bool bDone = V.Phase == EMotorPhase::Fitted;
    const auto& Box = State->Locker();
    const bool bSalvage = Weirline::Local::Salvage(*GetWorld());
    if (Controller->Inspecting()) return DrawSalvage(Box,*Controller,*Yard);
    const bool bReturn = Box.Place != ECorePlace::None;
    const FVector Here = Controller->GetPawn()->GetActorLocation();
    const auto Aid = StationPrompt(R, Id, Here, bLoaded, State->GetServerWorldTimeSeconds(),*Controller);
    const bool bMotor = V.Revision >= 0 && (bLoaded || V.Phase == EMotorPhase::Ground);
    const bool bTarget = Aid.Mark || (!Aid.Task && bMotor);
    const Weirline::Point Goal = Aid.Mark ? Weirline::Point{Aid.Goal.X, Aid.Goal.Y} :
        bLoaded ? Weirline::Pump : Weirline::Point{V.Site.X, V.Site.Y};
    const double Distance = FVector::Dist2D(Here, FVector(Goal.X, Goal.Y, 0));
    const bool bNear = Distance <= Weirline::ReachCm;

    const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(245,233,200));
    const FLinearColor Sea = FLinearColor::FromSRGBColor(FColor(145,223,181));
    const FLinearColor Ochre = FLinearColor::FromSRGBColor(FColor(248,188,100));
    const FLinearColor Ink(.009f, .013f, .013f, .98f);
    const auto Accent = bDone || bLoaded ? Sea : Ochre;
    const float W = Canvas->SizeX;
    const float H = Canvas->SizeY;
    const float S = FMath::Clamp(FMath::Min(W / 1280.f, H / 800.f), .72f, 1.8f);
    const float Margin = FMath::RoundToFloat(22*S);
    DrawTexture(Yard->Image(Sheet::Vignette), 0, 0, W, H, 0, 0, 1, 1);

    const auto Plate = [this, Yard, S](int U, int V0, int DX, int DY, float X, float Y, float Factor,
                                       float Rotation = 0.f)
    {
        DrawTexture(Yard->Image(Sheet::Signs), X, Y, DX*S*Factor, DY*S*Factor,
                    U/1024.f, V0/512.f, DX/1024.f, DY/512.f, FLinearColor::White,
                    BLEND_Translucent, 1, false, Rotation, FVector2D(.5,.5));
    };
    const auto Letter = [this, Yard, S](const FString& Text, float X, float Y, float Size, FLinearColor Color,
                                        bool bCenter = false)
    {
        const float Advance = FMath::Max(6.f, FMath::RoundToFloat(6 * S * Size));
        Stencil(*Yard, Text, X, Y, Advance, Color, bCenter);
    };
    FString Contact;
    const bool bActive = State->Watch().Enabled() && !bDone;
    const float SightScale = FMath::Max(.87f,FMath::Min(W,H)/800.f);
    TOptional<FVector2D> Sight;
    if (bActive)
    {
        Contact = DrawCrossing(*State, *Controller, *Yard, S);
        if (!bLoaded && !R.Out(Id)) Sight = DrawStickAim(*Controller,SightScale);
    }
    const auto CoversSight = [&](float X, float Y, float HalfWidth, float HalfHeight)
    {
        return Sight.IsSet() && FMath::Abs(Sight->X-X) < HalfWidth + 16*SightScale &&
            FMath::Abs(Sight->Y-Y) < HalfHeight + 16*SightScale;
    };
    const double Clock = State->GetServerWorldTimeSeconds();
    const bool bStunned = bActive && Controller->SafeAfter() > Clock;
    const bool bChanging = bActive && Controller->LoadingUntil() > Clock;
    const bool bReady = !bStunned && !bChanging;

    for (const auto& Ally : State->PlayerArray)
    {
        if (!Ally || Ally == Controller->PlayerState || !Ally->GetPawn() || R.Out(Ally->GetPlayerId())) continue;
        FVector2D Spot;
        if (!Controller->ProjectWorldLocationToScreen(Ally->GetPawn()->GetActorLocation(), Spot)) continue;
        const float X = float(Spot.X);
        float Y = float(Spot.Y) + 52*S;
        if (CoversSight(X,Y+8*S,42*S,12*S)) Y = float(Sight->Y)+20*SightScale;
        if (X < 50*S || X > W-50*S || Y < 116*S || Y > H-148*S) continue;
        const bool bOnDuty = V.HeldBy(Ally->GetPlayerId()) || R.Carrying(Ally->GetPlayerId()) ||
            Box.Holding(Ally->GetPlayerId());
        const auto Tone = bOnDuty ? Ochre : Sea;
        DrawRect(Ink,X-42*S,Y,84*S,19*S);
        DrawRect(Tone,X-6*S,Y-3*S,12*S,3*S);
        Letter(bOnDuty ? TEXT("CARRIER") : TEXT("MATE"), X, Y+4*S, 1.37f, Tone, true);
    }

    FString Objective = TEXT("LIFT THE MOTOR");
    if (V.Revision < 0)
    {
        Objective = TEXT("JOINING YARD");
    }
    else if (Aid.Task)
    {
        Objective = Aid.Task;
    }
    else if (bDone && bSalvage)
    {
        Objective = Box.Place==ECorePlace::Banked ? TEXT("CASE SAVED") :
                    Box.Place==ECorePlace::Cache ? TEXT("SEARCH CACHE") :
                    Box.Place==ECorePlace::Ground ? TEXT("RECOVER CASE") : TEXT("BACK TO DEPOT");
    }
    else if (bDone)
    {
        Objective = !bReturn ? TEXT("WATER RESTORED") :
            Box.Place == ECorePlace::Banked ? (Box.Raw ? TEXT("REFIT THE CORE") :
            Box.Masks.Contains(Id) ? TEXT("FILTER ON") : Box.Clean ? TEXT("FILTER READY") : TEXT("CREW EQUIPPED")) :
            Box.Place == ECorePlace::Ground ? TEXT("RECOVER CORE") :
            Box.Holding(Id) ? TEXT("BACK TO DEPOT") : TEXT("ESCORT CARRIER");
    }
    else if (bLoaded)
    {
        Objective = TEXT("FIT AT INTAKE");
    }
    else if (bStunned)
    {
        Objective = TEXT("TAKE COVER");
    }
    else if (bChanging)
    {
        Objective = TEXT("RELOADING");
    }
    else if (!bTarget)
    {
        Objective = TEXT("ESCORT CARRIER");
    }
    Plate(0, 0, 472, 124, Margin, Margin, .6f);
    const bool bClear = bActive && State->Watch().Resolve == 0;
    const TCHAR* Heading = bSalvage ? TEXT("SALVAGE RUN") :
        bReturn ? TEXT("RETURN   /   04") : Aid.Record ? Aid.Record : bClear ? TEXT("LOOKOUT GONE") : TEXT("CLINIC   /   03");
    Letter(Heading, Margin + 20*S, Margin + 12*S, 1.56f, bClear ? Sea : Accent);
    Letter(Objective, Margin + 20*S, Margin + 42*S, 2.63f, Paper);
    Plate(bDone ? 640 : 530, 8, 100, 100, W-Margin-62*S, Margin, .62f);

    if (bTarget && bReady)
    {
        const FVector Mark = bLoaded || R.Carrying(Id) ? FVector(1110, 0, 261) : FVector(Goal.X, Goal.Y, 105);
        FVector2D P;
        if (Controller->ProjectWorldLocationToScreen(Mark, P))
        {
            const float X = FMath::Clamp(float(P.X), 102*S, W - 102*S);
            float Y = FMath::Clamp(float(P.Y) - 42*S, 54*S, H - 136*S);
            FVector2D Crown;
            if (bNear && Controller->ProjectWorldLocationToScreen(Here + FVector(0,0,190), Crown))
            {
                Y = FMath::Clamp(Y, 54*S, FMath::Max(54*S, float(Crown.Y) - 38*S));
            }
            if (bActive && !bLoaded && Distance < 45.)
            {
                FVector2D Ground;
                if (Controller->ProjectWorldLocationToScreen(Here, Ground))
                {
                    Y = FMath::Min(H - 136*S, float(Ground.Y) + 71*S);
                }
            }
            if ((X < 396*S || X > W-176*S) && Y < 129*S)
            {
                Y = 129*S;
            }
            if (CoversSight(X,Y,80*S,36*S))
            {
                const float Gap = 36*S + 16*SightScale;
                const float Above = float(Sight->Y) - Gap;
                const float Top = (X < 396*S || X > W-176*S) ? 129*S : 54*S;
                Y = Above >= Top ? Above : float(Sight->Y) + Gap;
            }
            const float Angle = FMath::RadiansToDegrees(FMath::Atan2(float(P.X) - X, Y - float(P.Y)));
            const bool bOffTop = P.Y < Y;
            Plate(528, 144, 64, 54, X - 11.2f*S, Y + (bOffTop ? -31.f : 13.f)*S, .35f, Angle);
            Plate(0, 160, 256, 54, X - 79.36f*S, Y - 16.74f*S, .62f);
            if (Aid.Mark && Distance < 45.)
            {
                Letter(TEXT("IN REACH"), X, Y - 6.4f*S, 1.55f, Accent, true);
            }
            else if (!Aid.Mark && !bLoaded && Distance < 45.)
            {
                DrawTexture(Yard->Image(Sheet::Motor), X - 64*S, Y - 15*S, 30*S, 30*S, 0, 0, 1, 1);
                Letter(TEXT("AT FEET"), X + 14*S, Y - 6.4f*S, 1.55f, Accent, true);
            }
            else
            {
                const FString Title = FString::Printf(TEXT("%s   %.1f M"),
                    Aid.Mark ? Aid.Mark : bLoaded ? TEXT("PUMP") : TEXT("MOTOR"), Distance / 100.);
                Letter(Title, X, Y - 6.4f*S, 1.55f, Accent, true);
            }
        }
    }

    const float Feet = H - Margin;
    Plate(0, 320, 106, 108, Margin, Feet - 68*S, .63f);
    const FName ItemIcon(Box.Place==ECorePlace::Cache ? TEXT("crate") : Box.bPlate ? TEXT("plate") : TEXT("filter"));
    if (bReturn && Yard->Picture(ItemIcon))
        DrawTexture(Yard->Picture(ItemIcon), Margin + 4*S, Feet - 64*S, 58*S, 58*S, 0, 0, 1, 1,
                    Box.Place == ECorePlace::Ground ? FLinearColor(.52f,.52f,.44f) : FLinearColor::White);
    else if (Aid.Task && Yard->Gear())
        DrawTexture(Yard->Gear(), Margin + 4*S, Feet - 64*S, 58*S, 58*S, .25f*Aid.Icon, 0, .25f, 1);
    else
        DrawTexture(Yard->Image(Sheet::Motor), Margin + 4*S, Feet - 64*S, 58*S, 58*S, 0, 0, 1, 1,
                    bLoaded ? FLinearColor::White : FLinearColor(.34f,.34f,.34f,.61f));
    const FString Tag = bSalvage && bReturn ?
        (Box.Place==ECorePlace::Cache ? TEXT("EMPTY CASE") : Box.Place==ECorePlace::Banked ? TEXT("STORED") :
         Box.Place==ECorePlace::Ground ? TEXT("ON GROUND") : Box.bPlate ? TEXT("PLATE") : TEXT("CARTRIDGE")) : bReturn ?
        (Box.Holding(Id) ? TEXT("USED CORE") : Box.Place == ECorePlace::Banked ? TEXT("STORED") :
         Box.Place == ECorePlace::Ground ? TEXT("ON GROUND") : TEXT("WITH CREW")) : R.HasBag(Id) ? TEXT("PACK") : Id >= 0 && R.Tow == Id ? TEXT("TOW LINE") :
                        R.Out(Id) ? TEXT("OFF DUTY") :
                        bLoaded ? (V.Rate() == Weirline::Pace::Legacy ? TEXT("HEAVY LOAD") : TEXT("CARRYING")) :
                        bDone ? TEXT("INSTALLED") : TEXT("HANDS FREE");
    Plate(0, 160, 256, 54, Margin + 70*S, Feet - 58*S, .52f);
    Letter(Tag, Margin + 82*S, Feet - 50*S, 1.47f, Paper);
    if (bReturn)
    {
        const auto Status = bSalvage ?
            (Box.Place==ECorePlace::Banked ? TEXT("IN LOCKER") :
             Box.Place==ECorePlace::Cache ? TEXT("ONE SLOT") : TEXT("NOT SAVED")) :
            Box.Masks.Contains(Id) ? TEXT("FILTER ON") : Box.Place==ECorePlace::Banked ? TEXT("IN LOCKER") : TEXT("NO FILTER");
        Letter(Status, Margin + 82*S, Feet - 19*S, 1.35f, Accent);
    }
    else if (bLoaded || bDone)
    {
        Plate(528, bDone ? 268 : 233, 146, 28, Margin + 76*S, Feet - 23*S, .62f);
    }
    else
    {
        const FString Count = FString::Printf(TEXT("%d ON SITE"), State->PlayerArray.Num());
        Letter(Count, Margin + 82*S, Feet - 19*S, 1.35f, Accent);
    }

    const auto* Courier = Cast<AWeirlineRunner>(Controller->GetPawn());
    if (Courier && Weirline::Timed(V.Rate()) && !bDone)
    {
        const auto Tone = Courier->Winded() || Courier->Reserve() < 25 ? Ochre : Sea;
        const FString Key = Controller->Bind(Cmd::Sprint,TEXT("SHIFT"));
        const FString Tip = !Courier->Winded() ? Key+TEXT("   SPRINT") :
            Courier->SprintHeld() ? (Controls.bActive && Controls.Map.ToggleSprint ? TEXT("TAP ") : TEXT("RELEASE "))+Key :
            TEXT("CATCH BREATH");
        DrawRect(Ink, Margin, Feet - 110*S, 203*S, 36*S);
        Letter(Tip, Margin + 9*S, Feet - 104*S, 1.48f, Tone);
        DrawRect(FLinearColor(.07f,.095f,.085f), Margin + 9*S, Feet - 89*S, 185*S, 7*S);
        DrawRect(Tone, Margin + 9*S, Feet - 89*S, 1.85f*Courier->Reserve()*S, 7*S);
        DrawRect(Ink, Margin + 54*S, Feet - 89*S, 2*S, 7*S);
    }

    const FString Reply = Contact.IsEmpty() ? Controller->Response().ToUpper() : Contact;
    if (!Reply.IsEmpty())
    {
        DrawRect(Ink, W*.5f - 194*S, Feet - 90*S, 388*S, 35*S);
        Letter(Reply, W*.5f, Feet - 79*S, 1.51f, Ochre, true);
    }
    if (Box.Enabled() || Box.bFault)
        DrawReturn(*State, *Controller, *Yard, S);
    if (bReturn)
    {
        if (Controller->Study() && Controller->Study()->Playing())
            Letter(Controller->Bind(Cmd::Feedback,TEXT("F8"))+TEXT("  NOTE"),W-Margin-139*S,Feet-84*S,1.58f,Accent);
        return;
    }
    if (!Aid.Action.IsEmpty())
    {
        DrawRect(Ink,W*.5f-153*S,Feet-47*S,306*S,39*S);
        DrawRect(Sea,W*.5f-153*S,Feet-47*S,4*S,39*S);
        Letter(Aid.Action,W*.5f,Feet-36*S,Aid.Action.Len()>24 ? 1.48f : 1.82f,Paper,true);
    }
    else if (Controller->CanVisit())
    {
        DrawRect(Ink,W*.5f-153*S,Feet-47*S,306*S,39*S);
        DrawRect(Sea,W*.5f-153*S,Feet-47*S,4*S,39*S);
        Letter(Controller->Bind(Cmd::Use,TEXT("E"))+TEXT("   ENTER CLINIC"),W*.5f,Feet-36*S,1.88f,Paper,true);
    }
    else if (bReady && bMotor && !R.Carrying(Id) && !R.Out(Id) &&
             (bLoaded || FVector::Dist2D(Here,FVector(V.Site.X,V.Site.Y,0)) <= Weirline::ReachCm))
    {
        const float X = W*.5f - 117*S;
        const bool bDrop = bLoaded && !bNear;
        const TCHAR* Verb = bDrop ? TEXT("SET DOWN") : bLoaded ? TEXT("FIT MOTOR") : TEXT("LIFT MOTOR");
        if (Controls.bActive)
        {
            auto Prompt = Controls.Label(Controller->Context(),bDrop ? Cmd::Back : Cmd::Use)+TEXT("  ")+Verb;
            if (bLoaded && bNear) Prompt+=TEXT("   ")+Controller->Bind(Cmd::Back,TEXT("Q"))+TEXT(" DROP");
            DrawRect(Ink,W*.5f-153*S,Feet-47*S,306*S,39*S);
            DrawRect(Sea,W*.5f-153*S,Feet-47*S,4*S,39*S);
            Letter(Prompt,W*.5f,Feet-36*S,Prompt.Len()>24 ? 1.5f : 1.8f,Paper,true);
        }
        else
        {
            Plate(0, 224, 418, 60, X, Feet - 44*S, .56f);
            Letter(bDrop ? TEXT("Q") : TEXT("E"), X + 16.5f*S, Feet - 35*S, 1.89f, Ink, true);
            Letter(Verb, X + 46*S, Feet - 35*S, 1.76f, Paper);
            if (bLoaded && bNear) Letter(TEXT("Q DROP"), X + 159*S, Feet - 33.5f*S, 1.31f, Accent);
        }
    }
    const float KeyX = W - Margin - 213*S;
    if (Controller->Study() && Controller->Study()->Playing())
    {
        Plate(0,160,256,54,KeyX,Feet-97*S,.83f);
        Letter(Controller->Study()->Prompt(),KeyX+12*S,Feet-91*S,1.4f,Accent);
    }
    if (R.Out(Id)) return;
    if (!bActive)
    {
        Plate(0, 160, 256, 54, KeyX, Feet - 52*S, .83f);
        if (Controls.bActive)
        {
            Letter(Controls.Name(Weirline::Input::Button::Menu)+TEXT("   CONTROLS"),KeyX+16*S,Feet-46*S,1.46f,Accent);
            Letter(Controller->Bind(Cmd::Closer,TEXT(""))+TEXT(" ")+Controller->Bind(Cmd::Wider,TEXT(""))+
                TEXT("  ZOOM"),KeyX+16*S,Feet-27*S,1.46f,Paper);
        }
        else
        {
            Letter(TEXT("WASD  SHIFT  WHEEL"), KeyX + 16*S, Feet - 46*S, 1.46f, Accent);
            Letter(TEXT("MOVE  RUN    ZOOM"), KeyX + 16*S, Feet - 27*S, 1.46f, Paper);
        }
        return;
    }
    const int32 Count = Controller->Rounds();
    const auto Warn = FLinearColor::FromSRGBColor(FColor(255,137,93));
    Plate(0,0,472,124,KeyX,Feet-62*S,.45f);
    Letter(Controller->ShortMagazine() ? TEXT("SHORT") : TEXT("REED"), KeyX + 14*S, Feet - 51*S, 1.74f, Paper);
    for (int32 I=0; I<Controller->WeaponSetup().Rounds; ++I)
    {
        const float X = KeyX + (87+I*22)*S;
        const auto Fill = I < Count ? (bLoaded ? Sea : Ochre) : FLinearColor(.082f,.082f,.065f);
        DrawRect(Fill,X,Feet-51*S,13*S,12*S);
        DrawRect(Fill,X,Feet-37*S,13*S,2*S);
    }
    const FString Help = bStunned ? TEXT("RECOVERING") :
        bLoaded ? Controller->Bind(Cmd::Back,TEXT("Q"))+TEXT("  FREE HANDS") : bChanging ? TEXT("RELOADING") :
        (Count ? Controller->Bind(Cmd::Fire,TEXT("CLICK")) : FString(TEXT("EMPTY"))) +
        TEXT("  ")+Controller->Bind(Cmd::Reload,TEXT("R"))+TEXT(" RELOAD");
    Letter(Help, KeyX+14*S, Feet-26*S, 1.48f, (!Count && !bChanging) || bStunned ? Warn : Paper);
    if (!bReady)
    {
        const double Left = bStunned ? Controller->SafeAfter() - Clock : Controller->LoadingUntil() - Clock;
        const double Full = bStunned ? Weirline::Crossing::RecoverySeconds : Controller->WeaponSetup().Reload;
        const float Progress = float(FMath::Clamp(1.0 - Left/Full, 0.0, 1.0));
        DrawRect(bStunned ? Warn : Sea, KeyX+14*S, Feet-10*S, 176*S*Progress, 2*S);
    }
}

void AWeirlineHUD::Stencil(const AWeirlineYard& Yard, const FString& Text, float X, float Y,
                            float Advance, FLinearColor Color, bool bCenter)
{
    // Only sample the five by seven ink cells. At minimum scale, including the
    // two-texel gutters would put every sample on a stroke boundary.
    const float GlyphWidth = FMath::RoundToFloat(Advance * 5.f / 6.f);
    const float GlyphHeight = FMath::RoundToFloat(Advance * 7.f / 6.f);
    const float Inset = FMath::FloorToFloat(Advance / 12.f);
    const float Top = FMath::RoundToFloat(Y) + Inset;
    float Left = FMath::RoundToFloat(X - (bCenter ? Text.Len()*Advance*.5f : 0)) + Inset;
    for (const TCHAR Symbol : Text)
    {
        if (Symbol > 32 && Symbol < 96)
        {
            const int Cell = int(Symbol) - 32;
            DrawTexture(Yard.Image(Weirline::Sheet::Stencil), Left, Top, GlyphWidth, GlyphHeight,
                        (24 * (Cell % 16) + 2) / 384.f, (32 * (Cell / 16) + 2) / 128.f,
                        20.f / 384.f, 28.f / 128.f, Color);
        }
        Left += Advance;
    }
}
