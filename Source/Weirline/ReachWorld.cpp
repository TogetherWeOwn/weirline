#include "ReachHUD.h"

#include "ReachStage.h"
#include "Rules/ReachAppearance.h"
#include "ReachMode.h"
#include "ReachPalette.h"

namespace R=Weirline::Reach;
using namespace ReachPalette;

namespace
{
float ObjectWidth(int32 Id)
{
    constexpr float Widths[]={6,6,6,6,6,6,2,2,1.8f,1.7f,1,1,2,2,1,1,
        3,3,4,4,4,4,4,4,1.9f,1.7f,1.6f,2,2,2,2,1.55f,
        3.8f,2.4f,2.1f,2.45f,2.45f,3,2.55f,2.5f,4.7f,5,3,5,2.1f,5.5f,5,3};
    if(Id>=R::DockArt) return R::fixtureWidth(23+Id-R::DockArt);
    if(Id>=R::MarketArt) return Id==R::MarketArt+42?3.7f:2.9f;
    if(Id>=R::AlpineArt)
    {
        switch(Id-R::AlpineArt)
        {
        case 1:return 4.65f;
        case 4:case 28:return 4.25f;
        case 24:case 26:return 3.28f;
        case 42:case 46:return 3.2f;
        case 30:return 2.4f;
        default:return 2.65f;
        }
    }
    if(Id>=R::LittoralArt)
    {
        switch(Id-R::LittoralArt)
        {
        case 24:case 26:return 3.8f;
        case 30:return 2.45f;
        case 45:return 3.9f;
        case 46:return 3.15f;
        default:return 2.6f;
        }
    }
    return Widths[Id];
}
float Foot(int32 Id) {return Id<6?.79f:Id==40 || Id==41 || Id==43 || Id==13?.665f:.778f;}
}
EReachInk AReachHUD::Terrain() const
{
    switch(R::zone(Walker->at))
    {
    case R::Zone::Lowlands:return EReachInk::Surface;
    case R::Zone::Headland:return EReachInk::Headland;
    case R::Zone::Glacier:return EReachInk::Glacier;
    case R::Zone::Tollwater:return EReachInk::Tollwater;
    case R::Zone::Dock:return EReachInk::DockChart;
    case R::Zone::Condenser:return EReachInk::Hall;
    case R::Zone::PressureVault:return EReachInk::Vault;
    }
    return EReachInk::Surface;
}
void AReachHUD::TramRails()
{
    for(int32 I=0;I<int32(UE_ARRAY_COUNT(R::Rails));++I)
    {
        const auto& Rail=R::Rails[I];
        float X,Y,U,V;
        Place(Rail.at-Rail.half,X,Y);
        Place(Rail.at+Rail.half,U,V);
        if(X>W || Y>H || U<0 || V<0) continue;
        const bool Live=R::liveRail(*Land,Snapshot->camp,I);
        const int32 Ticks=Rail.untilPulse(Snapshot->time);
        const float Heat=Live?FMath::Clamp(1.f-float(Ticks)/48.f,0.f,1.f):0.f;
        const auto Lamp=Ink(!Live?0x99DEC8:Ticks>48?0xECAF65:0xFF7048,Live?.78f:.43f);
        for(float A:{X,U})
            for(float B:{Y,V})
            {
                Stroke(A,B,A+(A==X?1:-1)*.52f*PPM,B,2.1f,Lamp);
                Stroke(A,B,A,B+(B==Y?1:-1)*.35f*PPM,2.1f,Lamp);
                Glow(A,B,PPM*(.19f+Heat*.34f),Lamp,2);
            }
        if(!Live) continue;
        if(Ticks<=48) Fill(X,Y,U-X,V-Y,Ink(0xFF6332,.05f+Heat*.11f));
        if(Ticks<145 && Ticks!=0) continue;
        const bool Vertical=Rail.half.y>Rail.half.x;
        for(float T:{.36f,.64f})
        {
            float A=Vertical?X+(U-X)*T:X,B=Vertical?Y:Y+(V-Y)*T;
            for(int32 J=1;J<=22;++J)
            {
                const float Step=float(J)/22;
                const float Noise=FMath::Sin(39.1f*J+Ticks*11.3f+T*23)*PPM*.17f;
                const float NextX=Vertical?X+(U-X)*T+Noise:X+Step*(U-X);
                const float NextY=Vertical?Y+Step*(V-Y):Y+(V-Y)*T+Noise;
                Stroke(A,B,NextX,NextY,3.8f,Ink(0x58BED5,.56f));
                Stroke(A,B,NextX,NextY,1.3f,Milk);
                A=NextX;
                B=NextY;
            }
        }
    }
}
void AReachHUD::Ground()
{
    const auto Area=R::zone(Walker->at);
    const auto Bounds=R::extent(Area);
    float X,Y,U,V;
    Place(Bounds.low,X,Y);Place(Bounds.high,U,V);
    const bool Outside=Area==R::Zone::Lowlands;
    const auto Kind=Terrain();
    for(int32 I=-1;I<=1;++I)
        for(int32 J=-1;J<=1;++J)
        {
            if(!I && !J) continue;
            const float PosX=X+I*(U-X),PosY=Y+J*(V-Y);
            if(PosX>W || PosY>H || PosX+U-X<0 || PosY+V-Y<0) continue;
            DrawTexture(Atlas[int32(Kind)],PosX*K,PosY*K,(U-X)*K,(V-Y)*K,
                I?1.f:0.f,J?1.f:0.f,I?-1.f:1.f,J?-1.f:1.f,Ink(0x47535B),BLEND_Translucent);
        }
    if(Outside && FMath::Abs(Center.x-80)<W/PPM*.5f+6)
    {
        for(int32 I=0;I<154;++I)
        {
            const float Water=FMath::Fmod(I*43.87f+Now*.48f,120.f);
            if(FMath::Abs(Water-20)<3.45f || FMath::Abs(Water-107)<3.45f ||
               (Snapshot->camp.has(R::Winch) && FMath::Abs(Water-84)<3.4f)) continue;
            const float Edge=FMath::Sin(I*43.2f+.35f*Now);
            Place({80.f+5.25f*Edge,Water},X,Y);
            if(Y<0 || Y>H) continue;
            float Cycle=FMath::Pow(.5f+.5f*FMath::Cos(Now*1.1f+I*6.842f),3.f);
            Stroke(X-PPM*.16f,Y,X+PPM*(.12f+.25f*Cycle),Y-1,1.3f,Ink(0xB4E2D6,Cycle*.47f));
        }
    }
    float EdgeX,EdgeY,FarX,FarY;
    Place(Bounds.low,EdgeX,EdgeY);Place(Bounds.high,FarX,FarY);
    const float Fade=PPM*2.7f;
    if(Area==R::Zone::Headland) Tides();
    else if(Area==R::Zone::Tollwater) TramRails();
    else if(!Outside)
    {
        const float Frame=PPM*.7f;
        Fill(EdgeX-Frame,EdgeY-Frame,Frame,FarY-EdgeY+Frame*2,Ink(0x172327));
        Fill(FarX,EdgeY-Frame,Frame,FarY-EdgeY+Frame*2,Ink(0x172327));
        Fill(EdgeX,EdgeY-Frame,FarX-EdgeX,Frame,Ink(0x172327));
        Fill(EdgeX,FarY,FarX-EdgeX,Frame,Ink(0x172327));
        for(float DX=EdgeX;DX<FarX;DX+=PPM*2)
            for(float DY:{EdgeY-Frame,FarY}) Fill(DX,DY,2,Frame,Ink(0x536666));
        for(float DY=EdgeY;DY<FarY;DY+=PPM*1.44f)
            for(float DX:{EdgeX-Frame,FarX}) Fill(DX,DY,Frame,2,Ink(0x536666));
    }
    if(EdgeY> -Fade) Tile(EReachInk::Light,10,EdgeX,EdgeY,FarX-EdgeX,Fade,Ink(0x091518,.83f));
    if(FarY<H+Fade) Tile(EReachInk::Light,10,EdgeX,FarY-Fade,FarX-EdgeX,Fade,Ink(0x091518,.83f),180);
    for(int32 I=0;I<32;++I)
    {
        const float A=(1.f-I/32.f);
        FLinearColor C=Ink(0x08151D,.88f*A*A);
        Fill(EdgeX+I*Fade/32,EdgeY,Fade/32+1,FarY-EdgeY,C);
        Fill(FarX-(I+1)*Fade/32,EdgeY,Fade/32+1,FarY-EdgeY,C);
    }
}
void AReachHUD::FieldArt(int32 Id,R::Vec V,float Size,float Alpha)
{
    float X,Y;Place(V,X,Y);
    float Span=Size*PPM;
    if(Y+Span*.25f<0 || Y-Span>H || X+Span*.5f<0 || X-Span*.5f>W) return;
    if(Id!=40 && Id<R::DockArt)
    {
        const bool bStove=Id==R::AlpineArt+24 || Id==R::AlpineArt+25;
        const float Width=bStove?.30f:Id==31?.48f:Id==39?.42f:.63f;
        Glow(X+Span*.08f,Y-Span*.08f,Span*Width,Ink(0x0C1618,.58f*Alpha),1,.47f);
        Glow(X,Y-Span*.032f,Span*Width*.93f,Ink(0x090D0F,.9f*Alpha),1,.23f);
    }
    if(Id>=R::DockArt)
    {
        const int32 Index=Id-R::DockArt;
        const float Top=Y-Span*.868f;
        Glow(X,Y-Span*.04f,Span*.49f,Ink(0x0C1618,.26f),1,.21f);
        const auto Light=Ink(Index%2?0x66E2BD:0xFE833E,.64f*Alpha);
        if(Index<2)
        {
            Glow(X-Span*.156f,Top+Span*.127f,Span*.16f,Light,2);
            Glow(X+Span*.205f,Top+Span*.177f,Span*.13f,Light,2);
        }
        else Glow(X+Span*(Index<4?.022f:-.022f),Top+Span*.212f,Span*.15f,Light,2);
        return;
    }
    if(Id>=R::MarketArt+40 && Id<=R::MarketArt+42)
    {
        const int32 Index=Id-(R::MarketArt+40);
        const float Top=Y-Span*.868f;
        Tile(EReachInk::Port,24+Index,X-Span*.5f,Top,Span,Span,FLinearColor(1,1,1,Alpha));
        if(Index<2) Glow(X,Top+Span*.25f,Span*.18f,Ink(Index?0x55D4BA:0xFF743A,.67f*Alpha),2);
        return;
    }
    if(Id>=R::LittoralArt)
    {
        const bool bWinter=Id>=R::AlpineArt;
        const int32 Index=Id-(bWinter?R::AlpineArt:R::LittoralArt);
        float Top=Y-Span*(220.f/256.f);
        if(AnchorY<Top+Span*.79f && AnchorY>Top && FMath::Abs(X-AnchorX)<Span*.43f && Size>3)
            Alpha*=.27f;
        if(Index==17 || Index==20 || (bWinter?Index==45:Index==47))
            X+=FMath::Sin(Now*2.7f+V.x*.53f+V.y*.37f)*Span*.024f;
        if(!bWinter && (Index==44 || Index==28 || Index==29))
            Top+=FMath::Sin(Now*2.46f+V.x*.72f)*Span*.018f;
        Tile(bWinter?EReachInk::Foundry:EReachInk::Soundings,Index,X-Span*.5f,Top,Span,Span,FLinearColor(1,1,1,Alpha));
        if(Index==0 || Index==5 || Index==25 || Index==27 || Index==29)
        {
            const float Cycle=.37f+.16f*FMath::Sin(2.5f*Now+V.x);
            Glow(X,Top+Span*(Index==0?.24f:.49f),Span*.42f,Ink(bWinter && Index!=29?0xFF993E:Index?0x52EDE1:0xFFD895,Cycle*Alpha));
        }
        return;
    }
    const bool Structure=Id>=100;
    const int32 Which=Structure?Id-100:Id;
    float Top=Y-Span*(Structure?.81f:Foot(Which));
    if(AnchorY<Top+Span*.74f && AnchorY>Top && FMath::Abs(X-AnchorX)<Span*.42f &&
       (Structure || Which<6 || Which==45))
        Alpha*=.32f;
    if(!Structure && Which>=8 && Which<16) X+=FMath::Sin(Now*1.6f+V.x+V.y*.37f)*Span*.019f;
    Tile(Structure?EReachInk::Buildings:EReachInk::Banks,Which,X-Span*.5f,Top,Span,Span,FLinearColor(1,1,1,Alpha));
    if(!Structure && (Id==32 || Id==33))
    {
        const float F=.55f+.06f*FMath::Sin(4.2f*Now+V.x);
        Glow(X+(Id==32?.12f*Span:0),Top+Span*.27f,Span*.45f,Ink(Id==32?0xFFBD63:0xFE5B25,F*Alpha));
    }
}
void AReachHUD::Container(int32 SiteId,float X,float Y,float Size)
{
    const R::CargoView View=R::cargoView(*Land,*Snapshot,MySeat,SiteId);
    const bool bEmpty=Snapshot->camp.visited.test(SiteId);
    const float Span=Size*PPM;
    const float Lift=Span*.887f;
    const float Alpha=FMath::Abs(AnchorX-X)<Span*.38f && Y>AnchorY && Y-AnchorY<Span*.69f?.39f:1.f;
    if(View.tile>=80)
        Glow(X,Y-Span*.047f,Span*.47f,Ink(0x0C1618,.28f),1,.26f);
    else
    {
        Glow(X+Span*.092f,Y-Span*.081f,Span*.52f,Ink(0x0C1618,.74f*Alpha),1,.47f);
        Glow(X,Y-Span*.041f,Span*.453f,Ink(0x090D0F,.9f*Alpha),1,.32f);
        const float V=bEmpty?.68f:1.f;
        Tile(EReachInk::Cargo,View.tile,X-Span*.5f,Y-Lift,Span,Span,FLinearColor(V,V,V,Alpha));
    }
    if((View.tile>=60 && View.tile<=62) || View.tile==79 || View.tile>=92)
    {
        const float Height=View.tile==92?.428f:View.tile==93?.408f:View.tile==94?.425f:.497f;
        Glow(X,Y-Lift+Span*Height,Span*.13f,Ink(0xFF5029,.63f*Alpha),2);
        return;
    }
    const float Part=Span*.204f;
    for(int32 I=0;I<View.count;++I)
    {
        const float U=X+Part*.72f*(I-(View.count-1)*.5f);
        const float T=Y-Span*(.348f+(I%2)*.041f);
        Glow(U,T+Part*.23f,Part*.75f,Ink(0x091318,.96f*Alpha),1,.6f);
        Tile(EReachInk::Items,View.samples[I],U-Part*.5f,T-Part*.5f,Part,Part,
             FLinearColor(1,1,1,Alpha),I==1?-12.f:11.f);
    }
}
void AReachHUD::Avatar(R::Vec V,R::Vec Facing,int32 Type,float Size,float Pace,bool bWalk,bool bStrike,float Hit,bool bDown,EReachInk Sheet)
{
    float X,Y;Place(V,X,Y);
    const float Side=PPM*Size;
    if(X< -Side || X>W+Side || Y< -Side || Y>H+Side) return;
    const int32 Direction=R::heading(Facing);
    const int32 Pose=R::gait(bWalk,Pace,bStrike);
    const int32 Cell=(8*Type+Direction)*5+Pose;
    const float Bounce=bWalk?FMath::Sin(Pace*6.59f)*Side*.014f:FMath::Sin(Now*2.f+V.x)*Side*.009f;
    Glow(X,Y+2,Side*.4f,Ink(0x061214,.88f),1,.41f);
    Glow(X+Side*.09f,Y-Side*.06f,Side*.4f,Ink(0x050E0E,.63f),0,.46f);
    auto Shade=Hit>0?FLinearColor(1.8f,.55f,.39f):FLinearColor::White;
    const float Height=bDown?.6f*Side:Side;
    const float Top=bDown?Y-Height*.5f:Y-Height*.828125f+Bounce;
    Tile(Sheet,Cell,X-.5f*Side,Top,Side,Height,Shade,bDown?78.f:0.f);
}

