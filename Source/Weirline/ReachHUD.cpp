#include "ReachHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ReachAudio.h"
#include "ReachStage.h"
#include "Engine/World.h"
#include "ReachMode.h"
#include "Rules/ReachView.h"
#include "ReachPalette.h"

namespace R=Weirline::Reach;
using namespace ReachPalette;

void AReachHUD::BeginPlay()
{
    Super::BeginPlay();
    Operator=Cast<AReachController>(GetOwningPlayerController());
    if(!Operator.IsValid()) return;
    Land=&Operator->LocalLand;
    LoadAtlas();
    if(!bLoaded) return;
    Stage=GetWorld()->SpawnActor<AReachStage>();
    if(!Stage || !Stage->Open(Atlas[int32(EReachInk::Span)]))
    {
        bLoaded=false;
        Problem=TEXT("Check the installed crew models and lighting.");
        UE_LOG(LogTemp,Error,TEXT("Weirline stage failed to open"));
    }
}
void AReachHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if(IsValid(Stage)) Stage->Destroy();
    Super::EndPlay(Reason);
}
void AReachHUD::ReportSound() const
{
    if(Sound) Sound->Report();
}
void AReachHUD::LoadAtlas()
{
    const FString Root=FPaths::ProjectDir()/TEXT("Local/Reach");
    struct Layer {const TCHAR* Name;int32 Width,Height;};
    const Layer ImagesToLoad[]={
        {TEXT("chart-surface"),1920,1440},{TEXT("chart-hall"),768,768},{TEXT("chart-vault"),768,768},
        {TEXT("bridge"),1280,480},{TEXT("banks"),4096,3072},{TEXT("structures"),4608,3072},
        {TEXT("cast"),3840,4608},{TEXT("goods"),4096,4096},{TEXT("type"),1920,2160},{TEXT("ink"),2048,2048},
        {TEXT("chart-headland"),1536,1152},{TEXT("rangers"),3840,6144},
        {TEXT("littoral"),3840,1536},{TEXT("soundings"),4096,3072},
        {TEXT("chart-glacier"),1728,1344},{TEXT("foundry"),4096,3072},{TEXT("frostkin"),3840,1536},
        {TEXT("faces"),2048,1536},{TEXT("plates"),4096,2048},{TEXT("cargo"),4096,4096},
        {TEXT("chart-tollwater"),1536,1152},{TEXT("port"),4096,2048},{TEXT("tollfolk"),3840,1536},
        {TEXT("chart-dock"),1152,960},{TEXT("dockgear"),4096,2048},{TEXT("dockfolk"),3840,1536}};
    static_assert(UE_ARRAY_COUNT(ImagesToLoad)==int(EReachInk::Count));
    for(auto Item:ImagesToLoad)
    {
        const auto Name=Root/(FString(Item.Name)+TEXT(".png"));
        UTexture2D* T=FImageUtils::ImportFileAsTexture2D(Name);
        if(!T || T->GetSizeX()!=Item.Width || T->GetSizeY()!=Item.Height)
        {
            Problem=FString::Printf(TEXT("Check the installed %s layer."),Item.Name);
            UE_LOG(LogTemp,Error,TEXT("Reach art error %s"),*Problem);
            return;
        }
        Atlas.Add(T);
        T->Filter=TF_Bilinear;
        T->NeverStream=true;
        T->SRGB=true;
        T->AddressX=TA_Clamp;
        T->AddressY=TA_Clamp;
        T->UpdateResource();
    }
    if(!FFileHelper::LoadFileToArray(Advances,*(Root/TEXT("advances.bin"))) || Advances.Num()!=576)
    {
        Problem=TEXT("Letter spacing table missing.");
        UE_LOG(LogTemp,Error,TEXT("Reach label table missing"));
        return;
    }
    Sound=NewObject<UReachAudio>(this);
    Sound->RegisterComponent();
    if(!Sound->Open(Root))
    {
        Problem=TEXT("Check the installed field recordings.");
        UE_LOG(LogTemp,Error,TEXT("Reach audio incomplete"));
        return;
    }
    bLoaded=true;
    UE_LOG(LogTemp,Display,TEXT("Reach artwork loaded layers=%d audio=%d"),Atlas.Num(),Sound->ClipCount());
}
void AReachHUD::Fill(float X,float Y,float Width,float Height,FLinearColor Tint)
{
    if(Width>0 && Height>0) DrawRect(Tint,X*K,Y*K,Width*K,Height*K);
}
void AReachHUD::Stroke(float X,float Y,float U,float V,float Thickness,FLinearColor Tint)
{
    DrawLine(X*K,Y*K,U*K,V*K,Tint,FMath::Max(1.f,Thickness*K));
}
void AReachHUD::Ring(float X,float Y,float Radius,float Squish,float Fraction,FLinearColor Tint,float Thick,int32 N)
{
    float A=X,B=Y-Squish*Radius;
    for(int32 I=1;I<=N;++I)
    {
        float Q=2.f*PI*FMath::Clamp(Fraction,0.f,1.f)*I/N;
        float C=X+Radius*FMath::Sin(Q),D=Y-Squish*Radius*FMath::Cos(Q);
        Stroke(A,B,C,D,Thick,Tint);
        A=C;B=D;
    }
}
void AReachHUD::Tile(EReachInk Which,int32 Id,float X,float Y,float Width,float Height,FLinearColor Tint,float Yaw)
{
    if(X>W || Y>H || X+Width<0 || Y+Height<0 || Tint.A<=0) return;
    if(Which==EReachInk::Items && Id>=R::Carbine && Id<=R::Longshot && Walker && Snapshot)
    {
        Id=R::weaponModel(Snapshot->camp,*Walker,Id);
        Which=EReachInk::Plates;
        Y+=Height*.25f;
        Height*=.5f;
    }
    if(Which==EReachInk::Items && Id>=R::Cam)
    {
        Id-=R::Cam;
        Which=EReachInk::DockGear;
    }
    else if(Which==EReachInk::Items && Id>=R::FreightSeal)
    {
        Id-=R::FreightSeal;
        Which=EReachInk::Port;
    }
    if(Which==EReachInk::Cargo && Id>=80)
    {
        Id=8+Id-80;
        Which=EReachInk::DockGear;
    }
    else if(Which==EReachInk::Cargo && Id>=64)
    {
        Id=8+Id-64;
        Which=EReachInk::Port;
    }
    int32 Nx=1,Ny=1;
    switch(Which)
    {
    case EReachInk::Cast:Nx=20;Ny=24;break;
    case EReachInk::Frostkin:case EReachInk::Littoral:case EReachInk::Tollfolk:case EReachInk::DockFolk:Nx=20;Ny=8;break;
    case EReachInk::Port:case EReachInk::DockGear:Nx=8;Ny=4;break;
    case EReachInk::Rangers:Nx=20;Ny=32;break;
    case EReachInk::Foundry:case EReachInk::Soundings:case EReachInk::Banks:Nx=8;Ny=6;break;
    case EReachInk::Buildings:Nx=6;Ny=4;break;
    case EReachInk::Faces:Nx=4;Ny=3;break;
    case EReachInk::Items:case EReachInk::Plates:case EReachInk::Cargo:Nx=8;Ny=8;break;
    case EReachInk::Light:Nx=4;Ny=4;break;
    default:break;
    }
    DrawTexture(Atlas[int32(Which)],X*K,Y*K,Width*K,Height*K,float(Id%Nx)/Nx,float(Id/Nx)/Ny,
        1.f/Nx,1.f/Ny,Tint,BLEND_Translucent,1,false,Yaw,FVector2D(.5,.5));
}
void AReachHUD::Glow(float X,float Y,float Radius,FLinearColor Tint,int32 Shape,float Squish)
{
    Tile(EReachInk::Light,Shape,X-Radius,Y-Radius*Squish,Radius*2,Radius*Squish*2,Tint);
}
float AReachHUD::Measure(const FString& Value,float Pixels,int32 Font,float Spacing) const
{
    float Length=0;
    for(TCHAR Ch:Value)
    {
        const int32 At=(Font*96+FMath::Clamp(int32(Ch)-32,0,95))*2;
        Length+=(Advances[At]+256*Advances[At+1])*(Pixels/672.f)+Spacing;
    }
    return FMath::Max(0.f,Length-Spacing);
}
float AReachHUD::Label(const FString& Value,float X,float Y,float Pixels,FLinearColor Tint,int32 Font,
                       float Anchor,float Room,float Spacing)
{
    float Width=Measure(Value,Pixels,Font,Spacing);
    if(Room>0 && Width>Room)
    {
        Pixels*=Room/Width;
        Spacing*=Room/Width;
        Width=Room;
    }
    const float Factor=Pixels/42.f;
    float At=X-Width*Anchor;
    UTexture2D* Texture=Atlas[int32(EReachInk::Type)];
    for(TCHAR Ch:Value)
    {
        const int32 Id=Font*96+FMath::Clamp(int32(Ch)-32,0,95);
        if(Ch!=TEXT(' '))
            DrawTexture(Texture,FMath::RoundToFloat((At-5*Factor)*K),FMath::RoundToFloat((Y-10*Factor)*K),
                Factor*60*K,Factor*60*K,(Id%16)/16.f,(Id/16)/18.f,1.f/16,1.f/18,Tint,BLEND_Translucent);
        At+=(Advances[Id*2]+256*Advances[Id*2+1])*(Pixels/672.f)+Spacing;
    }
    return Width;
}
float AReachHUD::Wrap(const FString& Value,float X,float Y,float Pixels,FLinearColor Tint,float Room,int32 Font)
{
    TArray<FString> Parts;
    Value.ParseIntoArrayWS(Parts);
    FString Line;
    for(const FString& Word:Parts)
    {
        FString Test=Line.IsEmpty()?Word:Line+TEXT(" ")+Word;
        if(!Line.IsEmpty() && Measure(Test,Pixels,Font)>Room)
        {
            Label(Line,X,Y,Pixels,Tint,Font,0,Room);
            Y+=Pixels*1.35f;
            Line=Word;
        }
        else Line=MoveTemp(Test);
    }
    if(!Line.IsEmpty()) Label(Line,X,Y,Pixels,Tint,Font,0,Room);
    return Y+Pixels*1.35f;
}
void AReachHUD::PaneBox(float X,float Y,float Width,float Height,float Alpha)
{
    Fill(X+3,Y+5,Width,Height,Ink(0x020303,.42f));
    Fill(X,Y,Width,Height,Ink(0x111416,Alpha));
    Fill(X,Y,Width,1.3f,PaleLine);
    Fill(X,Y+Height-1,Width,1,Ink(0xA7A499,.22f));
}
void AReachHUD::Bar(float X,float Y,float Width,float Height,float Amount,FLinearColor Tint)
{
    Fill(X,Y,Width,Height,Ink(0x535550,.7f));
    Fill(X,Y,Width*FMath::Clamp(Amount,0.f,1.f),Height,Tint);
}
void AReachHUD::PrepareView(float Seconds)
{
    if(!bLoaded || !Operator.IsValid() || !Stage) return;
    Snapshot=Operator->Snapshot();
    Walker=Operator->Self();
    if(!Snapshot || !Walker)
    {
        Visuals.reset();
        LastZone=-1;
        return;
    }
    MySeat=Operator->Seat();
    int32 SX=0,SY=0;
    Operator->GetViewportSize(SX,SY);
    if(SX<=0 || SY<=0) return;
    Visuals.update(*Land,*Snapshot,MySeat,Seconds);
    K=FMath::Max(.1f,FMath::Min(SX/1440.f,SY/810.f));
    W=SX/K;
    H=SY/K;
    PPM=45.f*Operator->Scale*(Walker->focus?.85f:1.f);
    const int32 Area=int32(R::zone(Walker->at));
    const R::Vec Span{W/PPM,H/(PPM*R::tilt)};
    R::Framing Frame{Walker->aim*(Walker->focus?5.8f:1.55f)};
    for(int32 I=0;I<int32(Land->spawns.size());++I)
    {
        if(!R::boss(Land->spawns[I].type)) continue;
        const auto At=Visuals.threat(I);
        if(!At || R::zone(*At)!=R::zone(Walker->at)) continue;
        const auto State=Snapshot->threats[I].stance;
        if(State==R::Stance::Chase || State==R::Stance::Recover || State==R::Stance::Windup)
            Frame=R::frameDuel(Span,Frame.lead,*At-Walker->at);
        break;
    }
    ViewWidth=LastZone==Area?FMath::FInterpTo(ViewWidth,Frame.width,Seconds,6.f):Frame.width;
    PPM/=ViewWidth;
    const auto Goal=R::constrainCamera(R::extent(R::zone(Walker->at)),Span*ViewWidth,Walker->at,Walker->at+Frame.lead);
    const auto Gap=Goal-Center;
    if(LastZone!=Area || Gap.size()>11) Center=Goal;
    else Center=Center+Gap*FMath::Clamp(Seconds*13.f,.04f,1.f);
    if(!Stage->Follow(*Snapshot,Visuals,MySeat,Center,W/PPM,H/PPM))
    {
        Problem=TEXT("Check the installed landscape and equipment.");
        UE_LOG(LogTemp,Error,TEXT("Weirline stage load failed area=%d frame=%d"),Area,Snapshot->frame);
        bLoaded=false;
        return;
    }
    LastZone=Area;
    if(Operator->GetViewTarget()!=Stage.Get()) Operator->SetViewTarget(Stage.Get());
    Place(Walker->at,AnchorX,AnchorY);
    AnchorY-=PPM*.85f;
}

