#include "WeirlineYard.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "Rules/WeirlineSite.h"
#include "WeirlineAcoustics.h"
#include "WeirlineMatch.h"
#include "WeirlineRoutes.h"

AWeirlineYard::AWeirlineYard()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Site")));
    RootComponent->SetMobility(EComponentMobility::Static);
    Ambience = CreateDefaultSubobject<UWeirlineAcoustics>(TEXT("Canal"));
    Ambience->SetupAttachment(GetRootComponent());
    SetNetAddressable();

    int32 Index = 0;
    auto Bound = [this, &Index](FVector At, FVector Size, double Heading = 0)
    {
        const FName Name(*FString::Printf(TEXT("YardBounds_%d"), Index++));
        auto* Box = CreateDefaultSubobject<UBoxComponent>(Name);
        Box->SetMobility(EComponentMobility::Static);
        Box->SetupAttachment(GetRootComponent());
        Box->SetRelativeLocationAndRotation(At, FRotator(0, Heading, 0));
        Box->SetBoxExtent(Size * .5);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetGenerateOverlapEvents(false);
        Box->SetHiddenInGame(true);
    };
    Bound({0, 0, -22}, {3000, 1840, 44});
    for (int Sign : {-1, 1})
    {
        Bound({0, 935.0 * Sign, 77}, {3060, 30, 154});
        Bound({1515.0 * Sign, 0, 77}, {30, 1840, 154});
    }
    for (const auto& Piece : Weirline::Site)
    {
        Bound({Piece.North, Piece.East, Piece.Height * .5},
              {Piece.Depth, Piece.Width, Piece.Height}, Piece.Yaw);
    }
}

void AWeirlineYard::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender() ||
        FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
    {
        SetActorTickEnabled(false);
        return;
    }

    if (!OpenWorkshop())
    {
        UE_LOG(LogTemp, Error, TEXT("WL workshop unavailable. Check the local candidate in Docs/Assets.md."));
        SetActorTickEnabled(false);
        return;
    }
    Ambience->Listen();
}

void AWeirlineYard::Footfall(const FVector& At, bool bLoaded, bool bLeft) const
{
    Ambience->Footfall(At, bLoaded, bLeft);
}

void AWeirlineYard::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !HasArt())
    {
        return;
    }
    const auto& V = State->Read();
    Ambience->Follow(V);
    const auto& Locker = State->Locker();
    if (LooseCore)
    {
        const bool bGround = Locker.Place == ECorePlace::Ground;
        if (bGround) LooseCore->SetRelativeLocation(FVector(Locker.Site.X,Locker.Site.Y,2.));
        if (LooseCore->IsVisible() != bGround)
        {
            LooseCore->SetVisibility(bGround);
            UE_LOG(LogTemp, Display, TEXT("WL loose core=%d"),int32(LooseCore->IsVisible()));
        }
    }
    if (Locker.Enabled() && HasRound())
    {
        if (LastVent != Locker.Vent)
        {
            using Pulse = Weirline::Store::Effect;
            const auto Signal = Pulse(Locker.Vent);
            if (Signal == Pulse::Warning) Sound(EWardCue::Pressure);
            else if (Signal == Pulse::Released) Sound(EWardCue::Release);
            else if (Signal == Pulse::Protected) Sound(EWardCue::Membrane);
            else if (Signal == Pulse::Missed) Sound(EWardCue::Shelter);
        }
        else if (LastTransfer && LastTransfer != Locker.Sequence)
            Sound(LastRaw > Locker.Raw + Locker.Bent ? EWardCue::Bench :
                  LastRaw < Locker.Raw + Locker.Bent ? EWardCue::Latch : EWardCue::Strap);
        else if (LastCase != Locker.Place && Weirline::Local::Salvage(*GetWorld()))
        {
            if (Locker.Place==ECorePlace::Held) Sound(EWardCue::Strap);
            if (Locker.Place==ECorePlace::Ground && LastCase==ECorePlace::Held) Sound(EWardCue::Latch);
        }
        LastCase = Locker.Place;
        LastRaw = Locker.Raw + Locker.Bent;
        LastVent = Locker.Vent;
        LastTransfer = Locker.Sequence;
    }
    if (State->Relief().Enabled() && Passenger) UpdateStation(*State);
    if (State->Watch().Enabled())
    {
        if (Sentinel) Sighted(State->Watch());
        const double Cut = GetWorld()->GetTimeSeconds() - 1.4;
        Recent.RemoveAll([Cut](const FMark& Mark) { return Mark.Time < Cut; });
    }
    const bool bRunning = V.Phase == EMotorPhase::Fitted;
    const bool bOnCrate = V.Revision == 0;
    const double Seconds = GetWorld()->GetTimeSeconds();
    Parcel->SetVisibility(V.Revision >= 0 && V.Phase != EMotorPhase::Held);
    if (Parcel->IsVisible())
    {
        const double Tremor = .55 * FMath::Sin(Seconds * 72.);
        Parcel->SetRelativeLocation(bRunning ? FVector(1086, Tremor, 56) :
            FVector(V.Site.X, V.Site.Y, bOnCrate ? 14 : 2));
    }
    Beacon->SetVisibility(bRunning);
    for (int32 I = 0; I < Halos.Num(); ++I)
    {
        const double Ripple = FMath::Sin(Seconds * 2.4 + I) * .023 +
                              FMath::Sin(Seconds * 10.1 + I * 2.7) * .014;
        Halos[I]->SetRelativeScale3D(FVector(1.0 + Ripple));
    }
}

void AWeirlineYard::See(const FCrossingEvent& Event)
{
    using Weirline::Crossing::Answer;
    using Weirline::Crossing::Contact;
    const double Now = GetWorld()->GetTimeSeconds();
    if (Recent.Num() >= 24) Recent.RemoveAt(0);
    Recent.Add(FMark{Event, Now});
    if (Event.Kind == uint8(Answer::Shot))
    {
        if (Event.SourceId == INDEX_NONE)
        {
            KickEnd = Now + .145;
            FacingPoint = Event.To;
        }
        else if (Event.Surface == uint8(Contact::Coat))
        {
            FlinchEnd = Now + .19;
            LeaveAt = FlinchEnd + .64;
            FacingPoint = Event.From;
        }
    }
    Ambience->PlayContact(Event);
    UE_LOG(LogTemp, Display, TEXT("WL seen seq=%d kind=%d source=%d surface=%d cover=%d"),
        Event.Serial, Event.Kind, Event.SourceId, Event.Surface, int32(Event.bBlocked));
}
