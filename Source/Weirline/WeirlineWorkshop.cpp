#include "WeirlineYard.h"

#include "WeirlineAcoustics.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Rules/WeirlineSite.h"
#include "Rules/BarrelSockets.h"
#include "WeirlinePlayer.h"
#include "WeirlineRoutes.h"

namespace
{
using Weirline::Sheet;
constexpr double Tilt = Weirline::Foreshortening;
constexpr double Lift = Weirline::Rise;
const FVector TowardEye(-Lift, 0, Tilt);

UTexture2D* Upload(const Weirline::Bitmap& Source, bool bHardEdges)
{
    const TConstArrayView64<uint8> Pixels(Source.Bgra.data(), int64(Source.Bgra.size()));
    auto* Texture = UTexture2D::CreateTransient(int32(Source.Width), int32(Source.Height),
                                                PF_B8G8R8A8, NAME_None, Pixels);
    if (Texture)
    {
        Texture->SRGB = true;
        Texture->NeverStream = true;
        Texture->Filter = bHardEdges ? TF_Nearest : TF_Bilinear;
        Texture->AddressX = TA_Clamp;
        Texture->AddressY = TA_Clamp;
        Texture->UpdateResource();
    }
    return Texture;
}

UMaterialInstanceDynamic* ApplyInk(UObject* Outer, UMaterialInterface* Base, UTexture2D* Texture)
{
    auto* Instance = UMaterialInstanceDynamic::Create(Base, Outer);
    Instance->SetTextureParameterValue(TEXT("SpriteTexture"), Texture);
    return Instance;
}

UProceduralMeshComponent* ModelFor(AActor* Owner)
{
    auto* Mesh = NewObject<UProceduralMeshComponent>(Owner);
    Mesh->SetupAttachment(Owner->GetRootComponent());
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);
    return Mesh;
}

void Section(UProceduralMeshComponent* Model, int32 Index, UMaterialInterface* Material,
             const TArray<FVector>& Positions, const TArray<FVector2D>& UV,
             const TArray<FColor>& Colors = {})
{
    const TArray<int32> Faces = {0, 1, 2, 0, 2, 3};
    Model->CreateMeshSection(Index, Positions, Faces, {}, UV, Colors, {}, false);
    Model->SetMaterial(Index, Material);
}

void Layer(UProceduralMeshComponent* Model, const Weirline::Panel& Source, UMaterialInterface* Material)
{
    if (Source.Geometry.empty())
    {
        const double Extent = 3000. / Tilt;
        Section(Model, 0, Material,
            {{Extent,-3000,0}, {Extent,3000,0}, {-Extent,3000,0}, {-Extent,-3000,0}},
            {{0,0}, {1,0}, {1,1}, {0,1}});
        return;
    }
    const int32 Count = int32(Source.Geometry.size() / (3 * sizeof(float)));
    TArray<FVector> Positions;
    TArray<FVector2D> UV;
    TArray<int32> Indices;
    Positions.Reserve(Count);
    UV.Reserve(Count);
    Indices.Reserve(Count);
    for (int32 I = 0; I < Count; ++I)
    {
        float Point[3];
        FMemory::Memcpy(Point, Source.Geometry.data() + I * sizeof(Point), sizeof(Point));
        Positions.Emplace(100. * Point[1], 100. * Point[0], 100. * Point[2]);
        UV.Emplace((Point[0] - Source.Left) * Source.Density / Source.Texture.Width,
                   (Source.Top - Point[1] * Tilt - Point[2] * Lift) * Source.Density / Source.Texture.Height);
        Indices.Add(I);
    }
    Model->CreateMeshSection(0, Positions, Indices, {}, UV, {}, {}, false);
    Model->SetMaterial(0, Material);
}

TArray<FVector> Card(double Width, double Height, double Anchor, double Bias)
{
    const FVector Right(0, Width * .5, 0);
    const FVector Up(Tilt * Height, 0, Lift * Height);
    const FVector Top = Up * Anchor + TowardEye * Bias;
    return {Top - Right, Top + Right, Top + Right - Up, Top - Right - Up};
}

