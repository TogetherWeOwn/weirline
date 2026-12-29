#include "ReachGame.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string_view>

using namespace Weirline::Reach;
struct Journal final : Register
{
    std::string last;
    bool write(const Camp& c) override
    {
        if(!last.empty() && unpack(last)->revision+1!=c.revision) return false;
        last=pack(c);
        return unpack(last)==c;
    }
};

namespace
{
struct Trip
{
    Journal file;
    Game g{file,{}};
    const int me=g.join();
    const Runner& p=g.state.crew[me];
    const Camp& c=g.state.camp;
    [[noreturn]] void fail(const char* label) const
    {
        std::fprintf(stderr,"%s near %s (%g,%g)  HP %g  gun %d:%d+%d  %s  screen %d  rev %d  kills %d  frame %d\n",
            label,district(p.at),p.at.x,p.at.y,p.hp,p.gun,p.clip,p.reserve,p.note.c_str(),int(p.panel),
            c.revision,p.kills,g.state.frame);
        std::abort();
    }
    void press(Button b,int id=0)
    {
        if(!g.act(me,b,id,c.revision))
        {
            std::fprintf(stderr,"button %d arg %d\n",int(b),id);
            fail("refused");
        }
    }
    void frame(Input in={})
    {
        g.input(me,in);
        g.tick();
        if(p.hp<=0) fail("fallen");
        if(!g.land.open(p.at,c.has(Winch))) fail("outside");
    }
    void wait()
    {
        for(int i=0;i<200 && (p.task!=Task::Free || p.reload>0);++i) frame();
        if(p.task!=Task::Free || p.reload>0) fail("stalled");
    }
    bool defend()
    {
        int enemy=-1;
        float range=weapon(p.gun).range-1;
        for(int i=0;i<int(g.state.threats.size());++i)
        {
            const auto& f=g.state.threats[i];
            float d=distance(f.at,p.at);
            if(f.hp>0 && d<range && g.land.visible(p.at,f.at)) {range=d;enemy=i;}
        }
        if(enemy<0)
        {
            if(p.hp<72 && (p.dressings || p.bag.count[Wrap]))
            {
                press(Button::Treat);
                wait();
                return true;
            }
            return false;
        }
        Vec aim=(g.state.threats[enemy].at-p.at).unit();
        if(p.clip+p.reserve+p.bag.count[weapon(p.gun).ammo]==0)
        {
            if(range>1.8f) frame({aim,aim,true,false,false});
            else {g.act(me,Button::Melee);frame({{},aim,false,false,true});}
        }
        else
        {
            Vec dodge{};
            for(int i=0;i<int(g.state.threats.size());++i)
            {
                const auto& f=g.state.threats[i];
                if(f.stance!=Stance::Windup || !species(g.land.spawns[i].type).ranged ||
                   distance(p.at,f.marked)>2.7f) continue;
                Vec sidestep={-aim.y,aim.x};
                for(Vec dir:{sidestep,sidestep*(-1.f),aim,aim*(-1.f)})
                    if(g.land.sweep(p.at,p.at+dir*2.85f,c.has(Winch)) &&
                       (p.at-f.marked).dot(dir)>=-.05f) {dodge=dir;break;}
            }
            frame({dodge,aim,false,true,dodge.size()==0});
        }
        return true;
    }
    void walk(Vec dest)
    {
        if(p.panel!=Page::Field) press(Button::Close);
        const auto route=g.land.path(p.at,dest,c.has(Winch));
        if(route.empty()) fail("no path");
        for(Vec stop:route)
        {
            int steps=0;
            while(distance(p.at,stop)>.075f || p.cooldown>0)
            {
                if(++steps>2400) {std::fprintf(stderr,"to %g %g\n",stop.x,stop.y);fail("stuck");}
                if(defend()) continue;
                Vec move=stop-p.at;
                if(!g.land.sweep(p.at,stop,c.has(Winch)))
                {
                    auto surmount=g.land.path(p.at,stop,c.has(Winch));
                    assert(!surmount.empty());
                    move=surmount.front()-p.at;
                }
                if(move.size()>.22f) move=move.unit(); else move=move*4.f;
                frame({move,move,true,false,false});
            }
        }
        int budget=600;
        while(--budget && defend()) {}
        if(!budget) fail("defense");
        frame();
    }
    int find(std::string_view name)
    {
        for(int i=0;i<int(g.land.sites.size());++i)
            if(name==g.land.sites[i].name) return i;
        fail("missing location");
    }
    void visit(std::string_view name)
    {
        int s=find(name);
        walk(g.land.sites[s].at);
        if(closest(g.land,p.at)!=s) fail("wrong destination");
        press(Button::Use);
        wait();
        if(g.land.sites[s].kind==Site::Cache)
        {
            if(p.panel!=Page::Loot) fail("no items");
            press(Button::TakeAll);
            if(p.panel!=Page::Field) press(Button::Close);
        }
        if(g.land.sites[s].kind==Site::Mooring)
        {
            if(!p.bag.empty()) fail("unbanked");
            assert(distance(p.at,Home)<.1f);
        }
    }
    void craft(int item)
    {
        if(p.panel!=Page::Bench) visit("Machine bench");
        press(Button::Make,item);
        if(kit(item)) assert(c.has(item));
    }
    void collect(std::string_view name,std::string_view exit="Ropewalk hoist")
    {
        visit(name);visit(exit);
    }
};
}
int main()
{
    Trip trip;
    const auto& c=trip.c;
    assert(!c.has(Winch) && !c.signal && c.built==bit(Carbine));
    trip.visit("Contract board");
    trip.press(Button::Accept,0);
    trip.collect("Line crew's trunk");
    trip.visit("Contract board");
    trip.press(Button::Submit,0);
    trip.craft(Winch);
    trip.collect("Dredge lockbox");
    trip.collect("Mooring locker");
    trip.collect("Barge hold");
    trip.craft(Bench);
    trip.collect("Timber rack","Marsh barge");
    trip.craft(Pack);
    trip.collect("Porcelain cases","East ferry");
    trip.craft(Furnace);
    trip.collect("Greenhouse chest","East ferry");
    trip.craft(Armor);
    trip.collect("Furnace ash","East ferry");
    trip.collect("Firebox","Canal skiff");
    trip.collect("Foundry cache","East ferry");
    trip.craft(Automatic);
    trip.visit("Home locker");
    trip.press(Button::Equip,Automatic);
    trip.collect("Railman's kit","Canal skiff");
    trip.visit("Hoist to the condenser");
    assert(zone(trip.p.at)==Zone::Condenser);
    trip.visit("Drain switch");
    trip.visit("Pressure switch");
    trip.visit("Cooling tank");
    trip.visit("Service shaft");
    assert((c.signal&48)==48 && c.stock[Valve]>0);
    trip.craft(Dynamo);
    for(int i=0;i<4;++i) trip.craft(RifleAmmo);
    trip.visit("Home locker");
    trip.press(Button::PackStack,RifleAmmo);
    assert(trip.p.bag.count[RifleAmmo]==good(RifleAmmo).stack);
    trip.press(Button::PackStack,RifleAmmo);
    assert(trip.p.bag.count[RifleAmmo]==64 && !trip.c.stock[RifleAmmo]);
    trip.visit("Contract board");
    trip.press(Button::Accept,12);
    trip.visit("Hoist to the condenser");
    trip.visit("Pressure doors");
    assert(zone(trip.p.at)==Zone::PressureVault);
    trip.visit("Main turbine");
    assert(!matronAlive(trip.g.land,trip.g.state));
    assert(trip.p.bag.count[Core]==1);
    trip.visit("Emergency lift");
    trip.visit("Contract board");
    trip.press(Button::Submit,12);
    assert(c.done(12) && c.stock[Key]==1);
    assert(unpack(trip.file.last)==c);
    Game resumed(trip.file,*unpack(trip.file.last));
    assert(resumed.state.camp.done(12) && resumed.state.camp.has(Winch));
    std::printf("From an empty locker to a powered vault via normal actions: %d shifts, %d deposits, %d kills, %d marks, %d frames. Restart OK.\n",
        c.day,c.deliveries,trip.p.kills,c.coins,trip.g.state.frame);
}
