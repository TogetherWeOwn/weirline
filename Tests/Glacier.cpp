#include "ReachMenu.h"
#include "ReachNetwork.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>

using namespace Weirline::Reach;

struct Journal final: Register
{
    bool online=true;
    std::string last;
    bool write(const Camp& next) override
    {
        if(!online) return false;
        assert(next.revision==(last.empty()?0:unpack(last)->revision)+1);
        last=pack(next);
        assert(unpack(last)==next);
        return true;
    }
};
static void quiet(Game& g)
{
    for(auto& f:g.state.threats) f=Foe{};
}
static void run(Game& g,int frames)
{
    while(frames-->0) g.tick();
}
static int finish(Game& g,int id)
{
    auto& p=g.state.crew[id];
    int frames=0;
    while(p.task!=Task::Free && frames<180) {g.tick();++frames;}
    assert(p.task==Task::Free && frames>0);
    return frames;
}
static Vec station(const Land& land,Site kind,Zone z,int group=0)
{
    for(const auto& site:land.sites)
        if(site.kind==kind && zone(site.at)==z && site.group==group) return site.at;
    std::abort();
}
static Site destination(const Game& g,int who)
{
    int id=objective(g.land,g.state,who);
    assert(id>=0 && id<int(g.land.sites.size()));
    return g.land.sites[id].kind;
}

static void terrain()
{
    Land l;
    assert(l.entry(Well)==Alpine && !l.visible(Home,Alpine));
    for(bool bridge:{false,true})
    {
        for(float y:{26.f,73.f,95.f}) assert(l.sweep({44,GlacierY+y},{57,GlacierY+y},bridge));
        for(float y:{11.f,43.f,87.f}) assert(l.sweep({92,GlacierY+y},{107,GlacierY+y},bridge));
        for(float y:{14.f,47.f,83.f}) assert(!l.open({50,GlacierY+y},bridge));
        for(float y:{30.f,69.f,99.f}) assert(!l.open({100,GlacierY+y},bridge));
        assert(!l.sweep({43,GlacierY+40},{57,GlacierY+40},bridge));
        assert(!l.sweep({89,GlacierY+60},{112,GlacierY+60},bridge));
    }
    Journal journal;
    Game g(journal,{});
    quiet(g);
    auto& p=g.state.crew[g.join()];
    p.at=station(g.land,Site::Ferry,Zone::Lowlands);
    assert(g.act(0,Button::Use));
    assert(!g.act(0,Button::Travel,6) && !g.act(0,Button::Travel,7));
    g.state.camp.finished=bit(13);
    assert(!g.act(0,Button::Travel,7));
    assert(g.act(0,Button::Travel,6));
    finish(g,0);
    assert(p.at==Alpine && destination(g,0)==Site::Source);
}

static void cold()
{
    Journal journal;
    Game g(journal,{});
    quiet(g);
    auto& team=g.state.crew;
    for(int i=0;i<4;++i)
    {
        assert(g.join()==i);
        team[i].at=Well;
        team[i].bag.count[Coat]=i&1;
        team[i].bag.count[Lining]=i>>1;
    }
    assert(g.act(0,Button::Bag));
    constexpr float remaining[]={91.2f,95.6f,93.84f,96.92f};
    run(g,300);
    for(int i=0;i<4;++i) assert(std::abs(team[i].warmth-remaining[i])<.01f);
    assert(!whiteout(2159) && whiteout(2160) && whiteout(2699) && !whiteout(2700));
    g.state.time=2159;
    team[0].warmth=2;
    team[1].at=Alpine;
    team[2].at=Summit;
    team[3].warmth=25.1f;
    team[3].noteTime=0;
    run(g,30);
    auto& p=team[0];
    assert(p.hp==97 && p.warmth==0 && p.panel==Page::Bag);
    assert(team[1].warmth==100 && team[2].warmth==100);
    assert(team[3].noteTime>0 && std::abs(team[3].warmth-24.26f)<.01f);
    assert(!g.act(0,Button::Consume,Broth));
    p.bag.count[Broth]=2;
    assert(g.act(0,Button::Consume,Broth) && p.warmth==60 && p.hp==100 && p.water==100);
    assert(g.act(0,Button::Consume,Broth) && p.warmth==100 && !p.bag.count[Broth]);
    Frame f;
    assert(decode(encode(g.state,0),g.land,f));
    auto& other=f.state.crew[3];
    assert(std::abs(other.warmth-team[3].warmth)<.01f && other.bag.empty() && other.note.empty());
    assert(decode(encode(g.state,3),g.land,f));
    assert(f.state.crew[3].bag==team[3].bag && f.state.crew[3].note==team[3].note);
    auto invalid=g.state;
    invalid.crew[0].warmth=101;
    assert(!decode(encode(invalid,0),g.land,f) && f.owner==3);
    invalid=g.state;
    invalid.heat.fires.back()=2701;
    assert(!decode(encode(invalid,0),g.land,f) && f.owner==3);
    invalid=g.state;
    invalid.heat.pressure=781;
    assert(!decode(encode(invalid,0),g.land,f) && f.owner==3);
}

