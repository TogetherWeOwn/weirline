#include "ReachMenu.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>
#include <string_view>

using namespace Weirline::Reach;

int main()
{
    const Land land;
    State s;
    auto& p=s.crew[0];
    auto& c=s.camp;
    p.here=true;
    c.built|=bit(Winch)|bit(Dynamo);
    c.finished=bit(12)|bit(13)|bit(18)|bit(22);
    c.signal=bit(14)-1;
    auto go=[&](std::string_view name,RouteHint hint=RouteHint::None)
    {
        Frame remote;
        assert(decode(encode(s,0),land,remote));
        for(auto state:{&s,&remote.state})
        {
            for(auto focus:{Focus{},Focus{Local::TrackContract,LiftJob}})
            {
                auto guide=guidance(land,*state,0,focus);
                if(guide.site<0 || name!=land.sites.at(guide.site).name || hint!=guide.hint)
                    std::fprintf(stderr,"Expected %s/%d. Got %s/%d\n",name.data(),int(hint),guide.site<0?"no route":land.sites[guide.site].name,int(guide.hint));
                assert(guide.site>=0 && name==land.sites.at(guide.site).name && hint==guide.hint);
            }
        }
        return guidance(land,s,0).site;
    };
    go("Contract board",RouteHint::LiftContract);
    c.accepted=bit(LiftJob);
    go("Slipway");
    assert(guidance(land,s,0).passage==9);
    p.at=Dispatch;
    go("Dock passage",RouteHint::TakeSteps);
    p.at=DockEntry;
    go("West drain");
    c.rig.drained=Bay::East;
    const auto crate=go("East spindle crate");
    c.rig.drained=Bay::West;
    const auto box=go("West cam cradle");
    assert(std::string_view(dockCargo(land,s,0,Bay::West))=="CAM");
    assert(std::string_view(dockCargo(land,s,0,Bay::East))=="SPINDLE");
    p.bag.count[Cam]=1;
    c.partial[box][Wrap]=1;
    go("East drain");
    p.bag={};
    c.stock[Cam]=1;
    go("Gate locker",RouteHint::PackCam);
    p.at=Home;
    go("Home locker",RouteHint::PackCam);
    c.stock[Cam]=0;
    assert(guidance(land,s,0).hint==RouteHint::NextShift);
    c.stock[Spindle]=1;
    go("Home locker",RouteHint::NextShift);
    auto wire=encode(s,0);
    Frame invalid;
    wire[2]=2;
    assert(!decode(wire,land,invalid));
    wire[2]=0;
    for(int previous:{9,10,11})
    {
        wire[0]=std::uint8_t(previous);
        assert(!decode(wire,land,invalid));
    }
    c.stock[Spindle]=0;
    c.partial.erase(box);
    c.visited.mark(crate);
    c.stock[Cam]=1;
    go("Home locker",RouteHint::NextShift);
    c.rig.bankedAtDawn[0]=true;
    go("Home locker",RouteHint::NextShift);
    c.stock[Cam]=0;
    c.rig.bankedAtDawn={};
    c.visited={};
    c.partial[box][Wrap]=1;
    Bag part;
    part.count[Cam]=1;
    s.drops.push_back({land.sites[box].at,part,0,true});
    assert(guidance(land,s,0).passage==9);
    go("Slipway");
    p.at=Dispatch;
    go("Dock passage");
    assert(guidance(land,s,0).pack==0);
    p.at=DockEntry;
    assert(guidance(land,s,0).pack==0 && guidance(land,s,0).site<0);
    Frame cargo;
    assert(decode(encode(s,0),land,cargo));
    assert(std::string_view(dockCargo(land,cargo.state,0,Bay::West))=="RECOVER");
    s.drops.clear();
    p.bag=part;
    c.rig.drained=Bay::East;
    go("East spindle crate");
    p.bag.count[Spindle]=1;
    go("Cam socket",RouteHint::Challenge);
    s.threats.resize(land.spawns.size());
    const auto pressAt=DockOrigin+Vec{48,16};
    for(int i=0;i<int(land.spawns.size());++i)
        if(land.spawns[i].type==Hostile::Riveter)
        {
            auto& boss=s.threats[i];
            boss.at=DockOrigin+Vec{51,30};
            boss.hp=615;
            boss.stance=Stance::Chase;
            assert(pressTarget(land,s,p.at)==pressAt);
            p.at=DockOrigin+Vec{44,9};
            assert(pressTarget(land,s,p.at)==boss.at);
            Frame frame;
            assert(decode(encode(s,0),land,frame) && pressTarget(land,frame.state,p.at)==boss.at);
            boss={};
        }
    for(int i=0;i<int(land.spawns.size());++i)
        if(land.spawns[i].type==Hostile::Riveter) c.cleared.mark(i);
    go("Cam socket");
    c.rig.fitted[0]=true;
    p.bag.count[Cam]=0;
    assert(std::string_view(dockCargo(land,s,0,Bay::West))=="FITTED");
    go("Spindle socket");
    c.rig.fitted[1]=true;
    p.bag.count[Spindle]=0;
    const auto press=go("Regulator cradle");
    p.at=land.sites[press].at;
    c.visited.mark(press);
    p.bag.count[Regulator]=1;
    go("Crane hoist");
    p.at=Home;
    c.stock[Regulator]=1;
    p.bag={};
    go("Contract board",RouteHint::LiftContract);
    c.stock[Regulator]=0;
    c.finished|=bit(LiftJob);
    c.accepted=0;
    assert(guidance(land,s,0).site<0 && guidance(land,s,0).hint==RouteHint::None);
    p.panel=Page::Store;
    const auto locker=menu(land,s,0,2,{});
    assert(locker.rows.at(1).icon==Regulator && locker.rows.at(1).status=="FITTED");
    p.at=DockEntry;
    assert(land.sites.at(objective(land,s,0)).kind==Site::Mooring);
    std::puts("Graving Dock routes agree on host and client. Checked lockers, lost parts, recovery through Dispatch, both orders and lasting reward.");
}