TArray<FVector> RunnerCard(int32 Layer)
{
    // Both layers meet at the waist. The leg sheet reserves 55 more units for the forward boot.
    const double Anchor = Layer == 1 ? 244. : 299.;
    return Card(201, 201, Anchor / 320., 18. + Layer);
}

bool OnCard(UProceduralMeshComponent* Model, int32 Layer, Weirline::Art::Socket Tip,
            bool bMirror, FVector& World)
{
    if (!IsValid(Model) || !Model->IsVisible()) return false;
    const auto* Face = Model->GetProcMeshSection(Layer);
    if (!Face || Face->ProcVertexBuffer.Num() != 4) return false;
    const auto& V = Face->ProcVertexBuffer;
    const auto& Corner = V[0].Position;
    const double U = double(Tip.X) / Weirline::Art::Span;
    const double T = double(Tip.Y) / Weirline::Art::Span;
    const auto P = Corner + (V[1].Position - Corner) * (bMirror ? 1.-U : U)
                           + (V[3].Position - Corner) * T;
    World = Model->GetComponentTransform().TransformPosition(P);
    return true;
}

TArray<FVector2D> Region(Weirline::Pose Pose, bool bCore = false)
{
    const double Left = (Pose.Frame + (Pose.Mirror ? 1 : 0)) / 18.;
    const double Right = (Pose.Frame + (Pose.Mirror ? 0 : 1)) / 18.;
    const double Row = bCore ? Pose.Row - 5 : Pose.Row;
    const double Rows = bCore ? 5. : 10.;
    const double Top = Row / Rows;
    const double Bottom = (Row + 1) / Rows;
    return {{Left,Top}, {Right,Top}, {Right,Bottom}, {Left,Bottom}};
}

void Shade(UProceduralMeshComponent* Mesh, UMaterialInterface* Material, double Span)
{
    const double R = Span / Tilt;
    Section(Mesh, 0, Material, {{R,-Span,0}, {R,Span,0}, {-R,Span,0}, {-R,-Span,0}},
            {{0,0}, {1,0}, {1,1}, {0,1}});
}
}

UTexture2D* AWeirlineYard::Image(Sheet Id) const
{
    return Sheets[int32(Id)];
}

