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

void drive(int skip,checks::Itinerary journey=checks::Itinerary::Turbine,int pause=0,Record out={},int kit=-1,bool suppliesAtPump=false)
{
    const bool fromDock=journey==checks::Itinerary::Dock || journey==checks::Itinerary::SplitDock;
    const bool dock=fromDock || journey==checks::Itinerary::Complete;
    const bool carry=journey==checks::Itinerary::Market || fromDock;
    Game g(out,carry?*unpack(out.last):Camp{});
    if(dock) std::fprintf(stderr,"Sailing %d with skip %d and delay %d at revision %d\n",int(journey),skip,pause,g.state.camp.revision);
    const int me=g.join();
    const auto& p=g.state.crew[me];
    const auto& c=g.state.camp;
    if(kit>=0)
    {
        assert(carry && g.act(me,Button::LoadKit,kit,c.revision));
        assert(p.gun==Automatic && !fitted(c,p,Stock));
    }
    const bool freight=journey==checks::Itinerary::Tollwater || carry || dock;
    const bool winter=journey==checks::Itinerary::Winter || freight;
    const bool coast=journey==checks::Itinerary::Coast || winter;
    checks::Voyage pilot(journey);
    int rises=0, shots=0, menuActions=0;
    bool arrived=false;
    int seenBays=0;
    for(int i=0;i<(journey==checks::Itinerary::Complete?42000:32000);++i)
    {
        auto order=pilot.next(g.land,g.state,me);
        if(order.status==checks::Status::Done) {arrived=true;break;}
        if(order.status==checks::Status::Failed || p.hp<=0)
        {
            std::fprintf(stderr,"Start delay %d, skip %d, frame %d; %d loaded, %d reserve, %d pocket, %d wraps / %d.\n",
                        pause,skip,g.state.frame,p.clip,p.reserve,p.bag.count[weapon(p.gun).ammo],p.dressings,p.bag.count[Wrap]);
            for(int j=0;j<int(g.state.threats.size());++j)
            {
                const auto& f=g.state.threats[j];
                if(f.hp>0 && distance(f.at,p.at)<22)
                    std::fprintf(stderr,"%s at %.2f %.2f hp %.1f aiming %.2f %.2f, mode %d gap %.1f\n",
                               species(g.land.spawns[j].type).name,f.at.x,f.at.y,f.hp,f.marked.x,f.marked.y,int(f.stance),distance(p.at,f.at));
            }
            std::fprintf(stderr,"Voyage failed on %d at %g, %g, hp %g, screen %d, task %d, frame %d, %s. %s\n",
                        pilot.step,p.at.x,p.at.y,p.hp,int(p.panel),int(p.task),i,p.note.c_str(),order.sample);
            std::abort();
        }
        if(order.status==checks::Status::Capture)
        {
            ++rises;
            const std::string_view view=order.sample;
            if(suppliesAtPump && view=="eastflood")
            {
                Pickup loose;
                for(const auto& site:g.land.sites)
                    if(site.kind==Site::Pump && site.group==int(Bay::East)) loose.at=site.at;
                assert(zone(loose.at)==Zone::Dock && g.land.open(loose.at,true));
                loose.load.count[Scrap]=1;
                g.state.drops.push_back(loose);
            }
            if(view=="westflood" || view=="westfloor" || view=="eastflood" || view=="eastfloor")
            {
                const bool flooded=view.ends_with("flood");
                const bool west=view.starts_with("west");
                const auto bay=west?Bay::West:Bay::East;
                const int site=closest(g.land,p.at);
                assert(site>=0 && g.land.sites[site].group==(west?WestCradle:EastCrate));
                assert(bayAt(p.at)==bay && c.rig.wet(p.at)==flooded && p.panel==Page::Field);
                const auto action=actionAt(g.land,g.state,me,site);
                assert(bool(action.blocked)==flooded && std::string_view(action.label)==(flooded?"Flooded":"Search"));
                if(!west) assert(p.bag.count[Gaiters] && p.bag.count[Oiler]);
                const int index=(west?0:2)+(flooded?0:1);
                assert(index==seenBays);
                ++seenBays;
            }
        }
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
                for(int n=0;n<int(g.state.threats.size());++n)
                {
                    if(!boss(g.land.spawns[n].type) || zone(g.land.spawns[n].at)!=zone(p.at)) continue;
                    const auto& foe=g.state.threats[n];
                    std::fprintf(stderr,"%s %.1f,%.1f hp %g visible %d distance %.1f, %d rounds left\n",
                        species(g.land.spawns[n].type).name,foe.at.x,foe.at.y,foe.hp,int(g.land.visible(p.at,foe.at)),
                        distance(p.at,foe.at),p.clip+p.reserve+p.bag.count[weapon(p.gun).ammo]);
                }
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
        if(order.status==checks::Status::Press)
            for(int t=0;t<pause;++t) {g.input(me,{});g.tick();}
        assert(g.land.open(p.at,c.has(Winch)));
    }
    assert(arrived);
    if(journey==checks::Itinerary::SplitDock) assert(seenBays==4);
    if(journey==checks::Itinerary::Field)
    {
        assert(c.done(0) && c.has(Winch) && c.paid==1 && c.trained(Skill::Wayfinding));
        assert(c.coins==24+jobs()[0].reward+68-45);
        assert(rises>=7);
        assert(menuActions==6);
        assert(unpack(out.last)==c);
        std::printf("Training unlocked with three readings. %d marks left. Skip %d.\n",c.coins,skip);
        return;
    }
    assert(c.done(12) && c.has(Winch) && c.has(Dynamo) && (c.signal&112)==112);
    assert(c.stock[Key]==(coast?0:1) && !p.bag.count[Core] && !matronAlive(g.land,g.state));
    if(coast)
    {
        assert(c.done(13) && !lamplighterAlive(g.land,g.state) && !p.bag.count[Helix]);
        assert(!c.stock[Helix] && c.stock[Flare]>=2 && c.deliveries>=14 && (c.signal&0xf80)==0xf80);
        Game again(out,*unpack(out.last));
        assert(again.state.camp==c && unlocked(again.state.camp,5));
        assert(!lamplighterAlive(again.land,again.state));
        if(winter)
        {
            assert(c.done(18) && !c.stock[Battery] && c.stock[Heater]==1);
            assert(c.deliveries>=15 && c.stock[Coat] && (c.signal&0x3000)==0x3000);
            assert(!augerAlive(again.land,again.state) && unlocked(again.state.camp,7));
            if(freight)
            {
                assert(p.gun==Automatic && fitted(c,p,Stock));
                assert(c.done(22) && !c.stock[FreightSeal] && !p.bag.count[FreightSeal]);
                assert(c.deliveries>=16 && c.stock[Spool]>=3 && unlocked(again.state.camp,9));
                assert(!liveCount(again.land,again.state.camp) && !weigherAlive(again.land,again.state.camp));
                if(dock)
                {
                    assert(c.done(LiftJob) && c.stock[Sling]==1 && !c.stock[Regulator] && c.rig.assembled());
                    assert(c.rig.drained==Bay::East && !riveterAlive(again.land,again.state.camp));
                    assert(!c.stock[Cam] && !c.stock[Spindle] && p.bag.empty() && p.at==Home);
                    assert(c.deliveries==(journey==checks::Itinerary::SplitDock?18:17));
                    if(journey==checks::Itinerary::SplitDock) assert(c.stock[Gaiters] && c.stock[Oiler]);
                    std::printf("Dock clear. %d deliveries, %d marks, revision %d, lift %.1f s. Delay %d.\n",
                                c.deliveries,c.coins,c.revision,c.liftSeconds(),pause);
                }
                else
                {
                    assert(distance(p.at,landing(9))<1.f);
                    if(!skip && !pause && !carry)
                    {
                        assert(out.last.starts_with("WL6/"));
                        drive(0,checks::Itinerary::Dock,7,out);
                        drive(29,checks::Itinerary::SplitDock,0,out);
                        drive(81,checks::Itinerary::SplitDock,2,out);
                        drive(0,checks::Itinerary::SplitDock,0,out,-1,true);
                        drive(0,checks::Itinerary::Dock,27,out,((Automatic-Carbine)<<16)|fittingBit(Automatic,Stock));
                    }
                }
            }
            else if(skip==0 && pause==0)
            {
                drive(0,checks::Itinerary::Market,7,out);
                drive(0,checks::Itinerary::Market,27,out,((Automatic-Carbine)<<16)|fittingBit(Automatic,Stock));
            }
        }
    }
    assert(c.deliveries>=13 && shots>(carry?20:200) && rises>=10 && menuActions>=25);
    std::printf("Voyage complete after %d frames. %d exchanges from real menus, %d captured milestones, %d kills. Skip %d.\n",
                g.state.frame,menuActions,rises,p.kills,skip);
}
int main()
{
    drive(0);
    drive(29);
    drive(0,checks::Itinerary::Coast);
    drive(29,checks::Itinerary::Coast);
    drive(0,checks::Itinerary::Field);
    drive(29,checks::Itinerary::Field);
    drive(0,checks::Itinerary::Winter);
    drive(29,checks::Itinerary::Winter);
    for(int wait:{7,21,30}) drive(0,checks::Itinerary::Winter,wait);
    drive(0,checks::Itinerary::Tollwater);
    drive(29,checks::Itinerary::Tollwater);
    drive(0,checks::Itinerary::Complete);
    for(int wait:{7,21,30}) drive(0,checks::Itinerary::Tollwater,wait);
}
