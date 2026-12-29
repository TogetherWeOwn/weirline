#include "ReachMotion.h"
#include "ReachNetwork.h"

#include <algorithm>
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;

struct TestSave : Register
{
    bool write(const Camp&) override { return true; }
};
struct Travel
{
    Vec at;
    float longest=0;
    int stills=0;
    void draw(Vec p)
    {
        assert(p.x>=at.x && p.y==at.y);
        longest=std::max(longest,distance(at,p));
        if(at==p) ++stills;
        at=p;
    }
};

static void crossYard(int hz)
{
    TestSave save;
    Game g(save,{});
    const int viewer=g.join(), walker=g.join();
    Motion motion;
    Frame packet;
    auto publish=[&]{
        assert(decode(encode(g.state,viewer),g.land,packet));
        assert(packet.owner==viewer && packet.state.frame==g.state.frame);
    };
    publish();
    motion.update(g.land,packet.state,viewer,0);
    Travel raw{*motion.crew(walker)}, drawn=raw;
    for(int view=0;view<15;++view)
    {
        for(int tick=0;tick<2;++tick)
        {
            g.input(walker,{{1,0},{1,0}});
            g.tick();
        }
        publish();
        const auto location=packet.state.crew[walker].at;
        for(int draw=0;draw<hz/15;++draw)
        {
            motion.update(g.land,packet.state,viewer,1.f/hz);
            assert(motion.crew(viewer)==packet.state.crew[viewer].at);
            assert(packet.state.crew[walker].at==location && motion.crew(walker));
            raw.draw(location);
            drawn.draw(*motion.crew(walker));
            assert(drawn.at.x<=location.x && distance(drawn.at,location)<.3f);
        }
    }
    assert(raw.stills==hz-15 && raw.longest>.27f && drawn.stills==0);
    assert(drawn.longest<=4.3f/hz && distance(drawn.at,raw.at)<.001f);
    assert(distance(raw.at,{37.15f,92})<.01f);
    std::printf("Ropewalk at %d Hz with 15 crew packets. Still frames %d to %d. Largest step %.3f to %.3f m. End x %.2f m.\n",
                hz,raw.stills,drawn.stills,raw.longest,drawn.longest,drawn.at.x);
}

static void unevenDelivery()
{
    Land land;
    State s;
    Motion motion;
    auto& p=s.crew[1];
    s.crew[0].here=p.here=p.moving=true;
    s.threats.resize(land.spawns.size());
    auto& runner=s.threats[1];
    runner.hp=38;
    runner.stance=Stance::Chase;
    runner.moving=true;
    Travel walker{{33,92}}, animal{{36,92}};
    constexpr float seconds[]={.009f,.016f,.007f,.021f,.005f};
    int draw=0;
    for(int frame:{0,2,4,8,11,12,16,24,26,28,30})
    {
        s.frame=frame;
        p.at={33+6.6f*frame*Tick,92};
        runner.at={36+4.9f*frame*Tick,92};
        for(int i=0;i<5;++i)
        {
            motion.update(land,s,0,seconds[draw++%std::size(seconds)]);
            assert(motion.crew(1) && motion.threat(1));
            walker.draw(*motion.crew(1));
            animal.draw(*motion.threat(1));
            assert(walker.at.x<=p.at.x && distance(walker.at,p.at)<=.501f);
            assert(animal.at.x<=runner.at.x && distance(animal.at,runner.at)<=Radius+.001f);
            if(frame==24) assert(walker.at==p.at && animal.at==runner.at);
        }
    }
    motion.update(land,s,0,.2f);
    assert(motion.crew(1)==p.at && motion.threat(1)==runner.at);
}

