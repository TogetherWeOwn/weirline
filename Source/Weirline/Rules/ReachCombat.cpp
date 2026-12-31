#include "ReachGame.h"

#include <algorithm>
#include <cmath>

namespace Weirline::Reach
{
namespace
{
void decay(float& timer) { timer=std::max(0.f,timer-Tick); }
Vec turn(Vec v,float angle)
{
    const float s=std::sin(angle),c=std::cos(angle);
    return {v.x*c-v.y*s,v.y*c+v.x*s};
}
float bodyDistance(Vec at,Vec direction,Vec center,float radius)
{
    const Vec u=center-at;
    const float along=u.dot(direction);
    const float cross=u.y*direction.x-u.x*direction.y;
    if(std::abs(cross)>radius || along< -radius) return 10000;
    return std::max(0.f,along-std::sqrt(std::max(0.f,radius*radius-cross*cross)));
}
}
bool Blast::hits(Vec p) const
{
    for(int i=0;i<count;++i) if(distance(centers[i],p)<radius) return true;
    return false;
}
Blast blast(Hostile kind,const Foe& f)
{
    if(kind==Hostile::Riveter)
    {
        const auto axis=f.aim.unit()*2.9f;
        const Vec side{-axis.y,axis.x};
        const auto c=f.marked;
        return {{c,c+axis+side,c+axis-side,c-axis+side,c-axis-side},5,2.1f};
    }
    if(kind==Hostile::TorchHand)
    {
        const auto axis=f.aim.unit()*2.1f;
        return {{f.marked,f.marked-axis,f.marked-axis*2},3,1.35f};
    }
    if(kind==Hostile::Weighmaster)
    {
        const auto axis=f.aim.unit();
        const Vec side=Vec{-axis.y,axis.x}*3.4f;
        const auto fork=f.marked+axis*2.35f;
        return {{f.marked,fork-side,fork+side},3,2.25f};
    }
    if(kind==Hostile::Auger)
    {
        const auto axis=f.aim.unit()*3.75f;
        return {{f.marked,f.marked-axis,f.marked+axis},3,2.1f};
    }
    if(kind==Hostile::Lamplighter)
    {
        const Vec side=Vec{-f.aim.y,f.aim.x}.unit()*4.25f;
        return {{f.marked,f.marked-side,f.marked+side},3,1.8f};
    }
    if(kind==Hostile::Matron || kind==Hostile::Smelter)
        return {{f.marked},1,kind==Hostile::Matron?2.45f:1.75f};
    return {};
}
Squall squall(int time)
{
    constexpr int period=3240,duration=540,spacing=135;
    const int stage=time%period-(period-duration);
    if(stage<0) return {-stage,-1,0};
    const int pass=stage/spacing;
    return {0,spacing-1-stage%spacing,CoastX+2.f+4.f*pass};
}
bool Squall::exposed(Vec p) const
{
    if(pulse<0 || zone(p)!=Zone::Headland || sheltered(p)) return false;
    return std::abs(std::remainder(p.x-first,interval))<=width*.5f;
}
void Game::advance(int id)
{
    auto& p=state.crew[id];
    auto& o=orders[id];
    if(o.age<10) ++o.age; else o.in={};
    decay(p.noteTime);
    decay(p.invulnerable);
    decay(p.hurt);
    decay(p.confirmed);
    decay(p.cooldown);
    decay(p.recovery);
    p.sprint=p.moving=p.focus=false;
    if(p.hp<=0)
    {
        if(p.rescuer>=0) return;
        decay(p.fallen);
        if(p.fallen>0) return;
        evacuate(id);
        return;
    }
    const auto& c=state.camp;
    if(zone(p.at)==Zone::Glacier)
    {
        temperature(id);
        if(p.hp<=0) return;
    }
    const bool safe=sheltered(p.at);
    if(!safe)
    {
        if(zone(p.at)==Zone::Tollwater)
        {
            for(int i=0;i<int(std::size(Rails));++i)
            {
                const auto& rail=Rails[i];
                if(!rail.contains(p.at) || !liveRail(land,c,i)) continue;
                const int ticks=rail.untilPulse(state.time);
                if(ticks==48) effect(Cue::Alert,p.at,p.at,id);
                if(ticks==0)
                {
                    effect(Cue::Arc,rail.at,p.at,-1);
                    harm(id,p.bag.count[Boots]?6.f:24.f,false);
                    if(p.hp<=0) return;
                }
            }
        }
        if(zone(p.at)==Zone::Headland)
        {
            const auto storm=squall(state.time);
            if(storm.pulse==45 && storm.exposed(p.at)) effect(Cue::Alert,p.at,p.at,id);
            if(storm.pulse==0 && storm.exposed(p.at))
            {
                effect(Cue::Enemy,p.at+Vec{.65f,-7.f},p.at,-1);
                harm(id,p.bag.count[Helm]?8.f:16.f,false);
                if(p.hp<=0) return;
            }
        }
        p.water=std::max(0.f,p.water-Tick*(c.has(Still)?.085f:.185f));
        if(p.bleeding>0)
        {
            decay(p.bleeding);
            if(state.frame%30==0) harm(id,1,false);
            if(p.hp<=0) return;
        }
    }
    if(p.reload>0)
    {
        decay(p.reload);
        if(p.reload<=0)
        {
            int need=capacity(c,p,p.gun)-p.clip;
            int n=std::min(need,p.reserve);
            p.clip+=n;
            p.reserve-=n;
            auto& rounds=p.bag.count[weapon(p.gun).ammo];
            n=std::min(need-n,rounds);
            p.clip+=n;
            rounds-=n;
        }
    }
    if(p.panel!=Page::Field) return;
    const auto& cmd=o.in;
    if(p.task!=Task::Free)
    {
        if(cmd.move.size()>.25f || cmd.fire)
        {
            close(p);
            p.message("Interrupted",1.3f);
        }
        else
        {
            decay(p.remaining);
            if(p.remaining<=0) finish(id);
            return;
        }
    }
    if(cmd.aim.size()>.1f) p.aim=cmd.aim.unit();
    else if(cmd.move.size()>.1f && !cmd.focus && !cmd.fire) p.aim=cmd.move.unit();
    if(p.stamina>28) o.exhausted=false;
    p.focus=cmd.focus;
    const bool hauling=carriedBy(state,id)>=0 || wounded(state,id)>=0;
    const bool running=!hauling && cmd.sprint && !o.exhausted && !p.focus && !cmd.fire && p.reload<=0 && cmd.move.size()>.2f;
    if(running)
    {
        p.stamina=std::max(0.f,p.stamina-Tick*(c.trained(Skill::Wayfinding)?11.25f:15.f));
        if(p.stamina==0) o.exhausted=true;
    }
    else p.stamina=std::min(100.f,p.stamina+Tick*(p.water>0?12.f:3.f));
    const float weight=float(p.bag.weight())/p.bag.capacity(c);
    const bool wet=c.rig.wet(p.at);
    const float wade=wet?(p.bag.count[Gaiters]?.96f:.61f):1.f;
    const float haul=hauling?(p.bag.count[Sling]?.98f:.81f):1.f;
    const float speed=(running?6.6f:p.focus?2.45f:4.15f)*(1.f-.23f*weight)*(p.reload>0?.83f:1.f)*haul*wade;
    Vec at=land.move(p.at,cmd.move*(speed*Tick),c.has(Winch));
    float diff=distance(at,p.at);
    if(diff>.002f)
    {
        const int footstep=int(p.stride*1.03f);
        p.stride+=diff;
        p.moving=true;
        p.sprint=running;
        p.at=at;
        if(int(p.stride*1.03f)!=footstep)
        {
            if(running && !safe) noise(p.at,wet && !p.bag.count[Gaiters]?14.f:6.f);
            effect(Cue::Step,p.at,p.at,id);
        }
    }
    if(cmd.fire && !p.cooldown && !p.reload)
    {
        if(p.clip>0) strike(id,false);
        else if(p.reserve || p.bag.count[weapon(p.gun).ammo]) act(id,Button::Reload);
        else if(!p.noteTime) p.message("Empty. Use a hand strike or resupply");
    }
}
void Game::noise(Vec source,float radius)
{
    for(auto& f:state.threats)
    {
        if(f.stance==Stance::Dead || f.stance==Stance::Windup || f.stance==Stance::Recover ||
           f.stance==Stance::Chase || zone(f.at)!=zone(source) || distance(f.at,source)>radius) continue;
        f.stance=Stance::Listen;
        f.destination=source;
        f.memory=5;
    }
}
void Game::strike(int id,bool melee)
{
    auto& p=state.crew[id];
    const auto& c=state.camp;
    const auto& w=weapon(p.gun);
    const bool shotgun=p.gun==Scattergun;
    const float reach=melee?1.95f:w.range*(fitted(c,p,Scope)?1.18f:1.f);
    float spread=w.spread*(p.moving && !c.trained(Skill::SteadyHands)?1.45f:1.f)*(p.focus?.42f:1.f)*(fitted(c,p,Stock)?.72f:1.f);
    if(p.recovery>0) spread*=1.35f;
    if(shotgun) spread=std::max(.105f,spread);
    if(!melee) --p.clip;
    p.cooldown=melee?.56f:w.cycle;
    p.recovery=melee?.27f:fitted(c,p,Stock)?.13f:.22f;
    noise(p.at,melee?4.f:fitted(c,p,Silencer)?8.f:shotgun?28.f:21.f);
    const int count=melee?1:w.pellets;
    for(int ray=0;ray<count;++ray)
    {
        float deviation=melee?0.f:((2.f*(ray+random())/count)-1.f)*spread;
        Vec aim=turn(p.aim,deviation);
        int hit=-1;
        float range=reach*land.ray(p.at,p.at+aim*reach,false,false);
        for(int k=0;k<int(state.threats.size());++k)
        {
            auto& f=state.threats[k];
            if(f.stance==Stance::Dead || zone(f.at)!=zone(p.at)) continue;
            const auto type=land.spawns[k].type;
            const float radius=boss(type)?1.22f:
                (type==Hostile::Brute || type==Hostile::Rockback || type==Hostile::Ox || type==Hostile::Breaker || type==Hostile::HullGuard)?.74f:.57f;
            float contact=bodyDistance(p.at,aim,f.at,radius+(melee?.5f:0.f));
            if(contact<range && land.visible(p.at,f.at)) {hit=k;range=contact;}
        }
        const Cue cue=melee?Cue::Swing:shotgun?Cue::Blast:p.gun==Automatic?Cue::Burst:Cue::Shot;
        effect(cue,p.at,p.at+aim*range,id);
        if(hit<0) continue;
        auto& f=state.threats[hit];
        p.confirmed=.22f;
        f.hurt=.15f;
        effect(Cue::Hit,f.at,f.at,id);
        const auto type=land.spawns[hit].type;
        const bool shell=(type==Hostile::Rockback || type==Hostile::Breaker || type==Hostile::HullGuard) && f.stance!=Stance::Recover &&
                         f.aim.dot(aim)<-.35f;
        const float damage=melee?(p.bag.count[IceAxe]?54.f:27.f):w.damage*(c.has(Tools)?1.12f:1.f)*(shotgun?1.f-.45f*range/reach:1.f);
        f.hp-=damage*(shell?.42f:1.f);
        if(f.hp<=0) defeat(hit,id);
        else if(f.stance==Stance::Roam || f.stance==Stance::Listen)
        {
            f.stance=Stance::Listen;
            f.destination=p.at;
            f.memory=6;
        }
    }
}
void Game::defeat(int index,int by)
{
    Foe& f=state.threats[index];
    const auto& nest=land.spawns[index];
    Camp next=state.camp;
    next.cleared.mark(index);
    next.renown+=nest.level*2;
    if(!store(next))
    {
        f.hp=1;
        state.crew[by].message("Cannot save this encounter");
        return;
    }
    ++state.crew[by].kills;
    f.hp=0;
    f.stance=Stance::Dead;
    f.moving=false;
    Bag prize;
    switch(nest.type)
    {
    case Hostile::Forager:prize.count[Cloth]=2;prize.count[Cable]=1;break;
    case Hostile::Skitter:prize.count[Resin]=2;prize.count[Fish]=1;break;
    case Hostile::Rifle:prize.count[RifleAmmo]=14;prize.count[Wrap]=1;break;
    case Hostile::Brute:prize.count[Cog]=1;prize.count[Scrap]=2;break;
    case Hostile::Warden:prize.count[Chip]=1;prize.count[HeavyAmmo]=8;break;
    case Hostile::Smelter:prize.count[Coal]=3;prize.count[Shells]=6;break;
    case Hostile::Hound:prize.count[Fish]=2;prize.count[Resin]=1;break;
    case Hostile::Rockback:prize.count[Ceramic]=2;prize.count[Kelp]=2;break;
    case Hostile::Spear:prize.count[RifleAmmo]=20;prize.count[Flare]=1;break;
    case Hostile::Lynx:prize.count[Cloth]=2;prize.count[Broth]=1;break;
    case Hostile::Hunter:prize.count[RifleAmmo]=21;prize.count[Coal]=2;break;
    case Hostile::Ox:prize.count[Quartz]=1;prize.count[Cloth]=3;break;
    case Hostile::FloodDog:prize.count[Cloth]=1;prize.count[Pitch]=1;break;
    case Hostile::YardScout:prize.count[Fuse]=1;prize.count[RifleAmmo]=25;break;
    case Hostile::Breaker:prize.count[Spool]=1;prize.count[Wrap]=2;break;
    case Hostile::TowRat:prize.count[Cork]=1;prize.count[Cloth]=1;break;
    case Hostile::TorchHand:prize.count[Grease]=1;prize.count[RifleAmmo]=24;break;
    case Hostile::HullGuard:prize.count[Cable]=2;prize.count[Wrap]=2;break;
    case Hostile::Riveter:
        prize.count[Oiler]=1;prize.count[Trauma]=2;
        for(auto& mate:state.crew)
            if(mate.here) mate.message(state.camp.rig.assembled()?"Riveter down. The press is ready":"Riveter down. Fit both parts at the north press",5);
        break;
    case Hostile::Weighmaster:
        prize.count[Spool]=2;prize.count[HeavyAmmo]=12;prize.count[Trauma]=1;
        for(auto& p:state.crew) if(p.here && zone(p.at)==Zone::Tollwater)
            p.message(liveCount(land,state.camp)?"Weighmaster down. Disconnect the remaining rails":"Weighmaster down. Search the bonded safe",5);
        break;
    case Hostile::Auger:
        prize.count[Insulator]=2;prize.count[Trauma]=2;prize.count[Heater]=1;
        for(auto& p:state.crew) if(p.here) p.message("Auger down. Release the cell at the spindle",5);
        break;
    case Hostile::Lamplighter:
        prize.count[Gimbal]=1;prize.count[Bearing]=2;prize.count[Trauma]=1;
        for(auto& p:state.crew) if(p.here) p.message("Lamplighter down. Align the three receivers and lens",6);
        break;
    case Hostile::Matron:
        prize.count[Key]=1;prize.count[Bearing]=2;prize.count[Chip]=2;
        for(auto& p:state.crew) if(p.here) p.message("The Matron has fallen. Reach the main turbine",6);
        break;
    }
    drop(prize,f.at,-1);
    effect(Cue::Fall,f.at,f.at,-1);
}
void Game::harm(int id,float damage,bool bleed)
{
    auto& p=state.crew[id];
    if(p.hp<=0 || p.invulnerable>0 || sheltered(p.at)) return;
    const float absorbed=std::min(p.vest,damage*.64f);
    p.vest-=absorbed;
    p.hp=std::max(0.f,p.hp-damage+absorbed);
    if(bleed && !absorbed) p.bleeding=16;
    if(damage>1)
    {
        p.hurt=.36f;
        if(p.task!=Task::Free || p.panel==Page::Loot) {close(p);p.message("Hit! Get to cover",1.3f);}
        effect(Cue::Hit,p.at,p.at,-1);
    }
    if(p.hp>0) return;
    close(p);
    setDown(id);
    bool alone=true;
    for(const auto& mate:state.crew) if(mate.here && mate.hp>0) alone=false;
    p.fallen=alone?3.5f:24;
    p.reload=0;
    p.moving=false;
    p.message(alone?"The clinic will bring you back":"Wait for aid or return to the clinic",24);
    effect(Cue::Fall,p.at,p.at,id);
}
void Game::moveFoe(int index,Vec goal,float speed)
{
    Foe& f=state.threats[index];
    const bool bridge=state.camp.has(Winch);
    if(sheltered(goal) || zone(f.at)!=zone(goal)) return;
    Vec& next=paths[index];
    if(land.sweep(f.at,goal,bridge)) next=goal;
    else if((state.frame+index)%17==0 || !land.open(next,bridge))
    {
        auto route=land.path(f.at,goal,bridge);
        next=route.empty()?f.at:route.front();
    }
    const float gap=distance(next,f.at);
    if(gap<.035f) return;
    Vec v=(next-f.at).unit();
    Vec moved=land.move(f.at,v*std::min(gap,speed*Tick),bridge);
    if(sheltered(moved)) return;
    float diff=distance(moved,f.at);
    if(diff<.001f) return;
    f.moving=true;
    f.aim=v;
    f.stride+=diff;
    f.at=moved;
}

void Game::pursue(int index)
{
    auto& f=state.threats[index];
    if(f.stance==Stance::Dead) return;
    f.moving=false;
    const auto& nest=land.spawns[index];
    const auto& role=species(nest.type);
    decay(f.hurt);
    decay(f.wait);
    decay(f.memory);
    if(f.stance==Stance::Windup)
    {
        if(f.wait>0) return;
        f.stance=Stance::Recover;
        f.wait=role.interval;
        const auto pattern=blast(nest.type,f);
        const Vec to=pattern.count?f.marked:f.at+f.aim*role.reach;
        const Vec end=f.at+(to-f.at)*land.ray(f.at,to,false,false);
        const float rush=chargeRadius(nest.type);
        if(pattern.count)
        {
            const auto strike=nest.type==Hostile::Auger?Cue::Fracture:
                nest.type==Hostile::Weighmaster || nest.type==Hostile::Riveter?Cue::Weight:Cue::Enemy;
            for(int i=0;i<pattern.count;++i) effect(strike,f.at,pattern.centers[i],-1);
        }
        else effect(role.ranged?Cue::Enemy:Cue::Swing,f.at,end,-1);
        for(int id=0;id<CrewSize;++id)
        {
            auto& p=state.crew[id];
            if(!p.here || p.hp<=0 || p.invulnerable>0 || sheltered(p.at) ||
               zone(p.at)!=zone(f.at) || !land.visible(f.at,p.at)) continue;
            const Vec offset=p.at-f.at;
            bool hit=offset.size()<=role.reach && (offset.unit().dot(f.aim)>.25f || offset.size()<.5f);
            if(pattern.count) hit=pattern.hits(p.at);
            else if(role.ranged || rush>0)
                hit=bodyDistance(f.at,f.aim,p.at,rush>0?rush:.48f)<=distance(f.at,end);
            if(!hit) continue;
            const bool tether=nest.type==Hostile::Spear;
            const bool helmet=tether && p.bag.count[Helm];
            harm(id,role.damage*(1.f+.10f*(nest.level-1))*(helmet?.5f:1.f),random()<.21f);
            if(nest.type==Hostile::Hunter) p.warmth=std::max(0.f,p.warmth-18.f);
            if(nest.type==Hostile::Ox && p.hp>0)
            {
                const auto goal=land.move(p.at,f.aim*2.7f,state.camp.has(Winch));
                if(!sheltered(goal)) p.at=goal;
            }
            if(tether && !helmet && p.hp>0)
            {
                const Vec pull=offset.unit()*std::min(3.2f,std::max(0.f,offset.size()-1.25f));
                const Vec goal=p.at-pull;
                if(land.sweep(p.at,goal,state.camp.has(Winch))) p.at=goal;
            }
        }
        if(rush>0)
        {
            const Vec goal=f.at+f.aim*std::min(role.reach,distance(f.at,f.marked));
            if(!sheltered(goal) && land.sweep(f.at,goal,state.camp.has(Winch)))
            {
                f.stride+=distance(f.at,goal);
                f.at=goal;
            }
        }
        return;
    }
    if(f.stance==Stance::Recover)
    {
        if(f.wait>0) return;
        f.stance=Stance::Listen;
    }
    int seen=-1;
    float closestRange=1000;
    bool awake=false;
    for(int id=0;id<CrewSize;++id)
    {
        auto& p=state.crew[id];
        if(!p.here || p.hp<=0 || zone(p.at)!=zone(f.at)) continue;
        const float gap=distance(f.at,p.at);
        if(gap<35) awake=true;
        const float detection=role.detect*(p.sprint?1.23f:p.focus?.76f:1.f);
        if(gap>=(f.memory>0?std::max(role.detect+4.f,detection):detection) || gap>=closestRange ||
           sheltered(p.at) || p.invulnerable>0 || !land.visible(f.at,p.at)) continue;
        closestRange=gap;
        seen=id;
    }
    if(!awake) { f.stance=Stance::Roam;f.destination=nest.at;return; }
    if(seen>=0)
    {
        if(f.memory<=0) effect(Cue::Alert,f.at,f.at,seen);
        f.memory=4.75f;
        f.target=seen;
        f.destination=state.crew[seen].at;
        f.stance=Stance::Chase;
        if(closestRange<role.reach-.12f)
        {
            f.aim=(f.destination-f.at).unit();
            f.marked=f.destination;
            f.stance=Stance::Windup;
            f.wait=role.warn;
            return;
        }
    }
    else if(f.memory>0)
    {
        f.stance=Stance::Listen;
        if(distance(f.at,f.destination)<.4f) f.memory=0;
    }
    else
    {
        f.stance=Stance::Roam;
        if(distance(f.at,nest.at)>4.4f) f.destination=nest.at;
        else if(f.wait<=0)
        {
            const Vec there=nest.at+Vec{random()*5.f-2.5f,random()*5.f-2.5f};
            f.wait=2.f+random()*5.f;
            f.destination=land.sweep(f.at,there,state.camp.has(Winch))?there:nest.at;
        }
    }
    moveFoe(index,f.destination,role.speed*(f.stance==Stance::Roam?.34f:1.f));
}
void Game::tick()
{
    ++state.frame;
    state.time=(state.time+1)%32400;
    state.heat.tick();
    std::erase_if(state.effects,[this](const Effect& e){return state.frame-e.born>cueFrames(e.kind);});
    for(const auto& e:state.effects)
        if(e.kind==Cue::Clatter && state.frame-e.born==9) noise(e.to,19.f);
    for(int k=0;k<CrewSize;++k) if(valid(k)) advance(k);
    for(int k=0;k<int(state.threats.size());++k) pursue(k);
    for(auto& p:state.crew) if(p.rescuer>=0) p.at=state.crew[p.rescuer].at;
}
}
