#include "../Source/Weirline/Checks/ReachVoyage.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;

struct Record : Register
{
    Camp disk{};
    bool up=true;
    bool write(const Camp& value) override
    {
        if(!up || disk.revision+1!=value.revision) return false;
        disk=value;
        assert(unpack(pack(value))==value);
        return true;
    }
};
static void run(Game& g,int ticks)
{
    while(ticks-->0) g.tick();
}
static Frame see(const Game& g,int seat)
{
    auto bytes=encode(g.state,seat);
    Frame f{};
    assert(decode(bytes,g.land,f) && f.owner==seat);
    return f;
}
static void down(Runner& p,Vec at)
{
    p.at=at;
    p.hp=0;
    p.fallen=20;
}
static void clinics()
{
    Record rec;
    Game g(rec,{});
    assert(g.join()==0);
    auto& p=g.state.crew[0];
    const int origin=rescuePoint(g.land,p);
    assert(origin>=0);
    int seen=0;
    for(int i=0;i<int(g.land.sites.size());++i)
    {
        const auto& s=g.land.sites[i];
        if(s.kind!=Site::Clinic) continue;
        assert(sheltered(s.at) && g.land.open(s.at,false));
        assert(!g.act(0,Button::Rally));
        p.at=s.at;
        assert(g.act(0,Button::Use) && p.panel==Page::Clinic);
        assert(checks::findOption(g.land,g.state,0,Button::Rally,0));
        assert(!g.act(0,Button::Rally,1));
        assert(g.act(0,Button::Rally));
        assert(rescuePoint(g.land,see(g,0).state.crew[0])==i);
        assert(g.act(0,Button::Close));
        down(p,Home);
        assert(!g.act(0,Button::Recall,-1) && !g.act(0,Button::Recall,2));
        assert(g.act(0,Button::Recall));
        g.tick();
        ++seen;
        assert(p.at==s.at && p.hp==28 && !p.dressings && !p.vest && rec.disk.downs==seen);
        assert(g.act(0,Button::Use) && g.act(0,Button::Heal) && p.hp==100 && p.dressings);
    }
    assert(seen>=5);
    down(p,Home);
    assert(g.act(0,Button::Recall,1));g.tick();
    assert(p.at==g.land.sites[origin].at);
}
static void rescue()
{
    Record rec;
    Game g(rec,{});
    for(int i=0;i<3;++i) assert(g.join()==i);
    auto& a=g.state.crew[0];
    auto& b=g.state.crew[1];
    auto& c=g.state.crew[2];
    Vec place={32,92};
    a.bag.count[Resin]=3;
    b.at=c.at=place;
    down(a,place);
    assert(g.act(1,Button::Use) && b.task==Task::Revive);
    run(g,60);
    assert(a.hp==48 && a.bag.count[Resin]==3 && g.state.drops.empty() && rec.disk.downs==0);
    down(a,place);
    assert(g.act(0,Button::Recall));
    rec.up=false;
    g.tick();
    assert(a.hp==0 && a.bag.count[Resin]==3 && g.state.drops.empty());
    rec.up=true;
    run(g,33);
    assert(a.hp==28 && a.bag.empty() && g.state.drops.size()==1 && g.state.drops[0].sealed);
    assert(see(g,0).state.drops[0].load.count[Resin]==3);
    const auto observer=see(g,1);
    assert(observer.state.drops[0].load.empty() && observer.state.drops[0].active());
    assert(g.act(1,Button::Use));
    assert(!g.act(2,Button::Use));
    assert(carriedBy(g.state,1)==0 && carriedBy(g.state,2)==-1 && b.bag.empty() && c.bag.empty());
    assert(!g.act(1,Button::SetDown));
    assert(g.act(1,Button::Bag) && checks::findOption(g.land,g.state,1,Button::SetDown,0));
    assert(!g.act(1,Button::SetDown,8));
    assert(g.act(1,Button::SetDown) && g.act(1,Button::Close));
    assert(g.act(2,Button::Use) && c.bag.empty());
    g.input(2,{{1,0},{1,0},true});
    run(g,6);
    assert(c.moving && !c.sprint);
    g.input(2,{});
    const Vec dropped=c.at;
    g.leave(2);
    assert(carriedBy(g.state,2)<0 && g.state.drops[0].at==dropped);
    assert(g.act(1,Button::Use));
    b.at={30,94};
    assert(location(see(g,0).state,see(g,0).state.drops[0])==b.at);
    a.at=b.at;
    assert(g.act(0,Button::Use) && a.bag.count[Resin]==3 && !openRescues(g.state));
    assert(carriedBy(g.state,1)<0 && b.bag.empty());
}

