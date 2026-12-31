#include "ReachField.h"
#include "ReachMenu.h"
#include "ReachNetwork.h"

#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;

struct Journal: Register
{
    bool online=true;
    Camp last{};
    int commits=0;
    bool write(const Camp& c) override
    {
        if(!online) return false;
        assert(c.revision==commits+1 && unpack(pack(c))==c);
        last=c;
        ++commits;
        return true;
    }
};
static void advance(Game& g,int frames=105)
{
    while(frames-->0) g.tick();
}
static void allJobs()
{
    Land l;
    int total=0;
    for(const auto& j:fieldJobs())
    {
        Camp c;
        assert(progress(j,l,c)==0);
        const int job=total++;
        assert(claimField(l,c,job)==Result::Locked);
        assert(c==Camp{});
        for(int i=0;i<int(l.sites.size());++i)
            if(matches(j,l.sites[i])) c.visited.mark(i);
        for(int i=0;i<int(l.spawns.size());++i)
            if(matches(j,l.spawns[i])) c.cleared.mark(i);
        if(progress(j,l,c)<j.amount) std::fprintf(stderr,"Unreachable field contract %s\n",j.name);
        assert(progress(j,l,c)>=j.amount);
        assert(claimField(l,c,job)==Result::Good);
        assert(c.coins==24+j.reward && c.renown==j.reward && c.paid==bit(job));
        Camp after=c;
        assert(claimField(l,c,job)==Result::Known && c==after);
        assert(pack(c).starts_with(job<14?"WL4/":job<18?"WL5/":job<22?"WL6/":"WL7/") && unpack(pack(c))==c);
    }
    assert(total==FieldCount);
    Camp c;
    assert(claimField(l,c,-1)==Result::Invalid && claimField(l,c,FieldCount)==Result::Invalid);
    assert(study(c,Skill::Count)==Result::Invalid);
    auto old=pack(c);
    assert(old.starts_with("WL1/") && unpack(old)==c);
    c.visited.mark(89);
    assert(pack(c).starts_with("WL2/") && unpack(pack(c))==c);
    c.stock[Kelp]=2;
    c.partial[5][Scrap]=2;
    assert(pack(c).starts_with("WL3/") && unpack(pack(c))==c);
    c.skills=bit(2);c.paid=bit(4);
    auto record=pack(c);
    assert(record.starts_with("WL4/") && record.ends_with("/16/4/") && unpack(record)==c);
    record.resize(record.size()-5);
    for(auto invalid:{"0/0/","16/64/","16384/4/","1/-1/","1/1/1/","4/1","1/","4/71/"})
        assert(!unpack(record+invalid));
}
static void actualBoard()
{
    Journal db;
    Game g(db,{});
    const int me=g.join(),other=g.join();
    for(auto& f:g.state.threats) f=Foe{};
    auto& p=g.state.crew[me];
    auto& second=g.state.crew[other];
    const auto& c=g.state.camp;
    Focus route{Local::TrackField,0};
    assert(route.active(g.state));
    for(int count=0;count<3;++count)
    {
        int i=objective(g.land,g.state,me,route);
        assert(i>=0 && g.land.sites[i].kind==Site::Survey && !c.visited.test(i));
        p.at=second.at=g.land.sites[i].at;
        assert(g.act(me,Button::Use) && p.task==Task::Survey && p.duration==3.f);
        Frame report;
        assert(decode(encode(g.state,me),g.land,report) && report.state.crew[me].task==Task::Survey);
        if(!count)
        {
            advance(g,26);
            g.input(me,{{0,1},{0,1}});
            advance(g,1);
            g.input(me,{});
            assert(p.task==Task::Free && !c.visited.test(i));
            db.online=false;
            assert(g.act(me,Button::Use));
            advance(g);
            assert(p.task==Task::Free && !c.visited.test(i) && !db.commits);
            db.online=true;
            assert(g.act(me,Button::Use));
        }
        assert(g.act(other,Button::Use));
        advance(g);
        assert(c.visited.test(i) && db.commits==count+1);
        assert(!g.act(other,Button::Use) && c.paid==0);
        assert(progress(fieldJobs().front(),g.land,c)==count+1);
        assert(!g.act(me,Button::CollectField,0,c.revision));
    }
    auto dest=objective(g.land,g.state,me,route);
    assert(dest>=0 && g.land.sites[dest].kind==Site::Orders);
    p.at=second.at=g.land.sites[dest].at;
    assert(g.act(me,Button::Use) && g.act(other,Button::Use));
    assert(p.panel==Page::Orders);
    auto offer=menu(g.land,g.state,me,1,{}).rows.at(0);
    assert(offer.status=="READY" && offer.primary.button==Button::CollectField);
    assert(offer.field==0 && offer.job==-1 && offer.recipe==-1);
    auto revision=c.revision;
    db.online=false;
    assert(!g.act(me,Button::CollectField,0,revision) && !c.paid && c.coins==24);
    db.online=true;
    assert(g.act(other,Button::CollectField,0,revision));
    assert(!route.active(g.state) && !g.act(me,Button::CollectField,0,revision));
    assert(!g.act(me,Button::CollectField,0,c.revision));
    assert(c.coins==92 && c.renown==68 && c.paid==1 && db.commits==4);
    assert(!g.act(me,Button::Train,int(Skill::Portage),c.revision));
    auto choice=menu(g.land,g.state,me,2,{}).rows.at(0);
    assert(choice.primary.button==Button::Train && choice.primary.confirm);
    revision=c.revision;
    db.online=false;
    assert(!g.act(me,Button::Train,0,revision) && !c.skills && c.coins==92);
    db.online=true;
    assert(g.act(me,Button::Train,0,revision));
    assert(!g.act(other,Button::Train,0,revision));
    assert(!g.act(me,Button::Train,0,c.revision));
    assert(c.trained(Skill::Wayfinding) && c.coins==47 && db.commits==5);
    Frame result;
    assert(decode(encode(g.state,other),g.land,result) && result.state.camp==c);
    Game restart(db,*unpack(pack(db.last)));
    assert(restart.state.camp==c);
    int seat=restart.join();
    auto& first=restart.state.crew[seat];
    for(auto& site:restart.land.sites) if(site.kind==Site::Store && distance(site.at,Home)<11) first.at=site.at;
    assert(restart.act(seat,Button::Use) && first.panel==Page::Store);
    assert(restart.act(seat,Button::Rest,0,c.revision));
    const auto& next=restart.state.camp;
    assert(next.day==2 && !next.paid && next.skills==1 && next.coins==47 && !progress(fieldJobs()[0],restart.land,next));
    assert(!restart.act(seat,Button::CollectField,0,next.revision));
}
static void lessons()
{
    Camp training;
    for(int i=0;i<int(Skill::Count);++i)
    {
        Skill id=Skill(i);
        const auto& item=lesson(id);
        training.renown=item.renown-1;
        training.coins=item.cost;
        assert(study(training,id)==Result::Locked);
        training.renown=item.renown;
        --training.coins;
        assert(study(training,id)==Result::Money);
        ++training.coins;
        assert(study(training,id)==Result::Good && !training.coins);
        assert(study(training,id)==Result::Known && training.trained(id));
    }
    assert(Bag{}.pockets(training)==11 && Bag{}.capacity(training)==12000);
    training.built|=bit(Pack);
    assert(Bag{}.pockets(training)==17 && Bag{}.capacity(training)==20500);
    assert(reloadSeconds(training,Carbine)==weapon(Carbine).reload*.85f);
    Journal db;
    Game g(db,training);
    auto me=g.join(),other=g.join();
    auto& p=g.state.crew[me];
    for(auto& f:g.state.threats) f=Foe{};
    for(int t=0;t<30;++t)
    {
        g.input(me,{{1,0},{1,0},true});
        g.tick();
    }
    assert(std::abs(p.stamina-88.75f)<.01f);
    g.input(me,{});
    p.hp=10;
    assert(g.act(me,Button::Treat));
    advance(g,32);
    assert(p.hp==54);
    auto& mate=g.state.crew[other];
    mate.hp=0;mate.fallen=20;mate.at=p.at;
    assert(g.act(me,Button::Use) && p.task==Task::Revive && p.duration==1.2f);
    advance(g,39);
    assert(mate.hp==48);
    for(auto site:{Site::Survey,Site::Cache,Site::Mooring})
    {
        bool tried=false;
        for(const auto& t:g.land.sites)
        {
            if(t.kind!=site || zone(t.at)!=Zone::Lowlands) continue;
            p.at=t.at;
            assert(g.act(me,Button::Use));
            if(site==Site::Survey) assert(p.task==Task::Survey && p.duration==2.f);
            if(site==Site::Cache) assert(p.task==Task::Open && p.duration<.59f);
            if(site==Site::Mooring) assert(p.task==Task::Extract && p.duration==2.f);
            assert(g.act(me,Button::Close));
            tried=true;
            break;
        }
        assert(tried);
    }
}
int main()
{
    allJobs();
    actualBoard();
    lessons();
    std::puts("Surveyed and collected through the board with simultaneous readers. All field jobs have targets. Tested training, replay, interruption and new shifts.");
}