void AReachHUD::DrawHUD()
{
    Super::DrawHUD();
    if(!Canvas || !Operator.IsValid()) return;
    Snapshot=Operator->Snapshot();
    Walker=Operator->Self();
    if(!Snapshot || !Walker || !Ready() || LastZone!=int32(R::zone(Walker->at)))
    {
        DrawRect(Ink(0x121618),0,0,float(Canvas->SizeX),float(Canvas->SizeY));
        DrawText(Problem.IsEmpty()?TEXT("WEIRLINE    /    Opening the canal..."):Problem,Milk,48,48,nullptr,1.6f);
        return;
    }
    Now=Snapshot->frame*R::Tick;
    Sky=R::sunlight(Snapshot->time,Snapshot->camp.day);
    Hits.Reset();
    Sound->Listen(*Snapshot,*Land,MySeat,Operator->bSilence);
    World();
    Interface();
    if(Walker->panel!=R::Page::Field) Window();
}
R::Vec AReachHUD::MouseAim(float X,float Y) const
{
    if(K<=0 || !Walker) return {1,0};
    R::Vec D{X/K-AnchorX,(Y/K-AnchorY)/.72f};
    return D.size()>5.f?D.unit():R::Vec{};
}
void AReachHUD::Place(R::Vec V,float& X,float& Y) const
{
    X=W*.5f+(V.x-Center.x)*PPM;
    Y=H*.516f+(V.y-Center.y)*PPM*.72f;
}
bool AReachHUD::Pick(bool bAlt,bool bHover)
{
    if(!Operator.IsValid()) return false;
    auto& PC=*Operator.Get();
    float X=PC.PointerX/K,Y=PC.PointerY/K;
    for(const auto& Box:Hits)
    {
        if(X<Box.X || X>Box.X+Box.W || Y<Box.Y || Y>Box.Y+Box.H) continue;
        if(!Box.Element)
        {
            if(PC.Choice!=Box.Row) PC.Confirm=-1;
            PC.Choice=Box.Row;
            if(!bHover) PC.Choose(int32(bAlt));
        }
        else if(!bHover)
        {
            if(Box.Element==1)
            {
                PC.Pane=Box.Row;
                PC.Choice=0;
                PC.Confirm=-1;
            }
            if(Box.Element==2) PC.Choose(Box.Row);
            if(Box.Element==3) PC.Send(R::Button::Close);
        }
        return true;
    }
    return false;
}
