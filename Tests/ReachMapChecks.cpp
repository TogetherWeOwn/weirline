#include "ReachMap.h"
#include <cassert>
#include <cstdio>
using namespace Weirline::Reach;
int main()
{
    const Land land;
    assert(land.open(Home));
    for(auto at:{Vec{29,102},Vec{7,47},Vec{89,32}})
    {
        assert(!land.open(at));
        assert(!land.open(at,true));
        assert(land.visible(at,at+Vec{.25f,0}));
    }
    assert(!land.open({80,84}));
    assert(land.open({80,84},true));
    assert(land.open({80,20}));
    assert(land.open({80,107}));
    assert(!land.open({80,43},true));
    assert(!land.open({-2,80}));
    assert(!land.open({160,26}));
    assert(!land.open({42,0}));
    assert(!land.visible({31,85},{31,76}));
    assert(land.visible({28,92},{40,92}));
    assert(land.visible({40,92},{28,92}));
    assert(!land.visible({10,32},{206,32}));
    for(bool bridge:{false,true})
    {
        for(const auto& site:land.sites)
        {
            if(!land.open(site.at,bridge)) std::fprintf(stderr,"Buried %s (%.1f,%.1f)\n",site.name,site.at.x,site.at.y);
            assert(land.open(site.at,bridge));
            if(site.art==40)
            {
                assert(!land.open(site.display,bridge));
                assert(land.visible(site.at,site.display));
                assert(distance(site.at,site.display)<4.5f);
            }
            else if(zone(site.at)==Zone::Dock && (site.kind==Site::Cache || site.kind==Site::Socket || site.kind==Site::Pump))
            {
                assert(!land.open(site.display,bridge));
                assert(land.visible(site.at,site.display));
                assert(distance(site.at,site.display)==1.f);
                assert(site.at.x==site.display.x && site.at.y>site.display.y);
            }
            else assert(site.display==site.at);
            const Vec from=land.entry(site.at);
            auto route=land.path(from,site.at,bridge);
            if(route.empty()) std::fprintf(stderr,"Lost %s (%.1f,%.1f)\n",site.name,site.at.x,site.at.y);
            assert(!route.empty());
            assert(distance(route.back(),site.at)<0.05f);
            Vec here=from;
            for(Vec step:route)
            {
                assert(land.sweep(here,step,bridge));
                here=step;
            }
        }
        bool valid=true;
        for(const auto& patrol:land.spawns) {
            if(!land.open(patrol.at,bridge)) std::fprintf(stderr,"Buried spawn %.1f,%.1f\n",patrol.at.x,patrol.at.y);
            valid=valid && land.open(patrol.at,bridge);
        }
        assert(valid);
    }
    const auto normal=land.path({70,84},{91,84},false);
    const auto upgraded=land.path({70,84},{91,84},true);
    assert(!normal.empty() && !upgraded.empty());
    assert(normal.size()>upgraded.size());
    assert(land.sweep({70,84},{91,84},true));
    assert(!land.sweep({70,84},{91,84},false));
    std::printf("Reach map: %zu sites connected on foot, %zu obstacles, %zu patrol starts. Bridge changes travel.\n",
                land.sites.size(),land.walls.size(),land.spawns.size());
}
