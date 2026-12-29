#include "ReachGame.h"

#include <algorithm>

namespace Weirline::Reach
{
bool augerAlive(const Land& land,const State& state)
{
    for(int i=0;i<int(land.spawns.size());++i)
        if(land.spawns[i].type==Hostile::Auger) return !state.camp.cleared.test(i);
    return true;
}
bool whiteout(int time) { return time%2700>=2160; }

bool Heat::warm(const Land& land,Vec p) const
{
    if(sheltered(p)) return true;
    for(const auto& site:land.sites)
        if(site.kind==Site::Stove && fires[site.group]>0 && distance(p,site.at)<5 &&
           land.visible(p,site.at)) return true;
    return false;
}
void Heat::tick()
{
    if(pressure>0) --pressure;
    for(auto& fire:fires) if(fire>0) --fire;
}

void Game::temperature(int id)
{
    auto& p=state.crew[id];
    if(state.heat.warm(land,p.at))
    {
        p.warmth=std::min(100.f,p.warmth+Tick*10.f);
        return;
    }
    const float rate=whiteout(state.time)?2.4f:.88f;
    const float protection=(p.bag.count[Coat]?.5f:1.f)*(p.bag.count[Lining]?.7f:1.f);
    const float before=p.warmth;
    p.warmth=std::max(0.f,p.warmth-Tick*rate*protection);
    if(before>25 && p.warmth<=25)
    {
        p.message("Cold. Find a stove or drink hot broth",5);
        effect(Cue::Alert,p.at,p.at,id);
    }
    if(!p.warmth && state.frame%30==0) harm(id,3.f,false);
}
}
