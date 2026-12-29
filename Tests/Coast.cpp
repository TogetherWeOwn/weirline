#include "ReachNetwork.h"
#include "ReachMenu.h"
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;
struct Ledger: Register
{
    bool online=true;
    Camp last{};
    bool write(const Camp& c) override
    {
        if(!online || unpack(pack(c))!=c) return false;
        last=c;
        return true;
    }
};
static void run(Game& g,int frames)
{
    while(frames-->0) g.tick();
}
static void silence(Game& g)
{
    for(auto& f:g.state.threats) f=Foe{};
}
static Foe& spawn(Game& g,Hostile kind,Vec at)
{
    for(int k=0;k<int(g.land.spawns.size());++k)
    {
        if(g.land.spawns[k].type!=kind) continue;
        auto& f=g.state.threats[k];
        f.at=f.destination=at;
        f.stance=Stance::Roam;
        f.hp=species(kind).hp;
        f.wait=1;
        return f;
    }
    std::abort();
}
static void battles()
{
    Ledger disk;
    Game g(disk,{});
    auto& p=g.state.crew[g.join()];
    const Vec origin{372,28};
    auto start=[&](Hostile kind,float spacing)->Foe&
    {
        silence(g);
        p=Runner{};
        p.here=true;
        p.clip=7;
        p.at={origin.x+spacing,origin.y};
        g.input(0,{});
        assert(g.land.sweep(origin,p.at,false));
        Foe& enemy=spawn(g,kind,origin);
        g.tick();
        assert(enemy.stance==Stance::Windup);
        return enemy;
    };

    auto& hound=start(Hostile::Hound,3);
    Vec locked=p.at;
    p.at.y+=1.2f;
    run(g,16);
    assert(p.hp==100 && distance(hound.at,locked)<.02f);
    start(Hostile::Hound,3);
    run(g,16);
    assert(p.hp<100);
    start(Hostile::Spear,8);
    run(g,36);
    const float full=100-p.hp;
    assert(full>20 && p.at.x<origin.x+5);
    start(Hostile::Spear,8);
    p.bag.count[Helm]=1;
    run(g,36);
    assert(std::abs(100-p.hp-full*.5f)<.001f && p.at.x==origin.x+8);

    auto& crab=start(Hostile::Rockback,2);
    g.input(0,{{},{-1,0},false,true,true});
    g.tick();
    const float guarded=species(Hostile::Rockback).hp-crab.hp;
    assert(guarded>0 && guarded<17);
    g.input(0,{});
    run(g,29);
    assert(crab.stance==Stance::Recover);
    const float before=crab.hp;
    g.input(0,{{},{-1,0},false,true,true});
    g.tick();
    assert(before-crab.hp>=33);

    auto& boss=start(Hostile::Lamplighter,10);
    auto pattern=blast(Hostile::Lamplighter,boss);
    assert(pattern.count==3 && pattern.hits(p.at));
    Frame view;
    assert(decode(encode(g.state,0),g.land,view));
    p.at.y+=4.25f;
    run(g,50);
    assert(p.hp<60);
    start(Hostile::Lamplighter,10);
    p.at.x+=2.1f;
    run(g,50);
    assert(p.hp==100);
}
static void storms()
{
    Ledger file;
    Game g(file,{});
    silence(g);
    auto& p=g.state.crew[g.join()];
    int strikes=0,warnings=0;
    for(int i=0;i<3240;++i)
    {
        auto storm=squall(i);
        if(storm.pulse==45) ++warnings;
        if(storm.pulse!=0) continue;
        ++strikes;
        Vec hit{storm.first+32,28};
        assert(!storm.exposed(Harbour) && !storm.exposed(Refuge) && !storm.exposed(Home));
        assert(storm.exposed(hit) && !storm.exposed(hit+Vec{3,0}));
        for(int helm:{0,1})
        {
            p.at=hit;
            p.hp=100;
            p.bag.count[Helm]=helm;
            g.state.time=i-1;
            g.tick();
            assert(p.hp==(helm?92:84));
        }
    }
    assert(strikes==4 && strikes==warnings);
}
static void travel()
{
    Ledger out;
    Game g(out,{});
    silence(g);
    auto& c=g.state.camp;
    auto& p=g.state.crew[g.join()];
    p.at={32,98};
    c.stock[Key]=1;
    assert(g.act(0,Button::Use) && p.panel==Page::Travel);
    assert(!g.act(0,Button::Travel,4,c.revision));
    c.finished=bit(12);
    auto book=menu(g.land,g.state,0,0,{});
    assert(book.rows.size()==7 && book.rows[3].primary.confirm);
    assert(book.rows[5].primary.kind==Local::None && book.rows[6].primary.kind==Local::None);
    assert(!g.act(0,Button::Travel,6,c.revision) && !g.act(0,Button::Travel,7,c.revision));
    out.online=false;
    assert(!g.act(0,Button::Travel,4,c.revision));
    assert(!unlocked(c,4) && c.stock[Key]);
    out.online=true;
    assert(g.act(0,Button::Travel,4,c.revision));
    assert(!c.stock[Key] && unlocked(c,4) && !unlocked(c,5));
    assert(g.act(0,Button::Close));
    assert(g.act(0,Button::Use) && g.act(0,Button::Travel,4,c.revision));
    run(g,57);
    assert(p.at==Harbour);
    p.bag.count[Flare]=1;
    p.bag.count[Helix]=1;
    p.bag.count[Tonic]=1;
    p.bleeding=5;
    p.hp=30;
    p.water=1;
    assert(g.act(0,Button::Bag));
    assert(g.act(0,Button::Consume,Tonic));
    assert(!p.bleeding && p.hp==65 && p.water==71 && !p.bag.count[Tonic]);
    assert(!g.act(0,Button::Consume,Flare));
    p.at={368,28};
    assert(g.act(0,Button::Consume,Flare));
    run(g,95);
    g.input(0,{{0,1}});
    g.tick();
    g.input(0,{});
    assert(p.task==Task::Free && p.bag.count[Flare]);
    for(bool healthy:{false,true})
    {
        out.online=healthy;
        assert(g.act(0,Button::Bag));
        assert(g.act(0,Button::Consume,Flare));
        Frame view;
        assert(decode(encode(g.state,0),g.land,view) && view.state.crew[0].task==Task::Rescue);
        run(g,155);
        if(!healthy) assert(!sheltered(p.at) && p.bag.count[Flare] && p.bag.count[Helix] && !c.deliveries);
    }
    assert(p.at==Home && p.bag.empty() && out.last==c && c.deliveries==1);
    assert(c.stock[Helix] && !c.stock[Flare]);
}

int main()
{
    battles();
    storms();
    travel();
    std::puts("Tested the hound, harpoon, armor, Lamplighter, squalls, permanent passage, tonic and interrupted flare rescue.");
}
