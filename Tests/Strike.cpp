#include "ReachMotion.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;

struct Save : Register
{
    bool write(const Camp&) override { return true; }
};

static void crewAtEdge()
{
    Save keep;
    Game g(keep,{});
    const int first=g.join(), second=g.join();
    auto& s=g.state;
    const auto& land=g.land;
    int checked=0;
    for(int id=0;id<int(land.spawns.size());++id)
    {
        const auto kind=land.spawns[id].type;
        if(!boss(kind)) continue;
        auto& f=s.threats[id];
        const Vec mark=f.at+Vec{-3.1544f,4.2631f};
        f.windUp(mark,species(kind).warn);
        const auto pattern=blast(kind,f);
        for(int i=0;i<pattern.count;++i)
        {
            s.crew[first].at=mark;
            for(float edge:{-.001f,.001f})
            {
                const auto foot=pattern.centers[i]+Vec{pattern.radius+edge,0};
                s.crew[second].at=foot;
                Frame frame;
                const auto bytes=encode(s,second);
                assert(decode(bytes,land,frame));
                const auto& seen=frame.state.threats[id];
                assert(seen.marked==mark && seen.aim==f.aim);
                const auto remote=blast(kind,seen);
                assert(remote.centers==pattern.centers && remote.count==pattern.count);
                assert(pattern.hits(foot)==remote.hits(frame.state.crew[second].at));
                auto old=bytes;
                old[0]=12;
                assert(!decode(old,land,frame));
                ++checked;
            }
        }
        f.stance=Stance::Roam;
    }
    assert(checked==30);
    std::printf("Matched %d local and remote blast edges.\n",checked);
}

static void anglesAndCover()
{
    Save keep;
    Game g(keep,{});
    const int first=g.join(), second=g.join();
    auto& s=g.state;
    auto& land=g.land;
    land.walls.clear();
    int fights=0;
    for(int id=0;id<int(land.spawns.size());++id)
    {
        const auto kind=land.spawns[id].type;
        if(!boss(kind)) continue;
        auto& f=s.threats[id];
        const Vec point=f.at+Vec{2,5};
        s.crew[first].at=point;
        s.crew[second].at=f.at+Vec{-3,-2};
        Motion a,b;
        f.stance=Stance::Chase;
        a.update(land,s,first,Tick);
        assert(a.duel() && a.duel()->id==id && !a.duel()->tenths && !a.duel()->marked);
        f.windUp(point,species(kind).warn);
        int last=100;
        while(f.wait>0)
        {
            Frame frame;
            assert(decode(encode(s,second),land,frame));
            a.update(land,s,first,Tick);
            b.update(land,frame.state,second,Tick);
            const auto one=a.duel(), two=b.duel();
            assert(one && two && one->id==id && two->id==id);
            assert(one->toBoss==(Vec{-2,-5}) && two->toBoss==(Vec{3,2}));
            assert(one->marked && !two->marked);
            assert(one->tenths>0 && one->tenths<=last && one->tenths==two->tenths);
            last=one->tenths;
            f.wait-=Tick;
            ++s.frame;
        }
        assert(last==1);
        f.stance=Stance::Recover;
        f.wait=1;
        a.update(land,s,first,Tick);
        assert(a.duel() && !a.duel()->tenths && !a.duel()->marked);
        f.windUp(point,.3f);
        land.walls.push_back({f.at+Vec{1,2.5f},{.4f,.4f},1,1,true});
        a.update(land,s,first,Tick);
        b.update(land,s,second,Tick);
        assert(!a.duel() && b.duel());
        land.walls.clear();
        s.crew[first].at=Home;
        a.update(land,s,first,Tick);
        assert(!a.duel());
        b.reset();
        assert(!b.duel());
        f.stance=Stance::Dead;
        b.update(land,s,second,Tick);
        assert(!b.duel());
        ++fights;
    }
    assert(fights==5);
    std::puts("Five boss warnings follow the selected seat, cover, countdown and recovery.");
}

int main()
{
    crewAtEdge();
    anglesAndCover();
}
