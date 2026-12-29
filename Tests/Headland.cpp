#include "ReachMenu.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;
int main()
{
    Land l;
    const Vec west={352,80};
    assert(zone(west)==Zone::Headland && l.open(west) && sheltered(west));
    assert(!l.open({398,48}) && !l.open({398,48},true));
    assert(!l.open({398,87.9f}) && !l.open({368,92}));
    assert(l.sweep({389,36},{407,36},false));
    assert(l.sweep({389,71},{407,71},true));
    assert(l.sweep({389,12},{407,12},false));
    assert(!l.sweep({389,52},{407,52},false));
    assert(!l.open({338,7}) && !l.visible({312,44},{381,43}));
    assert(l.open({352,92}) && l.open({450,91}));
    assert(l.sweep({352,85},{352,92},false));
    assert(!l.open({356,91}));
    int shops=0,work=0,signals=0,lifts=0,boxes=0,bosses=0,patrols=0;
    for(const auto& site:l.sites)
    {
        if(zone(site.at)!=Zone::Headland) continue;
        if(!l.open(site.at)) std::fprintf(stderr,"Buried site %s at %.1f,%.1f\n",site.name,site.at.x,site.at.y);
        assert(l.entry(site.at)==west && l.open(site.at));
        auto steps=l.path(west,site.at,false);
        if(steps.empty()) std::fprintf(stderr,"Cannot reach %s\n",site.name);
        assert(!steps.empty() && steps.back()==site.at);
        if(site.kind==Site::Cache) ++boxes;
        if(site.kind==Site::Trader) ++shops;
        if(site.kind==Site::Engine) ++work;
        if(site.kind==Site::Beacon) ++signals;
        if(site.kind==Site::Mooring) ++lifts;
    }
    for(const auto& nest:l.spawns)
    {
        if(zone(nest.at)!=Zone::Headland) continue;
        if(!l.open(nest.at)) std::fprintf(stderr,"Buried nest at %.1f,%.1f\n",nest.at.x,nest.at.y);
        assert(l.open(nest.at));
        if(nest.type==Hostile::Lamplighter) ++bosses;
        ++patrols;
    }
    assert(boxes>=12 && lifts>=2 && signals==3 && work==1 && shops>=1 && bosses==1 && patrols>=18);
    assert(l.sites.size()>64 && l.spawns.size()>64);
    std::printf("Headland opens with %d patrols, %d caches, %d lifts and a fight at the observatory.\n",patrols,boxes,lifts);
}
