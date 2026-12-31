#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "Rules/ReachAppearance.h"
#include "Rules/ReachMotion.h"
#include "ReachStage.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;
class UTexture2D;

struct FReachShape
{
    TArray<FVector> Vertices;
    TArray<int32> Index;
    bool Load(const FString& Name);
};

USTRUCT()
struct FReachFixture
{
    GENERATED_BODY()

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Mesh;
    int32 Site=-1;
    int32 Cell=-1;
};

UCLASS()
class AReachStage : public ACameraActor
{
    GENERATED_BODY()

public:
    AReachStage();
    bool Open(UTexture2D* DeckMap,UTexture2D* GearMap);
    bool Follow(const Weirline::Reach::Land& Land,const Weirline::Reach::State& Game,
                const Weirline::Reach::Motion& Actors,
                int32 OwnerIndex,Weirline::Reach::Vec Center,float Width,float Height);
    bool Showing(int32 Slot) const;

private:
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Projection;
    UPROPERTY()
    TArray<TObjectPtr<UProceduralMeshComponent>> Figures;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Terrain;
    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> Deck;
    UPROPERTY()
    TArray<TObjectPtr<UProceduralMeshComponent>> Water;
    UPROPERTY()
    TArray<TObjectPtr<UTexture2D>> LightMaps;
    UPROPERTY()
    TObjectPtr<UTexture2D> GroundMap;
    UPROPERTY()
    TArray<FReachFixture> Fixtures;
    TMap<int32,FReachShape> FixtureShapes;
    struct FCostume
    {
        int32 Body=-1, Tool=-1, Step=-1;
    };
    FCostume Last[Weirline::Reach::CrewSize];
    TMap<int32,FReachShape> Library;
    float Grip[5][12]{};
    int32 Current=-1;
    UProceduralMeshComponent* CreateModel(UTexture2D* Paint);
    bool LoadBays();
    bool ShowFixtures(const Weirline::Reach::Land& Land,const Weirline::Reach::State& Game,
                      int32 Seat,Weirline::Reach::Vec Hub);
    bool Travel(Weirline::Reach::Zone Area);
    bool Show(int32 Slot,const Weirline::Reach::Appearance& Kit);
    bool Fit(UProceduralMeshComponent* Mesh,int32 Model,int32 Cell,bool bTool,int32 Step);
};