static void isolated()
{
    Record rec;
    Game g(rec,{});
    auto seat=g.join();
    auto helper=g.join();
    auto& a=g.state.crew[seat];
    auto& b=g.state.crew[helper];
    a.bag.count[Battery]=1;
    b.bag.count[Cable]=2;
    down(a,Home);
    g.leave(seat);
    assert(g.join()==seat);
    assert(g.act(seat,Button::Use));
    assert(carriedBy(g.state,seat)==0 && a.bag.empty());
    assert(see(g,seat).state.drops[0].load.empty());
    assert(g.act(seat,Button::Bag) && g.act(seat,Button::SetDown));
    assert(g.act(seat,Button::Close));
    assert(g.act(helper,Button::Use));
    assert(carriedBy(g.state,helper)==0 && !b.bag.count[Battery]);
    b.at=WestLock;
    rec.up=false;
    assert(g.act(helper,Button::Use) && b.task==Task::Extract);
    run(g,85);
    assert(rec.disk==Camp{} && b.bag.count[Cable]==2 && carriedBy(g.state,helper)==0 && b.at==WestLock);
    rec.up=true;
    assert(g.act(helper,Button::Use) && b.task==Task::Extract);
    run(g,85);
    assert(rec.disk.revision==1 && rec.disk.stock[Battery]==1 && rec.disk.stock[Cable]==2);
    assert(b.bag.empty() && b.at==Home && openRescues(g.state)==0 && carriedBy(g.state,helper)==-1);
    assert(!g.act(seat,Button::Use));
    assert(g.state.camp==*unpack(pack(rec.disk)));
}

static void downAgain()
{
    Record rec;
    Game g(rec,{});
    assert(g.join()==0 && g.join()==1 && g.join()==2);
    auto& a=g.state.crew[0];
    auto& b=g.state.crew[1];
    auto& c=g.state.crew[2];
    a.bag.count[Quartz]=3;
    b.bag.count[Wrap]=2;
    down(a,Home);assert(g.act(0,Button::Recall));g.tick();
    b.at=c.at=Home;
    assert(g.act(1,Button::Use));
    down(b,Home);assert(g.act(1,Button::Recall));g.tick();
    assert(carriedBy(g.state,1)<0 && openRescues(g.state)==2 && rec.disk.downs==2);
    assert(g.act(2,Button::Use));
    assert(!g.act(2,Button::Use));
    auto sealed=see(g,2).state;
    assert(carriedBy(sealed,2)>=0 && !sealed.drops[0].load.count[Quartz] && !sealed.drops[1].load.count[Wrap]);
    assert(c.bag.empty());
    c.at={29,88};
    assert(g.act(2,Button::Use) && c.panel==Page::Store);
    assert(!g.act(2,Button::Rest,0,rec.disk.revision));
    assert(!g.act(2,Button::Bank,0,rec.disk.revision-1));
    assert(g.act(2,Button::Bank,0,rec.disk.revision));
    assert(rec.disk.stock[Wrap]==2 && rec.disk.stock[Quartz]==0);
    assert(openRescues(g.state)==1);
    assert(g.act(2,Button::Rest,0,rec.disk.revision));
    assert(rec.disk.day==2 && !openRescues(g.state));
}

static void transport()
{
    Record rec;
    Game g(rec,{});
    assert(g.join()==0 && g.join()==1 && g.join()==2);
    auto& a=g.state.crew[0];
    auto& b=g.state.crew[1];
    auto& c=g.state.crew[2];
    a.bag.count[Battery]=1;
    b.bag.count[Cable]=2;
    down(a,Home);
    b.at=c.at=Home;
    assert(!g.act(0,Button::Lift));
    assert(g.act(2,Button::Use));
    assert(g.act(1,Button::Lift));
    assert(!g.act(1,Button::Lift));
    run(g,100);
    assert(a.hp==0 && a.fallen==20 && a.rescuer==1);
    assert(wounded(see(g,1).state,1)==0 && !b.bag.count[Battery]);
    assert(!g.act(2,Button::Lift));
    assert(!g.act(2,Button::Use));
    assert(g.act(1,Button::Bag) && checks::findOption(g.land,g.state,1,Button::SetDown,0));
    assert(g.act(1,Button::SetDown));
    assert(g.act(1,Button::Close));
    assert(g.act(2,Button::Lift));
    g.leave(2);
    assert(a.rescuer<0 && g.join()==2);
    assert(g.act(1,Button::Lift));
    for(int tick=0;tick<90;++tick) {g.input(1,{{1,0},{1,0},true});g.tick();}
    g.input(1,{});
    assert(!b.sprint && a.fallen==20 && distance(b.at,WestLock)<.7f && b.at==a.at);
    rec.up=false;
    assert(g.act(1,Button::Use) && b.task==Task::Extract);
    run(g,85);
    assert(rec.disk==Camp{} && b.bag.count[Cable]==2 && a.bag.count[Battery]==1 && a.rescuer==1);
    rec.up=true;
    assert(g.act(1,Button::Use));
    run(g,85);
    assert(a.hp==48 && a.rescuer<0 && a.bag.empty() && b.bag.empty());
    assert(rec.disk.revision==1 && rec.disk.deliveries==1 && !rec.disk.downs);
    assert(rec.disk.stock[Battery]==1 && rec.disk.stock[Cable]==2 && b.at==Home && distance(a.at,b.at)<2);
    down(a,b.at);
    assert(g.act(1,Button::Lift));
    assert(g.act(0,Button::Recall));
    assert(!g.act(2,Button::Lift));
    g.tick();
    assert(a.hp==28 && a.rescuer<0 && rec.disk.downs==1);
    down(a,b.at);
    assert(g.act(1,Button::Lift));
    g.leave(0);
    assert(wounded(g.state,1)<0);
}
int main()
{
    transport();
    clinics();
    rescue();
    isolated();
    downAgain();
    std::puts("Recovery clinic, field revive, two helpers, handoff, privacy, replacement, failed and successful transfer and shift tested.");
}
