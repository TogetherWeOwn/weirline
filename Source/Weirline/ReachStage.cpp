#include "ReachStage.h"

#include "Camera/CameraComponent.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace R=Weirline::Reach;
namespace
{
FString FieldPath(const FString& Key)
{
    return FPaths::ProjectDir()/TEXT("Local/Reach")/Key;
}

UTexture2D* Paint(const FString& Key,int32 Width,int32 Height)
{
    auto* Texture=FImageUtils::ImportFileAsTexture2D(FieldPath(Key+TEXT(".png")));
    if(!Texture || Texture->GetSizeX()!=Width || Texture->GetSizeY()!=Height)
    {
        UE_LOG(LogTemp,Error,TEXT("Weirline field texture failed %s, expected %dx%d"),*Key,Width,Height);
        return nullptr;
    }
    Texture->NeverStream=true;
    Texture->Filter=TF_Bilinear;
    Texture->SRGB=true;
    Texture->AddressX=Texture->AddressY=TA_Clamp;
    Texture->UpdateResource();
    return Texture;
}
}

bool FReachShape::Load(const FString& Name)
{
    TArray<uint8> Bytes;
    if(!FFileHelper::LoadFileToArray(Bytes,*FieldPath(Name+TEXT(".wlm"))) || Bytes.Num()<12) return false;
    int32 Header[3];
    FMemory::Memcpy(Header,Bytes.GetData(),12);
    const int32 N=Header[1],M=Header[2];
    if(Header[0]!=0x324D4C57 || N<3 || N>4000000 || M<=0 || M>6000000 || 12LL+12LL*(N+M)!=Bytes.Num()) return false;
    Vertices.SetNumUninitialized(N);
    for(int32 I=0;I<N;++I)
    {
        float Point[3];
        FMemory::Memcpy(Point,Bytes.GetData()+12*(I+1),12);
        Vertices[I]=FVector(Point[1]*100,Point[0]*100,Point[2]*100);
        if(Vertices[I].ContainsNaN() || Vertices[I].GetAbsMax()>40000) return false;
    }
    Index.SetNumUninitialized(3*M);
    FMemory::Memcpy(Index.GetData(),Bytes.GetData()+12*(N+1),12*M);
    for(int32 V:Index) if(V<0 || V>=N) return false;
    UE_LOG(LogTemp,Display,TEXT("Weirline model %s points=%d triangles=%d"),*Name,N,M);
    return true;
}

AReachStage::AReachStage()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(
        TEXT("/Engine/EngineMaterials/EmissiveTexturedMaterial.EmissiveTexturedMaterial"));
    Projection=Surface.Object;
    auto* Lens=GetCameraComponent();
    Lens->SetProjectionMode(ECameraProjectionMode::Orthographic);
    Lens->SetConstraintAspectRatio(false);
    Lens->bOverrideAspectRatioAxisConstraint=true;
    Lens->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
    Lens->SetAutoCalculateOrthoPlanes(false);
    Lens->SetUpdateOrthoPlanes(false);
    Lens->SetOrthoNearClipPlane(5);
    Lens->SetOrthoFarClipPlane(33000);
    Lens->PostProcessSettings.bOverride_VignetteIntensity=true;
    Lens->PostProcessSettings.VignetteIntensity=.236f;
    Lens->PostProcessSettings.bOverride_BloomIntensity=true;
    Lens->PostProcessSettings.BloomIntensity=.14f;
    Lens->PostProcessSettings.bOverride_AutoExposureBias=true;
    Lens->PostProcessSettings.AutoExposureBias=0;
}

UProceduralMeshComponent* AReachStage::CreateModel(UTexture2D* Texture)
{
    auto* Model=NewObject<UProceduralMeshComponent>(this);
    Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Model->SetGenerateOverlapEvents(false);
    Model->SetCastShadow(false);
    Model->SetVisibility(false);
    Model->RegisterComponent();
    Model->SetWorldLocation(FVector::ZeroVector);
    auto* Surface=UMaterialInstanceDynamic::Create(Projection,this);
    if(Texture) Surface->SetTextureParameterValue(TEXT("Texture"),Texture);
    Model->SetMaterial(0,Surface);
    return Model;
}

