#include "ReachMap.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string_view>

using namespace Weirline::Reach;

int main()
{
    const Land land;
    auto find=[&](std::string_view name) -> const Station&
    {
        for(const auto& site:land.sites) if(site.name==name) return site;
        std::fprintf(stderr,"Missing %s\n",name.data());
        std::abort();
    };
    const auto& out=find("Dock passage");
    const auto& back=find("East Dispatch steps");
    assert(out.kind==Site::Ladder && back.kind==Site::Ladder);
    assert(zone(out.at)==zone(Dispatch) && zone(out.to)!=zone(Dispatch));
    assert(sheltered(out.to) && sheltered(back.to));
    assert(!land.path(Dispatch,out.at,false).empty());
    assert(!land.path(out.to,back.at,false).empty());
    Vec p=out.to;
    for(auto name:{"West drain","West cam cradle","East drain","East spindle crate",
                   "Cam socket","Spindle socket","Regulator cradle","Crane hoist"})
    {
        const auto& step=find(name);
        assert(zone(step.at)==zone(out.to));
        assert(!land.path(p,step.at,false).empty());
        p=step.at;
    }
    assert(land.sites.size()<255 && land.spawns.size()<255);
    std::puts("Graving Dock reached from Dispatch, both halves recovered on foot, return routes open.");
}
