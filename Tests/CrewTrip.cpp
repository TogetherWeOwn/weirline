#include "../Source/Weirline/Checks/ReachCrewTrip.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string_view>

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

void handoff(int count,int lag)
{
    Ledger journal;
    Game g(journal,{});
    struct Agent
    {
        checks::CrewTrip pilot;
        std::deque<Action> queue;
        bool gone=false;
        int claims=0;
    };
    Agent player[CrewSize];
    Pile contents{};
    int delivered=-1,dropped=-1,exits=0,stale=0;
    for(int id=0;id<count;++id) assert(g.join()==id);
    for(int tick=0;tick<2800 && exits<count;++tick)
    {
        for(int id=0;id<count;++id)
        {
            auto& bot=player[id];
            if(bot.gone) continue;
            if(tick%2==0 && (tick+id*13)%31!=7)
            {
                Frame seen;
                assert(decode(encode(g.state,id),g.land,seen));
                auto op=bot.pilot.next(g.land,seen.state,id,count);
                if(op.status==checks::Status::Failed)
                {
                    std::fprintf(stderr,"Crew %d member %d failed at %d: %s\n",count,id,tick,op.sample);
                    std::abort();
                }
                if(op.status==checks::Status::Done)
                {
                    if(!g.state.crew[id].bag.empty())
                    {
                        assert(dropped<0 && !g.state.camp.deliveries);
                        dropped=id;
                    }
                    g.leave(id);
                    bot.gone=true;
                    ++exits;
                    continue;
                }
                if(op.status==checks::Status::Capture && std::string_view(op.sample)=="claim")
                {
                    if(contents==Pile{}) contents=seen.state.crew[id].contents;
                    assert(contents==seen.state.crew[id].contents);
                    ++bot.claims;
                }
                bot.queue.push_back({tick+lag+(id%2),op,seen.state.camp.revision});
            }
            if(bot.queue.empty() || tick<bot.queue.front().due) continue;
            auto op=bot.queue.front().order;
            const int rev=bot.queue.front().revision;
            bot.queue.pop_front();
            g.input(id,op.steer);
            if(op.status==checks::Status::Press)
            {
                if(op.key==Button::Make) delivered=id;
                if(!g.act(id,op.key,op.value,rev) && op.key==Button::TakeAll) ++stale;
            }
        }
        g.tick();
    }
    assert(exits==count && player[0].claims==1 && player[1].claims==1);
    assert(stale==1 && dropped!=-1 && delivered!=-1 && dropped!=delivered);
    assert(g.state.camp.deliveries==1 && g.state.camp==journal.disk && journal.disk.has(Winch));
    --contents[Cable];
    contents[Scrap]-=2;
    assert(journal.disk.stock==contents);
    std::printf("Crew %d, lag %d. Seat %d left with the load, %d recovered and built the winch. %d frames.\n",
                count,lag,dropped,delivered,g.state.frame);
}

int main()
{
    for(int count:{2,4})
        for(int lag:{0,3,7,10}) handoff(count,lag);
}
