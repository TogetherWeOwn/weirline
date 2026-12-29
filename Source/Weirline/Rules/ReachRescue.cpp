#include "ReachGame.h"
#include <algorithm>

namespace Weirline::Reach
{
int carriedBy(const State& state,int who)
{
    if(who<0) return -1;
    for(int i=0;i<int(state.drops.size());++i)
        if(state.drops[i].carrier==who) return i;
    return -1;
}

int openRescues(const State& state)
{
    return int(std::count_if(state.drops.begin(),state.drops.end(),[](const Pickup& d){return d.sealed;}));
}

Vec location(const State& state,const Pickup& pack)
{
    return pack.carrier<0?pack.at:state.crew[pack.carrier].at;
}

int parcel(const State& state,const Land& land,Vec p,int who)
{
    int index=-1;
    float best=Interact;
    const bool occupied=carriedBy(state,who)>=0;
    for(int k=0;k<int(state.drops.size());++k)
    {
        const auto& d=state.drops[k];
        if(!d.active()) continue;
        if(d.carrier>=0 && (who<0 || who!=d.owner)) continue;
        if(d.sealed && who!=d.owner && occupied) continue;
        Vec at=location(state,d);
        float gap=distance(p,at);
        if(gap<=best && land.visible(p,at)) {index=k;best=gap;}
    }
    return index;
}

int rescuePoint(const Land& land,const Runner& p)
{
    if(p.clinic>=0 && p.clinic<int(land.sites.size()) && land.sites[p.clinic].kind==Site::Clinic)
        return p.clinic;
    for(int i=0;i<int(land.sites.size());++i)
        if(land.sites[i].kind==Site::Clinic) return i;
    return -1;
}

void Game::drop(const Bag& bag,Vec at,int owner,bool sealed)
{
    if(bag.empty()) return;
    for(auto& d:state.drops) if(!d.active()) {d={at,bag,owner,sealed};return;}
    state.drops.push_back({at,bag,owner,sealed});
}

bool Game::setDown(int id)
{
    int index=carriedBy(state,id);
    if(index<0) return false;
    auto& p=state.crew[id];
    auto& d=state.drops[index];
    d.at=p.at;
    d.carrier=-1;
    p.message("Rescue pack set down");
    return true;
}

bool Game::retrieve(int id,int index)
{
    auto& p=state.crew[id];
    auto& d=state.drops[index];
    if(d.sealed && d.owner!=id)
    {
        if(d.carrier>=0 || carriedBy(state,id)>=0) return false;
        d.carrier=id;
        p.message("Pack slung. Bring it to a hoist or its owner",5);
        if(valid(d.owner))
            state.crew[d.owner].message("Crew "+std::to_string(id+1)+" is carrying your pack",5);
        effect(Cue::Collect,p.at,p.at,id);
        return true;
    }
    bool picked=false;
    for(int i=0;i<Goods;++i)
        while(d.load.count[i]>0 && p.bag.put(i,1,state.camp))
        {
            --d.load.count[i];
            picked=true;
        }
    if(d.load.empty())
    {
        if(valid(d.carrier)) state.crew[d.carrier].message("Pack returned to its owner");
        d={};
        p.message("Pack recovered");
    }
    else p.message(picked?"Some supplies remain":"Make space in your pack");
    if(picked) effect(Cue::Collect,p.at,p.at,id);
    return picked;
}

void Game::evacuate(int id)
{
    auto& p=state.crew[id];
    Camp next=state.camp;
    ++next.downs;
    if(!store(next))
    {
        p.message("Rescue waiting for a save");
        p.fallen=1;
        return;
    }
    setDown(id);
    const bool lost=!p.bag.empty();
    drop(p.bag,p.at,id,true);
    p.bag={};
    const int clinic=rescuePoint(land,p);
    p.at=clinic>=0?land.sites[clinic].at:Home;
    restore(p);
    p.hp=28;
    p.vest=0;
    p.dressings=0;
    p.invulnerable=3;
    p.message(lost?"Treat here. Your pack is sealed in the field":"Use the clinic to recover",6);
    orders[id]={};
    effect(Cue::Aid,p.at,p.at,id);
}
}
