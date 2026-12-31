#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/HUD.h"
#include "Rules/FieldKit.h"
#include "WeirlineMatch.h"
#include "WeirlineRound.h"
#include "WeirlineYard.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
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
    void See(const FCrossingEvent& Event);
    UTexture2D* Flashes() const;
    bool BarrelTip(const AWeirlineState& State, int32 SourceId, FVector& World) const;
    bool HasRound() const { return !RoomArt.IsEmpty(); }
    UTexture2D* Picture(FName Key) const { return RoomArt.FindRef(Key); }
    const FWardPage* Page(FName Key) const { return Pages.Find(Key); }
    void Sound(EWardCue Cue) const;
    UTexture2D* Gear() const { return Supplies; }
    struct FMark
    {
        FCrossingEvent Event;
        double Time;
    };
    const TArray<FMark>& Marks() const { return Recent; }
    bool HasArt() const { return Parcel != nullptr; }
    UTexture2D* Image(Weirline::Sheet Id) const;
    UProceduralMeshComponent* Outfit(AActor* Runner) const;
    void Animate(UProceduralMeshComponent* Model, Weirline::Pose Legs, Weirline::Pose Body, bool bCore) const;

private:
    bool OpenWorkshop();
    void LoadRound();
    bool LoadCargo(UMaterialInterface* Material);

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> CorePaint;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> LooseCore;

    uint8 LastVent = 0;
    int64 LastTransfer = 0;
    int32 LastRaw = 0;
    ECorePlace LastCase = ECorePlace::None;

    UPROPERTY()
    TMap<FName, TObjectPtr<UTexture2D>> RoomArt;
    TMap<FName, FWardPage> Pages;

    void LoadWatcher(UMaterialInterface* Material);
    void Sighted(const FWatchView& View);
    void LoadStation(UMaterialInterface* Material);
    void UpdateStation(const AWeirlineState& State);

    UPROPERTY()
    TObjectPtr<UTexture2D> Supplies;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Passenger;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Satchel;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Lines;
    int32 LastAidFrame = INDEX_NONE;
    int64 LastRelief = 0;
    double LastDrag = -1.;
    FVector TowDirection = FVector::ForwardVector;

    TArray<FMark> Recent;
    FIntPoint FacingPoint = FIntPoint(-950,0);
    int32 LastPose = -1;
    double FlinchEnd = 0;
    double KickEnd = 0;
    double LeaveAt = 0;

    UPROPERTY()
    TObjectPtr<UTexture2D> Reactions;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Sentinel;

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
    void DrawControls(const AWeirlineController& PC);
    void DrawRoutes(const AWeirlineController& PC);
    TOptional<FVector2D> DrawStickAim(const AWeirlineController& PC, float Scale);

private:
    void DrawReturn(const AWeirlineState& State, const AWeirlineController& PC, const AWeirlineYard& Yard, float Scale);
    static const TCHAR* LockerHint(const FDepotView& Box, int32 Id);
    void DrawSalvage(const FDepotView& Box, const AWeirlineController& PC, const AWeirlineYard& Yard);
    void DrawRound(const FWardView& Round, const AWeirlineController& PC, const AWeirlineYard& Yard);
    void Stencil(const AWeirlineYard& Yard, const FString& Text, float X, float Y, float Advance,
                 FLinearColor Color, bool bCenter = false);
    FString DrawCrossing(const AWeirlineState& State, const AWeirlineController& PC,
                         const AWeirlineYard& Yard, float Scale);

};
