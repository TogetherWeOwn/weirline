#include "ReachMenu.h"
#include <cassert>
#include <string_view>
#include <cstdio>

using namespace Weirline::Reach;
int main()
{
    Land l;
    Camp early,late;
    late.signal=bit(14)-1;
    for(int i=0;i<int(l.sites.size());++i)
    {
        const auto& spot=l.sites[i];
        late.visited.mark(i);
        std::string_view a=verb(l,early,i),b=verb(l,late,i);
        assert(!a.empty() && !b.empty());
        if(spot.kind==Site::Cache) assert(a=="Search" && b=="Empty");
        if(spot.kind==Site::Survey) assert(a=="Record" && b=="Recorded");
        if(spot.kind==Site::Beacon && spot.group) assert(a=="Activate" && b=="Active");
        if(spot.kind==Site::Engine)
            assert(spot.group==2?(a=="Release" && b=="Released"):spot.group==1?(a=="Align" && b=="Aligned"):(a=="Restart" && b=="Running"));
    }
    State s;
    auto& p=s.crew[0];
    p.here=true;
    int first=objective(l,s,0);
    assert(first>=0 && l.sites[first].kind==Site::Cache);
    p.bag.count[Scrap]=2;
    p.bag.count[Cable]=2;
    assert(l.sites[objective(l,s,0)].kind==Site::Mooring);
    s.camp.stock=p.bag.count;
    p.bag={};
    assert(l.sites[objective(l,s,0)].kind==Site::Workbench);
    p.panel=Page::Bench;
    auto blue=menu(l,s,0,0,{});
    assert(blue.rows.front().primary.arg==Winch && blue.rows.front().status=="READY");
    s.camp.built|=bit(Winch);
    assert(menu(l,s,0,0,{}).rows[0].primary.kind==Local::None);
    std::uint64_t recipes=0;
    Locations sites{};
    assert(l.sites.size()<=Locations::limit && l.spawns.size()<=Locations::limit);
    for(int k=1;k<=int(Page::Guide);++k)
    {
        p.panel=Page(k);
        if(p.panel==Page::Loot) { p.site=first; p.contents[Copper]=2; }
        const int tabs=int(menu(l,s,0,0,{}).tabs.size());
        for(int tab=0;tab==0 || tab<tabs;++tab)
        {
            auto m=menu(l,s,0,tab,{});
            assert(!m.rows.empty() && !m.title.empty());
            for(auto& row:m.rows)
            {
                assert(!row.title.empty() && row.icon>=0 && row.icon<Goods);
                if(row.recipe>=0) recipes|=bit(row.recipe);
                if(row.primary.kind==Local::Pin) sites.mark(row.primary.arg);
            }
        }
    }
    for(const auto& r:plans()) assert(recipes&bit(r.product));
    p.panel=Page::Chart;
    for(Vec at:{Sump,Deep,Harbour,Alpine})
    {
        p.at=at;
        for(int tab=0;tab<3;++tab)
            for(auto& row:menu(l,s,0,tab,{}).rows)
                if(row.primary.kind==Local::Pin) sites.mark(row.primary.arg);
    }
    for(int i=0;i<int(l.sites.size());++i) assert(sites.test(i));
    p.panel=Page::Store;
    assert(menu(l,s,0,2,{}).rows.front().primary.confirm);
    p.panel=Page::Guide;
    assert(menu(l,s,0,3,{}).rows.front().primary.confirm);
    std::puts("Menus expose every site and recipe. Shift and quit require confirmation.");
}
