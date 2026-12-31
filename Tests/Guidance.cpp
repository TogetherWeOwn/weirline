#include "ReachMenu.h"
#include <cassert>
#include <cstdio>
using namespace Weirline::Reach;

int main()
{
    Land l;
    State s;
    auto& p=s.crew[0];
    Camp& c=s.camp;
    p.here=true;
    auto goal=[&]()->const Station&
    {
        const int i=objective(l,s,0);
        assert(i>=0 && i<int(l.sites.size()));
        return l.sites[i];
    };
    p.at={304,28};
    p.bag.count[RifleAmmo]=64;
    c.built|=bit(Winch)|bit(Furnace)|bit(Bench)|bit(Dynamo);
    c.accepted=bit(12);
    c.signal=48;
    assert(goal().kind==Site::Engine);
    c.signal=112;
    assert(goal().kind==Site::Cache && goal().group==10);
    p.bag.count[Core]=1;
    assert(goal().kind==Site::Mooring);
    p.at=Sump;
    assert(goal().kind==Site::Mooring);
    p.bag.count[Core]=0;
    c.signal=0;
    assert(goal().kind==Site::Beacon && goal().group==4);
    c.signal=16;
    assert(goal().group==5);
    c.signal=48;
    assert(goal().kind==Site::Ladder && goal().group==1);
    p.at=Home;
    c.stock[Core]=1;
    assert(goal().kind==Site::Orders);
    c={};
    p.bag={};
    p.bag.count[Wrap]=1;
    assert(goal().kind==Site::Cache && goal().group==0);
    c.built|=bit(Winch);
    c.accepted=bit(5);
    assert(goal().kind==Site::Cache);
    auto first=objective(l,s,0);
    c.visited.mark(first);
    assert(objective(l,s,0)!=first);
    p.bag.count[Cell]=2;
    assert(goal().kind==Site::Mooring);
    p.bag={};
    c.stock[Cell]=2;
    p.at={134,75};
    assert(goal().kind==Site::Orders && goal().at.x>120);
    p.at=Home;
    c={};
    c.built|=bit(Winch);
    p.panel=Page::Bench;
    Focus assembly{Local::TrackRecipe,Dynamo};
    auto book=menu(l,s,0,0,{});
    bool canTrack=false;
    for(const auto& row:book.rows) if(assembly.matches(row.secondary)) canTrack=true;
    assert(canTrack && assembly.active(s));
    auto tracked=[&](Focus f)->const Station&
    {
        const int i=objective(l,s,0,f);
        assert(i>=0 && i<int(l.sites.size()));
        return l.sites[i];
    };
    assert(tracked(assembly).kind==Site::Cache && cacheSupply(tracked(assembly).group,Scrap));
    c.stock[Scrap]=3; c.stock[Cog]=1;
    assert(tracked(assembly).kind==Site::Workbench);
    c.built|=bit(Bench)|bit(Furnace);
    assert(tracked(assembly).kind==Site::Ladder);
    p.at=Sump;
    assert(tracked(assembly).kind==Site::Cache && cacheSupply(tracked(assembly).group,Valve));
    c.built|=bit(Dynamo);
    assert(!assembly.active(s));
    p.at=Home; p.panel=Page::Bag;
    c.accepted=bit(1)|bit(5);
    Focus job{Local::TrackContract,5};
    const auto journal=menu(l,s,0,2,{});
    assert(journal.rows.size()==2 && job.matches(journal.rows.back().secondary));
    assert(cacheSupply(tracked(job).group,Cell));
    c.accepted=bit(1);
    assert(!job.active(s));
    assert(cacheSupply(tracked(job).group,Spirit));
    c.accepted=bit(13);
    c.finished=bit(12);
    c.stock[Key]=1;
    job={Local::TrackContract,13};
    assert(tracked(job).kind==Site::Ferry);
    assert(goal().kind==Site::Ferry);
    p.at=Harbour;
    c.signal=bit(7);
    for(int k:{8,9,10})
    {
        assert(goal().kind==Site::Beacon && goal().group==k && tracked(job).group==k);
        c.signal|=bit(k);
    }
    assert(goal().kind==Site::Engine);
    c.signal|=bit(11);
    assert(goal().kind==Site::Cache && goal().group==13);
    p.bag.count[Helix]=1;
    assert(goal().kind==Site::Mooring && tracked(job).kind==Site::Mooring);
    p.bag={};
    p.at=Home;
    c={};
    c.built|=bit(Winch)|bit(Dynamo);
    c.signal=bit(14)-1;
    for(int id:{12,13,18,22})
    {
        int item=jobs()[id].delivery.kind;
        int box=-1;
        for(int i=0;i<int(l.sites.size());++i)
            if(l.sites[i].kind==Site::Cache && cacheSupply(l.sites[i].group,item)) box=i;
        assert(box>=0);
        c.partial[box][item]=1;
        assert(goal().kind==(id==12?Site::Ladder:Site::Ferry));
        c.partial.erase(box);
        c.visited.mark(box);
        assert(goal().kind==Site::Store && guidance(l,s,0).hint==RouteHint::NextShift);
        c.accepted=bit(id);
        assert(guidance(l,s,0,{Local::TrackContract,id}).hint==RouteHint::NextShift);
        const auto place=l.sites[box].at;
        Bag shipment;
        shipment.count[item]=1;
        s.drops.push_back({place,shipment,0,true});
        const Focus tracking{Local::TrackContract,id};
        const auto path=guidance(l,s,0,tracking);
        assert(path.pack==0 && path.hint==RouteHint::None);
        if(id==12)
        {
            assert(l.sites.at(path.site).kind==Site::Ladder);
            p.at=Sump;
            const auto stair=guidance(l,s,0,tracking);
            assert(stair.pack==0 && l.sites.at(stair.site).to==Deep);
        }
        else
        {
            assert(l.sites.at(path.site).kind==Site::Ferry && unlocked(c,path.passage));
            assert(zone(landing(path.passage))==zone(place));
        }
        p.at=place;
        const auto local=guidance(l,s,0,tracking);
        assert(local.pack==0 && local.site<0 && local.passage<0);
        p.at=Home;
        s.crew[1].here=true;
        s.crew[1].at=WestLock;
        s.drops.front().carrier=1;
        const auto handoff=guidance(l,s,0,tracking);
        assert(handoff.site<0 && handoff.pack==0 && handoff.passage<0);
        assert(location(s,s.drops.at(handoff.pack))==WestLock);
        assert(l.sites.at(objective(l,s,1)).kind==Site::Mooring);
        s.crew[1]={};
        s.drops.clear();
        c.stock[item]=1;
        assert(goal().kind==Site::Orders && guidance(l,s,0).hint==RouteHint::None);
        c.stock[item]=0;
        c.accepted=0;
        c.finished|=bit(id);
    }
    c={};
    c.built|=bit(Winch)|bit(Dynamo);
    c.finished=bit(12);
    c.signal=bit(6);
    assert(goal().kind==Site::Ladder);
    for(int i=0;i<int(l.spawns.size());++i)
        if(l.spawns[i].type==Hostile::Matron) c.cleared.mark(i);
    assert(goal().kind==Site::Store && guidance(l,s,0).hint==RouteHint::NextShift);
    p.bag.count[Key]=1;
    assert(goal().kind==Site::Mooring && guidance(l,s,0).hint==RouteHint::None);
    p.bag={};
    c.stock[Key]=1;
    assert(goal().kind==Site::Ferry && guidance(l,s,0).hint==RouteHint::None);
    std::puts("Spare supplies do not end a trip. Select available sites and show both pressure switches, the turbine and exit in sequence.");
}
