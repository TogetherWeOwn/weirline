#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Rules/ReachMenu.h"
#include "Rules/ReachMotion.h"
#include "ReachHUD.generated.h"

class AReachController;
class AReachStage;
class UReachAudio;
class UTexture2D;
struct FReachHit
{
    float X,Y,W,H;
    int32 Row;
    int32 Element;
};
struct FReachDraw
{
    float Y;
    int32 Group,Index;
};
enum class EReachInk : uint8 { Surface, Hall, Vault, Span, Banks, Buildings, Cast, Items, Type, Light, Headland, Rangers, Littoral, Soundings, Glacier, Foundry, Frostkin, Faces, Plates, Cargo, Tollwater, Port, Tollfolk, DockChart, DockGear, DockFolk, Count };

UCLASS()
class AReachHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void PrepareView(float Seconds);
    bool Pick(bool bAlt,bool bHover);
    Weirline::Reach::Vec MouseAim(float X,float Y) const;
    void ReportSound() const;
    bool Ready() const { return bLoaded && LastZone>=0; }
private:
    UPROPERTY()
    TArray<TObjectPtr<UTexture2D>> Atlas;
    UPROPERTY()
    TObjectPtr<UReachAudio> Sound;
    UPROPERTY()
    TObjectPtr<AReachStage> Stage;
    TArray<uint8> Advances;
    TArray<FReachHit> Hits;
    TArray<FReachDraw> Depth;
    TWeakObjectPtr<AReachController> Operator;
    const Weirline::Reach::Runner* Walker=nullptr;
    const Weirline::Reach::State* Snapshot=nullptr;
    const Weirline::Reach::Land* Land=nullptr;
    Weirline::Reach::Motion Visuals;
    Weirline::Reach::Vec Center{};
    float W=0,H=0,K=1,PPM=32,Now=0,Sky=1;
    float AnchorX=0,AnchorY=0;
    int32 MySeat=-1;
    int32 LastZone=-1;
    float ViewWidth=1;
    int32 LastMark=-2;
    int32 LastRoute=-300;
    bool bLoaded=false;
    FString Problem;
    TArray<Weirline::Reach::Vec> Route;
    void LoadAtlas();
    void Place(Weirline::Reach::Vec V,float& X,float& Y) const;
    void World();
    EReachInk Terrain() const;
    void Ground();
    void Tides();
    void TramRails();
    void Squalls();
    void Snow();
    void MountainHazards();
    void Sprites();
    void Weather();
    void Interface();
    void BossPanel(const Weirline::Reach::Duel& Fight,float X,float Y);
    void FloodChart(Weirline::Reach::Vec Low,float X,float Y,float Width,float Height,float Factor);
    void Compass(const Weirline::Reach::Route& Destination);
    void Guidance(const Weirline::Reach::Route& Destination);
    void Window();
    void Chart(const Weirline::Reach::Menu& Sheet,int32 Selected,float X,float Y,float Width,float Height);
    void Details(const Weirline::Reach::Row& Item,float X,float Y,float Width,float Height);
    void Avatar(Weirline::Reach::Vec V,Weirline::Reach::Vec Facing,int32 Type,float Size,
                float Stride,bool bWalk,bool bStrike,float Hit,bool bDown,EReachInk Sheet=EReachInk::Cast);
    void Container(int32 SiteId,float X,float Y,float Size);
    void FieldArt(int32 Id,Weirline::Reach::Vec V,float Size,float Alpha=1);
    void Glow(float X,float Y,float Radius,FLinearColor Tint,int32 Shape=0,float Squish=1);
    void Tile(EReachInk Which,int32 Id,float X,float Y,float Width,float Height,
              FLinearColor Tint=FLinearColor::White,float Yaw=0);
    void Fill(float X,float Y,float Width,float Height,FLinearColor Tint);
    void Stroke(float X,float Y,float U,float V,float Thickness,FLinearColor Tint);
    void Ring(float X,float Y,float Radius,float Squish,float Fraction,FLinearColor Tint,float Thick=1,int32 N=44);
    float Label(const FString& Value,float X,float Y,float Pixels,FLinearColor Tint,int32 Font=0,
                float Anchor=0,float Room=0,float Spacing=0);
    float Measure(const FString& Value,float Pixels,int32 Font=0,float Spacing=0) const;
    float Wrap(const FString& Value,float X,float Y,float Pixels,FLinearColor Tint,float Room,int32 Font=0);
    void PaneBox(float X,float Y,float Width,float Height,float Alpha=.94f);
    void Bar(float X,float Y,float Width,float Height,float Amount,FLinearColor Tint);
};
