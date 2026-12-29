#include "ReachMenu.h"
#include <cassert>
#include <string_view>
#include <cstdio>

using namespace Weirline::Reach;
int main()
{
    Land l;
    State early,ready,late;
    ready.camp.built|=bit(Dynamo);
    ready.camp.signal=bit(12)|0x700;
    for(int i=0;i<int(l.spawns.size());++i) ready.camp.cleared.mark(i);
    late.camp.signal=bit(14)-1;
    late.camp.cleared=ready.camp.cleared;
    for(int i=0;i<int(l.sites.size());++i)
    {
        const auto& spot=l.sites[i];
        late.camp.visited.mark(i);
        auto start=actionAt(l,early,0,i),open=actionAt(l,ready,0,i),done=actionAt(l,late,0,i);
        std::string_view a=start.label,b=done.label;
        assert(!a.empty() && !b.empty());
        if(spot.kind==Site::Cache)
        {
            bool guarded=spot.group==10 || spot.group==13 || spot.group==19 || spot.group==24;
            if(spot.group==WestCradle || spot.group==EastCrate) assert(start.blocked && a=="Flooded");
            else if(spot.group==RegulatorCradle) assert(start.blocked && a=="Guarded");
            else assert(guarded?(start.blocked && a=="Locked"):(!start.blocked && a=="Search"));
            assert(b=="Empty" && done.blocked);
            late.camp.visited={};
            for(int panel:l.isolators) late.camp.visited.mark(panel);
            late.camp.rig={spot.group==WestCradle?Bay::West:Bay::East,{true,true}};
            auto access=actionAt(l,late,0,i);
            assert(std::string_view(access.label)=="Search" && !access.blocked);
        }
        if(spot.kind==Site::Survey)
        {
            if(zone(spot.at)==Zone::Tollwater) assert(a=="Disconnect" && !start.blocked && b=="Isolated" && done.blocked);
            else assert(a=="Record" && !start.blocked && b=="Recorded" && done.blocked);
        }
        if(spot.kind==Site::Beacon && spot.group) assert(a=="Activate" && !start.blocked && b=="Active" && done.blocked);
        if(spot.kind==Site::Engine)
        {
            std::string_view verb=open.label;
            assert(start.blocked && !open.blocked && done.blocked);
            assert(spot.group==2?(verb=="Release" && b=="Released"):spot.group==1?(verb=="Align" && b=="Aligned"):(verb=="Restart" && b=="Running"));
        }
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
    std::array<bool,Goods> recipes{};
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
                if(row.recipe>=0) recipes.at(row.recipe)=true;
                if(row.primary.kind==Local::Pin) sites.mark(row.primary.arg);
            }
        }
    }
    for(const auto& r:plans()) assert(recipes.at(r.product));
    p.panel=Page::Chart;
    for(Vec at:{Sump,Deep,Harbour,Alpine,SouthQuay,DockEntry})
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
