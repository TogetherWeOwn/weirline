#include "ReachGame.h"
#include <cassert>
#include <cstdio>
using namespace Weirline::Reach;
struct Record : Register
{
    Camp disk{};
    bool up=true;
    bool write(const Camp& c) override
    {
        if(!up || c.revision!=disk.revision+1) return false;
        disk=c;
        return true;
    }
};
static void seconds(Game& g,float s)
{
    while(s>0) {g.tick();s-=Tick;}
}
static void walk(Game& g,int id,Vec dest)
{
    auto& p=g.state.crew[id];
    auto route=g.land.path(p.at,dest,g.state.camp.has(Winch));
    assert(!route.empty());
    for(Vec target:route)
    {
        int left=3000;
        while(distance(p.at,target)>.15f && --left)
        {
            Vec d=(target-p.at).unit();
            g.input(id,{d,d,true,false,false});
            g.tick();
        }
        assert(left>0);
    }
    g.input(id,{});
}
int main()
{
    Record file;
    Game g(file,{});
    const int me=g.join(), you=g.join();
    assert(me==0 && you==1);
    auto& a=g.state.crew[me];
    auto& b=g.state.crew[you];
    assert(distance(a.at,Home)<2);
    assert(!g.act(me,Button::Make,Winch,0));
    walk(g,me,{54,91});
    walk(g,you,{54,91});
    assert(g.act(me,Button::Use));
    assert(!g.act(me,Button::TakeAll));
    g.act(me,Button::Close);
    seconds(g,1.4f);
    assert(a.bag.empty() && a.panel==Page::Field);
    assert(g.act(me,Button::Use) && g.act(you,Button::Use));
    seconds(g,1.6f);
    assert(a.hp<100 && b.hp<100 && a.panel==Page::Field && b.panel==Page::Field);
    for(int step=0;step<40 && g.state.threats[0].hp>0;++step)
    {
        g.input(me,{{},(g.state.threats[0].at-a.at).unit(),false,true,true});
        g.tick();
    }
    assert(g.state.threats[0].hp==0 && a.kills==1);
    g.input(me,{});
    assert(g.act(me,Button::Use) && g.act(you,Button::Use));
    seconds(g,1.6f);
    assert(a.panel==Page::Loot && b.panel==Page::Loot);
    file.up=false;
    assert(!g.act(me,Button::TakeAll) && a.bag.empty());
    file.up=true;
    assert(g.act(me,Button::TakeAll));
    assert(!g.act(you,Button::TakeAll));
    assert(a.bag.count[Cable] && a.bag.count[Scrap]>=2 && b.bag.empty());
    g.leave(me);
    assert(!a.here);
    assert(g.act(you,Button::Use));
    assert(b.bag.count[Cable]);
    walk(g,you,WestLock);
    assert(g.act(you,Button::Use));
    seconds(g,3.8f);
    assert(b.bag.empty() && file.disk.stock[Scrap]>=2);
    walk(g,you,{23,91});
    assert(g.act(you,Button::Use));
    assert(g.act(you,Button::Make,Winch,file.disk.revision));
    assert(file.disk.has(Winch));
    Game second(file,file.disk);
    assert(second.state.camp.has(Winch));
    const auto fresh=second.join();
    assert(second.land.sweep({70,84},{91,84},true));
    assert(!second.act(fresh,Button::TakeAll));
    assert(!second.act(-1,Button::Use));
    assert(!second.act(55,Button::Use));
    std::puts("Cooperative search, loss, salvage, deposit and lasting crossing verified.");
}
