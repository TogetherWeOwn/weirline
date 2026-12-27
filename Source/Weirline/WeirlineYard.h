#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/HUD.h"
#include "WeirlineYard.generated.h"

class UStaticMeshComponent;
class UStaticMesh;

UCLASS()
class AWeirlineYard : public AActor
{
    GENERATED_BODY()

public:
    AWeirlineYard();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cube;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Parcel;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> Beacon;

    UStaticMeshComponent* Block(FVector At, FVector Size, FLinearColor Color, bool bSolid = false);
};

UCLASS()
class AWeirlineHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
};
