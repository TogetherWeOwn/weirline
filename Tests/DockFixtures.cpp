#include "ReachAppearance.h"

#include <cassert>
#include <cstdio>
#include <set>

using namespace Weirline::Reach;

int main()
{
    Land land;
    std::set<int> cells;
    int count=0;
    for(int i=0;i<int(land.sites.size());++i)
    {
        const auto& site=land.sites[i];
        State state;
        auto check=[&](int owner,int want)
        {
            const int cell=fixtureCell(land,state,owner,i);
            assert(cell==want);
            if(cell>=0) cells.insert(cell);
        };
        if(zone(site.at)!=Zone::Dock)
        {
            check(0,-1);
            continue;
        }
        if(site.kind==Site::Cache)
        {
            const int shut=8+3*(site.group-25);
            const int locked=site.group==25?20:site.group==26?21:site.group==28?22:14;
            check(0,locked);
            for(int j=0;j<int(land.spawns.size());++j) state.camp.cleared.mark(j);
            state.camp.rig={site.group==25?Bay::West:Bay::East,{true,true}};
            check(0,shut);
            auto& p=state.crew[1];
            p.panel=Page::Loot;
            p.site=i;
            p.contents[Scrap]=2;
            check(0,shut);
            check(1,shut+1);
            p.panel=Page::Field;
            state.camp.partial[i][Cable]=1;
            check(0,shut+1);
            check(1,shut+1);
            state.camp.partial.erase(i);
            state.camp.visited.mark(i);
            check(0,shut+2);
        }
        else if(site.kind==Site::Pump)
        {
            check(0,23);
            state.camp.rig.drained=Bay::East;
            check(1,site.group==2?24:23);
            state.camp.rig.drained=Bay::West;
            check(1,site.group==1?24:23);
        }
        else if(site.kind==Site::Socket)
        {
            const int slot=site.group;
            check(0,25+2*slot);
            state.camp.rig.fitted[1-slot]=true;
            check(0,25+2*slot);
            state.camp.rig.fitted[slot]=true;
            check(1,26+2*slot);
        }
        else
        {
            check(0,-1);
            continue;
        }
        for(bool bridge:{false,true})
        {
            assert(!land.open(site.display,bridge));
            assert(land.open(site.at,bridge));
            assert(distance(site.at,site.display)>.82f);
            assert(closest(land,site.at)==i);
            assert(!land.sweep(site.at,site.display,bridge));
            const Vec from=site.display+Vec{-2.15f,-.65f};
            const Vec to=site.display+Vec{2.15f,-.65f};
            const Vec nearEdge=site.display+Vec{-1.4f,-.65f};
            const Vec farEdge=site.display+Vec{1.4f,-.65f};
            assert(!land.sweep(from,to,bridge));
            if(land.open(from,bridge) && land.open(to,bridge)) assert(land.visible(from,to));
            assert(!land.sweep(nearEdge,farEdge,bridge));
            assert(land.visible(nearEdge,farEdge));
            int sides=0;
            for(auto p:{from,to,site.display+Vec{0,-2.62f},site.display+Vec{0,1.15f}})
            {
                if(!land.open(p,bridge)) continue;
                assert(closest(land,p)==i);
                assert(!land.path(p,site.at,bridge).empty());
                ++sides;
            }
            if(sides<3) std::fprintf(stderr,"%s accessible from %d sides\n",site.name,sides);
            assert(sides>=3);
        }
        ++count;
    }
    assert(count==18 && cells.size()==21);
    for(int n=8;n<=28;++n)
    {
        assert(cells.contains(n));
        assert(fixtureWidth(n)==(n<23?2.54f:n<25?3.5f:3.1f));
        const auto base=fixtureLight(0,0,0,n);
        assert(std::abs(base.x*8-(n%8)-.5f)<.00001f);
        assert(std::abs(base.y*4-(n/8)-(n<23?.887f:.868f))<.00001f);
        const auto top=fixtureLight(.3f,.2f,.4f,n);
        assert(std::abs(top.x*8-(n%8)-.8f)<.00001f);
        assert(std::abs((base.y-top.y)*4-.4215896f)<.00001f);
    }
    std::puts("18 dock placements, all 21 model states, two viewers and sheet alignment passed.");
}
