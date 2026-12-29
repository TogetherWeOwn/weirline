#pragma once

#include "ReachGame.h"
#include <cmath>

namespace Weirline::Reach
{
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
inline Vec modelLight(float east,float north,float height,int cell,int rows)
{
    const float u=.5f+east/rigSpan;
    const float v=rigFeet-(tilt*north+rise*height)/rigSpan;
    return {(float(cell%16)+u)/16.f,(float(cell/16)+v)/rows};
}
}
