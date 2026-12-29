#include "../Source/Weirline/Checks/ReachDockCrew.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string_view>

using namespace Weirline::Reach;
struct Ledger final : Register
{
    std::string last;
    bool write(const Camp& c) override
    {
        if(c.revision!=(last.empty()?1:unpack(last)->revision+1)) return false;
        last=pack(c);
        return unpack(last)==c;
    }
};

Input transmit(Input in)
{
    auto quant=[](float v){return std::round(v*32000.f)/32000.f;};
    in.move={quant(in.move.x),quant(in.move.y)};
    in.aim={quant(in.aim.x),quant(in.aim.y)};
    return in;
}

Ledger dispatch()
{
    Ledger disk;
    Game g(disk,{});
    const int me=g.join();
    checks::Voyage route(checks::Itinerary::Tollwater);
    bool arrived=false;
    for(int tick=0;tick<32000;++tick)
    {
        auto op=route.next(g.land,g.state,me);
        if(op.status==checks::Status::Done) {arrived=true;break;}
        assert(op.status!=checks::Status::Failed);
        if(op.status==checks::Status::Press)
            assert(g.act(me,op.key,op.value,g.state.camp.revision));
        g.input(me,transmit(op.steer));
        g.tick();
    }
    assert(arrived && g.state.camp.dispatchOpen() && !g.state.camp.done(LiftJob));
    assert(g.state.camp.deliveries==16 && disk.last.starts_with("WL6/"));
    assert(unpack(disk.last)==g.state.camp);
    return disk;
}

void pairTrip(Ledger disk,int lag)
{
    const Camp start=*unpack(disk.last);
    Game g(disk,start);
    struct Action { int due; checks::Order order; int revision; };
    struct Seat
    {
        checks::DockCrew pilot;
        std::deque<Action> commands;
        bool drained=false,claimed=false,installed=false,gone=false;
    };
    Seat seats[2];
    int payments=0;
    for(int i:{0,1}) assert(g.join()==i);
    for(int tick=0;tick<19500 && !(seats[0].gone && seats[1].gone);++tick)
    {
        for(int i:{0,1})
        {
            auto& seat=seats[i];
            if(seat.gone) continue;
            const auto& p=g.state.crew[i];
            if(tick%2==0 && (tick+i*13)%31!=7)
            {
                Frame view;
                assert(decode(encode(g.state,i),g.land,view));
                auto op=seat.pilot.next(g.land,view.state,i);
                if(op.status==checks::Status::Failed)
                {
                    for(int id:{0,1})
                    {
                        const auto& now=g.state.crew[id];
                        const Vec seen=view.state.crew[id].at;
                        const Vec goal=pressTarget(g.land,view.state,seen);
                        std::fprintf(stderr,"Host %.7f,%.7f open=%d client %.7f,%.7f open=%d target %.7f,%.7f open=%d\n",
                            now.at.x,now.at.y,g.land.open(now.at,true),seen.x,seen.y,g.land.open(seen,true),
                            goal.x,goal.y,g.land.open(goal,true));
                        std::fprintf(stderr,"Lag %d frame %d seat %d step %d at %.1f,%.1f hp %.1f, page %d, task %d, %s. %s\n",
                            lag,tick,id,seats[id].pilot.step,now.at.x,now.at.y,now.hp,int(now.panel),int(now.task),now.note.c_str(),op.sample);
                    }
                    std::abort();
                }
                if(op.status==checks::Status::Done)
                {
                    assert(view.state.camp.done(LiftJob) && p.bag.empty() && zone(p.at)==Zone::Lowlands);
                    g.leave(i);
                    seat.gone=true;
                    continue;
                }
                if(op.status==checks::Status::Capture)
                {
                    const std::string_view shot=op.sample;
                    if(shot==(i?"spindle":"cam"))
                    {
                        assert(p.bag.count[i?Spindle:Cam]==1 && !p.bag.count[i?Cam:Spindle]);
                        assert(g.state.camp.rig.drained==(i?Bay::East:Bay::West));
                        seat.claimed=true;
                    }
                    if(shot==(i?"rightsocket":"leftsocket"))
                    {
                        assert(seat.claimed && g.state.camp.rig.fitted[i] && !p.bag.count[i?Spindle:Cam]);
                        seat.installed=true;
                    }
                    if(shot=="liftbanked") assert(i==0 && g.state.camp.stock[Regulator]==1);
                    if(shot=="reward") assert(i==0 && payments==1);
                }
                if(op.status==checks::Status::Press && p.panel!=Page::Field && op.key!=Button::Close)
                    assert(checks::findOption(g.land,view.state,i,op.key,op.value));
                seat.commands.push_back({tick+lag+i,op,view.state.camp.revision});
            }
            if(seat.commands.empty() || tick<seat.commands.front().due) continue;
            const auto action=seat.commands.front();
            seat.commands.pop_front();
            const auto& op=action.order;
            g.input(i,transmit(op.steer));
            if(op.status!=checks::Status::Press) continue;
            const int before=g.state.camp.coins,renown=g.state.camp.renown;
            if(!g.act(i,op.key,op.value,action.revision)) continue;
            if(op.key==Button::Use && p.task==Task::Divert)
            {
                assert(g.land.sites[p.site].group==int(i?Bay::East:Bay::West));
                seat.drained=true;
            }
            if(op.key==Button::Submit)
            {
                assert(op.value==LiftJob && g.state.camp.coins==before+875 && g.state.camp.renown==renown+875);
                ++payments;
            }
        }
        g.tick();
    }
    for(const auto& seat:seats) assert(seat.gone && seat.drained && seat.claimed && seat.installed);
    assert(payments==1 && disk.last.starts_with("WL7/") && unpack(disk.last)==g.state.camp);
    Game again(disk,*unpack(disk.last));
    const auto& c=again.state.camp;
    assert(c==g.state.camp && c.done(LiftJob) && !c.signedUp(LiftJob));
    assert(c.rig.assembled() && c.rig.drained==Bay::East && !riveterAlive(again.land,c));
    assert(c.deliveries==start.deliveries+2 && c.downs==start.downs);
    assert(!c.stock[Cam] && !c.stock[Spindle] && !c.stock[Regulator] && c.stock[Sling]==1);
    assert(std::abs(c.liftSeconds()-1.9f)<.001f);
    for(int id:{0,1})
    {
        assert(again.join()==id);
        Frame seen;
        assert(decode(encode(again.state,id),again.land,seen));
        assert(seen.state.camp==c && seen.state.crew[id].bag.empty());
    }
    std::printf("Dock pair lag %d. Both sockets, %d deposits, %d marks, %.1f s lift. Reopened revision %d after %d frames.\n",
                lag,c.deliveries,c.coins,c.liftSeconds(),c.revision,g.state.frame);
}

int main()
{
    const auto earned=dispatch();
    for(int lag:{0,3,7,10}) pairTrip(earned,lag);
}