bool AWeirlineYard::OpenWorkshop()
{
    const FString Location = FPaths::ProjectDir() / TEXT("Local/Intake/Intake.wlp");
    const int64 Count = IFileManager::Get().FileSize(*Location);
    TArray<uint8> File;
    if (Count <= 0 || Count > int64(Weirline::MaxKitBytes) ||
        !FFileHelper::LoadFileToArray(File, *Location) || Count != File.Num())
    {
        return false;
    }
    const auto Kit = Weirline::ReadFieldKit({File.GetData(), std::size_t(File.Num())});
    if (!Kit)
    {
        return false;
    }
    auto* Solid = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Paper2D/MaskedUnlitSpriteMaterial.MaskedUnlitSpriteMaterial"));
    auto* Soft = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Paper2D/TranslucentUnlitSpriteMaterial.TranslucentUnlitSpriteMaterial"));
    if (!Solid || !Soft)
    {
        return false;
    }
    for (const auto& Source : Kit->Sheets)
    {
        const auto Id = Sheet(Sheets.Num());
        UTexture2D* Asset = Upload(Source, Id == Sheet::Stencil);
        if (!Asset)
        {
            return false;
        }
        Sheets.Add(Asset);
        if (Id <= Sheet::Lens)
        {
            Paint.Add(ApplyInk(this, Id < Sheet::Shadow ? Solid : Soft, Asset));
        }
    }

    for (const auto& Source : Kit->Scene)
    {
        UTexture2D* Texture = Upload(Source.Texture, false);
        if (!Texture)
        {
            return false;
        }
        auto* LayerMesh = ModelFor(this);
        Layer(LayerMesh, Source, ApplyInk(this, Solid, Texture));
        LayerMesh->RegisterComponent();
    }

    if (Weirline::Local::WithLookout(*GetWorld()))
    {
        LoadWatcher(Solid);
        LoadRound();
        const bool bReturn = Weirline::Local::Returning(*GetWorld());
        if (bReturn && (!HasRound() || !LoadCargo(Solid)))
        {
            UE_LOG(LogTemp,Error,TEXT("WL return trip requires the clinic and cargo kit."));
            return false;
        }
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("WLStation"))) LoadStation(Solid);
    const TArray<FVector2D> Full = {{0,0}, {1,0}, {1,1}, {0,1}};
    for (const auto& Lamp : Kit->Lamps)
    {
        auto* Halo = ModelFor(this);
        const double Span = FMath::Clamp(Lamp.Radius * 110., 265., 490.);
        const auto Tone = FLinearColor(FMath::Min(1.f,Lamp.Red), Lamp.Green * .69f, Lamp.Blue * .46f, .43f);
        const FColor Color = Tone.ToFColor(false);
        Section(Halo, 0, Paint[int32(Sheet::Halo)], Card(Span, Span, .5, 16.), Full, {Color,Color,Color,Color});
        Halo->SetRelativeLocation({Lamp.North * 100. + 8.2, Lamp.East * 100., Lamp.Height * 100. + 14.2});
        Halo->SetTranslucentSortPriority(2);
        Halo->RegisterComponent();
        Halos.Add(Halo);
    }
    Beacon = ModelFor(this);
    Section(Beacon, 0, Paint[int32(Sheet::Lens)], Card(96, 25, .5, 3), Full);
    Section(Beacon, 1, Paint[int32(Sheet::Halo)], Card(325, 325, .5, 7), Full,
            TArray<FColor>({FColor(44,245,140),FColor(44,245,140),FColor(44,245,140),FColor(44,245,140)}));
    Beacon->SetRelativeLocation({1115, 0, 211});
    Beacon->SetVisibility(false);
    Beacon->RegisterComponent();

    Parcel = ModelFor(this);
    Shade(Parcel, Paint[int32(Sheet::Shadow)], 86.);
    Section(Parcel, 1, Paint[int32(Sheet::Motor)], Card(102.3, 102.3, .809, 18.), Full);
    Parcel->SetVisibility(false);
    Parcel->RegisterComponent();
    UE_LOG(LogTemp, Display, TEXT("WL art layout=%08x layers=%d lamps=%d bytes=%d"),
        Weirline::SiteLayout, int32(Kit->Scene.size()), Halos.Num(), File.Num());
    return true;
}

UProceduralMeshComponent* AWeirlineYard::Outfit(AActor* Runner) const
{
    auto* Model = ModelFor(Runner);
    Model->SetAbsolute(false, true, false);
    Model->SetRelativeLocation(FVector(0, 0, -82));
    Shade(Model, Paint[int32(Sheet::Shadow)], 96.);
    for (int32 I = 1; I <= 2; ++I)
    {
        Section(Model, I, Paint[I-1], RunnerCard(I), Region({4,0,false}));
    }
    Model->RegisterComponent();
    return Model;
}

