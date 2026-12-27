#include "WeirlineYard.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "WeirlineMatch.h"
#include "WeirlinePlayer.h"

void AWeirlineHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    auto* Controller = Cast<AWeirlineController>(GetOwningPlayerController());
    if (!Canvas || !State || !Controller || !Controller->GetPawn() || !Controller->PlayerState)
    {
        return;
    }
    const auto& V = State->Read();
    const bool bLoaded = V.HeldBy(Controller->PlayerState->GetPlayerId());
    const bool bDone = V.Phase == EMotorPhase::Fitted;
    const bool bTarget = bLoaded || V.Phase == EMotorPhase::Ground;
    const FVector Here = Controller->GetPawn()->GetActorLocation();
    const Weirline::Point Goal = bLoaded ? Weirline::Pump : Weirline::Point{V.Site.X, V.Site.Y};
    const FVector WorldPoint(Goal.X, Goal.Y, 105);
    const auto Distance = FVector::Dist2D(Here, WorldPoint);
    const bool bNear = Distance <= Weirline::ReachCm;

    const FLinearColor Ink(.009f, .022f, .024f, .94f);
    const FLinearColor Paper(.90f, .91f, .82f);
    const FLinearColor Sea(.22f, .87f, .68f);
    const FLinearColor Ochre(1.f, .61f, .095f);
    const auto Accent = bDone || bLoaded ? Sea : Ochre;
    const float W = Canvas->SizeX;
    const float H = Canvas->SizeY;
    const float S = FMath::Clamp(FMath::Min(W / 1200.f, H / 750.f), .72f, 1.65f);
    const auto Label = [this, S](const FString& Text, float X, float Y, FLinearColor Color, float Factor)
    {
        DrawText(Text, Color, X, Y, GEngine->GetMediumFont(), S * Factor, false);
    };
    FString Objective = TEXT("Collect the motor");
    if (V.Revision < 0)
    {
        Objective = TEXT("Joining the yard");
    }
    else if (bDone)
    {
        Objective = TEXT("Water restored");
    }
    else if (bLoaded)
    {
        Objective = TEXT("Take the motor north");
    }
    else if (!bTarget)
    {
        Objective = TEXT("Escort the carrier north");
    }
    DrawRect(Ink, 18*S, 18*S, 376*S, 92*S);
    DrawRect(Accent, 18*S, 18*S, 4*S, 92*S);
    Label(TEXT("01   /   INTAKE YARD"), 36*S, 29*S, Accent, 1.13f);
    Label(Objective, 36*S, 53*S, Paper, 1.55f);
    const FString Detail = FString::Printf(TEXT("%d on site    /    %s"), State->PlayerArray.Num(),
        bLoaded && V.bBurden ? TEXT("Heavy load") : bDone ? TEXT("Pump online") : TEXT("North up"));
    Label(Detail, 36*S, 83*S, Paper, 1.f);

    if (bTarget && V.Revision >= 0)
    {
        FVector2D P;
        if (Controller->ProjectWorldLocationToScreen(WorldPoint, P))
        {
            const float X = FMath::Clamp(float(P.X), 85*S, W - 85*S);
            const float Y = FMath::Clamp(float(P.Y) - 25*S, 34*S, H - 136*S);
            const FString Title = FString::Printf(TEXT("%s   %.1f m"),
                bLoaded ? TEXT("PUMP") : TEXT("MOTOR"), Distance / 100.);
            DrawRect(Ink, X - 76*S, Y - 14*S, 152*S, 28*S);
            DrawRect(Accent, X - 76*S, Y + 14*S, 152*S, 2*S);
            Label(Title, X - 63*S, Y - 8*S, Accent, 1.15f);
        }
    }

    FString Action = Controller->Response();
    if (Action.IsEmpty())
    {
        if (bTarget && bNear && V.Revision >= 0)
        {
            Action = bLoaded ? TEXT("[E] Fit motor") : TEXT("[E] Lift motor");
        }
        else if (bLoaded)
        {
            Action = TEXT("[Q] Set motor down");
        }
        else if (bDone)
        {
            Action = TEXT("Delivery complete");
        }
    }
    if (!Action.IsEmpty())
    {
        const float Bar = FMath::Min(430*S, W - 36*S);
        DrawRect(Ink, (W - Bar) * .5f, H - 110*S, Bar, 43*S);
        Label(Action, (W - Bar) * .5f + 16*S, H - 98*S, Accent, 1.25f);
    }
    DrawRect(Ink, 18*S, H - 51*S, W - 36*S, 34*S);
    Label(TEXT("WASD  Move     SHIFT  Sprint     E  Use     Q  Drop     WHEEL  Zoom"),
          32*S, H - 42*S, Paper, W < 600*S ? .78f : 1.12f);
}
