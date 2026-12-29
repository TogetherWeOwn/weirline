#include "ReachAppearance.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>
#include <set>

using namespace Weirline::Reach;
struct ClosedBook : Register
{
    bool write(const Camp&) override { assert(false);return false; }
};

static void compass()
{
    const Vec cardinals[]={{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
    for(int dir=0;dir<8;++dir)
    {
        const auto aim=cardinals[dir].unit();
        assert(heading(aim)==dir);
        const double turn=projectionAngle(504+dir);
        assert(std::abs(std::cos(turn)-aim.x)<.001);
        assert(std::abs(std::sin(turn)+aim.y)<.001);
        const int tile=504+dir;
        const Vec grip=modelLight(aim.x,-aim.y,1,tile,32);
        assert(std::abs((grip.x*16-(tile%16)-.5f)*rigSpan-aim.x)<.001f);
        assert(std::abs((grip.y*32-(tile/16)-rigFeet)*rigSpan+rise-tilt*aim.y)<.001f);
    }
    assert(gait(false,1,false)==0 && gait(true,0,true)==4);
    assert(gait(true,0,false)==1 && gait(true,.5f,false)==2);
    assert(gait(true,1,false)==3 && gait(true,1.5f,false)==2);
}

int main()
{
    compass();
    ClosedBook book;
    Camp unlocked;
    unlocked.revision=1;
    for(int id=Carbine;id<=Stock;++id)
    {
        unlocked.built|=bit(id);
        unlocked.makers[id-Armor]=1;
    }
    assert(unpack(pack(unlocked))==unlocked);
    Game game(book,unlocked);
    assert(game.join()==0 && game.join()==1);
    auto& p=game.state.crew[0];
    assert(game.act(0,Button::Bag));
    std::set<int> plates;
    std::set<int> bodies;
    std::set<int> tools;
    for(int i=Carbine;i<=Longshot;++i)
    {
        if(p.gun!=i) assert(game.act(0,Button::Equip,i));
        for(int mask=0;mask<16;++mask)
        {
            for(int part=Silencer;part<=Stock;++part)
            {
                const bool on=(mask&(1<<(part-Silencer)))!=0;
                if(fitted(unlocked,p,part)!=on)
                    assert(game.act(0,on?Button::Attach:Button::Detach,part));
            }
            p.bag.count[Scrap]=2;
            Frame mine{},peer{};
            assert(decode(encode(game.state,0),game.land,mine));
            assert(decode(encode(game.state,1),game.land,peer));
            const auto& owner=mine.state.crew[0];
            const auto& other=peer.state.crew[0];
            assert(other.bag.empty() && other.removed==0 && other.visibleParts==mask);
            assert(owner.bag.count[Scrap]==2 && owner.removed==p.removed && owner.visibleParts==-1);
            const int plate=weaponModel(unlocked,owner,i);
            assert(plate==mask*4+i-Carbine);
            assert(plate==appearance(peer.state.camp,other).gun);
            assert(plate==appearance(game.state.camp,p).gun);
            plates.insert(plate);
            for(int direction=0;direction<8;++direction)
            {
                const Appearance look{i-Carbine,mask%5,plate,direction};
                assert(look.bodyLight()>=0 && look.bodyLight()<160);
                assert(look.gunLight()>=0 && look.gunLight()<512);
                bodies.insert(look.bodyLight());
                tools.insert(look.gunLight());
            }
        }
    }
    assert(plates.size()==64 && bodies.size()==160 && tools.size()==512);
    auto obsolete=encode(game.state,0);
    obsolete[0]=7;
    Frame refused;
    assert(!decode(obsolete,game.land,refused));
    std::puts("64 assemblies match on the runner, the HUD and a crewmate. Private cargo stays hidden. All 672 directional lights addressed.");
}
