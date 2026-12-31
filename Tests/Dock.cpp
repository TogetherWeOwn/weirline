#include "ReachMenu.h"
#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string_view>

using namespace Weirline::Reach;

namespace
{
struct Disk final : Register
{
    bool online=true;
    std::string last;
    bool write(const Camp& next) override
    {
        if(!online) return false;
        last=pack(next);
        assert(unpack(last)==next);
        return true;
    }
};

Camp legacy()
{
    const std::string bytes="WL6/333/1806/1/0/16/0/16777216/33554432/4456448/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/0/1/0/0/0/274877906944/0/18014398509481984/0/0/1/172/71/2/72/2097152/0/";
    const auto old=unpack(bytes);
    assert(old && old->rig==DockRig{} && old->dispatchOpen() && !old->done(LiftJob));
    assert(old->partial.at(172)[Ration]==2 && old->paid==bit(21) && old->stock[Boots]==1);
    assert(pack(*old)==bytes);
    return *old;
}

int indexOf(const Land& land,std::string_view name)
{
    for(int i=0;i<int(land.sites.size());++i) if(name==land.sites[i].name) return i;
    std::abort();
}

void clearYard(Game& game)
{
    for(auto& f:game.state.threats) f=Foe{};
}

void advance(Game& game,int steps=90)
{
    for(int i=0;i<steps;++i) game.tick();
}

void records()
{
    auto c=legacy();
    c.partial[181][Cam]=1;
    const auto encoded=pack(c);
    assert(encoded.starts_with("WL7/") && unpack(encoded)==c);
    assert(encoded.ends_with("/181/72/1/80/2097152/0/0/0/0/"));
    for(std::size_t n=0;n<encoded.size();++n) assert(!unpack(encoded.substr(0,n)));
    auto prior=encoded;
    prior[2]='6';
    assert(!unpack(prior));
    for(auto tail:{"3/0/0/","-1/0/0/","1/4/0/","2/1/0/0/","2/1","2/1/8/"})
        assert(!unpack(encoded.substr(0,encoded.size()-6)+tail));
    c.rig={Bay::East,{true,false}};
    assert(unpack(pack(c))==c);
    c.finished=0;
    assert(!unpack(pack(c)));
    Disk disk;
    Bag bag;
    c={};
    for(auto op:{Deal::Drain,Deal::FitPart})
        assert(transact(c,bag,disk,{0,op,1,1})==Result::Locked);
    assert(disk.last.empty());
    c=legacy();
    for(int id:{0,3,258,-255})
        assert(transact(c,bag,disk,{c.revision,Deal::Drain,id,1})==Result::Invalid);
    assert(transact(c,bag,disk,{c.revision,Deal::FitPart,2,1})==Result::Invalid);
    assert(transact(c,bag,disk,{c.revision,Deal::FitPart,1,1})==Result::Short);
    assert(disk.last.empty());
    c.paid=bit(FieldCount);
    assert(!unpack(pack(c)));
}

void passage()
{
    Disk disk;
    Game game(disk,{});
    clearYard(game);
    auto& p=game.state.crew[game.join()];
    auto& c=game.state.camp;
    p.at=game.land.sites[indexOf(game.land,"Dock passage")].at;
    for(auto flags:{bit(18),bit(22),bit(0)})
    {
        c.finished=flags;
        assert(!game.act(0,Button::Use) && p.task==Task::Free);
    }
    c=legacy();
    assert(game.act(0,Button::Use) && p.task==Task::Descend);
    advance(game);
    assert(p.at==DockEntry);
    p.at=game.land.sites[indexOf(game.land,"East Dispatch steps")].at;
    assert(game.act(0,Button::Use));
    advance(game);
    assert(p.at==Dispatch);
}

void pump()
{
    Disk disk;
    Game g(disk,legacy());
    clearYard(g);
    auto& c=g.state.camp;
    auto& p=g.state.crew[g.join()];
    auto& q=g.state.crew[g.join()];
    const int west=indexOf(g.land,"West drain"),east=indexOf(g.land,"East drain");
    const int cam=indexOf(g.land,"West cam cradle"),spindle=indexOf(g.land,"East spindle crate");
    auto at=[&](int site){return g.land.sites[site].at;};
    assert(bayAt(at(cam))==Bay::West && bayAt(at(spindle))==Bay::East);
    assert(c.rig.wet(at(cam)) && c.rig.wet(at(spindle)) && !c.rig.wet(at(east)));
    p.at=at(cam);
    q.at=at(spindle);
    assert(!g.act(0,Button::Use) && !g.act(1,Button::Use));
    p.at=at(west);
    q.at=at(east);
    assert(g.act(0,Button::Use) && p.duration>2.5f && !g.act(1,Button::Use));
    assert(g.act(0,Button::Close));
    advance(g);
    assert(c.rig.drained==Bay::None && disk.last.empty());
    disk.online=false;
    p.bag.count[Oiler]=1;
    assert(g.act(0,Button::Use) && p.duration==1);
    advance(g);
    assert(c.rig.drained==Bay::None && disk.last.empty() && p.bag.count[Oiler]==1);
    disk.online=true;
    assert(g.act(0,Button::Use));
    Frame client;
    assert(decode(encode(g.state,1),g.land,client));
    assert(client.state.crew[0].task==Task::Divert && client.state.crew[0].bag.empty());
    advance(g);
    assert(c.rig.drained==Bay::West && !c.rig.wet(at(cam)) && c.rig.wet(at(spindle)));
    assert(unpack(disk.last)==c && !g.act(0,Button::Use));
    const auto revision=c.revision;
    assert(g.act(1,Button::Use));
    advance(g,60);
    p.at=at(cam);
    assert(g.act(0,Button::Use));
    advance(g,36);
    assert(c.revision==revision && c.rig.drained==Bay::West);
    assert(q.task==Task::Free && p.panel==Page::Loot && !g.act(1,Button::Use));
    assert(g.act(0,Button::Take,Cam) && p.bag.count[Cam]==1);
    assert(!g.act(0,Button::Take,Cam) && g.act(0,Button::Close));
    assert(c.partial.at(cam)[Cam]==0);
    assert(p.note.find("press")!=std::string::npos && p.note.find("hoist")!=std::string::npos);
    assert(std::string_view(dockCargo(g.land,g.state,0,Bay::West))=="IN PACK");
    assert(std::string_view(dockCargo(g.land,g.state,1,Bay::West))=="CHECK CREW");
    p.hp=0;
    p.fallen=10;
    assert(!g.act(1,Button::Use));
    g.leave(0);
    assert(g.act(1,Button::Use));
    advance(g);
    assert(c.rig.drained==Bay::East && c.rig.wet(at(cam)));
    assert(decode(encode(g.state,1),g.land,client) && client.state.camp==c);
    assert(openRescues(g.state)==1 && g.state.drops[0].load.count[Cam]);
    assert(client.state.drops[0].load.empty());
    assert(std::string_view(dockCargo(g.land,client.state,1,Bay::West))=="CHECK CREW");
    q.at=at(cam);
    assert(g.act(1,Button::Use) && carriedBy(g.state,1)==0);
    q.at=g.land.sites[indexOf(g.land,"Latch hoist")].at;
    assert(g.act(1,Button::Use));
    advance(g);
    assert(c.stock[Cam]==1 && openRescues(g.state)==0 && unpack(disk.last)==c);
    assert(std::string_view(dockCargo(g.land,g.state,1,Bay::West))=="STORED");
}

void suppliesBesidePump()
{
    Disk disk;
    Game g(disk,legacy());
    clearYard(g);
    auto& p=g.state.crew[g.join()];
    const int east=indexOf(g.land,"East drain");
    p.at=g.land.sites[east].at;
    const auto& c=g.state.camp;
    while(p.bag.put(Scrap,1,c)) {}
    const auto full=p.bag;
    Pickup supplies;
    supplies.at=p.at;
    supplies.load.count[Scrap]=2;
    g.state.drops.push_back(supplies);
    auto prompt=[&](UseKind kind,int index)
    {
        const auto host=fieldUse(g.land,g.state,0);
        Frame client;
        assert(decode(encode(g.state,0),g.land,client));
        const auto other=fieldUse(g.land,client.state,0);
        assert(host.kind==kind && host.index==index);
        assert(other.kind==kind && other.index==index);
    };
    prompt(UseKind::Operate,east);
    assert(g.act(0,Button::Use));
    assert(p.task==Task::Divert && p.bag==full);
    assert(g.state.drops[0].load.count[Scrap]==2);
    advance(g);
    assert(c.rig.drained==Bay::East);
    --p.bag.count[Scrap];
    prompt(UseKind::Recover,0);
    assert(g.act(0,Button::Use));
    assert(p.bag==full && g.state.drops[0].load.count[Scrap]==1);
    p.bag={};
    assert(g.act(0,Button::Use));
    assert(!g.state.drops[0].active() && p.bag.count[Scrap]==1);

    p.at={388,204};
    assert(closest(g.land,p.at)<0 && g.land.open(p.at,true));
    p.bag=full;
    supplies.at=p.at;
    g.state.drops[0]=supplies;
    prompt(UseKind::MakeSpace,-1);
    assert(!g.act(0,Button::Use) && p.note=="Make space in your pack");
    supplies.sealed=true;
    supplies.owner=1;
    supplies.at.x+=.1f;
    g.state.drops.push_back(supplies);
    prompt(UseKind::Recover,1);
    auto& mate=g.state.crew[g.join()];
    mate.at=p.at;
    mate.hp=0;
    mate.fallen=4.f;
    prompt(UseKind::Revive,1);
    mate.hp=100;
    mate.fallen=0;
    assert(g.act(0,Button::Use) && carriedBy(g.state,0)==1 && p.bag==full);
    assert(g.state.drops[1].load==supplies.load);
}

void press()
{
    Disk disk;
    Game g(disk,legacy());
    clearYard(g);
    auto& p=g.state.crew[g.join()];
    auto& q=g.state.crew[g.join()];
    auto& c=g.state.camp;
    auto at=[&](const char* name){return g.land.sites[indexOf(g.land,name)].at;};
    p.at=q.at=at("Cam socket");
    p.bag.count[Cam]=q.bag.count[Cam]=1;
    q.bag.count[Spindle]=1;
    assert(!g.act(0,Button::Use));
    for(int i=0;i<int(g.land.spawns.size());++i)
        if(g.land.spawns[i].type==Hostile::Riveter) c.cleared.mark(i);
    const auto rev=c.revision;
    disk.online=false;
    assert(g.act(0,Button::Use));
    advance(g);
    assert(p.bag.count[Cam]==1 && !c.rig.fitted[0] && c.revision==rev);
    disk.online=true;
    assert(g.act(0,Button::Use) && g.act(1,Button::Use));
    Frame view;
    assert(decode(encode(g.state,0),g.land,view) && view.state.crew[1].task==Task::Fit);
    advance(g);
    assert(c.rig.fitted[0] && !c.rig.assembled() && c.revision==rev+1);
    assert(!p.bag.count[Cam] && q.bag.count[Cam]==1);
    p.at=at("Regulator cradle");
    assert(!g.act(0,Button::Use) && !g.act(1,Button::Use));
    q.at=at("Spindle socket");
    assert(g.act(1,Button::Use));
    advance(g,20);
    assert(g.act(1,Button::Close));
    advance(g);
    assert(!c.rig.assembled() && q.bag.count[Spindle]==1);
    assert(g.act(1,Button::Use));
    advance(g);
    assert(c.rig.assembled() && !q.bag.count[Spindle] && c.revision==rev+2);
    q.at=p.at;
    assert(g.act(0,Button::Use) && g.act(1,Button::Use));
    advance(g);
    assert(p.contents[Regulator]==1 && q.contents[Regulator]==1);
    assert(g.act(0,Button::Take,Regulator) && !g.act(1,Button::Take,Regulator));
    assert(p.bag.count[Regulator]==1 && !q.contents[Regulator]);
    assert(g.act(0,Button::Close));
    p.at=at("Crane hoist");
    assert(g.act(0,Button::Use) && p.duration==2.7f);
    disk.online=false;
    advance(g);
    assert(p.bag.count[Regulator]==1 && !c.stock[Regulator] && zone(p.at)==Zone::Dock);
    disk.online=true;
    assert(g.act(0,Button::Use));
    advance(g);
    assert(p.at==Home && c.stock[Regulator]==1 && unpack(disk.last)==c);
    Game resumed(disk,*unpack(disk.last));
    clearYard(resumed);
    auto& r=resumed.state.crew[resumed.join()];
    auto& saved=resumed.state.camp;
    r.at=at("Contract board");
    assert(resumed.act(0,Button::Use));
    assert(resumed.act(0,Button::Accept,LiftJob,saved.revision));
    const auto balance=saved.coins;
    const auto before=saved.revision;
    disk.online=false;
    assert(!resumed.act(0,Button::Submit,LiftJob,before));
    assert(saved.stock[Regulator]==1 && saved.coins==balance && !saved.done(LiftJob));
    disk.online=true;
    assert(resumed.act(0,Button::Submit,LiftJob,before));
    assert(!resumed.act(0,Button::Submit,LiftJob,before));
    assert(!resumed.act(0,Button::Submit,LiftJob,saved.revision));
    assert(saved.done(LiftJob) && saved.coins==balance+875 && !saved.stock[Regulator] && saved.stock[Sling]==1);
    assert(saved.rig.assembled() && unpack(disk.last)==saved);
    assert(resumed.act(0,Button::Close));
    for(const auto& site:g.land.sites)
    {
        if(site.kind!=Site::Mooring) continue;
        r.at=site.at;
        for(bool drill:{false,true})
        {
            saved.skills=drill?bit(int(Skill::BoatDrill)):0;
            assert(resumed.act(0,Button::Use));
            assert(std::abs(r.duration-(drill?1.2f:1.9f))<.001f);
            assert(resumed.act(0,Button::Close));
        }
    }
    saved.rig.drained=Bay::East;
    r.at=at("Home locker");
    assert(resumed.act(0,Button::Use));
    assert(resumed.act(0,Button::Rest,0,saved.revision));
    assert(saved.rig.assembled() && saved.rig.drained==Bay::None);
    assert(saved.done(LiftJob) && saved.paid==0 && unpack(disk.last)==saved);
    for(int i=0;i<int(g.land.spawns.size());++i)
        if(g.land.spawns[i].type==Hostile::Riveter) saved.cleared.mark(i);
    clearYard(resumed);
    r.at=at("Regulator cradle");
    assert(resumed.act(0,Button::Use));
    advance(resumed);
    assert(r.panel==Page::Loot && !r.contents[Regulator]);
}

void lostAfterBank()
{
    for(int lost:{Cam,Spindle})
    {
        const auto stored=lost==Cam?Spindle:Cam;
        Disk disk;
        auto start=legacy();
        start.accepted=bit(LiftJob);
        start.built|=bit(Winch)|bit(Dynamo);
        start.stock[stored]=1;
        start.rig.drained=lost==Cam?Bay::West:Bay::East;
        Game run(disk,start);
        clearYard(run);
        const int box=indexOf(run.land,lost==Cam?"West cam cradle":"East spindle crate");
        auto& p=run.state.crew[run.join()];
        p.at=run.land.sites[box].at;
        assert(run.act(0,Button::Use));
        advance(run);
        assert(run.act(0,Button::Take,lost) && p.bag.count[lost]==1);
        Game restart(disk,*unpack(disk.last));
        auto& q=restart.state.crew[restart.join()];
        auto& c=restart.state.camp;
        assert(c.stock[stored]==1 && !c.stock[lost] && q.bag.empty());
        const int locker=indexOf(restart.land,"Home locker");
        auto guide=guidance(restart.land,restart.state,0);
        assert(guide.site==locker && guide.hint==RouteHint::NextShift);
        q.at=restart.land.sites[locker].at;
        assert(restart.act(0,Button::Use) && restart.act(0,Button::Rest,0,c.revision));
        assert(c.day==start.day+1 && c.stock[stored]==1 && c.reserved(stored) && !c.reserved(lost));
        assert(guidance(restart.land,restart.state,0).hint==(stored==Cam?RouteHint::PackCam:RouteHint::PackSpindle));
        assert(restart.act(0,Button::Use) && restart.act(0,Button::Withdraw,stored,c.revision));
        assert(guidance(restart.land,restart.state,0).passage==9);
    }
}

void carryover()
{
    Disk disk;
    for(int part:{Cam,Spindle,Regulator})
    {
        auto start=legacy();
        start.accepted=bit(LiftJob);
        start.stock[part]=1;
        start.rig.fitted={part==Regulator,part==Regulator};
        Bag bag;
        assert(transact(start,bag,disk,{start.revision,Deal::Rest,0,1})==Result::Good);
        Game g(disk,*unpack(disk.last));
        auto& p=g.state.crew[g.join()];
        auto& c=g.state.camp;
        p.at=g.land.sites[indexOf(g.land,"Home locker")].at;
        assert(g.act(0,Button::Use));
        assert(g.act(0,Button::Withdraw,part,c.revision));
        assert(p.bag.count[part]==1 && !c.stock[part]);
        const Focus tracking{Local::TrackContract,LiftJob};
        const auto mark=guidance(g.land,g.state,0,tracking);
        assert(part==Regulator?g.land.sites.at(mark.site).kind==Site::Mooring:mark.passage==9);
        g.join();
        assert(guidance(g.land,g.state,1,tracking).hint==RouteHint::CheckCrew);
        Frame remote;
        assert(decode(encode(g.state,1),g.land,remote));
        assert(guidance(g.land,remote.state,1,tracking).hint==RouteHint::CheckCrew);
        const Bay side=part==Cam?Bay::West:Bay::East;
        if(part!=Regulator)
        {
            assert(remote.state.crew[0].bag.empty());
            assert(std::string_view(dockCargo(g.land,remote.state,1,side))=="CHECK CREW");
        }
        Game lost(disk,*unpack(disk.last));
        auto& survivor=lost.state.crew[lost.join()];
        assert(guidance(lost.land,lost.state,0,tracking).hint==RouteHint::NextShift);
        if(part!=Regulator) assert(std::string_view(dockCargo(lost.land,lost.state,0,side))=="NEXT SHIFT");
        clearYard(lost);
        survivor.at=lost.land.sites[indexOf(lost.land,"Home locker")].at;
        assert(lost.act(0,Button::Use) && lost.act(0,Button::Rest,0,lost.state.camp.revision));
        assert(guidance(lost.land,lost.state,0,tracking).passage==9);
        auto& next=lost.state.camp;
        next.rig.drained=part==Cam?Bay::West:Bay::East;
        for(int i=0;i<int(lost.land.spawns.size());++i)
            if(lost.land.spawns[i].type==Hostile::Riveter) next.cleared.mark(i);
        clearYard(lost);
        const auto which=part==Cam?"West cam cradle":part==Spindle?"East spindle crate":"Regulator cradle";
        survivor.at=lost.land.sites[indexOf(lost.land,which)].at;
        assert(lost.act(0,Button::Use));
        advance(lost);
        assert(survivor.panel==Page::Loot && survivor.contents[part]==1);
    }
}

float stride(bool dry,bool gaiters,bool carry,bool sling)
{
    Disk disk;
    Game g(disk,legacy());
    clearYard(g);
    auto& p=g.state.crew[g.join()];
    p.at=g.land.sites[indexOf(g.land,"West cam cradle")].at;
    assert(g.land.open(p.at) && g.land.sweep(p.at,p.at+Vec{5,0},false));
    assert(g.state.camp.rig.wet(p.at) && g.state.camp.rig.wet(p.at+Vec{5,0}));
    if(carry)
    {
        auto& q=g.state.crew[g.join()];
        q.at=p.at;
        q.hp=0;
        q.fallen=20;
        assert(g.act(0,Button::Lift));
    }
    if(dry) g.state.camp.rig.drained=Bay::West;
    p.bag.count[Gaiters]=gaiters?1:0;
    p.bag.count[Sling]=sling?1:0;
    const auto before=p.at;
    for(int i=0;i<30;++i)
    {
        g.input(0,{{1,0}});
        g.tick();
    }
    return distance(before,p.at);
}

void movement()
{
    const auto speed=stride(true,false,false,false);
    const auto wet=stride(false,false,false,false);
    const auto boots=stride(false,true,false,false);
    assert(wet>0 && wet<.65f*speed && boots>.9f*speed && boots<speed);
    assert(stride(true,false,true,true)>1.1f*stride(true,false,true,false));
    Foe boss;
    boss.aim={1,0};
    boss.marked={6,5};
    const auto cross=blast(Hostile::Riveter,boss);
    assert(cross.count==5 && cross.hits({6,5}) && cross.hits({3,2}) && cross.hits({9,2}));
    assert(cross.hits({3,8}) && cross.hits({9,8}) && !cross.hits({6,8}) && !cross.hits({9,5}));
    const auto jet=blast(Hostile::TorchHand,boss);
    assert(jet.hits({6,5}) && jet.hits({2,5}) && !jet.hits({6,7}));
}
}

int main()
{
    records();
    passage();
    pump();
    suppliesBesidePump();
    press();
    movement();
    lostAfterBank();
    carryover();
    std::puts("Graving Dock: legacy crates, diversion race, disconnect rescue, failed saves, pressure sockets, fast hoists and wading passed.");
}
