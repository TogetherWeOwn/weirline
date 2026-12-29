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

int main()
{
    crewAtEdge();
}