static void stoves()
{
    Journal journal;
    Game g(journal,{});
    quiet(g);
    auto& a=g.state.crew[g.join()];
    auto& b=g.state.crew[g.join()];
    auto& heat=g.state.heat;
    for(int index=0;index<6;++index)
    {
        a.at=b.at=station(g.land,Site::Stove,Zone::Glacier,index);
        a.bag=b.bag={};
        const int site=closest(g.land,a.at);
        assert(actionAt(g.land,g.state,0,site).blocked);
        assert(!g.act(0,Button::Use) && !heat.warm(g.land,a.at));
        a.bag.count[Coal]=b.bag.count[Coal]=1;
        assert(!actionAt(g.land,g.state,0,site).blocked);
        assert(g.act(0,Button::Use));
        run(g,30);
        g.input(0,{{0,1}});
        g.tick();
        g.input(0,{});
        assert(a.task==Task::Free && a.bag.count[Coal] && !heat.fires[index]);
        assert(g.act(0,Button::Use) && g.act(1,Button::Use));
        finish(g,0);
        assert(b.task==Task::Free && a.bag.count[Coal]+b.bag.count[Coal]==1);
        assert(!g.act(1,Button::Use) && heat.fires[index]==2700);
        const char* warm=actionAt(g.land,g.state,1,site).blocked;
        assert(warm && b.note==warm);
        a.warmth=b.warmth=10;
        run(g,30);
        assert(a.warmth>19 && b.warmth>19);
    }
    Frame f;
    assert(decode(encode(g.state,1),g.land,f) && f.state.heat.fires==heat.fires);
    run(g,2669);
    assert(heat.warm(g.land,b.at));
    g.tick();
    assert(!heat.warm(g.land,b.at) && b.warmth<100);
    assert(journal.last.empty());
}

static void relay()
{
    Journal journal;
    Camp access;
    access.finished=bit(13);
    Game g(journal,access);
    quiet(g);
    auto& a=g.state.crew[g.join()];
    auto& b=g.state.crew[g.join()];
    const int& pressure=g.state.heat.pressure;
    a.at=Well;
    b.at=Mast;
    const int pump=closest(g.land,Well),array=closest(g.land,Mast);
    assert(!actionAt(g.land,g.state,0,pump).blocked && actionAt(g.land,g.state,1,array).blocked);
    assert(!g.act(1,Button::Use));
    assert(g.act(0,Button::Use));
    run(g,50);
    assert(g.act(0,Button::Close) && pressure==0);
    assert(g.act(0,Button::Use));
    finish(g,0);
    assert(pressure==510 && destination(g,0)==Site::MastHead && destination(g,1)==Site::MastHead);
    assert(!g.act(0,Button::Use));
    const char* flowing=actionAt(g.land,g.state,0,pump).blocked;
    assert(flowing && a.note==flowing);
    assert(!actionAt(g.land,g.state,1,array).blocked);
    run(g,500);
    assert(g.act(1,Button::Use));
    finish(g,1);
    assert(!pressure && !unlocked(g.state.camp,7) && journal.last.empty());
    assert(destination(g,1)==Site::Source);
    assert(!actionAt(g.land,g.state,0,pump).blocked && actionAt(g.land,g.state,1,array).blocked);
    a.bag.count[Heater]=1;
    assert(g.act(0,Button::Use));
    finish(g,0);
    assert(pressure==780 && a.bag.count[Heater]==1);
    g.leave(0);
    assert(!a.here && g.state.drops.size()==1 && g.state.drops[0].load.count[Heater]);
    run(g,520);
    journal.online=false;
    assert(g.act(1,Button::Use));
    Frame f;
    assert(decode(encode(g.state,1),g.land,f) && f.state.heat.pressure==260 &&
           f.state.crew[1].task==Task::Link && !f.state.crew[0].here);
    finish(g,1);
    assert(pressure && !unlocked(g.state.camp,7) && journal.last.empty());
    journal.online=true;
    assert(g.act(1,Button::Use));
    finish(g,1);
    assert(!pressure && unlocked(g.state.camp,7) && !g.act(1,Button::Use));
    assert(destination(g,1)==Site::Engine);
    assert(actionAt(g.land,g.state,0,pump).blocked && actionAt(g.land,g.state,1,array).blocked);
    Game reopen(journal,*unpack(journal.last));
    auto& p=reopen.state.crew[reopen.join()];
    p.at=station(reopen.land,Site::Ferry,Zone::Lowlands);
    assert(reopen.act(0,Button::Use) && reopen.act(0,Button::Travel,7));
    finish(reopen,0);
    assert(p.at==Summit && reopen.state.camp.renown==90);
}