void AReachHUD::Sprites()
{
    Depth.Reset();
    auto Queue=[&](R::Vec At,int32 Group,int32 Id,float Extra=1.f)
    {
        if(R::zone(At)!=R::zone(Walker->at) || FMath::Abs(At.x-Center.x)>W/PPM*.5f+Extra ||
           FMath::Abs(At.y-Center.y)>H/(PPM*.72f)*.55f+Extra*1.35f) return;
        Depth.Add({At.y,Group,Id});
    };
    for(int32 I=0;I<int32(Land->walls.size());++I)
    {
        const auto& Block=Land->walls[I];
        if(Block.art==112 || Block.art==118 || Block.art==119 ||
            Block.art==R::LittoralArt+4 || Block.art==R::AlpineArt+4)
            Queue({Block.at.x,Block.at.y+Block.half.y},1,I,Block.width);
    }
    for(int32 I=0;I<int32(Land->sites.size());++I)
    {
        const auto& Site=Land->sites[I];
        Queue(Site.display,2,I,5);
        if(Site.kind==R::Site::Trader || Site.kind==R::Site::Clinic || Site.kind==R::Site::Workbench || Site.kind==R::Site::Ferry)
            Queue(Site.at+R::Vec{-1.18f,-.5f},5,I,3);
    }
    const R::Vec Facilities[]={{28,84},{33,84},{22,89},{26,96},{28,88},{24,89},{39,94}};
    for(int32 I=0;I<7;++I)
        if(Snapshot->camp.has(R::Radio+I)) Queue(Facilities[I],7,I,3);
    for(int32 I=0;I<int32(Snapshot->drops.size());++I)
    {
        const auto& Pack=Snapshot->drops[I];
        if(Pack.active() && Pack.carrier<0) Queue(Pack.at,6,I,2);
    }
    for(int32 I=0;I<int32(Snapshot->threats.size());++I)
    {
        if(auto At=Visuals.threat(I)) Queue(*At,3,I,5);
    }
    for(int32 I=0;I<R::CrewSize;++I)
        if(Snapshot->crew[I].rescuer<0) if(auto At=Visuals.crew(I)) Queue(*At,4,I,4);
    Depth.Sort([](const FReachDraw& A,const FReachDraw& B)
    {return A.Y!=B.Y?A.Y<B.Y:A.Group!=B.Group?A.Group<B.Group:A.Index<B.Index;});
    for(const auto& Part:Depth)
    {
        const int32 I=Part.Index;
        float X,Y;
        switch(Part.Group)
        {
        case 1:
        {
            const auto& Body=Land->walls[I];
            auto At=Body.at;
            At.y+=Body.half.y;
            const bool bPowered=(Body.art==R::LittoralArt+4 && (Snapshot->camp.signal&R::bit(11))) ||
                (Body.art==R::AlpineArt+4 && (Snapshot->heat.pressure || (Snapshot->camp.signal&R::bit(12))));
            if(bPowered)
            {
                Place(At,X,Y);
                const float Pulse=.31f+.065f*FMath::Sin(4.f*Now);
                Glow(X,Y-Body.width*PPM*.49f,PPM*1.95f,Ink(Body.art==R::AlpineArt+4?0xFFB05D:0x9CC8D7,Pulse));
            }
            if(Body.art==112 || Body.art==118 || Body.art==119)
            {
                Place(At,X,Y);
                const float S=Body.width*PPM;
                for(int32 J=0;J<6;++J)
                {
                    float T=FMath::Fmod(Now*.17f+J/6.f,1.f);
                    Glow(X+S*(.13f+T*.18f),Y-S*(.64f+T*.34f),S*(.07f+.1f*T),
                         Ink(0xB7BAB2,.27f*(1.f-T)),6,1.3f);
                }
            }
            break;
        }
        case 2:
        {
            const auto& Site=Land->sites[I];
            bool bCache=Site.kind==R::Site::Cache;
            bool bTaken=(bCache || Site.kind==R::Site::Survey) && Snapshot->camp.visited.test(I);
            const bool bLift=Site.kind==R::Site::Ladder;
            const float Size=bCache?2.54f:bLift?4.6f:ObjectWidth(Site.art);
            auto Location=Site.display;
            if(Site.art==40)
            {
                Location.y+=FMath::Sin(2.4f*Now+Site.at.y)*.055f;
                Place(Location,X,Y);
                Glow(X,Y,PPM*1.93f,Ink(0x061516,.64f),1,.36f);
            }
            const bool bCoastal=Site.art>=R::LittoralArt;
            const bool bSwitch=bCoastal && Site.kind==R::Site::Beacon && (Snapshot->camp.signal&R::bit(Site.group));
            const bool bHot=Site.kind==R::Site::Stove && Snapshot->heat.fires[Site.group]>0;
            const bool bLinked=(Snapshot->camp.signal&R::bit(12))!=0;
            const bool bEngaged=(Site.kind==R::Site::Source && (Snapshot->heat.pressure || bLinked)) ||
                (Site.kind==R::Site::MastHead && bLinked) ||
                (Site.kind==R::Site::Engine && Site.group==2 && (Snapshot->camp.signal&R::bit(13)));
            int32 Sprite=bLift?120:Site.art+int32(bSwitch || bHot || bEngaged);
            if(Site.art>=R::DockArt) Sprite=R::DockArt+R::fixtureCell(*Land,*Snapshot,MySeat,I)-23;
            if(Site.art==R::MarketArt+40 && bTaken) ++Sprite;
            if(bCoastal && Site.kind==R::Site::Orders) Sprite=36;
            if(bCoastal && Site.kind==R::Site::Trader) Sprite=38;
            if(bCoastal && Site.kind==R::Site::Clinic) Sprite=25;
            if(bHot)
            {
                Place(Site.at,X,Y);
                Glow(X,Y,PPM*5.f,Ink(0xFF993C,.46f),0,.72f);
                Ring(X,Y,PPM*5.f,.72f,float(Snapshot->heat.fires[Site.group])/R::Heat::burn,Ink(0xFFDC94,.63f),1.6f,60);
            }
            if(bCache)
            {
                Place(Location,X,Y);
                Container(I,X,Y,Size);
            }
            else if(Site.kind!=R::Site::Source)
                FieldArt(Sprite,Location,Size,bTaken?.63f:1.f);
            else if(bEngaged)
            {
                Place(Site.at,X,Y);
                Glow(X,Y-PPM,PPM*1.56f,Ink(0xF4A256,.16f+.065f*FMath::Sin(Now*6.f)));
            }
            Place(Site.fixtureHalfSize().x>0?Site.display:Site.at,X,Y);
            const float P=Y-PPM*Size*(bCache && Snapshot->camp.partial.contains(I)?.852f:.68f);
            if(!bTaken)
            {
                auto MarkColor=bCache?Gold:Aqua;
                if(Site.kind==R::Site::Beacon && Site.group>0 && (Snapshot->camp.signal&R::bit(Site.group)))
                    MarkColor=Ink(0x8BCC83);
                const float L=4.5f;
                const float T=P-5+2*FMath::Sin(Now*2.f+I);
                Glow(X,T,13,Ink(0x0B181E,.78f),2);
                Stroke(X-L,T,X,T-L,1.7f,MarkColor);Stroke(X,T-L,X+L,T,1.7f,MarkColor);
                Stroke(X+L,T,X,T+L,1.7f,MarkColor);Stroke(X,T+L,X-L,T,1.7f,MarkColor);
                if(R::distance(Site.at,Walker->at)<13 && !bCache && !R::near(*Land,Walker->at,Site.contact()) &&
                   Site.kind!=R::Site::Beacon)
                {
                    FString Tag=Words(R::actionAt(*Land,*Snapshot,MySeat,I).label).ToUpper();
                    const float Length=Measure(Tag,13,1,1.1f);
                    Fill(X-Length*.5f-5,T-27,Length+10,19,Ink(0x102123,.87f));
                    Label(Tag,X,T-24,13,Milk,1,.5f,0,1.1f);
                }
            }
            break;
        }
        case 3:
        {
            const auto& F=Snapshot->threats[I];
            const auto Kind=Land->spawns[I].type;
            const bool bShore=Kind>=R::Hostile::Hound;
            const bool bFrost=Kind>=R::Hostile::Lynx;
            const bool bMarket=Kind>=R::Hostile::FloodDog;
            const bool bDock=Kind>=R::Hostile::TowRat;
            const bool bBoss=R::boss(Kind);
            const bool bWarn=F.stance==R::Stance::Windup;
            const float Size=bBoss?4.45f:Kind==R::Hostile::Ox?3.9f:
                (Kind==R::Hostile::Brute || Kind==R::Hostile::Rockback || Kind==R::Hostile::Breaker || Kind==R::Hostile::HullGuard)?3.25f:
                Kind==R::Hostile::Skitter?1.95f:2.55f;
            const int32 Offset=bDock?int32(R::Hostile::TowRat):bMarket?int32(R::Hostile::FloodDog):bFrost?int32(R::Hostile::Lynx):bShore?int32(R::Hostile::Hound):0;
            const auto At=*Visuals.threat(I);
            Avatar(At,F.aim,int32(Kind)-Offset,Size,F.stride,F.moving,bWarn,F.hurt,
                   false,bDock?EReachInk::DockFolk:bMarket?EReachInk::Tollfolk:bFrost?EReachInk::Frostkin:bShore?EReachInk::Littoral:EReachInk::Cast);
            if(Visuals.duel() && Visuals.duel()->id==I && Walker->hp>0 && Walker->panel==R::Page::Field)
                break;
            Place(At,X,Y);
            const auto& Stats=R::species(Kind);
            const float Max=R::maxHealth(Land->spawns[I]);
            const float Upper=Y-Size*PPM*.84f;
            if(bWarn || F.hp<Max || F.stance==R::Stance::Chase || bBoss)
            {
                const float Span=bBoss?158.f:68.f;
                Fill(X-Span*.5f-3,Upper-5,Span+6,9,Ink(0x15181B,.84f));
                Bar(X-Span*.5f,Upper-3,Span,5,F.hp/Max,Vermilion);
                const FString Text=Words(Stats.name)+TEXT("  ")+Number(Land->spawns[I].level);
                const float L=Measure(Text,14,1);
                Fill(X-L*.5f-4,Upper-23,L+8,18,Ink(0x211313,.9f));
                Label(Text,X,Upper-21,14,Milk,1,.5f);
            }
            else
            {
                Stroke(X-6,Upper-6,X,Upper-1,2.4f,Vermilion);
                Stroke(X+6,Upper-6,X,Upper-1,2.4f,Vermilion);
            }
            break;
        }
        case 4:
        {
            const auto& P=Snapshot->crew[I];
            const auto At=*Visuals.crew(I);
            Place(At,X,Y);
            const bool bMe=I==MySeat;
            if(!bMe || P.hp<=0)
                Ring(X,Y,PPM*.53f,.52f,1,P.hp<=0?Vermilion:Aqua,1.5f,24);
            if(!Stage->Showing(I))
                Avatar(At,P.aim,P.outfit*4+(P.gun-R::Carbine),R::rigSpan,P.stride,P.moving,
                       P.recovery>.035f,P.hurt,P.hp<=0,EReachInk::Rangers);
            else
            {
                Glow(X+PPM*.14f,Y+2,PPM*.65f,Ink(0x101010,.42f),1,.38f);
                if(P.hurt>0) Glow(X,Y-PPM*.91f,PPM,Ink(0xED6F41,.21f));
            }
            const auto Passenger=R::wounded(*Snapshot,I);
            if(Passenger>=0)
            {
                const auto& Mate=Snapshot->crew[Passenger];
                Avatar(At+R::Vec{-.55f,-1.34f},P.aim,Mate.outfit*4+(Mate.gun-R::Carbine),
                       R::rigSpan,0,false,false,0,true,EReachInk::Rangers);
                Tile(EReachInk::Items,R::Trauma,X-PPM*1.35f,Y-PPM*2.7f,PPM*.9f,PPM*.9f);
            }
            if(R::carriedBy(*Snapshot,I)>=0)
            {
                Ring(X-PPM*.62f,Y-PPM*1.6f,PPM*.47f,1,1,Aqua,1.7f,25);
                Tile(EReachInk::Items,R::Pack,X-PPM*1.12f,Y-PPM*2.15f,PPM,PPM);
            }
            if(P.task==R::Task::Rescue)
            {
                const float Pulse=.35f+.24f*FMath::Sin(20*Now);
                Glow(X,Y-PPM*2.1f,PPM*2.85f,Ink(0xFF702C,Pulse));
                for(int32 N=0;N<9;++N)
                {
                    float T=FMath::Fmod(N/9.f+.59f*Now,1.f);
                    Glow(X+T*PPM,Y-PPM*(2+T*5),PPM*(.43f+1.6f*T),Ink(0xFB6931,.73f*(1.f-T)),6,1.4f);
                }
            }
            if(!bMe)
            {
                const float T=Y-PPM*2.6f;
                PaneBox(X-40,T-16,80,27);
                Label(P.hp<=0?TEXT("AID"):TEXT("CREW ")+Number(I+1),X,T-13,15,P.hp<=0?Vermilion:Aqua,1,.5f);
                Bar(X-33,T+4,66,3,P.hp*.01f,Aqua);
            }
            break;
        }
        case 5:
        {
            const auto& S=Land->sites[I];
            auto At=S.at+R::Vec{-1.18f,-.5f};
            int32 Type=S.kind==R::Site::Trader?7:S.kind==R::Site::Workbench?8:S.kind==R::Site::Clinic?9:10;
            const bool Near=R::distance(Walker->at,At)<5;
            Avatar(At,Near?(Walker->at-At).unit():R::Vec{.3f,1},Type,2.52f,Now,false,Near && FMath::Sin(Now*2)>0,0,false);
            break;
        }
        case 6:
        {
            const auto& P=Snapshot->drops[I];
            Place(P.at,X,Y);
            if(P.sealed) FieldArt(31,P.at,1.55f);
            else
            {
                Glow(X+PPM*.07f,Y-PPM*.1f,PPM*.77f,Ink(0x0B1217,.93f),1,.49f);
                Tile(EReachInk::Cargo,63,X-PPM*.81f,Y-PPM*1.35f,PPM*1.62f,PPM*1.62f);
            }
            if(P.sealed || R::near(*Land,Walker->at,P.at))
                Ring(X,Y,PPM*.62f,.43f,1,P.sealed?Aqua:Gold,1.5f,30);
            else
                Glow(X+PPM*.19f,Y-PPM*.84f,PPM*.27f,Ink(0xFFCE8F,.52f+.24f*FMath::Sin(Now*2.f+I)),2);
            if(P.sealed)
            {
                const auto Name=P.owner==MySeat?FString(TEXT("YOUR PACK")):
                    P.owner<0?FString(TEXT("CREW PACK")):TEXT("PACK   /   ")+Number(P.owner+1);
                const float T=Y-PPM*1.68f;
                Fill(X-48,T-4,96,20,Ink(0x102123,.9f));
                Label(Name,X,T,13,Aqua,1,.5f,90);
            }
            break;
        }
        case 7:
        {
            constexpr int32 Set[]={47,30,38,25,39,37,30};
            FieldArt(Set[I],Facilities[I],2.1f);
            break;
        }
        }
    }
}
void AReachHUD::Weather()
{
    const bool bSalt=R::zone(Walker->at)==R::Zone::Headland;
    const bool bStorm=bSalt && R::squall(Snapshot->time).pulse>=0;
    const bool bSnow=R::zone(Walker->at)==R::Zone::Glacier;
    const bool Outside=LastZone==0 || bSalt || bSnow;
    const float Shade=Outside?FMath::Min(bSnow?.28f:.34f,(1-Sky)*.37f+(bStorm?.14f:0.f)):.09f;
    Fill(0,0,W,H,Ink(Outside?0x0C2035:LastZone==1?0x061924:0x31171A,Shade));
    if(!Outside || Shade>.25f || Walker->bag.count[R::Lantern] || Walker->bag.count[R::Gimbal])
    {
        float Size=PPM*(Walker->bag.count[R::Gimbal]?12.f:Walker->bag.count[R::Lantern]?8.f:4.7f);
        Glow(AnchorX,AnchorY,Size,Ink(0xFFE0A0,.16f),0,.77f);
        Glow(AnchorX+Walker->aim.x*PPM*3.1f,AnchorY+Walker->aim.y*PPM*2.2f,Size*.75f,Ink(0xFAE0A2,.18f));
    }
    if(bSnow) Snow();
    else if(bStorm || (Outside && Snapshot->camp.day%5==2))
    {
        for(int32 I=0;I<440;++I)
        {
            float X=FMath::Fmod(W*1.2f+I*191.3f+FMath::Sin(I*1.29f)*154.f+Now*171.f,W+80)-40;
            float Y=FMath::Fmod(I*91.42f+Now*(760+I%11*15),H+40)-20;
            Stroke(X,Y,X+2.6f,Y+13,1,Ink(0xD5F9FF,.27f));
        }
    }
    if(Outside && !bSnow && Snapshot->camp.day%5==0)
        for(int32 I=0;I<12;++I)
        {
            float X=FMath::Fmod(I*245.31f+Now*17,W+1500.f)-720;
            Glow(X,H*(.5f+.48f*FMath::Sin(2.4f*I)),720,Ink(0xE2E9DA,.22f),6,.55f);
        }
    Glow(W*.5f,H*.5f,W*.51f,Ink(0x09191B,.44f),5,H/W);
    if(Walker->hurt>0 || Walker->hp<32)
        Glow(W*.5f,H*.5f,W*.51f,Ink(0x982D21,Walker->hurt*.9f+(Walker->hp<32?.27f:0)),5,H/W);
}
void AReachHUD::World()
{
    Ground();
    Sprites();
    Weather();
    if(R::zone(Walker->at)==R::Zone::Headland) Squalls();
    for(int32 I=0;I<int32(Snapshot->threats.size());++I)
    {
        const auto& F=Snapshot->threats[I];
        if(F.stance!=R::Stance::Windup || R::zone(F.at)!=R::zone(Walker->at) || !Land->visible(Walker->at,F.at)) continue;
        const auto Kind=Land->spawns[I].type;
        const auto& Stats=R::species(Kind);
        float X,Y,U,V;
        Place(F.at,X,Y);
        Place(F.marked,U,V);
        const float Time=FMath::Clamp(1.f-F.wait/Stats.warn,0.f,1.f);
        const auto Pattern=R::blast(Kind,F);
        if(Pattern.count || (!Stats.ranged && R::chargeRadius(Kind)==0))
        {
            for(int32 Aim=0;Aim<FMath::Max(1,Pattern.count);++Aim)
            {
                Place(Pattern.count?Pattern.centers[Aim]:F.at,U,V);
                const float Radius=PPM*(Pattern.count?Pattern.radius:Stats.reach);
                Ring(U,V,Radius,.72f,1,Ink(0xFF7753,.76f),2);
                Glow(U,V,Radius*Time,Ink(0xFF512C,.4f),3,.72f);
                Ring(U,V,Radius*Time,.72f,1,Vermilion,2);
            }
        }
        else
        {
            const auto Reach=F.aim*Stats.reach;
            Place(F.at+Reach*Land->ray(F.at,F.at+Reach,false,false),U,V);
            if(R::chargeRadius(Kind)>0)
            {
                Stroke(X,Y,U,V,PPM*2.f*R::chargeRadius(Kind),Ink(0xFF774C,.22f));
            }
            else {Y-=PPM*.88f;V-=PPM*.88f;}
            Stroke(X,Y,U,V,1.4f,Ink(0xFF6344,.61f));
            Stroke(X,Y,X+(U-X)*Time,Y+(V-Y)*Time,2.7f,Gold);
        }
    }
    for(const auto& E:Snapshot->effects)
    {
        if(R::zone(E.from)!=R::zone(Walker->at)) continue;
        const float Age=(Snapshot->frame-E.born)*R::Tick;
        float X,Y,U,V;
        Place(E.from,X,Y);Place(E.to,U,V);
        Y-=.87f*PPM;V-=.87f*PPM;
        if(E.kind==R::Cue::Shot || E.kind==R::Cue::Blast || E.kind==R::Cue::Enemy || E.kind==R::Cue::Burst)
        {
            if(Age>.13f) continue;
            auto Direction=(E.to-E.from).unit();
            X+=Direction.x*PPM;Y+=Direction.y*PPM*.72f;
            const float A=1.f-Age/.13f;
            Stroke(X,Y,U,V,1.4f,Ink(E.kind==R::Cue::Enemy?0xFF693F:0xFFD997,A));
            Glow(X,Y,PPM*.8f,Ink(0xFFC267,A*.79f));
            Glow(X,Y,PPM*.38f,Ink(0xFFF9BD,A));
        }
        if(E.kind==R::Cue::Clatter && Age<1.4f)
        {
            const float Fraction=FMath::Min(1.f,Age/.3f);
            const float PX=X+(U-X)*Fraction;
            const float PY=Y+(V-Y)*Fraction-PPM*(FMath::Sin(Fraction*UE_PI)*1.8f-Fraction*.85f);
            const float Size=PPM*.56f;
            Tile(EReachInk::Items,R::Rattle,PX-Size*.5f,PY-Size*.5f,Size,Size,Milk,610.f*Fraction);
            if(Age>.3f)
                Ring(PX,PY,(Age-.3f)*PPM*3.f,.72f,1,Ink(0xFFF0C7,(1.4f-Age)*.6f),1.8f);
        }
        if(E.kind==R::Cue::Arc && Age<.31f)
        {
            Glow(U,V,PPM*1.72f,Ink(0x7FCCEF,.52f*(1.f-Age/.31f)),2);
            for(int32 J=0;J<9;++J)
            {
                const float DX=FMath::Sin(J*2.39f)*PPM,DY=FMath::Cos(J*2.39f)*PPM;
                const float F=Age*4;
                Stroke(U+DX*F,V+DY*F,U+DX*(F+.23f),V+DY*(F+.23f),2,Ink(0xBBEEFF,1.f-Age/.31f));
            }
        }
        if(E.kind==R::Cue::Weight && E.source>=0)
        {
            Ring(X,Y+PPM*.34f,PPM*(.24f+Age),.8f,1,Ink(0xB4ECC2,FMath::Max(0.f,.85f-Age*2)),1.8f);
        }
        else if(E.kind==R::Cue::Weight && Age<.4f)
        {
            const float Radius=2.25f*PPM;
            const float Falloff=1.f-Age/.4f;
            const float Rise=PPM*FMath::Max(0.f,1.f-23*Age);
            V+=.87f*PPM;
            Glow(U,V,Radius,Ink(0x482F1A,.8f*Falloff),6,.72f);
            Ring(U,V,Radius*(1.f-.5f*Falloff),.72f,1,Ink(0xF5C174,.81f*Falloff),2);
            const bool bPiston=R::zone(E.from)==R::Zone::Dock;
            Tile(bPiston?EReachInk::DockGear:EReachInk::Port,bPiston?29:27,U-Radius*.5f,V-Radius*.91f-Rise,Radius,Radius,FLinearColor(1,1,1,Falloff));
        }
        if(E.kind==R::Cue::Fracture && Age<.48f)
        {
            V+=.87f*PPM;
            const float Radius=2.1f*PPM;
            const float Opacity=FMath::Max(0.f,1.f-Age/.48f);
            Glow(U,V,Radius,Ink(0xBCEAFF,Opacity),3,.72f);
            for(int32 I=0;I<8;++I)
            {
                const float DX=Radius*FMath::Sin(I*2.35f),DY=Radius*.72f*FMath::Cos(I*2.35f);
                const float Up=PPM*1.6f*FMath::Sin(Age*6.54f);
                Stroke(U,V,U+DX,V+DY,1.8f,Ink(0x084960,Opacity));
                Stroke(U+DX*.66f,V+DY*.66f-Up,U+DX*.75f,V+DY*.75f-Up-PPM*.29f,4,Ink(0xE0FCFF,Opacity));
            }
        }
        if(E.kind==R::Cue::Swing && Age<.2f)
            Ring(X,Y+PPM*.6f,PPM*(.6f+Age*4),.6f,1,Ink(0xFFE0A2,.7f-Age*3),2,22);
        if(E.kind==R::Cue::Hit || E.kind==R::Cue::Fall)
        {
            Glow(X,Y-Age*20,PPM*(.45f+Age*2),Ink(0xFFAC6F,.85f-Age*1.9f),12+(E.born%4));
            if(E.kind==R::Cue::Fall) Glow(X,Y,PPM*(1+Age*2),Ink(0xC6B494,.7f-Age),6);
        }
        if(E.kind==R::Cue::Step && Snapshot->camp.rig.wet(E.from))
        {
            if(Age>.42f) continue;
            const auto Shade=Ink(0xC9E9E2,.54f*(1.f-Age/.42f));
            Ring(X,Y+PPM*.72f,PPM*(.12f+Age*1.6f),.72f,1,Shade,1.3f,24);
            if(Age>.1f) Ring(X,Y+PPM*.72f,PPM*Age,.72f,1,Shade,1,18);
        }
        else if(E.kind==R::Cue::Step && Age<.25f)
            Glow(X,Y+PPM*.9f,PPM*.47f,Ink(0xC6B595,.18f-Age*.68f),6);
    }
}
