#include "ReachAppearance.h"
#include "ReachNetwork.h"

#include <cassert>
#include <cstdio>
#include <set>

using namespace Weirline::Reach;

struct Record : Register
{
    bool online=true;
    std::string last;
    bool write(const Camp& next) override
    {
        if(!online) return false;
        last=pack(next);
        return unpack(last)==next;
    }
};

static void allCaches()
{
    Land land;
    State fresh,unlocked;
    unlocked.camp.signal=bit(14)-1;
    for(int k:land.isolators) unlocked.camp.visited.mark(k);
    for(int i=0;i<int(land.spawns.size());++i) unlocked.camp.cleared.mark(i);
    std::set<int> tiles;
    int count=0,original=0,prior=0;
    for(int i=0;i<int(land.sites.size());++i)
    {
        const auto& s=land.sites[i];
        if(s.kind!=Site::Cache) continue;
        ++count;
        const int group=s.group;
        if(group<=19) ++original;
        if(group<25) ++prior;
        unlocked.camp.rig={group==25?Bay::West:Bay::East,{true,true}};
        const int bin=group<20?group:group<25?64+(group-20)*3:80+(group-25)*3;
        const int opened=group<20?group+20:bin+1;
        const int depleted=group<20?group+40:bin+2;
        const int initial=group==10?60:group==13?61:group==19?62:group==24?79:group==25?92:group==26?93:group==28?94:bin;
        assert(cargoView(land,fresh,0,i).tile==initial);
        assert(cargoView(land,unlocked,0,i).tile==bin);
        tiles.insert(initial);
        tiles.insert(bin);

        auto& worker=unlocked.crew[0];
        worker.panel=Page::Loot;
        worker.site=i;
        worker.contents[Scrap]=3;
        assert(cargoView(land,unlocked,0,i).tile==opened);
        assert(cargoView(land,unlocked,1,i).tile==bin);
        worker.panel=Page::Field;
        unlocked.camp.partial[i][Cloth]=1;
        unlocked.camp.partial[i][Flare]=1;
        const auto partial=cargoView(land,unlocked,1,i);
        assert(partial.tile==opened && partial.count==2);
        assert(partial.samples[0]==Cloth && partial.samples[1]==Flare && partial.samples[2]==-1);
        tiles.insert(partial.tile);
        unlocked.camp.partial.erase(i);
        unlocked.camp.visited.mark(i);
        const auto empty=cargoView(land,unlocked,1,i);
        assert(empty.tile==depleted && !empty.count);
        tiles.insert(empty.tile);
    }
    assert(original==80 && prior==103 && count==117 && tiles.size()==94 && !tiles.contains(63));
    for(int i=0;i<95;++i) assert(i==63 || tiles.contains(i));
}

static void liveSearch()
{
    Record disk;
    Game g(disk,{});
    const Vec point={52.8f,91};
    const int id=closest(g.land,point);
    assert(id>=0);
    const int a=g.join(),b=g.join();
    for(int player:{a,b})
    {
        g.state.crew[player].at=point;
        assert(g.act(player,Button::Use));
    }
    for(int i=0;i<32;++i) g.tick();
    for(int player:{a,b})
    {
        assert(g.state.crew[player].panel==Page::Loot);
        auto open=cargoView(g.land,g.state,player,id);
        assert(open.tile==20 && open.samples[0]==Cable);
    }
    assert(g.act(b,Button::Close));
    disk.online=false;
    assert(!g.act(a,Button::Take,Cable));
    assert(cargoView(g.land,g.state,b,id).tile==0);
    disk.online=true;
    assert(g.act(a,Button::Take,Cable));
    assert(g.act(a,Button::Close));
    Frame peer;
    assert(decode(encode(g.state,b),g.land,peer));
    auto left=cargoView(g.land,peer.state,b,id);
    assert(left.tile==20 && left.count==3 && left.samples[0]==Cable);
    assert(left.samples[1]==Scrap && left.samples[2]==Cloth);

    Game resumed(disk,*unpack(disk.last));
    const int owner=resumed.join();
    auto& p=resumed.state.crew[owner];
    p.at=point;
    assert(cargoView(resumed.land,resumed.state,owner,id).tile==20);
    assert(resumed.act(owner,Button::Use));
    for(int i=0;i<32;++i) resumed.tick();
    assert(p.contents[Cable]==1 && resumed.act(owner,Button::Take,Cable));
    const auto now=cargoView(resumed.land,resumed.state,owner,id);
    assert(now.tile==20 && now.samples[0]==Scrap);
    assert(resumed.act(owner,Button::TakeAll));
    Game end(disk,*unpack(disk.last));
    const int last=end.join();
    assert(cargoView(end.land,end.state,last,id).tile==40);
}

int main()
{
    allCaches();
    liveSearch();
    std::puts("117 caches, all 94 storage views, open trays, peer state, failed saves, two reloads and final depletion passed.");
}
