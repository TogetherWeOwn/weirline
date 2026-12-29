#pragma once
#include "ReachVoyage.h"

namespace Weirline::Reach::checks
{
class RescueTrip
{
    enum Phase { Join, ToDoctor, Talk, Setting, Set, Return, ToBox, Search, Loot, Forward, WaitHit, WaitAid,
                 Recall, Wake, WaitHome, Cover, Aid, Picked, Haul, Hoist, Lifting, Done };
    Phase phase=Join;
    int entered=0;
    void change(Phase stage,int frame) {phase=stage;entered=frame;}
public:
    Order next(const Land& land,const State& s,int me,bool retrieve)
    {
        const Runner& self=s.crew[me];
        const Runner& mate=s.crew[me^1];
        const auto& hurt=s.crew[0];
        const Vec clinic{24,97}, box{52.5f,91};
        const int time=s.frame-entered;
        if(!self.here || (me && self.hp<=0)) return fail("helper fell");
        if(phase!=Join && time>1420) return fail("rescue stalled");
        auto arrive=[&](Vec at,Phase after)
        {
            Vec delta=at-self.at;
            if(delta.size()>.25f)
                return Order{Status::Move,{delta*(1.f/std::max(2.2f,delta.size())),delta.unit()}};
            change(after,s.frame);
            return Order{};
        };
        auto capture=[&](const char* tag,Phase after)
        {
            change(after,s.frame);
            return image(tag);
        };
        switch(phase)
        {
        case Join:
            if(!mate.here) return {};
            return capture("crew",me?Cover:ToDoctor);
        case ToDoctor:return arrive(clinic,Talk);
        case Talk:
            if(time<15) return {};
            change(Setting,s.frame);
            return key(Button::Use);
        case Setting:
            if(self.panel!=Page::Clinic) return {};
            if(!findOption(land,s,me,Button::Rally,0)) return fail("missing clinic choice");
            change(Set,s.frame);
            return key(Button::Rally);
        case Set:
            if(self.clinic<0) return {};
            return capture("clinic",Return);
        case Return:
            if(time<18) return {};
            change(ToBox,s.frame);
            return key(Button::Close);
        case ToBox:
            if(self.panel!=Page::Field) return {};
            return arrive(box,Search);
        case Search:
            if(time<12) return {};
            change(Loot,s.frame);
            return key(Button::Use);
        case Loot:
            if(self.panel!=Page::Loot) return {};
            change(Forward,s.frame);
            return key(Button::TakeAll);
        case Forward:
            if(self.panel!=Page::Field) return {};
            if(self.bag.count[Cable]!=2 || self.bag.count[Scrap]!=3) return fail("empty pack");
            return capture("loaded",WaitHit);
        case WaitHit:
            if(self.hp<=0) return capture("down",retrieve?Recall:WaitAid);
            return arrive({61,91},WaitHit);
        case WaitAid:
            if(self.rescuer==1) return capture("lifted",WaitHome);
            if(self.hp>0) return fail("missed rescue");
            return {};
        case Recall:
            if(time<14) return {};
            change(Wake,s.frame);
            return key(Button::Recall);
        case Wake:
            if(self.hp<=0) return {};
            if(self.hp!=28 || !self.bag.empty() || distance(self.at,clinic)>1 || !openRescues(s))
                return fail("clinic recovery");
            return capture("hurt",WaitHome);
        case Cover:
            if((retrieve && !openRescues(s)) || (!retrieve && hurt.hp>0)) return {};
            return capture("locate",Aid);
        case Aid:
        {
            for(const auto& f:s.threats)
                if(f.hp>0 && distance(f.at,self.at)<16 && land.visible(self.at,f.at))
                    return {Status::Move,{{},(f.at-self.at).unit(),false,true,true}};
            Vec goal=hurt.at;
            if(retrieve)
            {
                const auto pick=std::find_if(s.drops.begin(),s.drops.end(),[](const auto& d){return d.sealed;});
                if(pick==s.drops.end()) return fail("missing sealed pack");
                goal=location(s,*pick);
            }
            if(distance(self.at,goal)>1.05f) return arrive(goal,Aid);
            change(Picked,s.frame);
            return key(retrieve?Button::Use:Button::Lift);
        }
        case Picked:
            if(retrieve?carriedBy(s,me)<0:wounded(s,me)<0)
            {
                if(time>18) change(Aid,s.frame);
                return {};
            }
            return capture(retrieve?"secured":"carry",Haul);
        case Haul:return arrive(WestLock,Hoist);
        case Hoist:
            if(time<17) return {};
            change(Lifting,s.frame);
            return key(Button::Use);
        case Lifting:
            if(self.task!=Task::Extract) return {};
            return capture("rescuing",WaitHome);
        case WaitHome:
            if(!s.camp.deliveries) return {};
            if(s.camp.deliveries!=1 || s.camp.downs!=int(retrieve) || s.camp.stock[Cable]<2 ||
                s.camp.stock[Scrap]<3 || !self.bag.empty() || openRescues(s) || hurt.rescuer>=0 ||
                hurt.hp!=(retrieve?28:48) || distance(hurt.at,retrieve?clinic:Home)>2)
                return fail("wrong result");
            return capture("landed",Done);
        case Done:
            if(time>32) return {Status::Done};
            return {};
        }
        return fail("invalid rescue phase");
    }
};
}
