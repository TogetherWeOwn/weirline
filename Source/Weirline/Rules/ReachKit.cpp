#include "ReachGame.h"
#include <algorithm>

namespace Weirline::Reach
{
int fittingMask(const Camp& camp,const Runner& p,int gun)
{
    if(gun<Carbine || gun>Longshot) return 0;
    int mask=0;
    for(int i=Silencer;i<=Stock;++i)
        if(camp.has(i) && !(p.removed & fittingBit(gun,i))) mask|=1<<(i-Silencer);
    return mask;
}

int capacity(const Camp& camp,const Runner& p,int gun)
{
    if(p.removed & fittingBit(gun,Magazine)) return weapon(gun).capacity;
    return magazine(camp,gun);
}

int fieldReserve(const Camp& c,const Runner& p)
{
    return weapon(p.gun).start+(p.gun==Scattergun && fitted(c,p,Magazine)?4:0);
}

bool Game::fit(int id,Button key,int arg)
{
    auto& p=state.crew[id];
    const auto& c=state.camp;
    if(!sheltered(p.at)) return false;
    if(key==Button::LoadKit)
    {
        if(orders[id].restored || p.panel!=Page::Field || distance(p.at,Home)>2 || arg<0 || arg>=1<<18) return false;
        orders[id].restored=true;
        int gun=Carbine+(arg>>16);
        p.gun=c.has(gun)?gun:Carbine;
        p.removed=std::uint16_t(arg&65535);
        p.clip=capacity(c,p,p.gun);
        p.reserve=fieldReserve(c,p);
        p.reload=p.recovery=p.cooldown=0;
        return true;
    }
    if(p.panel!=Page::Store && p.panel!=Page::Bag) return false;
    const int flag=fittingBit(p.gun,arg);
    if(!flag || !c.has(arg)) return false;
    const bool install=key==Button::Attach;
    if(fitted(c,p,arg)==install) return false;
    const int rounds=p.clip+p.reserve;
    const int maxReserve=fieldReserve(c,p);
    if(install) p.removed&=std::uint16_t(~flag);
    else p.removed|=std::uint16_t(flag);
    const int adjustment=fieldReserve(c,p)-maxReserve;
    p.clip=std::min(p.clip,capacity(c,p,p.gun));
    p.reserve=std::max(0,rounds+adjustment-p.clip);
    p.reload=0;
    p.message(std::string(install?"Fitted  /  ":"Removed  /  ")+good(arg).name);
    effect(Cue::Reload,p.at,p.at,id);
    return true;
}
}
