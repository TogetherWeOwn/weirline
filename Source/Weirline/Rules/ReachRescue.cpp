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

int wounded(const State& state,int who)
{
    if(who<0) return -1;
    for(int i=0;i<CrewSize;++i)
        if(state.crew[i].here && state.crew[i].rescuer==who) return i;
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

static bool canRecover(const Pickup& drop,const Runner& p,const Camp& camp,int who)
{
    if(drop.sealed && drop.owner!=who) return true;
    auto bag=p.bag;
    for(int i=0;i<Goods;++i)
        if(drop.load.count[i]>0 && bag.put(i,1,camp)) return true;
    return false;
}

FieldUse fieldUse(const Land& land,const State& state,int who)
{
    const int ally=patient(state,land,who);
    if(ally>=0) return {UseKind::Revive,ally};
    const auto& p=state.crew[who];
    const int site=closest(land,p.at);
    FieldUse choice{site<0?UseKind::None:UseKind::Operate,site};
    float best=Interact;
    if(site>=0) best=std::min(best,distance(p.at,land.sites[site].contact())+.05f);
    const bool occupied=carriedBy(state,who)>=0 || wounded(state,who)>=0;
    for(int k=0;k<int(state.drops.size());++k)
    {
        const auto& d=state.drops[k];
        if(!d.active() || (d.carrier>=0 && who!=d.owner)) continue;
        if(d.sealed && who!=d.owner && occupied) continue;
        const Vec at=location(state,d);
        const float gap=distance(p.at,at);
        if(gap>best || !land.visible(p.at,at)) continue;
        if(!canRecover(d,p,state.camp,who))
        {
            if(choice.kind==UseKind::None) choice.kind=UseKind::MakeSpace;
            continue;
        }
        choice={UseKind::Recover,k};
        best=gap;
    }
    return choice;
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

bool Game::lift(int id)
{
    auto& p=state.crew[id];
    if(p.panel!=Page::Field || carriedBy(state,id)>=0 || wounded(state,id)>=0) return false;
    const int who=patient(state,land,id);
    if(who<0) return false;
    auto& mate=state.crew[who];
    mate.rescuer=id;
    mate.at=p.at;
    p.reload=0;
    p.message("Carry your partner to a hoist");
    mate.message("Crew "+std::to_string(id+1)+" has you");
    effect(Cue::Aid,p.at,p.at,id);
    return true;
}

bool Game::setDown(int id)
{
    const int who=wounded(state,id);
    if(who>=0)
    {
        auto& mate=state.crew[who];
        mate.at=state.crew[id].at;
        mate.rescuer=-1;
        mate.message("Wait for help or return to the clinic",4);
        state.crew[id].message("Partner set down");
        return true;
    }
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
        if(d.carrier>=0 || carriedBy(state,id)>=0 || wounded(state,id)>=0) return false;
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

bool Game::landCrew(int id,Deal op)
{
    auto& p=state.crew[id];
    const int who=wounded(state,id);
    const bool loaded=!p.bag.empty() || carriedBy(state,id)>=0 ||
        (who>=0 && !state.crew[who].bag.empty());
    if((loaded || op==Deal::SignalRescue) && !spend(id,op,0,state.camp.revision)) return false;
    if(who>=0)
    {
        auto& mate=state.crew[who];
        mate.rescuer=-1;
        restore(mate);
        mate.hp=48;
        mate.vest=0;
        mate.at=Home+Vec{1,1};
        mate.message("Rescued. Your cargo is in the locker",6);
        orders[who]={};
    }
    p.at=Home;
    restore(p);
    p.message(who>=0?"Crew home. Both packs secure":"Ropewalk   /   Cargo safe",4);
    effect(Cue::Lift,p.at,p.at,id);
    return true;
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
