#include "../Source/Weirline/Checks/ReachVoyage.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>

using namespace Weirline::Reach;
struct Record final : Register
{
    std::string last;
    bool write(const Camp& c) override
    {
        if(c.revision!=(last.empty()?1:unpack(last)->revision+1)) return false;
        last=pack(c);
        return unpack(last)==c;
    }
};

void drive(int skip)
{
    Record out;
    Game g(out,{});
    const int me=g.join();
    const auto& p=g.state.crew[me];
    const auto& c=g.state.camp;
    checks::Voyage pilot;
    int rises=0, shots=0, menuActions=0;
    for(int i=0;i<32000;++i)
    {
        auto order=pilot.next(g.land,g.state,me);
        if(order.status==checks::Status::Done) break;
        if(order.status==checks::Status::Failed || p.hp<=0)
        {
            std::fprintf(stderr,"Voyage failed on %d at %g, %g, hp %g, screen %d, task %d, frame %d, %s. %s\n",
                        pilot.step,p.at.x,p.at.y,p.hp,int(p.panel),int(p.task),i,p.note.c_str(),order.sample);
            std::abort();
        }
        if(order.status==checks::Status::Capture) ++rises;
        if(order.status==checks::Status::Press)
        {
            if(p.panel!=Page::Field && order.key!=Button::Close)
            {
                auto where=checks::findOption(g.land,g.state,me,order.key,order.value);
                assert(where);
                ++menuActions;
            }
            if(!g.act(me,order.key,order.value,c.revision))
            {
                std::fprintf(stderr,"Action %d/%d refused on %d at %g, %g, %s\n",int(order.key),order.value,pilot.step,p.at.x,p.at.y,p.note.c_str());
                std::abort();
            }
        }
        Input in=order.steer;
        auto quant=[](float v){return std::round(v*32000.f)/32000.f;};
        in.move={quant(in.move.x),quant(in.move.y)};
        in.aim={quant(in.aim.x),quant(in.aim.y)};
        if(in.fire) ++shots;
        g.input(me,in);
        g.tick();
        if(skip && i%skip==skip-1 && order.status==checks::Status::Move) g.tick();
        assert(g.land.open(p.at,c.has(Winch)));
    }
    assert(c.done(12) && c.has(Winch) && c.has(Dynamo) && (c.signal&112)==112);
    assert(c.stock[Key]==1 && !p.bag.count[Core] && !matronAlive(g.land,g.state));
    assert(c.deliveries>=13 && shots>200 && rises>=10 && menuActions>=25);
    std::printf("Voyage complete after %d frames. %d exchanges from real menus, %d captured milestones, %d kills. Skip %d.\n",
                g.state.frame,menuActions,rises,p.kills,skip);
}
int main()
{
    drive(0);
    drive(29);
}
