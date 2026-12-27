#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/HUD.h"
#include "Rules/FieldKit.h"
#include "WeirlineYard.generated.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UTexture2D;
class UWeirlineAcoustics;

UCLASS()
class AWeirlineYard : public AActor
{
    GENERATED_BODY()

public:
    AWeirlineYard();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void Footfall(const FVector& At, bool bLoaded, bool bLeft) const;
    bool HasArt() const { return Parcel != nullptr; }
    UTexture2D* Image(Weirline::Sheet Id) const;
    UProceduralMeshComponent* Outfit(AActor* Runner) const;
    void Animate(UProceduralMeshComponent* Model, Weirline::Pose Legs, Weirline::Pose Body) const;

private:
    void Bound(FVector At, FVector Size, double Heading = 0);
    bool OpenWorkshop();

    UPROPERTY()
    TObjectPtr<UWeirlineAcoustics> Ambience;

    UPROPERTY()
    TArray<TObjectPtr<UTexture2D>> Sheets;

    UPROPERTY()
    TArray<TObjectPtr<UMaterialInstanceDynamic>> Paint;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Parcel;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Beacon;

    UPROPERTY()
    TArray<TObjectPtr<UProceduralMeshComponent>> Halos;
};

UCLASS()
class AWeirlineHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
};
