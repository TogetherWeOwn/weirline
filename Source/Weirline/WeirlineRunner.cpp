#include "WeirlinePlayer.h"
#include "WeirlineStudy.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"
#include "Rules/WeirlineSite.h"
#include "WeirlineMatch.h"
#include "WeirlineYard.h"

AWeirlineRunner::AWeirlineRunner()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(34.f, 82.f);
    auto* Move = GetCharacterMovement();
    Move->MaxWalkSpeed = Weirline::WalkSpeed;
    Move->BrakingDecelerationWalking = 2750.f;
    Move->MaxAcceleration = 3000.f;
    Move->MaxStepHeight = 17.f;
    Move->bOrientRotationToMovement = false;
    bUseControllerRotationYaw = true;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Survey"));
    Camera->SetupAttachment(GetRootComponent());
    Camera->SetAbsolute(true, true, false);
    Camera->SetProjectionMode(ECameraProjectionMode::Orthographic);
    Camera->SetConstraintAspectRatio(false);
    Camera->bOverrideAspectRatioAxisConstraint = true;
    Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
    Camera->SetAutoCalculateOrthoPlanes(false);
    Camera->SetUpdateOrthoPlanes(false);
    Camera->SetOrthoNearClipPlane(5);
    Camera->SetOrthoFarClipPlane(14000);
    Camera->SetOrthoWidth(Width);
}

void AWeirlineRunner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AWeirlineRunner, bSprinting);
    DOREPLIFETIME(AWeirlineRunner, bWinded);
    DOREPLIFETIME_CONDITION(AWeirlineRunner, Wind, COND_OwnerOnly);
}

void AWeirlineRunner::SetSprint(bool bActive)
{
    if (HasAuthority())
    {
        bSprinting = bActive;
        ForceNetUpdate();
    }
}

void AWeirlineRunner::Zoom(float Amount)
{
    AimWidth = FMath::Clamp(AimWidth + Amount, 1300.f, 3200.f);
}

void AWeirlineRunner::SetLookOffset(FVector Offset)
{
    AimOffset = Offset.GetClampedToMaxSize(205.0);
}

void AWeirlineRunner::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (IsLocallyControlled())
    {
        Width = FMath::FInterpTo(Width, AimWidth, DeltaSeconds, 14.f);
        LookOffset = FMath::VInterpTo(LookOffset, AimOffset, DeltaSeconds, 11.f);
        int32 Pixels = 0;
        int32 Rows = 0;
        if (const auto* PC = Cast<APlayerController>(GetController()))
        {
            PC->GetViewportSize(Pixels, Rows);
        }
        const float Limit = Rows > 0 && Pixels > 0 ? 3200.f * float(Pixels) / Rows : 3200.f;
        Camera->SetOrthoWidth(FMath::Min(Width, Limit));
        const FRotator North(-FMath::RadiansToDegrees(FMath::Asin(Weirline::Foreshortening)), 0, 0);
        FVector Watched = GetActorLocation();
        if (State && GetPlayerState() && State->Relief().Out(GetPlayerState()->GetPlayerId()))
        {
            const auto& V = State->Relief();
            Watched = FVector(V.Site.X,V.Site.Y,82.);
            if (V.Tow != INDEX_NONE)
                for (const auto& Entry : State->PlayerArray)
                    if (Entry && Entry->GetPlayerId() == V.Tow && Entry->GetPawn())
                        Watched = Entry->GetPawn()->GetActorLocation();
        }
        Camera->SetWorldLocationAndRotation(Watched + LookOffset - North.Vector() * 6500., North);
    }

    if (!State || !GetPlayerState())
    {
        return;
    }
    const auto& View = State->Read();
    const int32 Id = GetPlayerState()->GetPlayerId();
    const bool bCore = State->Locker().Holding(Id);
    const bool bLoaded = View.HeldBy(Id) || bCore;
    const bool bAssisting = State->Relief().Carrying(Id);
    const auto* PC = Cast<AWeirlineController>(GetController());
    const bool bCanSprint = !(PC && PC->Health().Injured());
    if (HasAuthority() && Weirline::Timed(View.Rate()))
    {
        Effort.Advance(DeltaSeconds, View.Rate(), bLoaded, GetVelocity().SizeSquared2D() > 25.,
                       bSprinting, bCanSprint);
        Wind = Effort.Percent();
        if (bWinded != Effort.Winded())
        {
            bWinded = Effort.Winded();
            ForceNetUpdate();
        }
    }
    GetCharacterMovement()->MaxWalkSpeed = State->Relief().Out(Id) ? 0.f :
        Weirline::Speed(bLoaded || bAssisting, bSprinting && bCanSprint && !bWinded, View.Rate());
    const auto* Yard = State->GetYard();
    if (!Yard || !Yard->HasArt())
    {
        return;
    }
    if (!Outfit)
    {
        Outfit = Yard->Outfit(this);
    }

    const FVector VelocityNow = GetVelocity();
    const double Speed = VelocityNow.Size2D();
    const double Yaw = GetActorRotation().Yaw;
    const double GroundYaw = Speed < 10 ? Yaw : VelocityNow.Rotation().Yaw;
    const int64 Foot = FMath::FloorToInt64(Steps * 2);
    Steps += Speed < 10 ? 0. : DeltaSeconds * Speed / (Speed >= 340 ? 260.0 : 187.0);
    if (Foot != FMath::FloorToInt64(Steps * 2) && GetCharacterMovement()->IsMovingOnGround())
    {
        Yard->Footfall(GetActorLocation(), bLoaded || bAssisting, (Foot & 1) != 0);
    }
    const int Frame = Weirline::Stride(Speed, Steps, GetWorld()->GetTimeSeconds());
    const auto Legs = Weirline::Facing(GroundYaw, Frame, bLoaded);
    const auto Body = Weirline::Facing(Yaw, Frame, bLoaded);
    if (Legs != LastLegs || Body != LastBody || bCore != bLastCore)
    {
        Yard->Animate(Outfit, Legs, Body, bCore);
        LastLegs = Legs;
        LastBody = Body;
        bLastCore = bCore;
    }
}

