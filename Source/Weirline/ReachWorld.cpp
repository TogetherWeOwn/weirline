#include "ReachHUD.h"

#include "Math/RandomStream.h"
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
void AReachHUD::Landscape()
{
    FRandomStream Stream(151051);
    auto Range=[&](float Low,float High){return float(Stream.FRandRange(Low,High));};
    auto Push=[&](R::Vec At,int32 Art,float Size){Scenery.Add({At,Art,Size});};
    auto Room=[&](R::Vec Point,float Radius)
    {
        if(!Land->open(Point,true)) return false;
        for(const auto& Body:Land->walls)
            if(FMath::Abs(Point.x-Body.at.x)<Body.half.x+Radius &&
               FMath::Abs(Point.y-Body.at.y)<Body.half.y+Radius) return false;
        for(const auto& Spot:Land->sites)
            if(R::distance(Spot.at,Point)<Radius+1) return false;
        return true;
    };
    for(int32 I=0;I<3400;++I)
    {
        R::Vec At{Range(.8f,159),Range(.8f,119)};
        if(R::sheltered(At) || !Room(At,.34f)) continue;
        const bool Wet=FMath::Abs(At.x-80)<9.f && (At.y<16 || (At.y>24 && At.y<80) || (At.y>88 && At.y<103) || At.y>111);
        if(At.x>89 && At.y<80 && Stream.FRand()<.67f) continue;
        int32 Art=Wet?Stream.RandRange(8,10):Stream.RandRange(10,15);
        const float Size=Art==13?Range(.7f,1.65f):Range(.38f,1.19f);
        Push(At,Art,Size);
    }
    for(int32 I=0;I<420;++I)
    {
        R::Vec At{Range(.7f,159.3f),Range(.7f,119.3f)};
        const bool West=At.x<74;
        const bool Edge=At.x<5 || At.y<6 || At.y>115 || At.x>156;
        if(!Edge && ((!West && At.y<80) || R::sheltered(At) || (At.x<49 && At.y>72))) continue;
        if(!Room(At,1.65f)) continue;
        if(!Edge && West && At.y>33 && Stream.FRand()<.4f) continue;
        const int32 Art=West && At.y<38?Stream.RandRange(0,3):Stream.RandRange(2,7);
        Push(At,Art,Art>5?Range(1.7f,2.7f):Range(4.3f,7.3f));
        for(int32 J=0;J<6;++J)
        {
            R::Vec Side=At+R::Vec{Range(-1.6f,1.6f),Range(-1.4f,1.4f)};
            if(Room(Side,.43f)) Push(Side,Stream.RandRange(10,14),Range(.68f,2.4f));
        }
    }
    for(int32 I=0;I<235;++I)
    {
        R::Vec At{(I%2?73.84f:86.16f)+Range(-.4f,.4f),Range(.6f,119.4f)};
        if(FMath::Abs(At.y-20)<3.8f || FMath::Abs(At.y-84)<3.8f || FMath::Abs(At.y-107)<3.8f) continue;
        Push(At,Stream.RandRange(8,9),Range(1,2.25f));
    }
    for(R::Vec V:std::initializer_list<R::Vec>{{24,87},{39,87},{44,91},{25,99},{37,99},{10,44},{91,24},{72,24},
        {96,102},{87,80},{72,80},{135,68},{128,79},{137,81},{121,28},{150,92},{91,103},{73,103},
        {186,24},{203,22},{231,27},{233,57},{268,26},{285,33},{312,19},{316,55}})
        Push(V,32,3.8f);
    for(R::Vec V:std::initializer_list<R::Vec>{{16,92},{46,99},{47,83},{7,52},{58,49},
        {119,88},{112,39},{99,32},{141,102},{125,79},{146,77},{35,21}})
        Push(V,45,4.75f);
    Push({27.2f,102.8f},9,1.88f);Push({32.4f,108.7f},8,2.1f);
    Push({90.7f,34.8f},8,1.7f);Push({.6f,44.1f},9,1.8f);
    Push({19,91},27,2.4f);Push({21,89},30,2.3f);
    Push({25,94},25,1.3f);Push({39,89},27,1.4f);Push({30,82},26,1.38f);
    Push({29,84},12,1.47f);Push({36,83},12,1.37f);Push({38,84},11,1.22f);
    Push({129,75},46,3.5f);Push({131,75},26,1.69f);
    Push({66,59},44,1.6f);Push({69,59},44,1.6f);
    for(int32 I=0;I<1280;++I)
    {
        R::Vec At{Range(340.4f,467.6f),Range(.5f,87.6f)};
        if(!Room(At,.39f) || R::sheltered(At)) continue;
        const float Channel=FMath::Abs(At.x-398.f);
        if(Channel<6 || (At.x>418 && At.x<438 && At.y<30)) continue;
        const bool Edge=At.x<344 || At.y<4 || At.x>464;
        if(Edge && Stream.FRand()<.31f && Room(At,1.3f))
            Push(At,R::LittoralArt+(At.x<392?18:19),Range(3.1f,5.3f));
        else if(At.y>80 || Channel<9 || Stream.FRand()<.41f)
            Push(At,R::LittoralArt+17,Range(.7f,1.97f));
        else if(At.y>39 && At.y<60 && At.x<390)
            Push(At,R::LittoralArt+42,Range(.53f,1.23f));
        else Push(At,R::LittoralArt+(Stream.FRand()<.54f?20:16),Range(.67f,1.97f));
    }
    for(R::Vec At:std::initializer_list<R::Vec>{{352,91},{450,91}})
        Push(At,R::LittoralArt+44,5.7f);
    for(R::Vec At:std::initializer_list<R::Vec>{{346,76},{444,75},{419,54},{451,15},{393,68},{403,32}})
        Push(At,R::LittoralArt+47,3.54f);
    for(R::Vec At:std::initializer_list<R::Vec>{{351,79},{445,83},{409,71},{389,71},{386,35},{406,35},{443,21},{429,19},{418,57}})
        Push(At,32,3.7f);
    Push({422,22},R::LittoralArt+41,4.35f);
    Push({434,22},R::LittoralArt+41,4.35f);
    for(int32 I=0;I<1050;++I)
    {
        const R::Vec At{Range(.44f,143.5f),R::GlacierY+Range(.6f,111.4f)};
        if((At.x>44 && At.x<57) || (At.x>92 && At.x<107) || !Room(At,.47f)) continue;
        const bool Edge=At.x<4 || At.x>140 || At.y<R::GlacierY+4 || At.y>R::GlacierY+108;
        if(Edge && Stream.FRand()<.58f && Room(At,1.25f))
            Push(At,R::AlpineArt+Stream.RandRange(16,19),Range(3.2f,5.6f));
        else if(Stream.FRand()<.073f) Push(At,R::AlpineArt+20,Range(.9f,1.74f));
        else Push(At,R::AlpineArt+Stream.RandRange(21,22),Range(.65f,1.54f));
    }
    for(R::Vec At:std::initializer_list<R::Vec>{{45,25},{56,25},{45,72},{56,72},{93,42},{106,42},{93,85},{106,85}})
        Push(At+R::Vec{0,R::GlacierY},R::AlpineArt+45,3.8f);
    for(R::Vec At:std::initializer_list<R::Vec>{{42,29},{37,77},{108,47},{110,91},{72,67},{18,99},{130,16}})
        Push(At+R::Vec{0,R::GlacierY},R::AlpineArt+23,2.1f);
    for(int32 X=0;X<11;++X)
    {
        if(X<5 || X>6)
            Push({float(14+X*3),107.f+Range(0,3)},Stream.RandRange(0,5),Range(4,6.6f));
        if(X<5) Push({13.7f,85.f+X*3.f},Stream.RandRange(0,4),Range(4,5.8f));
    }
}
EReachInk AReachHUD::Terrain() const
{
    switch(R::zone(Walker->at))
    {
    case R::Zone::Lowlands:return EReachInk::Surface;
    case R::Zone::Headland:return EReachInk::Headland;
    case R::Zone::Glacier:return EReachInk::Glacier;
    case R::Zone::Condenser:return EReachInk::Hall;
    case R::Zone::PressureVault:return EReachInk::Vault;
    }
    return EReachInk::Surface;
}
void AReachHUD::Ground()
{
    Fill(0,0,W,H,Coal);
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
    Tile(Kind,0,X,Y,U-X,V-Y);
    if(Outside && Snapshot->camp.has(R::Winch))
    {
        Place({72,81},X,Y);Place({88,87},U,V);
        Tile(EReachInk::Span,0,X,Y,U-X,V-Y);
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
    if(Id>=R::LittoralArt)
    {
        const bool bWinter=Id>=R::AlpineArt;
        const int32 Index=Id-(bWinter?R::AlpineArt:R::LittoralArt);
        float Top=Y-Span*(220.f/256.f);
        if(Top>H || Top+Span<0 || X+Span*.5f<0 || X-Span*.5f>W) return;
        if(AnchorY<Top+Span*.79f && AnchorY>Top && FMath::Abs(X-AnchorX)<Span*.43f && Size>3)
            Alpha*=.27f;
        if(Index==17 || Index==20 || (bWinter?Index==45:Index==47))
            X+=FMath::Sin(Now*2.7f+V.x*.53f+V.y*.37f)*Span*.024f;
        if(!bWinter && (Index==44 || Index==28 || Index==29))
            Top+=FMath::Sin(Now*2.46f+V.x*.72f)*Span*.018f;
        if(Index<=7 || Index==18)
            Glow(X+Span*.11f,Y-Span*.13f,Span*.63f,Ink(0x041218,.56f*Alpha),1,.47f);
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
    if(Top>H || Top+Span<0 || X+Span*.5f<0 || X-Span*.5f>W) return;
    if(AnchorY<Top+Span*.74f && AnchorY>Top && FMath::Abs(X-AnchorX)<Span*.42f &&
       (Structure || Which<6 || Which==45))
        Alpha*=.32f;
    if(Structure || (Which<6 && Size>3))
    {
        Glow(X+Span*.09f,Y-Span*.13f,Span*.63f,Ink(0x041218,.56f*Alpha),1,.47f);
    }
    if(!Structure && Which>=8 && Which<16) X+=FMath::Sin(Now*1.6f+V.x+V.y*.37f)*Span*.019f;
    Tile(Structure?EReachInk::Buildings:EReachInk::Banks,Which,X-Span*.5f,Top,Span,Span,FLinearColor(1,1,1,Alpha));
    if(!Structure && (Id==32 || Id==33))
    {
        const float F=.55f+.06f*FMath::Sin(4.2f*Now+V.x);
        Glow(X+(Id==32?.12f*Span:0),Top+Span*.27f,Span*.45f,Ink(Id==32?0xFFBD63:0xFE5B25,F*Alpha));
    }
}
void AReachHUD::Avatar(R::Vec V,R::Vec Facing,int32 Type,float Size,float Pace,bool bWalk,bool bStrike,float Hit,bool bDown,EReachInk Sheet)
{
    float X,Y;Place(V,X,Y);
    const float Side=PPM*Size;
    if(X< -Side || X>W+Side || Y< -Side || Y>H+Side) return;
    const float Angle=FMath::Atan2(Facing.x,-Facing.y);
    int32 Direction=(FMath::RoundToInt(Angle*4.f/PI)+8)%8;
    constexpr int32 Steps[]={1,2,3,2};
    const int32 Pose=bStrike?4:bWalk?Steps[FMath::FloorToInt(Pace*2.1f)%4]:0;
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
    for(int32 I=0;I<Scenery.Num();++I)
    {
        const auto& Piece=Scenery[I];
        Queue(Piece.At,0,I,Piece.Size);
    }
    for(int32 I=0;I<int32(Land->walls.size());++I)
    {
        const auto& Block=Land->walls[I];
        if(Block.art==R::Bank || Block.art==R::Drawbridge) continue;
        if(Block.art==R::Bulkhead)
        {
            if(R::zone(Block.at)!=R::zone(Walker->at)) continue;
            float X,Y,U,V;
            Place(Block.at-Block.half,X,Y);
            Place(Block.at+Block.half,U,V);
            if(U<0 || X>W || V<0 || Y>H+30) continue;
            const float Lip=.55f*PPM;
            Fill(X+4,Y+3,U-X+7,V-Y+6,Ink(0x020E12,.63f));
            Fill(X,Y,U-X,V-Y,Ink(0x102529));
            Fill(X,Y-Lip,U-X,V-Y,Ink(0x435762));
            Fill(X,Y-Lip,U-X,3,Ink(0x8B9A8E));
            Fill(X,Y-Lip,2,V-Y,Ink(0x95AEAA));
            Fill(X+3,V-Lip+1,U-X-6,3,Ink(0xC59555));
            for(float Pos=X+9;Pos<U;Pos+=PPM*.8f)
                Fill(Pos,V-Lip+5,4,Lip-7,Ink(0x324142));
            for(float Pos=Y+7;Pos<V;Pos+=PPM*.72f)
                Fill(X+4,Pos-Lip,U-X-8,2,Ink(0x233640));
            continue;
        }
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
        case 0:
        {
            const auto& P=Scenery[I];
            FieldArt(P.Art,P.At,P.Size);
            break;
        }
        case 1:
        {
            const auto& Body=Land->walls[I];
            auto At=Body.at;
            At.y+=Body.half.y;
            const bool bPowered=(Body.art==R::LittoralArt+4 && (Snapshot->camp.signal&R::bit(11))) ||
                (Body.art==R::AlpineArt+4 && (Snapshot->heat.pressure || (Snapshot->camp.signal&R::bit(12))));
            FieldArt(Body.art+int32(bPowered),At,Body.width);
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
            float Size=bLift?4.6f:ObjectWidth(Site.art);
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
            const int32 Sprite=bLift?120:Site.art+int32(bSwitch || (bCoastal && bCache && bTaken) || bHot || bEngaged);
            if(bHot)
            {
                Place(Site.at,X,Y);
                Glow(X,Y,PPM*5.f,Ink(0xFF993C,.46f),0,.72f);
                Ring(X,Y,PPM*5.f,.72f,float(Snapshot->heat.fires[Site.group])/R::Heat::burn,Ink(0xFFDC94,.63f),1.6f,60);
            }
            FieldArt(Sprite,Location,Size,bTaken?.65f:1.f);
            Place(Site.at,X,Y);
            const float P=Y-PPM*Size*.68f;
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
                if(R::distance(Site.at,Walker->at)<13 && !bCache && !R::near(*Land,Walker->at,Site.at) &&
                   Site.kind!=R::Site::Beacon)
                {
                    FString Tag=Words(R::verb(*Land,Snapshot->camp,I)).ToUpper();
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
            const bool bBoss=Kind==R::Hostile::Matron || Kind==R::Hostile::Lamplighter || Kind==R::Hostile::Auger;
            const bool bWarn=F.stance==R::Stance::Windup;
            const float Size=bBoss?5.1f:Kind==R::Hostile::Ox?4.1f:(Kind==R::Hostile::Brute || Kind==R::Hostile::Rockback)?3.7f:
                Kind==R::Hostile::Skitter?2.45f:3.1f;
            const int32 Offset=bFrost?int32(R::Hostile::Lynx):bShore?int32(R::Hostile::Hound):0;
            const auto At=*Visuals.threat(I);
            Avatar(At,F.aim,int32(Kind)-Offset,Size,F.stride,F.moving,bWarn,F.hurt,
                   false,bFrost?EReachInk::Frostkin:bShore?EReachInk::Littoral:EReachInk::Cast);
            Place(At,X,Y);
            const auto& Stats=R::species(Kind);
            const float Max=Stats.hp*(1.f+.15f*(Land->spawns[I].level-1));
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
            Ring(X,Y,PPM*.53f,.52f,1,bMe?Ink(0xF9D990,.72f):Aqua,1.5f,24);
            Avatar(At,P.aim,P.outfit*4+(P.gun-R::Carbine),3.15f,P.stride,P.moving,P.recovery>.035f,P.hurt,P.hp<=0,EReachInk::Rangers);
            const auto Passenger=R::wounded(*Snapshot,I);
            if(Passenger>=0)
            {
                const auto& Mate=Snapshot->crew[Passenger];
                Avatar(At+R::Vec{-.55f,-1.34f},P.aim,Mate.outfit*4+(Mate.gun-R::Carbine),
                       2.95f,0,false,false,0,true,EReachInk::Rangers);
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
            Avatar(At,Near?(Walker->at-At).unit():R::Vec{.3f,1},Type,3,Now,false,Near && FMath::Sin(Now*2)>0,0,false);
            break;
        }
        case 6:
        {
            const auto& P=Snapshot->drops[I];
            FieldArt(31,P.at,1.55f);
            Place(P.at,X,Y);
            Ring(X,Y,PPM*.54f,.56f,1,P.sealed?Aqua:Gold,1.35f,22);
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
    float Shade=Outside?FMath::Min(.59f,(1-Sky)*.71f+(bStorm?.22f:0.f)):.21f;
    Fill(0,0,W,H,Ink(Outside?0x0C2035:LastZone==1?0x061924:0x31171A,Shade));
    for(auto Item:Depth)
    {
        if(Item.Group!=0 || Scenery[Item.Index].Art!=32) continue;
        float X,Y;Place(Scenery[Item.Index].At,X,Y);
        const float Size=PPM*Scenery[Item.Index].Size;
        Glow(X+Size*.11f,Y-Size*.51f,Size*.52f,Ink(0xFFD590,.2f+Shade*.56f));
        Glow(X+Size*.12f,Y,Size*.89f,Ink(0xFFC375,.08f+Shade*.22f),0,.53f);
    }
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
        if(E.kind==R::Cue::Step && Age<.25f)
            Glow(X,Y+PPM*.9f,PPM*.47f,Ink(0xC6B595,.18f-Age*.68f),6);
    }
}
