#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;
struct Ledger: Register
{
    bool online=true;
    std::string last;
    bool write(const Camp& c) override
    {
        if(!online) return false;
        last=pack(c);
        return unpack(last)==c;
    }
};
static void open(Game& world,int seat,Vec at)
{
    auto& p=world.state.crew[seat];
    p.at=at;
    assert(world.act(seat,Button::Use));
    for(int i=0;i<30;++i) world.tick();
    assert(p.panel==Page::Loot);
}
int main()
{
    Ledger disk;
    const Vec cache{52.8f,91};
    Game g(disk,{});
    const int id=g.join();
    open(g,id,cache);
    auto& p=g.state.crew[id];
    Pile contents=p.contents;
    assert(contents[Cable]==2);
    assert(g.act(id,Button::Take,Cable));
    --contents[Cable];
    assert(p.contents==contents);
    disk.online=false;
    assert(!g.act(id,Button::Take,Cable));
    assert(p.contents==contents && p.bag.count[Cable]==1);
    disk.online=true;
    Game second(disk,*unpack(disk.last));
    const auto fresh=second.join();
    open(second,fresh,cache);
    auto& q=second.state.crew[fresh];
    assert(q.bag.empty() && q.contents==contents);
    Frame view;
    assert(decode(encode(second.state,fresh),second.land,view));
    assert(view.state.crew[fresh].contents==contents && view.state.camp==second.state.camp);
    assert(second.act(fresh,Button::TakeAll));
    assert(q.bag.count==contents);
    Game third(disk,*unpack(disk.last));
    const auto last=third.join();
    third.state.crew[last].at=cache;
    assert(!third.act(last,Button::Use));
    const Vec other{64,89};
    Game untouched(disk,{});
    int a=untouched.join();
    open(untouched,a,other);
    open(third,last,other);
    assert(untouched.state.crew[a].contents==third.state.crew[last].contents);
    std::puts("An interrupted partial search retains exactly the remainder. Loot at other sites stays fixed on reopening.");
}
