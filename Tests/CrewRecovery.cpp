#include "../Source/Weirline/Checks/ReachRescueTrip.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <set>
#include <string>

using namespace Weirline::Reach;
struct Ledger final : Register
{
    Camp disk{};
    bool write(const Camp& c) override
    {
        if(c.revision!=disk.revision+1) return false;
        disk=c;
        return true;
    }
};
struct Action
{
    int due;
    checks::Order order;
    int revision;
};

void recover(bool retrieve,int delay)
{
    Ledger journal;
    Game g(journal,{});
    struct Agent
    {
        checks::RescueTrip pilot;
        std::deque<Action> queue;
        bool gone=false;
        std::set<std::string> marks;
    };
    Agent player[2];
    int exits=0;
    for(int id=0;id<2;++id) assert(g.join()==id);
    for(int tick=0;tick<3400 && exits<2;++tick)
    {
        for(int id=0;id<2;++id)
        {
            auto& bot=player[id];
            if(bot.gone) continue;
            if(tick%2==0 && (tick+id*13)%31!=7)
            {
                Frame seen;
                assert(decode(encode(g.state,id),g.land,seen));
                auto op=bot.pilot.next(g.land,seen.state,id,retrieve);
                if(op.status==checks::Status::Failed)
                {
                    std::fprintf(stderr,"Retrieval %d (+%d) seat %d at %d: %s\n",int(retrieve),delay,id,tick,op.sample);
                    for(const auto& p:g.state.crew) if(p.here)
                        std::fprintf(stderr,"at %.2f %.2f hp %.1f page %d rescuing %d, %s\n",
                            p.at.x,p.at.y,p.hp,int(p.panel),p.rescuer,p.note.c_str());
                    for(const auto& tag:bot.marks) std::fprintf(stderr,"%s ",tag.c_str());
                    std::abort();
                }
                if(op.status==checks::Status::Done)
                {
                    g.leave(id);
                    bot.gone=true;
                    ++exits;
                    continue;
                }
                if(op.status==checks::Status::Capture) assert(bot.marks.insert(op.sample).second);
                bot.queue.push_back({tick+delay+id,op,seen.state.camp.revision});
            }
            if(bot.queue.empty() || tick<bot.queue.front().due) continue;
            auto [due,op,rev]=bot.queue.front();
            bot.queue.pop_front();
            g.input(id,op.steer);
            if(op.status==checks::Status::Press) assert(g.act(id,op.key,op.value,rev));
        }
        g.tick();
    }
    assert(exits==2 && g.state.camp==journal.disk && journal.disk.deliveries==1);
    assert(journal.disk.downs==int(retrieve) && !openRescues(g.state));
    for(auto marker:{"crew","loaded","clinic","down",retrieve?"hurt":"lifted","landed"})
        assert(player[0].marks.contains(marker));
    for(auto marker:{"crew","locate",retrieve?"secured":"carry","rescuing","landed"})
        assert(player[1].marks.contains(marker));
    std::printf("Verified %s at delay %d with two ordinary snapshots, %d ticks.\n",
                retrieve?"clinic and pack":"rescue at the hoist",delay,g.state.frame);
}

int main()
{
    for(bool retrieve:{false,true})
        for(int lag:{0,3,7,10}) recover(retrieve,lag);
}
