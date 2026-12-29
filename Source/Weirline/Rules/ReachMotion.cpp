#include "ReachMotion.h"

#include <algorithm>

namespace Weirline::Reach
{
void Motion::reset()
{
    runners={};
    foes.clear();
    fight.reset();
    lastFrame=lastOwner=lastDay=-1;
    remaining=age=0;
}

std::optional<Vec> Motion::crew(int index) const
{
    return index>=0 && index<CrewSize?runners[index].shown:std::nullopt;
}

std::optional<Vec> Motion::threat(int index) const
{
    return index>=0 && std::size_t(index)<foes.size()?foes[index].shown:std::nullopt;
}

void Motion::update(const Land& land,const State& state,int owner,float seconds)
{
    if(owner<0 || owner>=CrewSize || !state.crew[owner].here)
    {
        reset();
        return;
    }
    constexpr int packetTicks=2;
    const auto eye=state.crew[owner].at;
    const int steps=lastFrame>=0 && state.frame>=lastFrame?state.frame-lastFrame:-1;
    const bool fresh=steps!=0;
    const float gap=steps*Tick;
    age+=seconds;
    if(steps<0 || steps>2*packetTicks || lastOwner!=owner || lastDay!=state.camp.day ||
       zone(observer)!=zone(eye) || distance(eye,observer)>1.f ||
       !std::isfinite(age) || seconds<0 || age>(2*packetTicks+1)*Tick)
    {
        remaining=0;
    }
    else if(fresh) remaining=std::min(gap,packetTicks*Tick);
    const float fraction=seconds>=0 && seconds<remaining?seconds/remaining:1.f;
    remaining=fraction<1?remaining-seconds:0.f;
    if(fresh) age=0;
    auto place=[&](Track& track,const auto& actor,float speed,bool moving,bool enemy)
    {
        Vec at=actor.at;
        constexpr float wireRounding=.02f;
        if(track.shown && moving && actor.hurt<=0 && fraction<1 &&
           actor.hp==track.hp && actor.stride>=track.stride && at!=*track.shown &&
           (fresh?distance(at,track.sample)<=speed*gap+wireRounding:at==track.sample) &&
           (!fresh || land.sweep(*track.shown,at,state.camp.has(Winch))))
        {
            const auto offset=*track.shown-at;
            const float limit=enemy?Radius:.5f;
            const Vec next=at+offset*std::min(1.f-fraction,limit/offset.size());
            if(!enemy || land.visible(eye,next)) at=next;
        }
        track={at,actor.at,actor.hp,actor.stride};
    };
    for(int id=0;id<CrewSize;++id)
    {
        auto& track=runners[id];
        const auto& p=state.crew[id];
        if(!p.here || zone(p.at)!=zone(eye)) {track={};continue;}
        bool moving=id!=owner && p.moving && p.task==Task::Free && p.hp>0 && p.recovery<=0;
        if(moving && fresh)
            for(const auto& e:state.effects)
                if(e.source==id && e.born>lastFrame && (e.kind==Cue::Shot || e.kind==Cue::Blast ||
                   e.kind==Cue::Burst || e.kind==Cue::Swing)) moving=false;
        place(track,p,6.6f,moving,false);
    }
    fight.reset();
    foes.resize(std::min(state.threats.size(),land.spawns.size()));
    for(std::size_t id=0;id<foes.size();++id)
    {
        auto& track=foes[id];
        const auto& f=state.threats[id];
        if(f.hp<=0 || f.stance==Stance::Dead || !land.visible(eye,f.at)) {track={};continue;}
        const bool moving=f.moving && f.stance!=Stance::Windup && f.stance!=Stance::Recover;
        const auto kind=land.spawns[id].type;
        place(track,f,species(kind).speed,moving,true);
        const bool armed=f.stance==Stance::Windup;
        if(boss(kind) && (armed || f.stance==Stance::Chase || f.stance==Stance::Recover))
        {
            const int hundredths=int(std::lround(100.f*f.wait));
            const int left=armed?std::max(1,(hundredths+9)/10):0;
            fight=Duel{int(id),*track.shown-eye,left,armed && blast(kind,f).hits(eye)};
        }
    }
    lastOwner=owner;
    lastFrame=state.frame;
    lastDay=state.camp.day;
    observer=eye;
}
}