static Foe& spawn(Game& g,Hostile kind,Vec at)
{
    assert(g.land.open(at));
    for(int k=0;k<int(g.land.spawns.size());++k)
    {
        if(g.land.spawns[k].type!=kind) continue;
        auto& f=g.state.threats[k];
        f.at=f.destination=at;
        f.stance=Stance::Roam;
        f.hp=species(kind).hp;
        return f;
    }
    std::abort();
}
static void attacks()
{
    Journal journal;
    Game g(journal,{});
    auto& p=g.state.crew[g.join()];
    const Vec origin{59,GlacierY+17.7f};
    auto windup=[&](Hostile kind,float gap)->Foe&
    {
        quiet(g);
        p=Runner{};
        p.here=true;
        p.at=origin+Vec{gap,0};
        assert(g.land.sweep(origin,p.at,false));
        Foe& foe=spawn(g,kind,origin);
        g.tick();
        assert(foe.stance==Stance::Windup);
        return foe;
    };
    for(auto kind:{Hostile::Lynx,Hostile::Hunter,Hostile::Ox})
    {
        const float gap=kind==Hostile::Hunter?11.f:kind==Hostile::Ox?5.f:3.f;
        auto& f=windup(kind,gap);
        const Vec target=p.at;
        p.at.y+=1.3f;
        run(g,45);
        assert(p.hp==100 && p.warmth>98);
        if(kind!=Hostile::Hunter) assert(distance(f.at,target)<.02f);
        windup(kind,gap);
        run(g,45);
        assert(p.hp<100);
        if(kind==Hostile::Ox) assert(p.at.x>target.x+2.5f && g.land.open(p.at));
        if(kind==Hostile::Hunter) assert(p.warmth<82);
    }
    for(float dx:{-3.75f,0.f,3.75f})
    {
        windup(Hostile::Auger,12);
        p.at.x+=dx;
        assert(g.land.open(p.at));
        run(g,45);
        assert(p.hp<50);
    }
    windup(Hostile::Auger,12);
    p.at.y+=2.4f;
    run(g,45);
    assert(p.hp==100);
    windup(Hostile::Auger,12);
    p.at=p.at+Vec{3.75f,-1};
    assert(g.land.open(p.at) && !g.land.visible(origin,p.at));
    run(g,45);
    assert(p.hp==100);
    for(int axe:{0,1})
    {
        auto& f=windup(Hostile::Ox,1.5f);
        p.aim={-1,0};
        p.bag.count[IceAxe]=axe;
        const float hp=f.hp;
        assert(g.act(0,Button::Melee));
        assert(hp-f.hp==(axe?54:27));
    }
}

static void release()
{
    Journal journal;
    Camp access;
    access.finished=bit(13);
    access.signal=bit(12);
    Game g(journal,access);
    quiet(g);
    auto& a=g.state.crew[g.join()];
    auto& b=g.state.crew[g.join()];
    const auto& c=g.state.camp;
    a.at=b.at=station(g.land,Site::Engine,Zone::Glacier,2);
    auto& boss=spawn(g,Hostile::Auger,a.at+Vec{2,4});
    assert(!g.act(0,Button::Use));
    boss.hp=1;
    g.input(0,{{},{2,4},false,true,true});
    g.tick();
    g.input(0,{});
    assert(!augerAlive(g.land,g.state) && a.kills==1);
    const Vec backup=station(g.land,Site::Cache,Zone::Glacier,19);
    b.at=backup;
    assert(!g.act(1,Button::Use));
    b.at=a.at;
    a.bag.count[IceAxe]=1;
    journal.online=false;
    assert(g.act(0,Button::Use));
    finish(g,0);
    assert(!(c.signal&bit(13)) && !a.bag.count[Battery] && c.revision==1);
    journal.online=true;
    assert(a.bag.put(Scrap,10,c));
    assert(g.act(0,Button::Use));
    finish(g,0);
    assert(!(c.signal&bit(13)) && !a.bag.count[Battery] && c.revision==1);
    a.bag.count[Scrap]=0;
    assert(g.act(0,Button::Use) && g.act(1,Button::Use));
    assert(finish(g,0)<50 && b.task!=Task::Free);
    finish(g,1);
    assert(c.revision==2 && (c.signal&bit(13)) && a.bag.count[Battery]==1 && !b.bag.count[Battery]);
    assert(!g.act(1,Button::Use));
    assert(destination(g,0)==Site::Mooring);
    Game retry(journal,*unpack(journal.last));
    quiet(retry);
    auto& agent=retry.state.crew[retry.join()];
    assert(!augerAlive(retry.land,retry.state));
    agent.at=backup;
    assert(destination(retry,0)==Site::Cache);
    assert(retry.act(0,Button::Use));
    finish(retry,0);
    assert(agent.contents[Battery]==1 && agent.contents[Heater]==1);
    assert(retry.act(0,Button::Take,Battery) && agent.bag.count[Battery]==1);
    assert(!retry.act(0,Button::Take,Battery));
    auto saved=unpack(journal.last);
    assert(saved && saved->partial.at(agent.site)[Battery]==0 && saved->partial.at(agent.site)[Heater]==1);
    Game restored(journal,*saved);
    quiet(restored);
    auto& next=restored.state.crew[restored.join()];
    next.at=backup;
    assert(restored.act(0,Button::Use));
    finish(restored,0);
    assert(!next.contents[Battery] && next.contents[Heater]==1);
    assert(restored.act(0,Button::Close));
    assert(destination(restored,0)==Site::Mooring);
    next.at=station(restored.land,Site::Mooring,Zone::Glacier);
    assert(restored.act(0,Button::Use));
    finish(restored,0);
    assert(next.at==Home);
    next.at=station(restored.land,Site::Store,Zone::Lowlands);
    assert(restored.act(0,Button::Use) && restored.act(0,Button::Rest,0,saved->revision));
    assert(restored.state.camp.partial.empty() && restored.state.camp.day==2);
    assert(unlocked(restored.state.camp,7) && augerAlive(restored.land,restored.state));
    next.at=backup;
    assert(!restored.act(0,Button::Use));
}