bool AWeirlineYard::LoadCargo(UMaterialInterface* Material)
{
    const auto Read = [](const TCHAR* Name, int32 Width, int32 Height) -> UTexture2D*
    {
        const FString Path = FPaths::ProjectDir() / TEXT("Local/Round/Cargo") / Name;
        const int64 Bytes = IFileManager::Get().FileSize(*Path);
        TArray<uint8> Data;
        if (Bytes < 33 || Bytes > int64(Width)*Height*5 ||
            !FFileHelper::LoadFileToArray(Data,*Path) || Data.Num() != Bytes) return nullptr;
        const uint8 Header[] = {
            137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,
            0,0,uint8(Width>>8),uint8(Width),0,0,uint8(Height>>8),uint8(Height),8,6,0,0,0
        };
        if (FMemory::Memcmp(Data.GetData(),Header,sizeof(Header))) return nullptr;
        auto* ArtTexture = FImageUtils::ImportBufferAsTexture2D(Data);
        if (!ArtTexture || ArtTexture->GetSizeX() != Width || ArtTexture->GetSizeY() != Height) return nullptr;
        ArtTexture->AddressX = TA_Clamp;
        ArtTexture->AddressY = TA_Clamp;
        ArtTexture->Filter = TF_Bilinear;
        ArtTexture->UpdateResource();
        return ArtTexture;
    };
    auto* Hands = Read(TEXT("Haul.png"),3456,960);
    auto* Loose = Read(TEXT("Core.png"),192,192);
    if (!Hands || !Loose) return false;
    RoomArt.Add(FName(TEXT("core")),Loose);
    CorePaint = ApplyInk(this,Material,Hands);
    LooseCore = ModelFor(this);
    Shade(LooseCore,Paint[int32(Sheet::Shadow)],55.);
    Section(LooseCore,1,ApplyInk(this,Material,Loose),Card(78.,78.,.75,18.),
            {{0,0},{1,0},{1,1},{0,1}});
    LooseCore->SetVisibility(false);
    LooseCore->RegisterComponent();
    return true;
}

void AWeirlineYard::Animate(UProceduralMeshComponent* Model, Weirline::Pose Legs,
                            Weirline::Pose Body, bool bCore) const
{
    auto* Coat = bCore ? CorePaint.Get() : Paint[int32(Sheet::Coat)].Get();
    if (Model->GetMaterial(2) != Coat)
    {
        Model->SetMaterial(2,Coat);
        UE_LOG(LogTemp, Display, TEXT("WL carried core=%d"),int32(Model->GetMaterial(2) == CorePaint.Get()));
    }
    Model->UpdateMeshSection(1, RunnerCard(1), {}, Region(Legs), {}, {});
    Model->UpdateMeshSection(2, RunnerCard(2), {}, Region(Body,bCore), {}, {});
}

bool AWeirlineRunner::BarrelTip(FVector& World) const
{
    const auto [Row, Frame, Mirror] = LastBody;
    if (Row < 0 || Row >= 5 || Frame < 0 || Frame >= 18) return false;
    return OnCard(Outfit, 2, Weirline::Art::CourierTips[Row][Frame], Mirror, World);
}

bool AWeirlineYard::BarrelTip(const AWeirlineState& State, int32 SourceId, FVector& World) const
{
    if (SourceId == INDEX_NONE)
    {
        if (LastPose < 0 || LastPose >= 60) return false;
        const auto Tip = Weirline::Art::LookoutTips[LastPose / 12][(LastPose / 2) % 6];
        return OnCard(Sentinel, 1, Tip, (LastPose & 1) != 0, World);
    }
    for (const auto& Entry : State.PlayerArray)
    {
        if (!Entry || Entry->GetPlayerId() != SourceId) continue;
        const auto* Shooter = Cast<AWeirlineRunner>(Entry->GetPawn());
        return Shooter && Shooter->BarrelTip(World);
    }
    return false;
}

UTexture2D* AWeirlineYard::Flashes() const
{
    return Reactions;
}

