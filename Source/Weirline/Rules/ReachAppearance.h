#pragma once

#include "ReachGame.h"
#include <cmath>

namespace Weirline::Reach
{
struct CargoView
{
    int tile;
    std::array<int,3> samples{-1,-1,-1};
    int count=0;
};
inline CargoView cargoView(const Land& land,const State& state,int owner,int site)
{
    const int group=land.sites[site].group;
    const auto& c=state.camp;
    const int base=group<20?group:group<WestCradle?64+(group-20)*3:80+(group-WestCradle)*3;
    const int step=group<20?20:1;
    if(c.visited.test(site)) return {base+2*step};
    if(actionAt(land,state,owner,site).blocked)
    {
        if(group==WestCradle) return {92};
        if(group==EastCrate) return {93};
        if(group==RegulatorCradle) return {94};
        return {group==10?60:group==13?61:group==19?62:79};
    }
    const auto& p=state.crew[owner];
    const auto partial=c.partial.find(site);
    const bool searching=p.panel==Page::Loot && p.site==site;
    if(!searching && partial==c.partial.end()) return {base};
    CargoView view{base+step};
    const Pile& stock=searching?p.contents:partial->second;
    for(int i=0;i<Goods && view.count<int(view.samples.size());++i)
        if(stock[i]) view.samples[view.count++]=i;
    return view;
}

inline int weaponModel(const Camp& camp,const Runner& runner,int gun)
{
    const int mask=runner.visibleParts>=0 && runner.gun==gun?runner.visibleParts:fittingMask(camp,runner,gun);
    return (gun-Carbine)+4*mask;
}

inline int heading(Vec aim)
{
    return (int(std::round(std::atan2(aim.x,-aim.y)*1.27323954473516f))+8)%8;
}

inline constexpr double projectionAngle(int cell)
{
    return (2-cell%8)*.7853981633974483;
}

inline int gait(bool moving,float stride,bool striking)
{
    constexpr int walk[]={1,2,3,2};
    return striking?4:moving?walk[int(std::floor(stride*2.1f))&3]:0;
}

struct Appearance
{
    int coat,step,gun,direction;
    int body() const { return coat*5+step; }
    int bodyLight() const { return 8*body()+direction; }
    int gunLight() const { return 8*gun+direction; }
};

inline Appearance appearance(const Camp& camp,const Runner& p)
{
    return {p.outfit,gait(p.moving,p.stride,p.recovery>.035f),weaponModel(camp,p,p.gun),heading(p.aim)};
}

inline constexpr float tilt=.72f;
inline constexpr float rise=.6939740629159f;
inline constexpr float rigFeet=.828125f;
inline constexpr float rigSpan=2.72f;
inline int fixtureCell(const Land& land,const State& state,int owner,int site)
{
    const auto& s=land.sites[site];
    const auto& rig=state.camp.rig;
    if(s.kind==Site::Cache && s.group>=WestCradle && s.group<=RegulatorCradle)
        return 8+cargoView(land,state,owner,site).tile-80;
    if(s.kind==Site::Pump) return 23+(int(rig.drained)==s.group);
    if(s.kind==Site::Socket) return 25+2*s.group+int(rig.fitted[s.group]);
    return -1;
}

inline constexpr float fixtureWidth(int cell)
{
    return cell<23?2.54f:cell<25?3.5f:3.1f;
}

inline Vec fixtureLight(float east,float north,float height,int cell)
{
    const float u=.5f+east;
    const float v=(cell<23?.887f:.868f)-tilt*north-rise*height;
    return {(float(cell%8)+u)/8.f,(float(cell/8)+v)/4.f};
}

inline Vec modelLight(float east,float north,float height,int cell,int rows)
{
    const float u=.5f+east/rigSpan;
    const float v=rigFeet-(tilt*north+rise*height)/rigSpan;
    return {(float(cell%16)+u)/16.f,(float(cell/16)+v)/rows};
}
}
