#include "ReachMenu.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>

using namespace Weirline::Reach;

struct Ledger final: Register
{
    bool online=true;
    std::string last;
    bool write(const Camp& next) override
    {
        if(!online) return false;
        last=pack(next);
        assert(unpack(last)==next);
        return true;
    }
};

static void advance(Game& g,int frames=99)
{
    while(frames-->0) g.tick();
}
static int indexOf(const Land& land,Site type,int group=0,Zone area=Zone::Tollwater)
{
    for(int i=0;i<int(land.sites.size());++i)
    {
        const auto& s=land.sites[i];
        if(s.kind==type && s.group==group && zone(s.at)==area) return i;
    }
    std::abort();
}
static void still(Game& g)
{
    for(auto& f:g.state.threats) f=Foe{};
}
static void rail()
{
    Ledger disk;
    Game g(disk,{});
    still(g);
    auto& p=g.state.crew[g.join()];
    auto& q=g.state.crew[g.join()];
    const int safe=indexOf(g.land,Site::Cache,24);
    for(int i=0;i<3;++i)
    {
        const auto& rail=Rails[i];
        assert(g.land.open(rail.at) && !sheltered(rail.at));
        p.at=q.at=rail.at;
        p.invulnerable=q.invulnerable=0;
        q.bag.count[Boots]=1;
        p.hp=q.hp=100;
        g.state.time=149-rail.lead;
        g.tick();
        assert(p.hp==76 && q.hp==94);
        const int panel=g.land.isolators[i];
        p.at=q.at=g.land.sites[panel].at;
        p.bag.count[Fuse]=1;
        assert(liveCount(g.land,g.state.camp)==3-i);
        assert(g.act(0,Button::Use));
        assert(p.remaining==1);
        assert(g.act(0,Button::Close));
        advance(g,36);
        assert(liveRail(g.land,g.state.camp,i));
        disk.online=false;
        assert(g.act(0,Button::Use));
        advance(g,36);
        assert(liveRail(g.land,g.state.camp,i) && p.bag.count[Fuse]==1);
        disk.online=true;
        assert(g.act(0,Button::Use) && g.act(1,Button::Use));
        assert(p.remaining<q.remaining);
        advance(g);
        assert(g.state.camp.revision==i+1 && !liveRail(g.land,g.state.camp,i));
        assert(actionAt(g.land,g.state,0,safe).blocked);
        q.at=rail.at;
        advance(g,150);
        assert(q.hp==94);
        Frame other;
        assert(decode(encode(g.state,1),g.land,other));
        assert(!liveRail(g.land,other.state.camp,i) && other.state.crew[0].bag.empty());
    }
    auto saved=unpack(disk.last);
    assert(saved && !liveCount(g.land,*saved));
    Game resumed(disk,*saved);
    assert(!liveCount(resumed.land,resumed.state.camp));
    assert(weigherAlive(resumed.land,resumed.state.camp));
    assert(actionAt(resumed.land,resumed.state,0,safe).blocked);
    for(int n=0;n<int(resumed.land.spawns.size());++n)
        if(resumed.land.spawns[n].type==Hostile::Weighmaster) resumed.state.camp.cleared.mark(n);
    assert(!actionAt(resumed.land,resumed.state,0,safe).blocked);
}
static void stranded(const Camp& clear)
{
    Ledger disk;
    Game g(disk,clear);
    auto& p=g.state.crew[g.join()];
    const int safe=indexOf(g.land,Site::Cache,24);
    const int ferry=indexOf(g.land,Site::Ferry,0,Zone::Lowlands);
    p.at=g.land.sites[safe].at;
    assert(g.act(0,Button::Use));
    advance(g,33);
    assert(g.act(0,Button::Take,FreightSeal) && g.act(0,Button::Close));
    p.hp=0;
    p.fallen=20;
    assert(g.act(0,Button::Recall));
    g.tick();
    assert(p.hp==28 && zone(p.at)==Zone::Lowlands && p.bag.empty());
    assert(openRescues(g.state)==1 && g.state.drops.front().load.count[FreightSeal]==1);
    const auto revision=g.state.camp.revision;
    assert(objective(g.land,g.state,0)==ferry);
    Frame client;
    assert(decode(encode(g.state,0),g.land,client));
    assert(objective(g.land,client.state,0)==ferry);
    for(const State* state:{&g.state,&client.state})
    {
        const auto route=guidance(g.land,*state,0);
        assert(route.pack==0 && route.passage==8 && route.hint==RouteHint::None);
        assert(guidance(g.land,*state,0,{Local::Pin,ferry}).pack<0);
        State tracked=*state;
        tracked.camp.accepted=bit(22);
        assert(guidance(g.land,tracked,0,{Local::TrackContract,22}).passage==8);
    }
    p.at=g.land.sites[ferry].at;
    assert(g.act(0,Button::Use));
    int flagged=0;
    for(const auto& row:menu(g.land,g.state,0,0,{}).rows)
        if(row.status=="YOUR PACK")
        {
            assert(row.primary.button==Button::Travel && row.primary.arg==8);
            ++flagged;
        }
    assert(flagged==1 && g.act(0,Button::Travel,8));
    advance(g,65);
    assert(p.at==SouthQuay);
    const auto local=guidance(g.land,g.state,0);
    assert(local.pack==0 && local.site<0 && local.passage<0);
    assert(decode(encode(g.state,0),g.land,client) && guidance(g.land,client.state,0).pack==0);
    p.at=g.land.sites[safe].at;
    assert(g.act(0,Button::Use));
    assert(openRescues(g.state)==0 && p.bag.count[FreightSeal]==1 && g.state.camp.revision==revision);
    assert(guidance(g.land,g.state,0).pack<0);
    assert(g.land.sites.at(objective(g.land,g.state,0)).kind==Site::Mooring);
}
static void otherGoods(const Camp& emptySafe)
{
    Ledger disk;
    Game g(disk,emptySafe);
    auto& p=g.state.crew[g.join()];
    g.state.camp.accepted=bit(22);
    const Focus freight{Local::TrackContract,22};
    auto route=[&]{return guidance(g.land,g.state,0,freight);};
    assert(route().hint==RouteHint::NextShift);
    p.at=g.land.sites[indexOf(g.land,Site::Cache,24)].at;
    assert(g.act(0,Button::Use));
    advance(g,33);
    assert(g.act(0,Button::Take,Spool));
    if(p.panel==Page::Loot) assert(g.act(0,Button::Close));
    assert(p.bag.count[Spool]>0 && !p.bag.count[FreightSeal]);
    p.hp=0;
    p.fallen=20;
    assert(g.act(0,Button::Recall));
    g.tick();
    assert(p.hp==28 && openRescues(g.state)==1);
    const auto pack=route();
    assert(pack.pack==0 && pack.passage==8 && pack.hint==RouteHint::None);
    Frame client;
    assert(decode(encode(g.state,0),g.land,client));
    assert(guidance(g.land,client.state,0,freight).passage==8);
    auto& drop=g.state.drops.front();
    drop.owner=-1;
    assert(route().hint==RouteHint::CheckCrew);
    drop.sealed=false;
    assert(route().hint==RouteHint::CheckCrew);
    p.bag=drop.load;
    drop={};
    assert(g.land.sites.at(route().site).kind==Site::Mooring && route().hint==RouteHint::None);
    auto& mate=g.state.crew[g.join()];
    mate.bag=p.bag;
    p.bag={};
    assert(route().hint==RouteHint::CheckCrew);
    mate.bag={};
    mate.at=SouthQuay;
    assert(route().hint==RouteHint::CheckCrew);
    mate.at=Home;
    mate.task=Task::Open;
    assert(route().hint==RouteHint::CheckCrew);
    mate.task=Task::Free;
    mate.hp=0;
    assert(route().hint==RouteHint::CheckCrew);
    mate.hp=28;
    assert(route().hint==RouteHint::NextShift);
}
static void cargo()
{
    Ledger disk;
    Game initial(disk,{});
    auto& m=initial.state.crew[initial.join()];
    m.at=initial.land.sites[indexOf(initial.land,Site::Ferry,0,Zone::Lowlands)].at;
    assert(initial.act(0,Button::Use) && !initial.act(0,Button::Travel,8));
    initial.state.camp.finished=bit(18);
    assert(!initial.act(0,Button::Travel,9) && initial.act(0,Button::Travel,8));
    advance(initial,65);
    assert(m.at==SouthQuay && sheltered(m.at));
    assert(initial.land.sites.at(objective(initial.land,initial.state,0)).kind==Site::Survey);

    Camp clear=initial.state.camp;
    clear.built|=bit(Winch);
    clear.finished|=bit(12)|bit(13);
    for(int n:initial.land.isolators) clear.visited.mark(n);
    for(int n=0;n<int(initial.land.spawns.size());++n) clear.cleared.mark(n);
    stranded(clear);
    Game g(disk,clear);
    auto& p=g.state.crew[g.join()];
    auto& q=g.state.crew[g.join()];
    const int safe=indexOf(g.land,Site::Cache,24);
    p.at=q.at=g.land.sites[safe].at;
    assert(objective(g.land,g.state,0)==safe);
    assert(g.act(0,Button::Use) && g.act(1,Button::Use));
    advance(g,33);
    assert(p.contents[FreightSeal]==1 && q.contents[FreightSeal]==1);
    disk.online=false;
    assert(!g.act(0,Button::Take,FreightSeal) && p.bag.empty());
    disk.online=true;
    assert(g.act(1,Button::Take,FreightSeal) && !g.act(0,Button::Take,FreightSeal));
    assert(p.contents[FreightSeal]==0 && q.bag.count[FreightSeal]==1);
    assert(g.act(0,Button::Close) && g.act(1,Button::Close));
    assert(g.land.sites.at(objective(g.land,g.state,1)).kind==Site::Mooring);
    assert(g.land.sites.at(objective(g.land,g.state,0)).kind==Site::Mooring);
    assert(!g.state.camp.partial.at(safe)[FreightSeal]);
    auto snapshot=unpack(disk.last);
    assert(snapshot->partial.at(safe)[Spool]==2);
    otherGoods(*snapshot);
    Game copy(disk,*snapshot);
    auto& prior=copy.state.crew[copy.join()];
    const int locker=indexOf(copy.land,Site::Store,0,Zone::Lowlands);
    const int ferry=indexOf(copy.land,Site::Ferry,0,Zone::Lowlands);
    assert(prior.at==Home && prior.bag.empty());
    assert(objective(copy.land,copy.state,0)==locker);
    assert(guidance(copy.land,copy.state,0).hint==RouteHint::NextShift);
    assert(objective(copy.land,copy.state,0,{Local::Pin,ferry})==ferry);
    assert(guidance(copy.land,copy.state,0,{Local::Pin,locker}).hint==RouteHint::None);
    copy.state.camp.accepted=bit(22);
    assert(objective(copy.land,copy.state,0,{Local::TrackContract,22})==locker);
    assert(guidance(copy.land,copy.state,0,{Local::TrackContract,22}).hint==RouteHint::NextShift);
    prior.at=g.land.sites[safe].at;
    assert(copy.act(0,Button::Use));
    advance(copy,32);
    assert(!prior.contents[FreightSeal] && prior.contents[Spool]==2);
    assert(copy.act(0,Button::Close));
    prior.at=copy.land.sites[locker].at;
    assert(copy.act(0,Button::Use) && copy.act(0,Button::Rest,0,copy.state.camp.revision));
    assert(objective(copy.land,copy.state,0)==ferry && liveCount(copy.land,copy.state.camp)==3);
    assert(guidance(copy.land,copy.state,0).hint==RouteHint::None);
    p.at=Home;
    assert(guidance(g.land,g.state,0).hint==RouteHint::CheckCrew);
    Frame client;
    assert(decode(encode(g.state,0),g.land,client) && client.state.crew[1].bag.empty());
    assert(guidance(g.land,client.state,0).hint==RouteHint::CheckCrew);
    State loose=g.state;
    loose.drops.push_back({q.at,q.bag,1});
    loose.crew[1]={};
    assert(guidance(g.land,loose,0).hint==RouteHint::CheckCrew);
    assert(decode(encode(loose,0),g.land,client) && client.state.drops.empty());
    assert(guidance(g.land,client.state,0).hint==RouteHint::CheckCrew);
    loose.drops.front().sealed=true;
    assert(guidance(g.land,loose,0).hint==RouteHint::CheckCrew);
    assert(decode(encode(loose,0),g.land,client) && client.state.drops.at(0).load.empty());
    assert(guidance(g.land,client.state,0).hint==RouteHint::CheckCrew);
    q.at=g.land.sites[indexOf(g.land,Site::Mooring)].at;
    disk.online=false;
    assert(g.act(1,Button::Use));
    advance(g);
    assert(q.bag.count[FreightSeal] && !g.state.camp.stock[FreightSeal]);
    disk.online=true;
    assert(g.act(1,Button::Use));
    advance(g);
    assert(q.at==Home && q.bag.empty() && g.state.camp.stock[FreightSeal]==1);
    assert(g.land.sites.at(objective(g.land,g.state,0)).kind==Site::Orders);
    assert(guidance(g.land,g.state,0).hint==RouteHint::None);
    q.at=g.land.sites[indexOf(g.land,Site::Orders,0,Zone::Lowlands)].at;
    auto& c=g.state.camp;
    assert(g.act(1,Button::Use) && g.act(1,Button::Accept,22,c.revision));
    assert(g.act(1,Button::Submit,22,c.revision));
    assert(!g.act(1,Button::Submit,22,c.revision));
    assert(c.done(22) && !c.stock[FreightSeal] && unlocked(c,9));
    const int board=indexOf(g.land,Site::Orders,0,Zone::Lowlands);
    for(int seat:{0,1})
    {
        assert(decode(encode(g.state,seat),g.land,client));
        for(const auto* state:{&g.state,&client.state})
        {
            const Route next=guidance(g.land,*state,seat);
            assert(next.site==board && next.hint==RouteHint::LiftContract);
        }
    }
    const auto latest=unpack(disk.last);
    assert(latest && unlocked(*latest,9));
    Bag bag;
    assert(transact(c,bag,disk,{c.revision,Deal::Rest,0,1})==Result::Good);
    assert(unlocked(c,9) && weigherAlive(g.land,c) && liveCount(g.land,c)==3 && !c.partial.contains(safe));
    assert(actionAt(g.land,g.state,1,safe).blocked);
}