bool AReachStage::Open(UTexture2D* DeckMap,UTexture2D* GearMap)
{
    TArray<uint8> Data;
    if(!Projection || !FFileHelper::LoadFileToArray(Data,*FieldPath(TEXT("grip.bin"))) || Data.Num()!=int32(sizeof(Grip))) return false;
    FMemory::Memcpy(Grip,Data.GetData(),sizeof(Grip));
    for(auto& Frame:Grip)
        for(float Value:Frame)
            if(!FMath::IsFinite(Value) || FMath::Abs(Value)>2) return false;
    LightMaps.Add(Paint(TEXT("body"),4096,2560));
    LightMaps.Add(Paint(TEXT("held"),4096,8192));
    LightMaps.Add(GearMap);
    if(!LightMaps[0] || !LightMaps[1] || !GearMap) return false;
    FReachShape Crossing;
    if(!DeckMap || !Crossing.Load(TEXT("bridge"))) return false;
    Deck=CreateModel(DeckMap);
    TArray<FVector2D> UV;
    UV.Reserve(Crossing.Vertices.Num());
    for(const FVector& V:Crossing.Vertices)
        UV.Emplace(.5+V.Y/1850.,.5-(V.X*R::tilt+V.Z*R::rise-43.)/693.75);
    Deck->CreateMeshSection(0,Crossing.Vertices,Crossing.Index,{},UV,{},{},false);
    Terrain=CreateModel(nullptr);
    for(int32 I=0;I<R::CrewSize;++I)
    {
        Figures.Add(CreateModel(LightMaps[0]));
        Figures.Add(CreateModel(LightMaps[1]));
    }
    return true;
}

bool AReachStage::LoadBays()
{
    static constexpr const TCHAR* Keys[]={TEXT("wet-west"),TEXT("wet-east")};
    const auto Box=R::extent(R::Zone::Dock);
    const auto Hub=(Box.low+Box.high)*.5f;
    while(Water.Num()<int32(UE_ARRAY_COUNT(Keys)))
    {
        const int32 Slot=Water.Num();
        FReachShape Shape;
        if(!Shape.Load(Keys[Slot])) return false;
        UTexture2D* Light=Paint(Keys[Slot],1392,1008);
        if(!Light) return false;
        auto* Model=CreateModel(Light);
        TArray<FVector2D> UV;
        UV.Reserve(Shape.Vertices.Num());
        for(const auto& V:Shape.Vertices)
            UV.Emplace(.5+V.Y/2900.,.5-(V.X*R::tilt+(V.Z-23.)*R::rise)/2100.);
        Model->CreateMeshSection(0,Shape.Vertices,Shape.Index,{},UV,{},{},false);
        const auto Corner=R::bayCorner(Slot?R::Bay::East:R::Bay::West);
        const auto Middle=Corner+R::Vec{R::BaySide*.5f,R::BaySide*.5f};
        Model->SetWorldLocation(FVector((Hub.y-Middle.y)*100,(Middle.x-Hub.x)*100,0));
        Water.Add(Model);
    }
    return true;
}