void AWeirlineYard::LoadWatcher(UMaterialInterface* Material)
{
    using namespace Weirline::Crossing;
    const auto File = FPaths::ProjectDir() / TEXT("Local/Sluice/Sluice.wlx");
    const auto Bytes = IFileManager::Get().FileSize(*File);
    TArray<uint8> Bundle;
    if (Bytes < 1 || Bytes > int64(MaxTrialBytes) || !FFileHelper::LoadFileToArray(Bundle,*File) ||
        Bundle.Num() != Bytes) return;
    auto Kit = ReadLockKit({Bundle.GetData(), std::size_t(Bytes)});
    if (!Kit) return;
    auto* Figure = Upload(Kit->Watch, false);
    auto* Reaction = Upload(Kit->Sparks, false);
    if (!Figure || !Reaction) return;
    Reactions = Reaction;
    Ambience->Prime(MoveTemp(Kit->Clips));
    Sentinel = ModelFor(this);
    Shade(Sentinel, Paint[int32(Sheet::Shadow)], 94);
    Section(Sentinel, 1, ApplyInk(this, Material, Figure), Card(201,201,299./320.,18.),
        {{0,0},{1./6.,0},{1./6.,.2},{0,.2}});
    Sentinel->SetRelativeLocation(FVector(Lookout.X,Lookout.Y,0));
    Sentinel->SetVisibility(false);
    Sentinel->RegisterComponent();
    UE_LOG(LogTemp, Display, TEXT("WL sluice bytes=%d clips=%d"), Bundle.Num(), int32(SlotCount));
}

void AWeirlineYard::Sighted(const FWatchView& View)
{
    using Weirline::Crossing::Lookout;
    const double Now = GetWorld()->GetTimeSeconds();
    const bool bAway = View.Resolve == 0;
    if (bAway && (LeaveAt == 0 || Now >= LeaveAt))
    {
        Sentinel->SetVisibility(false);
        return;
    }
    Sentinel->SetVisibility(true);
    int32 Frame = Weirline::Stride(0,0,Now);
    if (View.Traveler != INDEX_NONE)
    {
        FacingPoint = View.Focus;
        Frame = 2;
    }
    if (Now < KickEnd) Frame = 3;
    if (Now < FlinchEnd) Frame = 4;
    if (bAway && Now >= FlinchEnd)
    {
        Frame = 5;
        const double T = FMath::Clamp((Now - FlinchEnd) / .64,0.,1.);
        Sentinel->SetRelativeLocation(FVector(Lookout.X + T*38, Lookout.Y + T*204, FMath::Abs(FMath::Sin(T*11.))*7));
        FacingPoint = FIntPoint(Lookout.X + 32, Lookout.Y + 330);
    }
    const auto Heading = FVector(FacingPoint.X-Lookout.X, FacingPoint.Y-Lookout.Y,0).Rotation().Yaw;
    const auto Pose = Weirline::Facing(Heading,Frame,false);
    const int32 Key = Pose.Row*12 + Frame*2 + int32(Pose.Mirror);
    if (Key == LastPose) return;
    LastPose = Key;
    const double L = (Frame + int32(Pose.Mirror)) / 6.;
    const double R = (Frame + int32(!Pose.Mirror)) / 6.;
    const double U = Pose.Row / 5.;
    const double D = U + .2;
    Sentinel->UpdateMeshSection(1, Card(201,201,299./320.,18.), {}, {{L,U},{R,U},{R,D},{L,D}}, {}, {});
}

namespace
{
constexpr int32 Links = 9;

TArray<FVector> Bridle(FVector From, FVector To, double Sag)
{
    TArray<FVector> Edges;
    Edges.Reserve(2*(Links+1));
    const FVector Perp = FVector::CrossProduct(To-From,TowardEye).GetSafeNormal()*2.2;
    for (int32 I=0; I<=Links; ++I)
    {
        const double U = double(I)/Links;
        const FVector Center = From+(To-From)*U-FVector(0,0,4.*Sag*U*(1.-U));
        Edges.Add(Center-Perp);
        Edges.Add(Center+Perp);
    }
    return Edges;
}

void FitLines(UProceduralMeshComponent& Lines, UMaterialInterface* Material)
{
    TArray<FVector2D> UV;
    TArray<int32> Indices;
    for (int32 I=0; I<=Links; ++I)
    {
        UV.Add({.09,0});
        UV.Add({.91,0});
        const int32 V = I*2;
        if (I<Links) Indices.Append({V,V+1,V+2,V+2,V+1,V+3});
    }
    for (int32 K=0; K<2; ++K)
    {
        Lines.CreateMeshSection(K,Bridle({0,0,0},{105,0,78},6.),Indices,{},UV,{},{},false);
        Lines.SetMaterial(K,Material);
    }
    Lines.SetVisibility(false);
    Lines.RegisterComponent();
}
}

