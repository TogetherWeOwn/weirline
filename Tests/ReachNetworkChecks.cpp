#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>
using namespace Weirline::Reach;
struct TestSave : Register
{
    bool write(const Camp&) override {return true;}
};
int main()
{
    TestSave journal;
    Game g(journal,{});
    int id=g.join(), other=g.join();
    assert(g.state.crew[id].outfit!=g.state.crew[other].outfit);
    assert(g.act(id,Button::Outfit,3));
    assert(!g.act(id,Button::Outfit,4));
    assert(!g.act(other,Button::Outfit,-1));
    for(int i=0;i<600;++i)
    {
        g.input(id,{{.3f,.4f},{1,0},false,i%4==0,false});
        g.tick();
        if(i%10) continue;
        auto bytes=encode(g.state,id);
        Frame f;
        assert(decode(bytes,g.land,f) && f.owner==id && f.state.camp==g.state.camp);
        const auto& p=f.state.crew[id];
        const auto& authority=g.state.crew[id];
        assert(p.here && distance(p.at,authority.at)<.025f && p.clip==authority.clip);
        assert(f.state.crew[other].here && p.outfit==3 && f.state.crew[other].outfit==1);
        assert(f.state.threats.size()==g.state.threats.size());
        for(int k=0;k<int(g.state.threats.size());++k)
        {
            const auto& enemy=g.state.threats[k];
            if(distance(enemy.at,p.at)<26 && enemy.hp>0)
                assert(distance(f.state.threats[k].at,enemy.at)<.025f);
        }
        bytes.pop_back();
        assert(!decode(bytes,g.land,f));
        assert(f.owner==id && f.state.frame==g.state.frame);
    }
    g.state.crew[id].at={61,82};
    assert(!g.act(id,Button::Outfit,0));
    const auto packet=encode(g.state,id);
    for(std::size_t n=0;n<packet.size();++n)
    {
        Frame f;
        assert(!decode(std::span(packet.data(),n),g.land,f));
    }
    auto old=packet;
    old.push_back(1);
    Frame result;
    assert(!decode(old,g.land,result));
    auto& friendRunner=g.state.crew[other];
    friendRunner.bag.count[Key]=2;
    friendRunner.message("crew-only message");
    for(auto cue:{Cue::Ignite,Cue::Fracture,Cue::Steam,Cue::Arc,Cue::Clatter,Cue::Weight})
    {
        g.state.effects.clear();
        g.state.effects.push_back({g.state.frame,cue,g.state.crew[id].at,g.state.crew[id].at,id});
        Frame sound;
        assert(decode(encode(g.state,id),g.land,sound));
        assert(sound.state.effects.size()==1 && sound.state.effects.front().kind==cue);
        g.state.effects.front().born=g.state.frame-(cue==Cue::Clatter?42:12);
        assert(decode(encode(g.state,id),g.land,sound));
        --g.state.effects.front().born;
        assert(!decode(encode(g.state,id),g.land,sound));
        g.state.effects.front().born=g.state.frame;
    }
    auto view=encode(g.state,id);
    assert(decode(view,g.land,result));
    assert(result.state.crew[other].bag.empty() && result.state.crew[other].note.empty());
    assert(decode(encode(g.state,other),g.land,result));
    assert(result.state.crew[other].bag.count[Key]==2 && result.state.crew[other].note==friendRunner.note);
    std::printf("Crew frames round trip with visible patrols, private inventory and no partial updates. Sample %zu bytes.\n",packet.size());
}