static void consumables()
{
    Ledger disk;
    Game g(disk,{});
    still(g);
    auto& p=g.state.crew[g.join()];
    p.at=SouthQuay;
    p.bag.count[Ration]=1;
    p.bag.count[Rattle]=2;
    p.water=7;p.hp=52;p.stamina=44;
    assert(g.act(0,Button::Bag) && g.act(0,Button::Consume,Ration));
    assert(!p.bag.count[Ration] && p.hp==74 && p.stamina==100 && !p.water);
    p.at=MarketOrigin+Vec{13,77.2f};
    p.aim={0,-1};
    assert(!g.act(0,Button::Consume,Rattle) && p.bag.count[Rattle]==2);
    p.at=SouthQuay;
    p.aim={1,0};
    auto& f=g.state.threats.back();
    f.at=f.destination=p.at+Vec{14,0};
    f.hp=100;f.stance=Stance::Roam;f.wait=3;
    assert(g.act(0,Button::Consume,Rattle) && p.bag.count[Rattle]==1 && p.panel==Page::Field);
    const auto toss=g.state.effects.back();
    assert(toss.kind==Cue::Clatter && toss.to.x>p.at.x+11 && g.land.open(toss.to));
    advance(g,8);
    assert(f.stance==Stance::Roam);
    advance(g,1);
    assert(f.stance==Stance::Listen && f.destination==toss.to);
    Frame view;
    auto wire=encode(g.state,0);
    assert(decode(wire,g.land,view) && view.state.crew[0].bag.count[Rattle]==1);
    wire[0]=8;
    assert(!decode(wire,g.land,view));
    f.aim={1,0};f.marked=p.at;
    const auto fork=blast(Hostile::Weighmaster,f);
    assert(fork.count==3 && fork.hits(p.at) && fork.hits(p.at+Vec{2,4}) && !fork.hits(p.at-Vec{3,0}));
}
static void records()
{
    Camp c;
    c.stock[Heater]=1;
    c.finished=bit(18);
    c.partial[140][Battery]=1;
    auto old=pack(c);
    assert(old.starts_with("WL5/") && unpack(old)==c);
    c.partial[172][Ration]=2;
    const auto next=pack(c);
    assert(next.starts_with("WL6/") && unpack(next)==c);
    for(std::size_t n=0;n<next.size();++n) assert(!unpack(next.substr(0,n)));
    auto malformed=next;
    malformed[2]='5';
    assert(!unpack(malformed));
    c.partial.erase(172);
    assert(pack(c)==old);
    c.stock[Boots]=1;
    c.stock[FreightSeal]=1;
    assert(unpack(pack(c))==c);
}
int main()
{
    records();
    rail();
    cargo();
    consumables();
    std::puts("Tollwater: safe access, power failure and retry, shared claim, banking, new shift, sound lure and old records.");
}
