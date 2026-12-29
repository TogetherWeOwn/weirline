#pragma once
#include "ReachVoyage.h"

namespace Weirline::Reach::checks
{
class CrewTrip
{
    enum Phase { Join, Approach, Prepare, Search, BothOpen, Claim, Leave, Recover,
                 Carrier, ToLift, Board, Unload, ToBench, OpenBench, Build, Wait, Done };
    Phase phase=Join;
    int entered=0;
    void change(Phase stage,int frame) {phase=stage;entered=frame;}
public:
    Order next(const Land& land,const State& s,int me,int count)
    {
        const Runner& self=s.crew[me];
        const Vec trunk{52.5f,91};
        const auto& mate=s.crew[me^1];
        const int time=s.frame-entered;
        if(!self.here || self.hp<=0 || (phase!=Join && time>1500)) return fail("crew timed out");
        auto arrive=[&](Vec at,Phase next)
        {
            Vec delta=at-self.at;
            if(delta.size()>.17f)
            {
                return Order{Status::Move,{delta*(1.f/std::max(2.2f,delta.size())),delta.unit()}};
            }
            change(next,s.frame);
            return Order{};
        };
        switch(phase)
        {
        case Join:
            for(int i=0;i<count;++i) if(!s.crew[i].here) return {};
            change(me<2?Approach:Wait,s.frame);
            return image("crew");
        case Approach:return arrive(trunk,Prepare);
        case Prepare:
            if(distance(trunk,self.at)>.32f) {change(Approach,s.frame);return {};}
            for(const auto& f:s.threats)
                if(f.hp>0 && distance(f.at,self.at)<17 && land.visible(self.at,f.at))
                {
                    entered=s.frame;
                    return {Status::Move,{{},(f.at-self.at).unit(),false,true,true}};
                }
            if(!mate.here || distance(mate.at,trunk)>.38f || mate.moving || time<20) return {};
            change(Search,s.frame);
            return key(Button::Use);
        case Search:
            if(self.panel==Page::Loot)
            {
                if(self.contents[Cable]!=2 || self.contents[Scrap]!=3) return fail("cargo changed");
                change(BothOpen,s.frame);
                return image("claim");
            }
            if(time>70 && self.task==Task::Free) change(Approach,s.frame);
            return {};
        case BothOpen:
            if(time<64) return {};
            change(Claim,s.frame);
            return key(Button::TakeAll);
        case Claim:
            if(self.panel!=Page::Field || time<14) return {};
            if(self.bag.empty()) {change(Recover,s.frame);return image("denied");}
            if(self.bag.count[Cable]!=2 || self.bag.count[Scrap]!=3) return fail("partial cargo");
            change(Leave,s.frame);
            return image("owner");
        case Leave:
            if(time<18) return {};
            return {Status::Done};
        case Recover:
            if(mate.here || fieldUse(land,s,me).kind!=UseKind::Recover) return {};
            change(Carrier,s.frame);
            return key(Button::Use);
        case Carrier:
            if(self.bag.empty()) return {};
            if(self.bag.count[Cable]!=2 || self.bag.count[Scrap]!=3) return fail("dropped another pack");
            change(ToLift,s.frame);
            return image("handoff");
        case ToLift:return arrive(WestLock,Board);
        case Board:
            if(time<18) return {};
            change(Unload,s.frame);
            return key(Button::Use);
        case Unload:
            if(s.camp.deliveries!=1 || !self.bag.empty() || distance(self.at,Home)>1) return {};
            change(ToBench,s.frame);
            return image("bank");
        case ToBench:return arrive({23,91},OpenBench);
        case OpenBench:
            if(time<16) return {};
            change(Build,s.frame);
            return key(Button::Use);
        case Build:
            if(self.panel!=Page::Bench) return {};
            change(Wait,s.frame);
            return key(Button::Make,Winch);
        case Wait:
            if(!s.camp.has(Winch)) return {};
            if(s.camp.deliveries!=1 || s.camp.stock[Cable]!=1 || s.camp.stock[Scrap]!=1)
                return fail("wrong final supplies");
            change(Done,s.frame);
            return image("built");
        case Done:if(time>18) return {Status::Done};return {};
        }
        return fail("invalid phase");
    }
};
}