bool AReachStage::ShowFixtures(const R::Land& Land,const R::State& Game,int32 Seat,R::Vec Hub)
{
    if(Fixtures.IsEmpty())
    {
        for(int32 I=0;I<int32(Land.sites.size());++I)
        {
            if(R::fixtureCell(Land,Game,Seat,I)<0) continue;
            auto& Object=Fixtures.AddDefaulted_GetRef();
            Object.Site=I;
            Object.Mesh=CreateModel(LightMaps[2]);
            const auto At=Land.sites[I].display;
            Object.Mesh->SetWorldLocation(FVector((Hub.y-At.y)*100,(At.x-Hub.x)*100,0)+FVector(-R::rise,0,R::tilt)*720.);
        }
    }
    for(auto& Object:Fixtures)
    {
        const int32 Cell=R::fixtureCell(Land,Game,Seat,Object.Site);
        if(Cell==Object.Cell) continue;
        if(Cell<8 || Cell>28) return false;
        auto* Shape=FixtureShapes.Find(Cell);
        if(!Shape)
        {
            FReachShape Fresh;
            if(!Fresh.Load(FString::Printf(TEXT("fixture-%02d"),Cell))) return false;
            Shape=&FixtureShapes.Add(Cell,MoveTemp(Fresh));
        }
        TArray<FVector2D> UV;
        UV.Reserve(Shape->Vertices.Num());
        for(const auto& V:Shape->Vertices)
        {
            const auto P=R::fixtureLight(float(V.Y*.01),float(V.X*.01),float(V.Z*.01),Cell);
            if(FMath::FloorToInt(P.x*8)!=Cell%8 || FMath::FloorToInt(P.y*4)!=Cell/8) return false;
            UV.Emplace(P.x,P.y);
        }
        Object.Mesh->SetWorldScale3D(FVector(R::fixtureWidth(Cell)));
        Object.Mesh->CreateMeshSection(0,Shape->Vertices,Shape->Index,{},UV,{},{},false);
        Object.Mesh->SetVisibility(true);
        UE_LOG(LogTemp,Display,TEXT("Weirline dock model site=%d cell=%d"),Object.Site,Cell);
        Object.Cell=Cell;
    }
    return true;
}

bool AReachStage::Travel(R::Zone Area)
{
    const int32 Id=int32(Area);
    if(Id==Current) return true;
    static constexpr const TCHAR* Names[]={TEXT("surface"),TEXT("hall"),TEXT("vault"),TEXT("headland"),TEXT("glacier"),TEXT("tollwater"),TEXT("dock")};
    static_assert(UE_ARRAY_COUNT(Names)==int(R::Zone::Dock)+1);
    if(Area==R::Zone::Dock && !LoadBays()) return false;
    if(Id<0 || Id>=int32(UE_ARRAY_COUNT(Names))) return false;
    const FString Name=Names[Id];
    const R::Fence Bounds=R::extent(Area);
    const auto Span=Bounds.high-Bounds.low;
    const int32 Width=FMath::RoundToInt(Span.x*48.f);
    const int32 Height=FMath::RoundToInt(Span.y*R::tilt*48.f);
    FReachShape Shape;
    if(!Shape.Load(Name)) return false;
    GroundMap=Paint(Name,Width,Height);
    if(!GroundMap) return false;
    TArray<FVector2D> UV;
    UV.Reserve(Shape.Vertices.Num());
    for(const FVector& V:Shape.Vertices)
        UV.Emplace(.5+V.Y*.48/Width,.5-(V.X*R::tilt+V.Z*R::rise)*.48/Height);
    CastChecked<UMaterialInstanceDynamic>(Terrain->GetMaterial(0))->SetTextureParameterValue(TEXT("Texture"),GroundMap);
    Terrain->CreateMeshSection(0,Shape.Vertices,Shape.Index,{},UV,{},{},false);
    Terrain->SetVisibility(true);
    for(auto& Object:Fixtures) Object.Mesh->SetVisibility(Area==R::Zone::Dock);
    Current=Id;
    UE_LOG(LogTemp,Display,TEXT("Weirline landscape %s at %dx%d"),*Name,Width,Height);
    return true;
}

bool AReachStage::Fit(UProceduralMeshComponent* Mesh,int32 Model,int32 Cell,bool bTool,int32 Step)
{
    const int32 Key=Model+(bTool?20:0);
    FReachShape* Shape=Library.Find(Key);
    if(!Shape)
    {
        FReachShape Fresh;
        const FString Name=FString::Printf(TEXT("%s%02d"),bTool?TEXT("held"):TEXT("body"),Model);
        if(!Fresh.Load(Name)) return false;
        Shape=&Library.Add(Key,MoveTemp(Fresh));
    }
    const double Angle=R::projectionAngle(Cell);
    const double C=FMath::Cos(Angle),S=FMath::Sin(Angle);
    TArray<FVector> Posed;
    TArray<FVector2D> UV;
    UV.Reserve(Shape->Vertices.Num());
    if(bTool) Posed.Reserve(Shape->Vertices.Num());
    for(const FVector& P:Shape->Vertices)
    {
        const auto Point=R::modelLight(float((C*P.Y-S*P.X)*.01),float((S*P.Y+C*P.X)*.01),float(P.Z*.01),Cell,bTool?32:10);
        UV.Emplace(Point.x,Point.y);
        if(bTool)
        {
            auto Row=[&](int32 J)
            {
                const auto* G=Grip[Step]+J*4;
                return G[0]*P.Y+G[1]*P.X+G[2]*P.Z+100*G[3];
            };
            Posed.Emplace(Row(1),Row(0),Row(2));
        }
    }
    Mesh->CreateMeshSection(0,bTool?Posed:Shape->Vertices,Shape->Index,{},UV,{},{},false);
    return true;
}