void AWeirlineYard::LoadStation(UMaterialInterface* Material)
{
    using namespace Weirline::Recovery;
    const auto File = FPaths::ProjectDir() / TEXT("Local/Station/Station.wlr");
    const auto Bytes = IFileManager::Get().FileSize(*File);
    TArray<uint8> Bundle;
    if (Bytes != int64(StationBytes) || !FFileHelper::LoadFileToArray(Bundle,*File) ||
        Bundle.Num() != Bytes) return;
    auto Kit = ReadStation({Bundle.GetData(), std::size_t(Bytes)});
    if (!Kit) return;
    auto* Figure = Upload(Kit->Poses, false);
    auto* GearArt = Upload(Kit->Equipment, false);
    constexpr uint8 Edge[] = {17,26,32,255,41,108,151,255,83,168,218,255,22,32,44,255};
    auto* Rope = Upload({4,1,Edge},false);
    if (!Figure || !GearArt || !Rope) return;
    Supplies = GearArt;
    Lines = ModelFor(this);
    FitLines(*Lines,ApplyInk(this,Material,Rope));
    Ambience->PrimeStation(MoveTemp(Kit->Audio));
    Passenger = ModelFor(this);
    Shade(Passenger, Paint[int32(Sheet::Shadow)], 119.);
    Section(Passenger, 1, ApplyInk(this, Material, Figure), Card(240,240,.70,14.),
            {{0,0},{1./12.,0},{1./12.,.125},{0,.125}});
    Passenger->SetVisibility(false);
    Passenger->RegisterComponent();
    Satchel = ModelFor(this);
    Shade(Satchel, Paint[int32(Sheet::Shadow)], 37.);
    Section(Satchel, 1, ApplyInk(this, Material, GearArt), Card(76.,76.,.88,27.),
            {{0,0},{.25,0},{.25,1},{0,1}});
    Satchel->SetVisibility(false);
    Satchel->RegisterComponent();
    UE_LOG(LogTemp, Display, TEXT("WL stationkit bytes=%d clips=%d"), Bundle.Num(), int32(Takes));
}

