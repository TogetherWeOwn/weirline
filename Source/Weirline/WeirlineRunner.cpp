#include "WeirlinePlayer.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirlineMatch.h"

namespace
{
void TintRunner(UStaticMeshComponent* Piece, const FLinearColor& Color)
{
    if (auto* Material = Piece->CreateDynamicMaterialInstance(0))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Color);
    }
}
}

AWeirlineRunner::AWeirlineRunner()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(34.f, 82.f);
    auto* Move = GetCharacterMovement();
    Move->MaxWalkSpeed = Weirline::WalkSpeed;
    Move->BrakingDecelerationWalking = 2750.f;
    Move->MaxAcceleration = 3000.f;
    Move->bOrientRotationToMovement = false;
    bUseControllerRotationYaw = true;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Survey"));
    Camera->SetupAttachment(GetRootComponent());
    Camera->SetAbsolute(true, true, false);
    Camera->FieldOfView = 58.f;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Box(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Round(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto Shape = [this](const TCHAR* Name, UStaticMesh* MeshAsset, FVector At, FVector Scale)
    {
        auto* Piece = CreateDefaultSubobject<UStaticMeshComponent>(FName(Name));
        Piece->SetupAttachment(GetRootComponent());
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetStaticMesh(MeshAsset);
        Piece->SetRelativeLocation(At);
        Piece->SetRelativeScale3D(Scale);
        return Piece;
    };
    Coat = Shape(TEXT("Jacket"), Box.Object, FVector(0, 0, 2), FVector(.38, .56, .92));
    Shape(TEXT("Hood"), Round.Object, FVector(6, 0, 59), FVector(.34, .34, .29));
    Shape(TEXT("Facing"), Box.Object, FVector(35, 18, 30), FVector(.50, .09, .11));
    Pack = Shape(TEXT("Motor"), Box.Object, FVector(-26, 0, 32), FVector(.25, .48, .57));
    Pack->SetVisibility(false);
}

void AWeirlineRunner::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer)
    {
        TintRunner(Coat, FLinearColor(.085f, .32f, .30f));
        TintRunner(Pack, FLinearColor(.99f, .38f, .03f));
    }
}

void AWeirlineRunner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AWeirlineRunner, bSprinting);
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
    Height = FMath::Clamp(Height + Amount, 760.f, 1900.f);
}

void AWeirlineRunner::SetLookOffset(FVector Offset)
{
    LookOffset = Offset.GetClampedToMaxSize(205.0);
}

void AWeirlineRunner::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (State && GetPlayerState())
    {
        const auto& View = State->Read();
        const bool bHasMotor = View.HeldBy(GetPlayerState()->GetPlayerId());
        Pack->SetVisibility(bHasMotor);
        GetCharacterMovement()->MaxWalkSpeed = Weirline::Speed(bHasMotor, bSprinting, View.bBurden);
    }

    if (IsLocallyControlled())
    {
        const FRotator North(-69, 0, 0);
        Camera->SetWorldLocationAndRotation(GetActorLocation() + LookOffset - North.Vector() * Height, North);
    }
}
