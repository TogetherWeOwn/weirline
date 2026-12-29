#include "ReachHUD.h"

#include "ReachPalette.h"

namespace R=Weirline::Reach;
using namespace ReachPalette;

void AReachHUD::Snow()
{
    const bool bBlowing=R::whiteout(Snapshot->time);
    const float Chill=1.f-Walker->warmth*.01f;
    const float Gust=1.f+.25f*FMath::Sin(2.4f*Now);
    const int32 Flakes=bBlowing?550:212;
    const float Scroll=bBlowing?415.f:48.f;
    if(bBlowing)
    {
        Fill(0,0,W,H,Ink(0xE2F8FF,.1f*Gust));
        for(int32 I=0;I<16;++I)
        {
            const float X=FMath::Fmod(I*197.16f+Now*(220+I*23),W+1220)-610;
            const float Y=H*(.51f+.51f*FMath::Sin(I*3.13f+Now*.27f+I*I*.41f));
            Glow(X,Y,620,Ink(0xD6EEFF,.26f),6,.32f);
        }
    }
    for(int32 I=0;I<Flakes;++I)
    {
        const float Height=.44f+.1f*(I%13);
        const float X=FMath::Fmod(W*1.6f+I*153.7f+Scroll*Height*Now+
            (bBlowing?40.f:20.f)*FMath::Sin(I+Now*1.73f)-Center.x*3.f*Height,W+100)-50;
        const float Y=FMath::Fmod(H*3.f+I*91.7f+Height*Now*54.f-Center.y*2.7f*Height,H+62)-31;
        const auto Tint=Ink(0xF4FCFF,.26f+.28f*Height);
        if(bBlowing) Stroke(X,Y,X+Height*14*Gust,Y+3.1f,Height*1.23f,Tint);
        else Fill(X,Y,2*Height,2.4f*Height,Tint);
    }
    const float Frost=.13f*int32(bBlowing)+.61f*Chill*Chill;
    if(Frost>.02f) Glow(W*.5f,H*.5f,W*.51f,Ink(0xADDFFF,Frost),5,H/W);
    for(const auto& Item:Depth)
    {
        if(Item.Group!=2) continue;
        const auto& S=Land->sites[Item.Index];
        if(S.kind!=R::Site::Stove || !Snapshot->heat.fires[S.group]) continue;
        float X,Y;Place(S.at,X,Y);
        for(int32 I=0;I<9;++I)
        {
            const float T=FMath::Fmod(Now*.7f+I*.71f,1.f);
            Glow(X+PPM*(.3f+T*T*Gust),Y-PPM*(2.45f+2.7f*T),PPM*(.14f+T*.58f),Ink(0xC8D1CC,.49f*(1.f-T)),6,1.35f);
        }
    }
}

void AReachHUD::MountainHazards()
{
    const auto& Heat=Snapshot->heat;
    const float X=26,Y=H-178;
    const bool bWarming=Heat.warm(*Land,Walker->at);
    const bool bBlowing=R::whiteout(Snapshot->time);
    const auto Color=bWarming?Gold:Walker->warmth<25?Vermilion:Ink(0xA8DCFF);
    PaneBox(X,Y,343,52,.94f);
    Tile(EReachInk::Items,Walker->bag.count[R::Coat]?R::Coat:R::Broth,X+9,Y+5,41,41);
    Label(TEXT("WARMTH   ")+Number(FMath::CeilToInt(Walker->warmth))+TEXT("%"),X+58,Y+10,15,Color,1,0,134,1);
    const int32 Seconds=(2700-Snapshot->time%2700+29)/30;
    FString Tag=bWarming?TEXT("SHELTER"):bBlowing?TEXT("WHITEOUT   ")+Number(Seconds)+TEXT(" s"):
        TEXT("STORM IN   ")+Number(Seconds-18)+TEXT(" s");
    Label(Tag,X+325,Y+10,14,Color,1,1,136,.8f);
    Bar(X+58,Y+34,267,5,Walker->warmth*.01f,Color);
    if(Heat.pressure<=0) return;
    const float Left=W*.5f-157;
    PaneBox(Left,27,314,63,.95f);
    const auto Steam=Heat.pressure<150?Vermilion:Gold;
    Tile(EReachInk::Foundry,27,Left+7,34,46,46);
    Label(TEXT("HIGH SIGNAL"),Left+62,42,18,Milk,1,0,146,1.4f);
    Label(FString::Printf(TEXT("%.1f s"),Heat.pressure*R::Tick),Left+292,39,22,Steam,2,1);
    const auto Remaining=FMath::Min(Heat.pressure,R::Heat::pump);
    Bar(Left+62,72,230,5,float(Remaining)/R::Heat::pump,Steam);
    if(Heat.pressure>R::Heat::pump)
        Bar(Left+62,63,230,4,float(Heat.pressure-R::Heat::pump)/(R::Heat::assisted-R::Heat::pump),Aqua);
}