void AWeirlineYard::UpdateStation(const AWeirlineState& State)
{
    using Weirline::Recovery::Intent;
    using Weirline::Recovery::Voice;
    const auto& V = State.Relief();
    const double Now = State.GetServerWorldTimeSeconds();
    const double Age = FMath::Max(0.,Now-V.ChangedAt);
    const auto FindCourier = [&State](int32 Id) -> const APawn*
    {
        if (Id != INDEX_NONE)
            for (const auto& Entry : State.PlayerArray)
                if (Entry && Entry->GetPlayerId() == Id) return Entry->GetPawn();
        return nullptr;
    };
    const APawn* Hauler = FindCourier(V.Tow);
    const APawn* Handler = FindCourier(V.Holder);
    Lines->SetVisibility(Hauler != nullptr);
    FVector Site(V.Site.X,V.Site.Y,0);
    if (Hauler)
    {
        const auto Spot = Hauler->GetActorLocation();
        const auto Velocity = Hauler->GetVelocity();
        const bool bMoving = Velocity.Size2D() > 25;
        if (bMoving)
        {
            const auto Heading = FMath::RInterpConstantTo(TowDirection.Rotation(),
                Velocity.GetSafeNormal2D().Rotation(), GetWorld()->GetDeltaSeconds(), 365.f);
            TowDirection = Heading.Vector();
        }
        Site = FVector(Spot.X,Spot.Y,0) - TowDirection*181.;
        for (int32 K=0; K<2; ++K)
        {
            const double Side = K == 0 ? -1. : 1.;
            const double Offset = 60.*(1.-FMath::Abs(TowDirection.Y));
            const FVector Pin = Site+FVector(38.*TowDirection.X,Side*Offset+88.*TowDirection.Y,37.+Side*19.*TowDirection.Y);
            const FVector Grip = Spot+FVector(0,Side*18.,-7.);
            Lines->UpdateMeshSection(K,Bridle(Pin,Grip,bMoving ? 7. : 23.),{},{},{},{});
        }
        if (Velocity.Size2D() > 25 && Now-LastDrag > 1.15)
        {
            LastDrag = Now;
            Ambience->PlayHelp(Voice::Tow, int64(Now), Site);
        }
    }
    const bool bInWard = V.Stage == ERescueStage::Returned;
    if (bInWard) Site += FVector(-32,108,0);
    const bool bWell = V.Stage == ERescueStage::Treated;
    if (bWell && V.LastAction == uint8(Intent::Admit)) Site += FVector(-32,108,0);
    int32 Row = FMath::Fmod(Now, 6.) < 2.4 ? 1 : 0;
    int32 Column = int32(FMath::Fmod(Now,1.2)*10.);
    if (V.Lost()) Row = 7;
    else if (V.Tow != INDEX_NONE) Row = 6;
    else if (bWell)
    {
        Row = Age < 1.2 ? 2 : Age < 2.4 ? 3 : 4;
        Column = int32(FMath::Fmod(Age,1.2)*10.);
    }
    Column = FMath::Clamp(Column,0,11);
    const int32 Cell = Row*12 + Column;
    Passenger->SetVisibility(!bWell || V.Patient == MAX_int32);
    Passenger->SetRelativeLocation(Site);
    if (Cell != LastAidFrame)
    {
        LastAidFrame = Cell;
        const double L = (Column*128+.5)/1536., R = (Column*128+127.5)/1536.;
        const double U = (Row*128+.5)/1024., D = (Row*128+127.5)/1024.;
        const double Anchor = Row == 4 ? .86 : Row == 3 ? .835 : Row == 2 ? .77 : .70;
        Passenger->UpdateMeshSection(1, Card(240,240,Anchor,14.), {}, {{L,U},{R,U},{R,D},{L,D}}, {}, {});
    }

    FVector BagPoint(V.BagSite.X,V.BagSite.Y,0);
    if (V.Bag == EPackPlace::Attached) BagPoint = Site + FVector(-52,bInWard ? -98 : 98,0);
    else if (V.Bag == EPackPlace::Held && Handler)
    {
        const FVector At = Handler->GetActorLocation();
        BagPoint = FVector(At.X-39.,At.Y+47.,55.);
    }
    Satchel->SetVisibility(V.Lost() && V.Bag != EPackPlace::Stored);
    Satchel->SetRelativeLocation(BagPoint);

    if (LastRelief && V.Revision != LastRelief && Age < 1.5)
    {
        switch (Intent(V.LastAction))
        {
        case Intent::Treat: Ambience->PlayHelp(Voice::Wrap,V.Revision,Site); break;
        case Intent::SetDown: Ambience->PlayHelp(Voice::Strip,V.Revision,V.Bag == EPackPlace::Ground ? BagPoint : Site); break;
        case Intent::Haul: Ambience->PlayHelp(Voice::Buckle,V.Revision,Site); break;
        case Intent::TakePack: Ambience->PlayHelp(Voice::Pouch,V.Revision,BagPoint); break;
        case Intent::Deposit: Ambience->PlayHelp(Voice::Buckle,V.Revision,BagPoint); break;
        case Intent::Admit: Ambience->PlayHelp(bWell ? Voice::Rise : Voice::Buckle,V.Revision,Site); break;
        default: break;
        }
    }
    LastRelief = V.Revision;
}
