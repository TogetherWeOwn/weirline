#include "ReachHUD.h"

#include "ReachPalette.h"

namespace R=Weirline::Reach;
using namespace ReachPalette;

void AReachHUD::Tides()
{
    const R::Vec Half{W/PPM*.5f+2.f,H/PPM*.695f*.5f+2.f};
    for(int32 I=0;I<430;++I)
    {
        const float Speed=.28f+.24f*FMath::Sin(I*3.13f);
        const float Phase=I*6.817f+Now*(.55f+Speed);
        const float Crest=.5f+.5f*FMath::Cos(Phase);
        R::Vec V;
        if(I<170)
        {
            V={398+5.68f*FMath::Sin(I*16.76f),20+FMath::Fmod(I*108.151f+Now*Speed,68.f)};
            if((V.y>31.5f && V.y<39.4f) || (V.y>67.5f && V.y<74.4f)) continue;
        }
        else
        {
            V={R::CoastX+FMath::Fmod(48.671f*I,128.f),88.18f+FMath::Fmod(I*6.372f+Now*Speed,7.7f)};
            if((V.y<93.3f && FMath::Abs(V.x-R::Harbour.x)<2.8f) ||
               (V.y<92.3f && FMath::Abs(V.x-R::Refuge.x)<2.6f)) continue;
        }
        if(FMath::Abs(Center.x-V.x)>Half.x || FMath::Abs(Center.y-V.y)>Half.y) continue;
        float X,Y;
        Place(V,X,Y);
        const float Size=PPM*(.06f+Crest*.36f);
        Stroke(X-Size,Y,X+Size,Y-2,1.3f,Ink(0xB9F6EB,.52f*Crest*Crest));
        if(Crest>.72f) Stroke(X-Size*.51f,Y+3,X+Size*.2f,Y+2,1,Ink(0xD5F9F3,.45f*Crest));
    }
    const auto& Camp=Snapshot->camp;
    for(int32 I=0;I<2;++I)
    {
        float X,Y;
        Place(I?R::Refuge:R::Harbour,X,Y);
        if(X< -PPM*11 || Y< -PPM*9 || X>W+PPM*11 || Y>H+PPM*9) continue;
        const int32 Count=int32(bool(Camp.signal&R::bit(8)))+int32(bool(Camp.signal&R::bit(9)))+
                          int32(bool(Camp.signal&R::bit(10)));
        for(int32 J=0;J<3;++J)
        {
            const float DX=X+PPM*(J-1)*1.12f;
            const float DY=Y+PPM*1.52f;
            const bool bActive=J<Count;
            Glow(DX,DY,PPM*.55f,Ink(bActive?0x3DE3CF:0x09191B,bActive?.77f:.61f),3,.7f);
            Ring(DX,DY,PPM*.28f,.72f,1,bActive?Aqua:Gold,1.5f,22);
        }
    }
}

void AReachHUD::Squalls()
{
    const auto Storm=R::squall(Snapshot->time);
    const bool bActive=Storm.pulse>=0;
    const bool bUnsafe=Storm.exposed(Walker->at);
    if(bActive)
    {
        const float Urgency=FMath::Clamp(1.f-Storm.pulse/135.f,0.f,1.f);
        const float Alpha=.04f+.13f*Urgency;
        const uint32 Color=Storm.pulse<37?0xFF9B53:0xFFE593;
        for(float X=Storm.first;X<R::CoastX+128;X+=R::Squall::interval)
        {
            float U,Top,V,End;
            const float Half=R::Squall::width*.5f;
            Place({X-Half,0},U,Top);
            Place({X+Half,96},V,End);
            if(V<0 || U>W) continue;
            const float Left=FMath::Max(0.f,U),Right=FMath::Min(W,V);
            Top=FMath::Max(0.f,Top);
            End=FMath::Min(H,End);
            Fill(Left,Top,Right-Left,End-Top,Ink(Color,Alpha));
            for(float Edge:{U,V})
            {
                const float Step=PPM*.41f;
                const float Start=Top+FMath::Fmod(Now*42.f,Step);
                for(float Y=Start;Y<End;Y+=Step)
                    Fill(Edge-1,Y,2,Step*.52f,Ink(Color,.45f+.4f*Urgency));
            }
            if(Storm.pulse<7)
            {
                const float BoltX=(U+V)*.5f;
                for(int32 I=0;I<22;++I)
                {
                    const float Step=(End-Top)/22;
                    const float Y=Top+I*Step;
                    Stroke(BoltX+PPM*.48f*FMath::Sin(I*47.7f),Y,
                           BoltX+PPM*.48f*FMath::Sin((I+1)*47.7f),Y+Step,2.1f,Ink(0xF9F8DF,.57f));
                }
            }
        }
        for(const auto At:{R::Harbour,R::Refuge})
        {
            float X,Y;Place(At,X,Y);
            if(X> -PPM*8 && X<W+PPM*8 && Y> -PPM*6 && Y<H+PPM*6)
            {
                Glow(X,Y,PPM*8,Ink(0x53FDD3,.18f),3,.72f);
                Ring(X,Y,PPM*8,.72f,1,Aqua,2.25f,80);
            }
        }
    }
    if(Walker->panel!=R::Page::Field || (!bActive && Storm.warning>(Walker->bag.count[R::Gauge]?900:150))) return;
    const auto Time=FString::Printf(TEXT("%.1f s"),(bActive?Storm.pulse:Storm.warning)*R::Tick);
    const auto Title=bUnsafe?TEXT("MOVE OUT OF THE LIGHT"):bActive?R::sheltered(Walker->at)?
                     TEXT("HARBOR SHELTER"):TEXT("KEEP CLEAR OF LIGHT"):TEXT("SQUALL APPROACHING");
    const auto Color=bUnsafe?Vermilion:bActive?Aqua:Gold;
    PaneBox(26,179,300,44,.94f);
    Fill(26,179,4,44,Color);
    Label(Title,42,193,15,Color,1,0,202,.7f);
    Label(Time,310,191,18,Milk,2,1,60);
    if(bActive) Bar(42,214,268,2,Storm.pulse/135.f,Color);
}
