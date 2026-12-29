#include "../Source/Weirline/Checks/ReachVoyage.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;
struct Record : Register
{
    bool write(const Camp&) override {assert(false);return false;}
};

static void change(Game& g,Button key,int id)
{
    assert(checks::findOption(g.land,g.state,0,key,id));
    assert(g.act(0,key,id));
    if(key==Button::Attach || key==Button::Detach)
        assert(!g.act(0,key,id));
}

static Camp supplied()
{
    Camp stock;
    for(int kit=Carbine;kit<=Stock;++kit)
    {
        stock.built|=bit(kit);
        stock.makers[kit-Armor]=1;
    }
    return stock;
}

int main()
{
    Record rec;
    Game start(rec,{});
    assert(start.join()==0);
    auto& p0=start.state.crew[0];
    assert(start.act(0,Button::Bag));
    assert(!start.act(0,Button::Attach,Silencer));
    assert(!start.act(0,Button::Detach,Silencer));
    assert(!start.act(0,Button::Equip,Longshot));
    assert(start.act(0,Button::Close));
    assert(!start.act(0,Button::LoadKit,-1));
    assert(!start.act(0,Button::LoadKit,1<<18));
    assert(start.act(0,Button::LoadKit,3<<16) && p0.gun==Carbine);
    assert(!start.act(0,Button::LoadKit,0));

    auto kit=supplied();
    Game g(rec,kit);
    assert(g.join()==0 && g.join()==1);
    auto& p=g.state.crew[0];
    auto& c=g.state.camp;
    auto& b=g.state.crew[1];
    assert(g.act(0,Button::Bag));
    for(int gun=Carbine;gun<=Longshot;++gun)
    {
        if(p.gun!=gun) change(g,Button::Equip,gun);
        const int rounds=p.clip+p.reserve;
        const int extras=gun==Scattergun?4:0;
        for(int mask=0;mask<=15;++mask)
        {
            for(int i=Silencer;i<=Stock;++i)
            {
                bool full=(mask&(1<<(i-Silencer)))!=0;
                if(fitted(c,p,i)!=full) change(g,full?Button::Attach:Button::Detach,i);
                assert(fitted(c,p,i)==full);
            }
            assert(fittingMask(c,p,gun)==mask);
            assert(capacity(c,p,gun)==((mask&2)?magazine(c,gun):weapon(gun).capacity));
            assert(p.clip<=capacity(c,p,gun) && p.clip+p.reserve==rounds-((mask&2)?0:extras));
            assert(fittingMask(c,b,gun)==15 && c==kit);
            Frame frame{};
            assert(decode(encode(g.state,0),g.land,frame));
            const auto& me=frame.state.crew[0];
            assert(me.removed==p.removed && me.gun==gun && fittingMask(c,me,gun)==mask);
            assert(decode(encode(g.state,1),g.land,frame));
            assert(!frame.state.crew[0].removed);
        }
        change(g,Button::Detach,gun-Carbine+Silencer);
    }
    for(int gun=Carbine;gun<=Longshot;++gun)
        assert(fittingMask(c,p,gun)==(15^(1<<(gun-Carbine))));

    int saved=((p.gun-Carbine)<<16)|p.removed;
    g.leave(0);
    assert(g.join()==0 && p.removed==0);
    assert(g.act(0,Button::LoadKit,saved));
    assert(p.gun==Longshot && fittingMask(c,p,Longshot)==7);
    assert(!g.act(0,Button::Detach,Scope));
    p.at={54,91};
    assert(g.act(0,Button::Bag));
    assert(!g.act(0,Button::Attach,Stock) && !g.act(0,Button::Detach,Scope));
    assert(!checks::findOption(g.land,g.state,0,Button::Attach,Stock));
    for(int arg:{-1,0,int(Longshot),1000000000})
        assert(!g.act(0,Button::Detach,arg));
    std::puts("64 assemblies on four frames. Each saved per weapon, with ownership, duplicate commands and field limits checked.");
}
