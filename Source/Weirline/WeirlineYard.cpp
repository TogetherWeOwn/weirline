#include "WeirlineYard.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirlineMatch.h"

namespace
{
FLinearColor Paint(const TCHAR* Hex)
{
    return FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
}
}

AWeirlineYard::AWeirlineYard()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Site")));
    RootComponent->SetMobility(EComponentMobility::Static);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Box(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Cube = Box.Object;

    auto Light = [this](const TCHAR* Name, FRotator Rotation, float Intensity, FLinearColor Color, bool bShadows)
    {
        auto* Source = CreateDefaultSubobject<UDirectionalLightComponent>(FName(Name));
        Source->SetupAttachment(GetRootComponent());
        Source->SetMobility(EComponentMobility::Movable);
        Source->SetRelativeRotation(Rotation);
        Source->SetIntensity(Intensity);
        Source->SetLightColor(Color);
        Source->SetCastShadows(bShadows);
    };
    Light(TEXT("Sun"), FRotator(-47, -38, 0), 5.f, FLinearColor(1.f, .84f, .66f), true);
    Light(TEXT("Bounce"), FRotator(-68, 148, 0), 1.8f, FLinearColor(.61f, .79f, 1.f), false);
}

UStaticMeshComponent* AWeirlineYard::Block(FVector At, FVector Size, FLinearColor Color, bool bSolid)
{
    if (bSolid)
    {
        auto* Box = NewObject<UBoxComponent>(this);
        Box->SetMobility(EComponentMobility::Static);
        Box->SetupAttachment(GetRootComponent());
        Box->SetRelativeLocation(At);
        Box->SetBoxExtent(Size * .5);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetGenerateOverlapEvents(false);
        Box->RegisterComponent();
    }
    if (GetNetMode() == NM_DedicatedServer)
    {
        return nullptr;
    }
    auto* Piece = NewObject<UStaticMeshComponent>(this);
    Piece->SetupAttachment(GetRootComponent());
    Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Piece->SetGenerateOverlapEvents(false);
    Piece->SetStaticMesh(Cube);
    Piece->SetRelativeLocation(At);
    Piece->SetRelativeScale3D(Size * .01);
    Piece->RegisterComponent();
    if (auto* Material = Piece->CreateDynamicMaterialInstance(0))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Color);
    }
    return Piece;
}

void AWeirlineYard::BeginPlay()
{
    Super::BeginPlay();
    const auto Concrete = Paint(TEXT("737872"));
    const auto Slab = Paint(TEXT("454F51"));
    const auto Water = Paint(TEXT("1B4048"));
    const auto Iron = Paint(TEXT("283438"));
    const auto Rust = Paint(TEXT("A15538"));
    const auto Warning = Paint(TEXT("FFC462"));
    const auto Pool = Paint(TEXT("78D6C1"));
    Block({0, 0, -22}, {3000, 1840, 44}, Concrete, true);
    Block({0, 0, -58}, {6000, 6000, 18}, Water);
    for (int Sign : {-1, 1})
    {
        Block({0, 935.0 * Sign, 77}, {3060, 30, 154}, Iron, true);
        Block({1515.0 * Sign, 0, 77}, {30, 1840, 154}, Iron, true);
        Block({0, 711.0 * Sign, .6}, {3020, 120, 1}, Slab);
        Block({0, 686.0 * Sign, 1.5}, {3020, 5, 1}, Iron);
        Block({0, 736.0 * Sign, 1.5}, {3020, 5, 1}, Iron);
    }
    for (int I = -5; I <= 5; ++I)
    {
        Block({I * 124.0, -155, 1}, {61, 8, 1}, Warning);
        Block({I * 124.0, 155, 1}, {61, 8, 1}, Warning);
    }
    for (int I = -1; I <= 1; ++I)
    {
        Block({I * 459.0, -375, 66}, {309, 132, 132}, Rust, true);
        Block({I * 459.0, -375, 136}, {321, 144, 9}, Iron);
    }
    Block({250, 403, 91}, {580, 252, 182}, Slab, true);
    Block({250, 403, 186}, {600, 270, 8}, Iron);
    Block({-425, 553, 54}, {238, 346, 108}, Iron, true);
    Block({-425, 553, 110}, {212, 325, 4}, Rust);

    Block({Weirline::Depot.X, 0, 1}, {408, 408, 2}, Slab);
    Block({Weirline::Pump.X, 0, 1}, {340, 400, 2}, Water);
    Block({Weirline::Pump.X + 136, 0, 79}, {58, 398, 158}, Iron, true);
    Block({Weirline::Pump.X + 120, 0, 162}, {90, 405, 9}, Pool);
    for (int Sign : {-1, 1})
    {
        Block({Weirline::Pump.X + 162, Sign * 266.0, 47}, {74, 139, 94}, Slab, true);
        Block({Weirline::Depot.X, Sign * 200.0, 3}, {408, 9, 2}, Warning);
    }
    Parcel = Block({Weirline::Depot.X, 0, 31}, {62, 72, 54}, Warning);
    Beacon = Block({Weirline::Pump.X + 95, 0, 129}, {30, 100, 25}, Pool);
    if (Beacon)
    {
        Beacon->SetVisibility(false);
    }
    else
    {
        SetActorTickEnabled(false);
    }
}

void AWeirlineYard::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!Parcel || !State)
    {
        return;
    }
    const auto& V = State->Read();
    Parcel->SetVisibility(V.Revision >= 0 && V.Phase != EMotorPhase::Held);
    if (Parcel->IsVisible())
    {
        Parcel->SetRelativeLocation(FVector(V.Site.X, V.Site.Y, 32));
    }
    Beacon->SetVisibility(V.Phase == EMotorPhase::Fitted);
}
