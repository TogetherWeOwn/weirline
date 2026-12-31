#include "ReachGame.h"

namespace Weirline::Reach
{
bool riveterAlive(const Land& land,const Camp& camp)
{
    for(int i=0;i<int(land.spawns.size());++i)
        if(land.spawns[i].type==Hostile::Riveter) return !camp.cleared.test(i);
    return false;
}

Vec pressTarget(const Land& land,const State& state,Vec from)
{
    for(int i=0;i<int(land.spawns.size());++i)
    {
        const auto& nest=land.spawns[i];
        if(nest.type!=Hostile::Riveter) continue;
        if(i<int(state.threats.size()))
        {
            const auto& foe=state.threats[i];
            if(foe.hp>0 && distance(foe.at,from)<32 && land.visible(from,foe.at)) return foe.at;
        }
        return nest.at;
    }
    return from;
}

SiteAction pumpAction(const State& state,int who,Bay target)
{
    const auto dry=state.camp.rig.drained;
    if(dry==target) return {"Drained","This bay is dry. The opposite drain will flood it"};
    for(int i=0;i<CrewSize;++i)
    {
        const auto& mate=state.crew[i];
        if(!mate.here || i==who) continue;
        if(mate.task==Task::Divert) return {"Pump busy","Wait for the other drain"};
        if(dry!=Bay::None && bayAt(mate.at)==dry)
            return {"Occupied",dry==Bay::West?"Move the crew out of the west bay first":"Move the crew out of the east bay first"};
    }
    return {target==Bay::West?"Drain west":"Drain east"};
}

SiteAction socketAction(const Land& land,const State& state,int who,int socket)
{
    const auto& camp=state.camp;
    if(camp.rig.fitted[socket]) return {"Fitted","This part is already installed"};
    if(riveterAlive(land,camp)) return {"Guarded","Stop the Riveter at the north press"};
    if(socket==0 && !state.crew[who].bag.count[Cam]) return {"Cam needed","Bring the bronze cam from the west bay"};
    if(socket==1 && !state.crew[who].bag.count[Spindle]) return {"Spindle needed","Bring the drive spindle from the east bay"};
    return {socket==0?"Fit cam":"Fit spindle"};
}
}