bool AReachStage::Show(int32 Slot,const R::Appearance& Kit)
{
    FCostume& Old=Last[Slot];
    if(Kit.bodyLight()!=Old.Body)
    {
        if(!Fit(Figures[Slot*2],Kit.body(),Kit.bodyLight(),false,Kit.step)) return false;
        Old.Body=Kit.bodyLight();
    }
    if(Old.Tool!=Kit.gunLight() || Old.Step!=Kit.step)
    {
        if(!Fit(Figures[Slot*2+1],Kit.gun,Kit.gunLight(),true,Kit.step)) return false;
        Old.Step=Kit.step;
        Old.Tool=Kit.gunLight();
    }
    return true;
}

bool AReachStage::Showing(int32 Slot) const
{
    return Figures.IsValidIndex(Slot*2) && Figures[Slot*2]->IsVisible();
}

bool AReachStage::Follow(const R::Land& Land,const R::State& Game,const R::Motion& Actors,
                         int32 OwnerIndex,R::Vec Center,float Width,float Height)
{
    const auto Area=R::zone(Game.crew[OwnerIndex].at);
    if(!Travel(Area)) return false;
    const R::Fence Limits=R::extent(Area);
    const R::Vec Hub=(Limits.low+Limits.high)*.5f;
    if(Area==R::Zone::Dock && !ShowFixtures(Land,Game,OwnerIndex,Hub)) return false;
    const FVector TowardsEye(-R::rise,0,R::tilt);
    for(int32 I=0;I<Water.Num();++I)
        Water[I]->SetVisibility(Area==R::Zone::Dock && Game.camp.rig.drained!=(I?R::Bay::East:R::Bay::West));
    Deck->SetVisibility(Area==R::Zone::Lowlands && Game.camp.has(R::Winch));
    if(Deck->IsVisible())
        Deck->SetWorldLocation(FVector((Hub.y-84)*100,(80-Hub.x)*100,0)+TowardsEye*175);
    const FVector Target((Hub.y-Center.y+.016f*Height/R::tilt)*100,(Center.x-Hub.x)*100,0);
    GetCameraComponent()->SetOrthoWidth(Width*100);
    SetActorLocationAndRotation(Target+TowardsEye*15000,(-TowardsEye).Rotation());
    for(int32 I=0;I<R::CrewSize;++I)
    {
        const R::Runner& P=Game.crew[I];
        const auto At=Actors.crew(I);
        const bool bDraw=At && P.here && P.hp>0 && P.rescuer<0 && R::zone(*At)==Area;
        if(!bDraw)
        {
            Figures[2*I]->SetVisibility(false);
            Figures[2*I+1]->SetVisibility(false);
            continue;
        }
        const R::Appearance Kit=R::appearance(Game.camp,P);
        if(!Show(I,Kit)) return false;
        const FVector Site((Hub.y-At->y)*100,(At->x-Hub.x)*100,3);
        const float Facing=FMath::RadiansToDegrees(FMath::Atan2(P.aim.y,P.aim.x));
        for(int32 J=0;J<2;++J)
        {
            auto* Mesh=Figures[2*I+J].Get();
            Mesh->SetWorldLocationAndRotation(Site+TowardsEye*1720,FRotator(0,Facing,0));
            Mesh->SetVisibility(true);
        }
    }
    return true;
}
