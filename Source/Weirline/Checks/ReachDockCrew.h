#pragma once
#include "ReachVoyage.h"

namespace Weirline::Reach::checks
{
class DockCrew
{
    enum Phase { Join, Contract, Supplies, Craft, Equip, Sail, Passage, Meet, WestPump, WestCargo,
                 EastPump, EastCargo, Press, Sockets, RegulatorCase, Hoist, Delivery, Finish };
    Voyage combat{Itinerary::Dock};
    int entered=0,sendAfter=0;
    Vec waypoint{},destination{};

    Order advance(Phase phase,int frame,const char* sample=nullptr)
    {
        step=phase;
        entered=frame;
        return sample?image(sample):Order{};
    }
    Order walk(const Land& land,const Runner& p,Vec at)
    {
        if(destination!=at || distance(waypoint,p.at)<.36f || !land.sweep(p.at,waypoint,true))
        {
            auto path=land.path(p.at,at,true);
            if(path.empty()) return fail("dock route");
            destination=at;
            waypoint=path.front();
        }
        const Vec delta=waypoint-p.at;
        const Vec facing=delta.unit();
        const float strength=std::clamp(delta.size()/2.3f,.25f,1.f);
        return {Status::Move,{facing*strength,facing,delta.size()>4.f}};
    }

public:
    int step=Join;
    Order next(const Land& land,const State& s,int me)
    {
        if(me<0 || me>1) return fail("dock requires two players");
        const auto& p=s.crew[me];
        const auto& mate=s.crew[me^1];
        const auto& c=s.camp;
        if(!p.here || p.hp<=0 || (step!=Join && s.frame-entered>3600)) return fail("dock crew stalled");
        if(p.task!=Task::Free || s.frame<sendAfter) return {};
        if(p.panel==Page::Field && zone(p.at)==Zone::Dock)
            if(auto order=combat.defend(land,s,p)) return *order;
        auto press=[&](Button button,int value=0)
        {
            sendAfter=s.frame+16;
            return key(button,value);
        };
        auto visit=[&](std::string_view name,Button button=Button::Use,int id=0,bool assist=false)
        {
            int target=0;
            while(target<int(land.sites.size()) && land.sites[target].name!=name) ++target;
            if(target==int(land.sites.size())) return fail("missing dock stop");
            if(p.panel!=Page::Field)
            {
                if(p.site!=target) return press(Button::Close);
                if(!findOption(land,s,me,button,id)) return fail("missing dock action");
                return press(button,id);
            }
            const auto goal=land.sites[target].at;
            if(distance(goal,p.at)>.65f || closest(land,p.at)!=target) return walk(land,p,goal);
            if(assist || p.moving || p.cooldown>0 || p.reload>0) return Order{};
            return press(Button::Use);
        };
        const int rounds=4*good(RifleAmmo).stack;
        const int aid=good(Trauma).stack;
        switch(step)
        {
        case Join:
            if(!mate.here) return {};
            if(!unlocked(c,9) || !c.has(Automatic) || c.done(LiftJob) || c.rig.drained!=Bay::None)
                return fail("need an earned East Dispatch save");
            return advance(Contract,s.frame);
        case Contract:
            if(me==1)
            {
                if(zone(mate.at)==Zone::Lowlands) return {};
                return advance(Equip,s.frame);
            }
            if(!c.signedUp(LiftJob)) return visit("Contract board",Button::Accept,LiftJob);
            return advance(Supplies,s.frame);
        case Supplies:
        {
            const auto batch=plan(RifleAmmo)->quantity;
            const int batches=(2*rounds-c.stock[RifleAmmo]+batch-1)/batch;
            for(int item:{Coal,Scrap,Trauma})
                if(c.stock[item]<(item==Trauma?2*aid:batches))
                    return visit("Nessa  /  Provisions",Button::Buy,item);
            return advance(Craft,s.frame);
        }
        case Craft:
            if(c.stock[RifleAmmo]<2*rounds) return visit("Machine bench",Button::Make,RifleAmmo);
            return advance(Equip,s.frame);
        case Equip:
            if(p.gun!=Automatic) return visit("Home locker",Button::Equip,Automatic);
            if(!fitted(c,p,Stock)) return visit("Home locker",Button::Attach,Stock);
            if(p.bag.count[RifleAmmo]<rounds) return visit("Home locker",Button::PackStack,RifleAmmo);
            if(p.bag.count[Trauma]<aid) return visit("Home locker",Button::PackStack,Trauma);
            return advance(Sail,s.frame);
        case Sail:
            if(zone(p.at)!=Zone::Tollwater) return visit("Slipway",Button::Travel,9);
            return advance(Passage,s.frame);
        case Passage:
            if(zone(p.at)!=Zone::Dock) return visit("Dock passage");
            return advance(Meet,s.frame);
        case Meet:
            if(zone(mate.at)!=Zone::Dock) return {};
            return advance(WestPump,s.frame);
        case WestPump:
            if(c.rig.drained!=Bay::West) return visit("West drain",Button::Use,0,me==1);
            return advance(WestCargo,s.frame);
        case WestCargo:
            if(me==0 && p.bag.count[Cam]) return advance(EastPump,s.frame,"cam");
            if(me==1 && emptied(land,c,WestCradle)) return advance(EastPump,s.frame);
            return visit("West cam cradle",Button::TakeAll,0,me==1);
        case EastPump:
            if(c.rig.drained!=Bay::East)
                return visit("East drain",Button::Use,0,me==0 || bayAt(mate.at)==Bay::West);
            return advance(EastCargo,s.frame);
        case EastCargo:
            if(me==1 && p.bag.count[Spindle]) return advance(Press,s.frame,"spindle");
            if(me==0 && emptied(land,c,EastCrate)) return advance(Press,s.frame);
            return visit("East spindle crate",Button::TakeAll,0,me==0);
        case Press:
            if(riveterAlive(land,c)) return walk(land,p,pressTarget(land,s,p.at));
            if(!c.rig.fitted[me]) return visit(me?"Spindle socket":"Cam socket");
            if(p.bag.count[me?Spindle:Cam]) return fail("part still in pack");
            return advance(Sockets,s.frame,me?"rightsocket":"leftsocket");
        case Sockets:
            if(!c.rig.assembled()) return {};
            return advance(me?Hoist:RegulatorCase,s.frame);
        case RegulatorCase:
            if(!p.bag.count[Regulator]) return visit("Regulator cradle",Button::TakeAll);
            return advance(Hoist,s.frame);
        case Hoist:
            if(zone(p.at)!=Zone::Lowlands) return visit("Crane hoist");
            if(!p.bag.empty()) return fail("undelivered cargo");
            return advance(Delivery,s.frame,me?nullptr:"liftbanked");
        case Delivery:
            if(c.done(LiftJob))
            {
                if(c.stock[Regulator] || c.stock[Sling]!=1) return fail("lost lift reward");
                return advance(Finish,s.frame,me?nullptr:"reward");
            }
            if(me || zone(mate.at)!=Zone::Lowlands) return {};
            return visit("Contract board",Button::Submit,LiftJob);
        case Finish:
            return {Status::Done};
        }
        return fail("unknown dock phase");
    }
private:
    static bool emptied(const Land& land,const Camp& c,int group)
    {
        for(int i=0;i<int(land.sites.size());++i)
            if(land.sites[i].kind==Site::Cache && land.sites[i].group==group)
                return c.visited.test(i);
        return false;
    }
};
}