static void payment()
{
    Journal journal;
    Camp start;
    start.finished=bit(13);
    start.signal=bit(12)|bit(13);
    Game g(journal,start);
    quiet(g);
    auto& a=g.state.crew[g.join()];
    const auto& c=g.state.camp;
    a.at=station(g.land,Site::Mooring,Zone::Glacier);
    a.bag.count[Battery]=1;
    journal.online=false;
    assert(g.act(0,Button::Use));
    finish(g,0);
    assert(a.bag.count[Battery]==1 && !c.deliveries && zone(a.at)==Zone::Glacier);
    journal.online=true;
    assert(g.act(0,Button::Use));
    finish(g,0);
    assert(a.at==Home && c.deliveries==1 && c.stock[Battery]==1 && a.bag.empty());
    auto& b=g.state.crew[g.join()];
    a.at=b.at=station(g.land,Site::Orders,Zone::Lowlands);
    assert(g.act(0,Button::Use) && g.act(1,Button::Use));
    assert(g.act(0,Button::Accept,18,c.revision));
    const int seen=c.revision;
    journal.online=false;
    assert(!g.act(0,Button::Submit,18,seen));
    assert(c.coins==24 && c.stock[Battery]==1 && !c.done(18));
    journal.online=true;
    assert(g.act(1,Button::Submit,18,seen));
    assert(!g.act(0,Button::Submit,18,seen) && !g.act(0,Button::Submit,18,c.revision));
    assert(!g.act(0,Button::Accept,18,c.revision));
    Game restored(journal,*unpack(journal.last));
    const auto& paid=restored.state.camp;
    assert(paid.done(18) && !paid.stock[Battery] && paid.stock[Heater]==1);
    assert(paid.coins==784 && paid.renown==760 && paid.revision==3);
}

static void records()
{
    Camp c;
    c.skills=bit(int(Skill::Triage));
    c.signal=bit(11);
    c.stock[Flare]=1;
    c.partial[5][Scrap]=2;
    const auto prior=pack(c);
    assert(prior.starts_with("WL4/") && unpack(prior)==c);
    c.stock[Heater]=1;
    const auto current=pack(c);
    assert(current.starts_with("WL5/") && unpack(current)==c);
    for(std::size_t n=0;n<current.size();++n) assert(!unpack(current.substr(0,n)));
    auto malformed=current;
    malformed[2]='4';
    assert(!unpack(malformed) && !unpack(current+"/"));
    c.stock[Heater]=0;
    assert(pack(c)==prior);
    c.partial[133][Lining]=1;
    assert(pack(c).starts_with("WL5/") && unpack(pack(c))==c);
    c.paid=bit(17);
    c.accepted=bit(21);
    c.visited.mark(132);
    assert(unpack(pack(c))==c);
    auto invalid=c;
    invalid.paid=bit(FieldCount);
    assert(!unpack(pack(invalid)));
    invalid=c;
    invalid.accepted=bit(int(jobs().size()));
    assert(!unpack(pack(invalid)));
    invalid=c;
    invalid.signal=bit(14);
    assert(!unpack(pack(invalid)));
}

int main()
{
    terrain();
    cold();
    stoves();
    relay();
    attacks();
    release();
    payment();
    records();
    std::puts("High basin crossings, heat, shared stoves, delayed relay, frost attacks, cell recovery, one payout and saved records passed.");
}