int main()
{
    for(int run=0;run<5;++run) crossYard(60);
    crossYard(30);
    crossYard(120);
    unevenDelivery();
    Motion motion;
    Land land;
    State s;
    Runner& eye=s.crew[0];
    Runner& ally=s.crew[1];
    eye.here=ally.here=ally.moving=true;
    ally.at={34,92};
    s.threats.resize(land.spawns.size());
    Foe& runner=s.threats[1];
    runner.at={36,92};
    runner.hp=38;
    runner.moving=true;
    runner.stance=Stance::Chase;
    auto draw=[&](int advance=2,float dt=1.f/60){
        s.frame+=advance;
        motion.update(land,s,0,dt);
    };
    draw();
    assert(!motion.crew(-1) && !motion.crew(CrewSize) && !motion.crew(2));
    assert(!motion.threat(-1) && !motion.threat(int(s.threats.size())) && !motion.threat(0));
    assert(motion.crew(1)==ally.at && motion.threat(1)==runner.at);
    eye.at.x+=.12f;
    runner.at.x+=.2f;
    ally.at.x+=.25f;
    draw();
    assert(motion.crew(0)==eye.at && motion.crew(1)->x>34 && motion.crew(1)->x<ally.at.x);
    const float previous=motion.threat(1)->x;
    draw(0,.01f);
    assert(previous>36 && motion.threat(1)->x>previous && motion.threat(1)->x<runner.at.x);
    draw(0,.09f);
    assert(motion.threat(1)==runner.at && motion.crew(1)==ally.at);
    draw(0,.34f);
    runner.at.x+=.2f;
    ally.at.x+=.25f;
    draw(2,.005f);
    assert(motion.threat(1)==runner.at && motion.crew(1)==ally.at);
    runner.at.x+=.2f;
    ally.at.x+=.25f;
    draw(14);
    assert(motion.threat(1)==runner.at && motion.crew(1)==ally.at);
    ally.at.x+=.2f;
    runner.at.x+=.2f;
    ++s.camp.day;
    draw();
    assert(motion.threat(1)==runner.at && motion.crew(1)==ally.at);
    ally.at.x+=3;
    runner.at.x+=4;
    draw();
    assert(motion.threat(1)==runner.at && motion.crew(1)==ally.at);
    runner.stance=Stance::Windup;
    runner.at.x+=.2f;
    ally.at.x+=.2f;
    s.effects.push_back({s.frame+1,Cue::Shot,ally.at,runner.at,1});
    draw();
    assert(motion.threat(1)==runner.at && motion.crew(1)==ally.at);
    runner.stance=Stance::Chase;
    runner.hurt=.15f;
    runner.at.x+=.2f;
    ally.hp=0;
    ally.at.x+=.2f;
    draw();
    assert(motion.threat(1)==runner.at && motion.crew(1)==ally.at);
    runner.hp=0;
    ally.here=false;
    draw();
    assert(!motion.threat(1) && !motion.crew(1));
    ally.here=true;
    ally.hp=100;
    ally.at.x+=.2f;
    runner.hurt=0;
    runner.hp=38;
    runner.at.x+=.2f;
    draw();
    assert(motion.threat(1)==runner.at && motion.crew(1)==ally.at);
    eye.at=Alpine;
    draw();
    assert(!motion.threat(1) && !motion.crew(1));
    eye.at=Home;
    land.walls={{{34,92},{.03f,.03f},0,0,true}};
    runner.at={36,91.8f};
    draw();
    assert(motion.threat(1)==runner.at);
    runner.at={36,92.2f};
    assert(land.visible(eye.at,runner.at) && !land.visible(eye.at,{36,92}));
    draw(4,Tick);
    assert(motion.threat(1)==runner.at);
    runner.at.y=92;
    draw();
    assert(!motion.threat(1));
    runner.at.y=92.2f;
    draw();
    assert(motion.threat(1)==runner.at);
    land.walls={{{34.45f,93.45f},{.1f,.1f},0,0,false}};
    ally.at={34,93.2f};
    draw();
    ally.at={34.2f,93};
    assert(land.open(ally.at) && land.open(*motion.crew(1)) && !land.sweep(*motion.crew(1),ally.at,false));
    draw();
    assert(motion.crew(1)==ally.at);
    motion.reset();
    assert(!motion.threat(1) && !motion.crew(1));
    draw();
    assert(motion.crew(1)==ally.at && motion.threat(1)==runner.at);
    eye.here=false;
    draw();
    assert(!motion.threat(1) && !motion.crew(1));
}