void AWeirlineRunner::MoveBlockedBy(const FHitResult& Impact)
{
    Super::MoveBlockedBy(Impact);
    if (!bTracing || !Impact.bBlockingHit || FMath::Abs(Impact.ImpactNormal.Z) > .6) return;
    if (const auto* Component = Impact.GetComponent())
    {
        if (!Cast<AWeirlineYard>(Component->GetOwner())) return;
        const FString Name = Component->GetName();
        if (!Name.StartsWith(TEXT("YardBounds_"))) return;
        BlockedBy = FCString::Atoi(*Name + 11);
        ContactPoint = {FMath::RoundToInt32(Impact.ImpactPoint.X), FMath::RoundToInt32(Impact.ImpactPoint.Y)};
    }
}

void AWeirlineRunner::ObserveMovement(int32 North, int32 East, bool bMark, bool bScripted, FWeirlineStudy* Study)
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now < NextSample && !bMark) return;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || State->Read().Revision < 0 || !GetPlayerState()) return;
    if (!bTracing)
    {
        UE_LOG(LogTemp, Display, TEXT("WLP1 start %08x %d %d %d"),
            Weirline::SiteLayout, int32(bScripted), int32(State->Read().PaceId), int32(State->Watch().Enabled()));
        bTracing = true;
    }
    NextSample = Now + .1;
    const FVector P = GetActorLocation();
    const auto Round = [](double Value) { return FMath::RoundToInt32(Value); };
    UE_LOG(LogTemp, Display, TEXT("WLP1 step %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d"),
        Round(Now * 1000.), Round(P.X), Round(P.Y), North, East, Round(GetVelocity().Size2D()),
        Round(GetActorRotation().Yaw), Round(Camera->OrthoWidth), int32(SprintHeld()), int32(Reserve()),
        int32(Winded()), int32(State->Read().Phase), State->Watch().Resolve, BlockedBy,
        ContactPoint.X, ContactPoint.Y, int32(bMark));
    if (Study)
    {
        Study->Record(0, {Round(P.X), Round(P.Y), North, East, Round(GetVelocity().Size2D()),
            Round(GetActorRotation().Yaw), Round(Camera->OrthoWidth), int32(SprintHeld()), int32(Reserve()),
            int32(Winded()), int32(State->Read().Phase), State->Watch().Resolve, BlockedBy,
            ContactPoint.X, ContactPoint.Y, int32(bMark)});
    }
    BlockedBy = INDEX_NONE;
    ContactPoint = FIntPoint::ZeroValue;
}
