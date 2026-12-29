#include "ReachGame.h"
#include "ReachField.h"

#include <algorithm>
#include <utility>

namespace Weirline::Reach
{
namespace
{
constexpr int SaveLimit=1000000000;
constexpr Vec Landings[]={WestLock,{10,47},{93,32},{136,79},Harbour,Refuge,Alpine,Summit,SouthQuay,Dispatch};
constexpr const char* Destinations[]={"Ropewalk","Rushbank","Switchback","Saltglass","Keel Yard","Cove Nine","Stone Tram","Summit Line","South Quay","East Dispatch"};
static_assert(std::size(Landings)==std::size(Destinations));
constexpr Weapon Arms[]={
    {RifleAmmo,9,36,1,34,21,.035f,.34f,1.42f},
    {RifleAmmo,18,54,1,20,17,.078f,.108f,1.74f},
    {Shells,2,16,8,17,11,.175f,.32f,1.25f},
    {HeavyAmmo,4,12,1,99,31,.018f,.97f,2.1f}
};
constexpr Species Fauna[]={
    {"Hookhand",54,2.15f,1.75f,14,.60f,1.18f,9,false},
    {"Bank scout",65,2.2f,13,14,.84f,1.54f,15,true},
    {"Hammerback",115,1.88f,2.45f,35,.96f,1.35f,12,false},
    {"Reed runner",38,4.9f,1.45f,10,.34f,1.03f,11,false},
    {"Vault warden",130,2.1f,16,25,1.02f,1.48f,17,true},
    {"Cinder keeper",94,2.6f,8,22,.95f,1.4f,12,true},
    {"The Matron",640,2.3f,15,34,1.24f,1.1f,21,true},
    {"Shoal hound",52,5.25f,3.8f,16,.47f,1.1f,13,false},
    {"Harpooner",91,2.45f,18,24,1.15f,1.69f,20,true},
    {"Rockback",162,1.94f,2.7f,30,.97f,1.73f,13,false},
    {"The Lamplighter",780,2.f,20,37,1.55f,1.52f,23,true},
    {"Lynx",60,5.25f,4.2f,17,.6f,1.18f,12,false},
    {"Icicle",102,2.4f,20,30,1.42f,2.12f,22,true},
    {"Hearth ox",230,2.7f,6.8f,33,1.25f,1.6f,15,false},
    {"The Auger",900,1.9f,22,44,1.42f,1.58f,24,true},
    {"Flood dog",68,5.1f,4.6f,19,.75f,1.21f,13,false},
    {"Yard scout",111,2.6f,17,28,1.22f,1.86f,19,true},
    {"Gate breaker",194,2.3f,3.4f,33,1.15f,1.85f,14,false},
    {"The Weighmaster",940,1.78f,21,42,1.55f,1.73f,23,true},
    {"Tow rat",64,5.6f,3.8f,16,.68f,1.2f,12,false},
    {"Torch hand",116,2.4f,11,26,1.26f,1.76f,17,true},
    {"Hull guard",214,2.36f,6.1f,32,1.31f,2.1f,15,false},
    {"The Riveter",990,1.85f,21,44,1.68f,1.72f,24,true}
};
static_assert(std::size(Fauna)==int(Hostile::Riveter)+1);
constexpr Part Supply[][3]={
    {{Cable,2},{Scrap,3},{Cloth,1}},
    {{Copper,2},{Cell,1},{Scrap,2}},
    {{Spirit,2},{Wrap,2},{Cloth,2}},
    {{Fish,3},{Resin,2},{Flask,1}},
    {{Cog,2},{Scrap,3},{Resin,2}},
    {{Cell,2},{Copper,2},{Lens,1}},
    {{Coal,4},{Scrap,3},{Cog,1}},
    {{Ceramic,3},{Lens,2},{Bearing,1}},
    {{RifleAmmo,20},{Trauma,1},{Chip,1}},
    {{Coolant,2},{Valve,1},{Bearing,1}},
    {{Core,1},{Chip,2},{Valve,1}},
    {{Flare,1},{RifleAmmo,24},{Kelp,2}},
    {{Kelp,4},{Lantern,1},{Tonic,1}},
    {{Helix,1},{Gauge,1},{Chip,2}},
    {{Coal,3},{Broth,2},{Wrap,2}},
    {{Insulator,1},{Cloth,3},{Scrap,3}},
    {{Quartz,2},{Coal,2},{RifleAmmo,24}},
    {{IceAxe,1},{HeavyAmmo,8},{Trauma,1}},
    {{Quartz,3},{Lining,1},{Tonic,1}},
    {{Battery,1},{Heater,1},{Bearing,2}},
    {{Spool,2},{Fuse,1},{Pitch,1}},
    {{Salt,2},{Fish,2},{Ration,1}},
    {{Pitch,2},{Rattle,1},{RifleAmmo,24}},
    {{Fuse,2},{Tonic,1},{HeavyAmmo,8}},
    {{FreightSeal,1},{Spool,2},{Tonic,2}},
    {{Cam,1},{Cork,2},{Wrap,2}},
    {{Spindle,1},{Grease,2},{RifleAmmo,24}},
    {{Cork,2},{Grease,1},{Wrap,1}},
    {{Regulator,1},{Grease,2},{Tonic,2}}
};
static_assert(std::size(Supply)==RegulatorCradle+1);
bool inRange(int id,std::size_t n) { return id>=0 && std::size_t(id)<n; }
bool ready(const Runner& p) { return p.here && p.hp>0; }
}
bool readyForShift(const Runner& runner)
{
    return ready(runner) && distance(runner.at,Home)<=11 && runner.bag.empty() && runner.task==Task::Free;
}
bool checkCrew(const State& state,int who)
{
    if(state.crewCheckPending) return true;
    if(std::any_of(state.drops.begin(),state.drops.end(),[](const Pickup& d){return d.active();})) return true;
    for(int id=0;id<CrewSize;++id)
        if(id!=who && state.crew[id].here && !readyForShift(state.crew[id])) return true;
    return false;
}
const Weapon& weapon(int id) { return Arms[id-Carbine]; }
const Species& species(Hostile id) { return Fauna[int(id)]; }
int magazine(const Camp& camp,int id)
{
    const int base=weapon(id).capacity;
    return base+((camp.has(Magazine) && id!=Scattergun)?(base+2)/3:0);
}
int cacheSupply(int group,int item)
{
    if(!inRange(group,std::size(Supply))) return 0;
    for(const auto& part:Supply[group]) if(part.kind==item) return part.amount;
    return 0;
}
const char* activity(Task task)
{
    switch(task)
    {
    case Task::Open:return "Searching";
    case Task::Extract:return "Hoisting out";
    case Task::Descend:return "In the lift";
    case Task::Revive:return "Bringing them around";
    case Task::Return:return "On the canal";
    case Task::Dress:return "Treating wound";
    case Task::Signal:return "Setting relay";
    case Task::Restart:return "Starting machinery";
    case Task::Stoke:return "Lighting stove";
    case Task::Prime:return "Pumping steam";
    case Task::Link:return "Charging High Signal";
    case Task::Divert:return "Diverting water";
    case Task::Fit:return "Fitting part";
    case Task::Survey:return "Working at station";
    case Task::Rescue:return "Calling the rescue skiff";
    default:return "";
    }
}
const char* weather(int day)
{
    constexpr const char* kinds[]={"River mist","Clear","Light rain","Overcast","Sunbreak"};
    return kinds[day%5];
}
float sunlight(int frame,int day)
{
    const float clock=frame%32400/32400.f;
    float bright=.5f+.5f*std::cos((clock-.20f)*6.2831853f);
    if(day%5==2 || day%5==0) bright*=.71f;
    return .24f+.76f*bright;
}
bool unlocked(const Camp& camp,int destination)
{
    if(destination==8) return camp.done(18);
    if(destination==9) return camp.dispatchOpen();
    if(destination==6) return camp.done(13);
    if(destination==7) return camp.done(13) && (camp.signal&bit(12));
    if(destination==4) return (camp.signal&bit(7))!=0;
    if(destination==5) return (camp.signal&bit(7)) && camp.done(13);
    return destination==0 || (destination>=1 && destination<=3 && (camp.signal&bit(destination)));
}
Vec landing(int destination) { return Landings[destination]; }
const char* landingName(int destination) { return Destinations[destination]; }
int nearestLanding(const Camp& camp,Vec target)
{
    if(zone(target)==Zone::Dock && unlocked(camp,9)) return 9;
    int best=-1;
    for(int i=0;i<int(std::size(Landings));++i)
        if(zone(landing(i))==zone(target) && unlocked(camp,i) &&
           (best<0 || distance(target,landing(i))<distance(target,landing(best)))) best=i;
    return best;
}
bool near(const Land& land,Vec from,Vec to)
{
    return distance(from,to)<=Interact && land.visible(from,to);
}
int closest(const Land& land,Vec p)
{
    float best=Interact;
    int index=-1;
    for(int k=0;k<int(land.sites.size());++k)
    {
        Vec q=land.sites[k].contact();
        const float gap=distance(q,p);
        if(gap<=best && land.visible(p,q)) { index=k; best=gap; }
    }
    return index;
}
int patient(const State& state,const Land& land,int id)
{
    for(int other=0;other<CrewSize;++other)
    {
        const auto& p=state.crew[other];
        if(id!=other && p.here && p.hp<=0 && p.fallen>Tick && p.rescuer<0 && near(land,state.crew[id].at,p.at)) return other;
    }
    return -1;
}
bool lamplighterAlive(const Land& land,const State& state)
{
    for(int i=0;i<int(land.spawns.size());++i)
        if(land.spawns[i].type==Hostile::Lamplighter) return !state.camp.cleared.test(i);
    return true;
}
bool matronAlive(const Land& land,const State& state)
{
    for(int i=0;i<int(land.spawns.size());++i)
        if(land.spawns[i].type==Hostile::Matron) return !state.camp.cleared.test(i);
    return true;
}
void Runner::message(const std::string& text,float timeLeft)
{
    note=text;
    noteTime=timeLeft;
}
Game::Game(Register& record,const Camp& start) : save(record)
{
    state.camp=start;
    populate();
}
float Game::random()
{
    dice=dice*1664525u+1013904223u;
    return (dice>>8)/16777216.f;
}
bool Game::valid(int id) const { return inRange(id,CrewSize) && state.crew[id].here; }
void Game::restore(Runner& p)
{
    p.hp=p.water=p.stamina=p.warmth=100;
    p.bleeding=p.fallen=p.hurt=p.reload=p.cooldown=p.recovery=0;
    p.vest=state.camp.has(Armor)?65.f:0.f;
    p.dressings=state.camp.has(Cot)?3:1;
    p.reserve=fieldReserve(state.camp,p);
    p.clip=capacity(state.camp,p,p.gun);
}
void Game::populate()
{
    auto& c=state.camp;
    state.drops.clear();
    state.effects.clear();
    state.time=0;
    state.heat={};
    dice=std::uint32_t(c.day)*0x9e3779b9u;
    caches.assign(land.sites.size(),{});
    paths.assign(land.spawns.size(),{});
    state.threats.assign(land.spawns.size(),{});
    populateRegion(Zone::Lowlands);
    const auto checkpoint=dice;
    dice=std::uint32_t(c.day)*0x259c31u;
    populateRegion(Zone::Headland);
    dice=std::uint32_t(c.day)*0x851273u;
    populateRegion(Zone::Glacier);
    dice=std::uint32_t(c.day)*0x168D31u;
    populateRegion(Zone::Tollwater);
    dice=std::uint32_t(c.day)*0x65b431u;
    populateRegion(Zone::Dock);
    dice=checkpoint;
}
void Game::populateRegion(Zone territory)
{
    const auto& c=state.camp;
    auto region=[](Vec p)
    {
        const auto z=zone(p);
        return (z==Zone::Condenser || z==Zone::PressureVault)?Zone::Lowlands:z;
    };
    for(int k=0;k<int(land.sites.size());++k)
    {
        const auto& station=land.sites[k];
        if(region(station.at)!=territory) continue;
        if(station.kind!=Site::Cache) continue;
        Pile& stock=caches[k];
        for(auto part:Supply[station.group]) stock[part.kind]=part.amount;
        constexpr int extras[]={Coal,RifleAmmo,Cloth,Spirit,Flask,Wrap,Resin,Shells,Lantern};
        int item=extras[int(random()*std::size(extras))];
        stock[item]+=item==RifleAmmo?9:item==Shells?4:1;
        if(c.visited.test(k)) stock={};
        else if(auto it=c.partial.find(k);it!=c.partial.end()) stock=it->second;
        for(int part:{Cam,Spindle,Regulator})
            if(c.reserved(part)) stock[part]=0;
    }
    for(int k=0;k<int(land.spawns.size());++k)
    {
        const Nest& nest=land.spawns[k];
        if(region(nest.at)!=territory) continue;
        Foe& f=state.threats[k];
        f.at=f.destination=paths[k]=nest.at;
        if(c.cleared.test(k)) continue;
        f.stance=Stance::Roam;
        f.hp=species(nest.type).hp*(1.f+.15f*(nest.level-1));
        f.wait=random()*4.f;
    }
}
int Game::join()
{
    for(int id=0;id<CrewSize;++id)
    {
        auto& p=state.crew[id];
        if(p.here) continue;
        orders[id]={};
        p=Runner{};
        p.here=true;
        p.outfit=id%Wardrobe;
        p.at={Home.x+float(id%2),Home.y+float(id/2)};
        restore(p);
        p.message(state.camp.day==1 && !state.camp.has(Winch)?"Find the line crew's trunk east of the hoist":"Ropewalk   /   Crew supplied",6);
        return id;
    }
    return -1;
}
void Game::leave(int id)
{
    if(!valid(id)) return;
    auto& p=state.crew[id];
    setDown(id);
    drop(p.bag,p.at,id,p.hp<=0);
    for(auto& d:state.drops) if(d.owner==id) d.owner=-1;
    p={};
    orders[id]={};
}
void Game::input(int id,Input in)
{
    if(!valid(id)) return;
    auto axis=[](Vec v)
    {
        if(!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.size())) return Vec{};
        return v.size()>1.f?v.unit():v;
    };
    in.move=axis(in.move);
    in.aim=axis(in.aim);
    orders[id].in=in;
    orders[id].age=0;
}
void Game::close(Runner& p)
{
    p.panel=Page::Field;
    p.task=Task::Free;
    p.target=p.site=-1;
    p.duration=p.remaining=0;
    p.contents={};
}
void Game::effect(Cue what,Vec at,Vec to,int who)
{
    state.effects.push_back({state.frame,what,at,to,who});
}
bool Game::begin(Runner& p,Task task,int index,float seconds)
{
    p.task=task;
    p.remaining=p.duration=seconds;
    p.target=index;
    p.reload=0;
    p.panel=Page::Field;
    return true;
}
bool Game::store(Camp next)
{
    if(next.revision>=SaveLimit || next.coins>SaveLimit || next.renown>SaveLimit || next.downs>SaveLimit) return false;
    ++next.revision;
    if(!save.write(next)) return false;
    state.camp=next;
    return true;
}
bool Game::spend(int id,Deal op,int item,int revision)
{
    auto& p=state.crew[id];
    const bool deliver=op==Deal::Bank || op==Deal::SignalRescue;
    const int cargo=deliver?carriedBy(state,id):-1;
    const int mate=deliver?wounded(state,id):-1;
    const Bag* extra=cargo>=0?&state.drops[cargo].load:mate>=0?&state.crew[mate].bag:nullptr;
    Bag joint;
    if(extra)
    {
        if(op==Deal::SignalRescue && !p.bag.count[Flare]) return false;
        joint=p.bag;
        for(int i=0;i<Goods;++i) joint.count[i]+=extra->count[i];
    }
    const Result verdict=transact(state.camp,extra?joint:p.bag,save,{revision,op,item,id+1});
    if(verdict!=Result::Good)
    {
        p.message(report(verdict));
        return false;
    }
    if(mate>=0)
    {
        state.crew[mate].bag={};
        p.bag={};
    }
    if(cargo>=0)
    {
        const int recipient=state.drops[cargo].owner;
        if(valid(recipient)) state.crew[recipient].message("Your pack arrived at the home locker",6);
        state.drops[cargo]={};
        p.bag={};
    }
    effect(op==Deal::Drain?Cue::Steam:op==Deal::FitPart?Cue::Weight:Cue::Trade,p.at,p.at,id);
    switch(op)
    {
    case Deal::Link:p.message("High Signal charged. Summit route unlocked",5);break;
    case Deal::ReleaseCell:p.message("Cold cell released. Take it to a tram",5);break;
    case Deal::Make: p.message(std::string("Made  /  ")+good(item).name);break;
    case Deal::Submit:
        if(item==LiftJob)
        {
            for(auto& member:state.crew) if(member.here) member.message("Regulator online  /  +875 marks  /  All hoists 0.8 s faster",6);
        }
        else p.message("Delivered  +"+std::to_string(jobs()[item].reward)+" marks");
        break;
    case Deal::Accept:p.message("Added to field journal");break;
    case Deal::Bank:p.message("Pack secured in the home locker");break;
    case Deal::Switch:
        p.message(item==11?"Lens aligned. Bring the coil home":item>=8?"Coastal receiver active":
                  item==7?"Passage to the headland open":item<4?"Skiff route opened":"Pressure control engaged");
        break;
    case Deal::SignalRescue:p.message("Rescue skiff has your cargo");break;
    case Deal::Restart:p.message("Turbine online. Get the heart home",5);break;
    case Deal::Buy:p.message("Purchase sent to your locker");break;
    case Deal::Sell:p.message("Sold one from your locker");break;
    case Deal::PackStack:p.message("Moved a stack into the pack");break;
    case Deal::Withdraw:p.message("Packed one");break;
    case Deal::Rest:p.message("New shift");break;
    case Deal::Drain:case Deal::FitPart:
    {
        const char* text=op==Deal::Drain?(item==int(Bay::West)?"West dry  /  East flooded":"East dry  /  West flooded"):
            state.camp.rig.assembled()?"Press ready. Take the regulator from the cradle":
            item==0?"Cam installed. Bring the spindle":"Spindle installed. Bring the cam";
        for(auto& member:state.crew) if(member.here && zone(member.at)==Zone::Dock) member.message(text,4);
        break;
    }
    }
    return true;
}

SiteAction actionAt(const Land& land,const State& state,int who,int site)
{
    const auto& s=land.sites[site];
    const auto& c=state.camp;
    switch(s.kind)
    {
    case Site::Store:return {"Open locker"};
    case Site::Workbench:return {"Craft"};
    case Site::Orders:return {"Contracts"};
    case Site::Trader:return {"Trade"};
    case Site::Clinic:return {"Recover"};
    case Site::Mooring:return {"Extract"};
    case Site::Ferry:return {"Take skiff"};
    case Site::Pump:return pumpAction(state,who,Bay(s.group));
    case Site::Socket:return socketAction(land,state,who,s.group);
    case Site::Ladder:
        if(s.group==2)
        {
            if(!c.dispatchOpen()) return {"Locked","Deliver the battery and freight seal to open East Dispatch"};
            return {"Enter dock"};
        }
        if(s.group==3) return {"To Dispatch"};
        if(s.group==1 && (c.signal&48)!=48) return {"Locked","Set both switches in Condenser Hall"};
        return {"Ride lift"};
    case Site::Cache:
        if(c.visited.test(site)) return {"Empty","Empty this shift"};
        if(s.group==WestCradle && c.rig.drained!=Bay::West)
            return {"Flooded","Use the west drain on the central walkway"};
        if(s.group==EastCrate && c.rig.drained!=Bay::East)
            return {"Flooded","Use the east drain on the central walkway"};
        if(s.group==RegulatorCradle)
        {
            if(riveterAlive(land,c)) return {"Guarded","Stop the Riveter before using the press"};
            if(!c.rig.assembled()) return {"Incomplete","Fit the bronze cam and drive spindle at the sockets"};
        }
        if(s.group==24)
        {
            if(liveCount(land,c)) return {"Locked","Disconnect the three rail breakers this shift"};
            if(weigherAlive(land,c)) return {"Locked","The Weighmaster guards the bonded safe"};
        }
        if(s.group==19 && (!(c.signal&bit(13)) || augerAlive(land,state)))
            return {"Locked","Release the cell at the drill spindle"};
        if(s.group==13 && (!(c.signal&bit(11)) || lamplighterAlive(land,state)))
            return {"Locked","Clear the observatory and power its lens"};
        if(s.group==10 && (!(c.signal&bit(6)) || matronAlive(land,state)))
            return {"Locked","Clear the vault and restart its turbine"};
        return {c.partial.contains(site)?"Reopen":"Search"};
    case Site::Beacon:
        if(!s.group)
        {
            if(c.has(Winch)) return {"Span open","Middle span is down"};
            return {"Winch needed","Build the winch at the Ropewalk bench"};
        }
        if(c.signal&bit(s.group)) return {"Active","Signal is active"};
        return {"Activate"};
    case Site::Engine:
        if(s.group==2)
        {
            if(c.signal&bit(13)) return {"Released","Spindle open. Check the refrigerated case"};
            if(!(c.signal&bit(12))) return {"Locked","Charge High Signal from the glacial well"};
            if(augerAlive(land,state)) return {"Guarded","Defeat the Auger to unlock the spindle"};
            return {"Release"};
        }
        if(s.group==1)
        {
            if(c.signal&bit(11)) return {"Aligned","The lens is active. Search the chamber"};
            if((c.signal&0x700)!=0x700) return {"No power","Power all three coastline receivers"};
            if(lamplighterAlive(land,state)) return {"Guarded","Bring down the Lamplighter first"};
            return {"Align"};
        }
        if(c.signal&bit(6)) return {"Running","Turbine online. Check the core chamber"};
        if(matronAlive(land,state)) return {"Guarded","The Matron guards the turbine"};
        if(!c.has(Dynamo)) return {"No power","Build the dynamo at Ropewalk"};
        return {"Restart"};
    case Site::Stove:
        if(state.heat.fires[s.group]) return {"Lit","Warm up beside the stove"};
        if(!state.crew[who].bag.count[Coal]) return {"Stove","Bring one charcoal in your pack"};
        return {"Stoke"};
    case Site::Source:
        if(c.signal&bit(12)) return {"Online","High Signal is powered"};
        if(state.heat.pressure) return {"Flowing","Reach High Signal to the north"};
        return {"Pump"};
    case Site::MastHead:
        if(c.signal&bit(12)) return {"Online","The summit tram is open"};
        if(!state.heat.pressure) return {"No pressure","Start the pump at the glacial well"};
        return {"Charge"};
    case Site::Survey:
        if(zone(s.at)==Zone::Tollwater)
        {
            if(c.visited.test(site)) return {"Isolated","Power stays off until the next shift"};
            return {"Disconnect"};
        }
        if(c.visited.test(site)) return {"Recorded","Recorded this shift"};
        return {"Record"};
    }
    return {"","Unavailable"};
}

bool Game::use(int id)
{
    auto& p=state.crew[id];
    const int friendId=patient(state,land,id);
    if(friendId>=0) return begin(p,Task::Revive,friendId,state.camp.trained(Skill::Triage)?1.2f:1.9f);
    const int index=parcel(state,land,p.at,id);
    const int site=closest(land,p.at);
    if(index>=0 && (site<0 || distance(location(state,state.drops[index]),p.at)<=distance(land.sites[site].contact(),p.at)+.05f))
        return retrieve(id,index);
    if(site<0) return false;
    const auto& s=land.sites[site];
    const Camp& c=state.camp;
    p.site=site;
    if(const char* reason=actionAt(land,state,id,site).blocked)
    {
        p.message(reason);
        return false;
    }
    switch(s.kind)
    {
    case Site::Pump:
        if(!p.bag.count[Oiler]) noise(p.at,21.f);
        return begin(p,Task::Divert,site,p.bag.count[Oiler]?1.f:2.6f);
    case Site::Socket:return begin(p,Task::Fit,site,1.6f);
    case Site::Stove:return begin(p,Task::Stoke,site,1.2f);
    case Site::Source:
        noise(p.at,20);
        return begin(p,Task::Prime,site,2.f);
    case Site::MastHead:return begin(p,Task::Link,site,1.5f);
    case Site::Survey:
        noise(p.at,16.f);
        if(zone(s.at)==Zone::Tollwater && p.bag.count[Fuse]) return begin(p,Task::Survey,site,1.f);
        return begin(p,Task::Survey,site,c.trained(Skill::Locksmith)?2.f:3.f);
    case Site::Cache:
        if(caches[site]==Pile{})
        {
            p.message("Empty this shift");
            return false;
        }
        return begin(p,Task::Open,site,c.trained(Skill::Locksmith)?.88f*2/3:.88f);
    case Site::Store:p.panel=Page::Store;break;
    case Site::Orders:p.panel=Page::Orders;break;
    case Site::Trader:p.panel=Page::Stall;break;
    case Site::Clinic:p.panel=Page::Clinic;break;
    case Site::Workbench:p.panel=Page::Bench;break;
    case Site::Ferry:p.panel=Page::Travel;break;
    case Site::Mooring:return begin(p,Task::Extract,site,c.liftSeconds());
    case Site::Ladder:return begin(p,Task::Descend,site,1.25f);
    case Site::Beacon:return begin(p,Task::Signal,site,1.2f);
    case Site::Engine:
        if(s.group==2) return begin(p,Task::Restart,site,p.bag.count[IceAxe]?1.5f:5.f);
        return begin(p,Task::Restart,site,s.group==1?3.6f:2.f);
    }
    p.noteTime=0;
    return true;
}
void Game::finish(int id)
{
    auto& p=state.crew[id];
    const Task task=p.task;
    const int target=p.target;
    const int site=p.site;
    close(p);
    if(task==Task::Revive)
    {
        if(!valid(target)) return;
        auto& other=state.crew[target];
        if(other.hp>0 || other.fallen<=Tick || other.rescuer>=0 || !near(land,p.at,other.at)) return;
        other.hp=48;
        other.bleeding=other.fallen=0;
        other.invulnerable=2.2f;
        other.message("Back on your feet");
        p.message("Crewmate rescued");
        effect(Cue::Aid,p.at,other.at,id);
        return;
    }
    if(task==Task::Dress) {consume(id,target);return;}
    if(task==Task::Rescue)
    {
        landCrew(id,Deal::SignalRescue);
        return;
    }
    if(!inRange(site,land.sites.size()) || !near(land,p.at,land.sites[site].contact())) return;
    const auto& s=land.sites[site];
    switch(task)
    {
    case Task::Divert:case Task::Fit:
    {
        if(auto reason=actionAt(land,state,id,site).blocked) {p.message(reason);break;}
        spend(id,task==Task::Divert?Deal::Drain:Deal::FitPart,s.group,state.camp.revision);
        break;
    }
    case Task::Stoke:
        if(state.heat.fires[s.group] || !p.bag.count[Coal]) break;
        --p.bag.count[Coal];
        state.heat.fires[s.group]=Heat::burn;
        effect(Cue::Ignite,p.at,p.at,id);
        p.message("Stove lit for 90 seconds");
        break;
    case Task::Prime:
        if(state.heat.pressure || (state.camp.signal&bit(12))) break;
        state.heat.pressure=p.bag.count[Heater]?Heat::assisted:Heat::pump;
        effect(Cue::Steam,p.at,p.at,id);
        for(auto& mate:state.crew)
            if(mate.here && zone(mate.at)==Zone::Glacier) mate.message("Charge High Signal to the north",4);
        break;
    case Task::Link:
        if(!state.heat.pressure) {p.message("No pressure. Pump at the well again");break;}
        if(spend(id,Deal::Link,0,state.camp.revision)) state.heat.pressure=0;
        break;
    case Task::Survey:
    {
        if(state.camp.visited.test(site)) {p.message("Already recorded");break;}
        auto next=state.camp;
        next.visited.mark(site);
        if(!store(std::move(next))) {p.message(report(Result::Offline));break;}
        effect(Cue::Collect,p.at,p.at,id);
        if(zone(s.at)==Zone::Tollwater)
        {
            const auto remaining=liveCount(land,state.camp);
            for(auto& mate:state.crew)
                if(mate.here && zone(mate.at)==Zone::Tollwater)
                    mate.message(remaining?std::string(s.name)+" off  /  "+std::to_string(remaining)+" live":
                                 "All lines safe. Check the weighbridge",4);
        }
        else p.message(std::string("Reading saved  /  ")+s.name);
        break;
    }
    case Task::Open:
        if(caches[site]==Pile{}) { p.message("Already cleared");break; }
        if(auto reason=actionAt(land,state,id,site).blocked) {p.message(reason);break;}
        p.panel=Page::Loot;
        p.site=site;
        p.contents=caches[site];
        p.noteTime=0;
        effect(Cue::Collect,p.at,p.at,id);
        break;
    case Task::Extract:
        landCrew(id,Deal::Bank);
        break;
    case Task::Descend:
        p.at=s.to;
        p.invulnerable=1.5f;
        p.message(district(p.at));
        effect(Cue::Lift,p.at,p.at,id);
        break;
    case Task::Return:
        if(unlocked(state.camp,target))
        {
            p.at=landing(target);
            p.invulnerable=2;
            p.message(landingName(target));
            effect(Cue::Lift,p.at,p.at,id);
        }
        break;
    case Task::Signal:spend(id,Deal::Switch,s.group,state.camp.revision);break;
    case Task::Restart:
        if(s.group==2) spend(id,Deal::ReleaseCell,0,state.camp.revision);
        else if(s.group==1) spend(id,Deal::Switch,11,state.camp.revision);
        else spend(id,Deal::Restart,0,state.camp.revision);
        break;
    default:break;
    }
}
void Game::refresh(int index)
{
    for(auto& p:state.crew)
        if(p.panel==Page::Loot && p.site==index)
        {
            p.contents=caches[index];
            if(p.contents==Pile{}) close(p);
        }
}
bool Game::claim(int id,int item)
{
    auto& p=state.crew[id];
    int index=p.site;
    if(p.panel!=Page::Loot || item< -1 || item>=Goods || !inRange(index,caches.size()) ||
       !near(land,p.at,land.sites[index].contact())) return false;
    if(auto reason=actionAt(land,state,id,index).blocked) {close(p);p.message(reason);return false;}
    Pile after=caches[index];
    if(item>=0 && !after[item]) return false;
    Bag bag=p.bag;
    for(int i=0;i<Goods;++i)
    {
        if(item>=0 && item!=i) continue;
        while(after[i]>0 && bag.put(i,1,state.camp))
        {
            --after[i];
            if(item>=0) break;
        }
    }
    if(bag==p.bag) {p.message("Make space in your pack");return false;}
    Camp next=state.camp;
    if(after==Pile{})
    {
        next.visited.mark(index);
        next.partial.erase(index);
    }
    else next.partial[index]=after;
    if(!store(std::move(next))) {p.message(report(Result::Offline));return false;}
    int part=-1;
    for(int k:{Cam,Spindle,Regulator})
        if(bag.count[k]>p.bag.count[k]) part=k;
    p.bag=bag;
    caches[index]=after;
    refresh(index);
    effect(Cue::Collect,p.at,p.at,id);
    if(part==Cam || part==Spindle)
        p.message(std::string(good(part).name)+"  /  Fit at the north press or bank at a hoist",5);
    else if(part==Regulator) p.message("Regulator packed  /  Extract at the crane hoist, then visit the board",5);
    else p.message(after==Pile{}?"Packed. Reach a hoist to secure it":"Packed");
    return true;
}
bool Game::consume(int id,int item)
{
    auto& p=state.crew[id];
    if(item!=Wrap && item!=Trauma && item!=Stew && item!=Flask && item!=Tonic && item!=Broth && item!=Ration) return false;
    bool supply=item==Wrap && p.dressings>0;
    if(!supply && !p.bag.count[item]) return false;
    if(item==Wrap || item==Trauma)
    {
        if(p.hp>=100 && !p.bleeding) return false;
        p.hp=std::min(100.f,p.hp+(item==Trauma?75:32)+(state.camp.has(Cot)?8:0)+(state.camp.trained(Skill::Triage)?12:0));
        p.bleeding=0;
    }
    else
    {
        p.stamina=100;
        p.water=std::clamp(p.water+(item==Ration?-10:item==Stew?30:70),0.f,100.f);
        if(item==Ration) p.hp=std::min(100.f,p.hp+22);
        if(item==Broth) {p.warmth=std::min(100.f,p.warmth+60);p.hp=std::min(100.f,p.hp+15);}
        if(item==Stew) p.hp=std::min(100.f,p.hp+28);
        if(item==Tonic) {p.hp=std::min(100.f,p.hp+35);p.bleeding=0;}
    }
    if(supply) --p.dressings; else --p.bag.count[item];
    p.message(item==Flask?"Refreshed":item==Stew || item==Ration?"Recovered strength":item==Broth?"Warmed up":"Wound treated");
    effect(Cue::Aid,p.at,p.at,id);
    return true;
}
bool Game::act(int id,Button key,int arg,int revision)
{
    if(!valid(id)) return false;
    Runner& p=state.crew[id];
    if(!ready(p))
    {
        if(key==Button::Recall && (arg==0 || arg==1))
        {
            p.rescuer=-1;
            if(arg==1) p.clinic=-1;
            p.fallen=Tick;
            return true;
        }
        return false;
    }
    if(key==Button::Close)
    {
        close(p);
        p.reload=0;
        return true;
    }
    if(p.task!=Task::Free) return false;
    auto toggle=[&](Page page)
    {
        const bool same=p.panel==page;
        close(p);
        if(!same) p.panel=page;
        return true;
    };
    if(key==Button::Bag) return toggle(Page::Bag);
    if(key==Button::Map) return toggle(Page::Chart);
    if(key==Button::Guide) return toggle(Page::Guide);
    if(key==Button::Use) return p.panel==Page::Field && use(id);
    if(key==Button::Lift) return arg==0 && lift(id);
    if(key==Button::TakeAll) return claim(id,-1);
    if(key==Button::Attach || key==Button::Detach || key==Button::LoadKit) return fit(id,key,arg);
    if(key==Button::SetDown && p.panel==Page::Bag && arg==0) return setDown(id);
    if(arg<0 || arg>=Goods) return false;
    if(key==Button::Take) return claim(id,arg);
    if(key==Button::Treat || (key==Button::Consume && p.panel==Page::Bag))
    {
        const int chosen=key==Button::Treat ?
            ((p.dressings || p.bag.count[Wrap])?Wrap:Trauma):arg;
        if(chosen==Flare && p.bag.count[Flare])
        {
            if(sheltered(p.at) || (zone(p.at)!=Zone::Lowlands && zone(p.at)!=Zone::Headland))
            {
                p.message(sheltered(p.at)?"Move away from shelter first":"Use flares in the lowlands or at the coast");
                return false;
            }
            close(p);
            noise(p.at,30);
            return begin(p,Task::Rescue,Flare,state.camp.trained(Skill::BoatDrill)?4.f:5.f);
        }
        if(chosen==Rattle && p.bag.count[Rattle])
        {
            const auto dir=p.aim.unit();
            const auto reach=dir*12.f;
            const float length=12.f*land.ray(p.at,p.at+reach,true,state.camp.has(Winch))-.15f;
            const auto ends=p.at+dir*length;
            if(length<2.f || distance(p.at,ends)<2.f || !land.open(ends,state.camp.has(Winch)) || zone(p.at)!=zone(ends))
            {
                p.message("Face an open lane first");
                return false;
            }
            --p.bag.count[Rattle];
            close(p);
            effect(Cue::Clatter,p.at,ends,id);
            return true;
        }
        if(chosen==Stew || chosen==Flask || chosen==Tonic || chosen==Broth || chosen==Ration) return consume(id,chosen);
        if(chosen!=Wrap && chosen!=Trauma) return false;
        if(p.hp>=100 && !p.bleeding) {p.message("In good health");return false;}
        if(!p.bag.count[chosen] && !(chosen==Wrap && p.dressings))
        {
            p.message("No dressings left");return false;
        }
        close(p);
        return begin(p,Task::Dress,chosen,chosen==Trauma?1.55f:.86f);
    }
    if(key==Button::Drop && p.panel==Page::Bag && p.bag.count[arg])
    {
        Bag out{};
        out.count[arg]=p.bag.count[arg];
        p.bag.count[arg]=0;
        drop(out,p.at,id);
        p.message("Left on the ground");
        return true;
    }
    if(key==Button::Outfit && arg<Wardrobe && sheltered(p.at))
    {
        p.outfit=arg;
        return true;
    }
    if(key==Button::Equip && (p.panel==Page::Store || p.panel==Page::Bag) &&
       sheltered(p.at) && arg>=Carbine && arg<=Longshot && state.camp.has(arg))
    {
        p.gun=arg;
        p.clip=capacity(state.camp,p,p.gun);
        p.reserve=fieldReserve(state.camp,p);
        p.reload=p.recovery=p.cooldown=0;
        p.message(std::string("Equipped  /  ")+good(arg).name);
        return true;
    }
    if(p.panel==Page::Field)
    {
        if(p.reload>0 || p.cooldown>0) return false;
        if(key==Button::Reload)
        {
            const auto& w=weapon(p.gun);
            if(p.clip>=capacity(state.camp,p,p.gun)) return false;
            if(!p.reserve && !p.bag.count[w.ammo]) {p.message("No matching rounds");return false;}
            p.reload=reloadSeconds(state.camp,p.gun);
            effect(Cue::Reload,p.at,p.at,id);
            return true;
        }
        if(key==Button::Melee)
        {
            strike(id,true);
            return true;
        }
        return false;
    }
    if(!inRange(p.site,land.sites.size()) || !near(land,p.at,land.sites[p.site].contact())) return false;
    switch(p.panel)
    {
    case Page::Store:
        if(key==Button::Bank)
        {
            if(wounded(state,id)>=0)
            {
                if(revision!=state.camp.revision) {p.message(report(Result::Stale));return false;}
                if(!landCrew(id,Deal::Bank)) return false;
                close(p);
                return true;
            }
            return spend(id,Deal::Bank,0,revision);
        }
        if(key==Button::PackStack) return spend(id,Deal::PackStack,arg,revision);
        if(key==Button::Withdraw) return spend(id,Deal::Withdraw,arg,revision);
        if(key==Button::Rest)
        {
            for(const auto& mate:state.crew)
                if(mate.here && !readyForShift(mate))
                {
                    p.message("Bring everyone home and bank all bags");return false;
                }
            for(const auto& d:state.drops) if(d.carrier>=0)
            {
                p.message("Deliver the rescued pack to the locker first");return false;
            }
            if(!spend(id,Deal::Rest,0,revision)) return false;
            populate();
            for(auto& mate:state.crew) if(mate.here)
            {
                close(mate);
                mate.clinic=-1;
                restore(mate);
                mate.message("Shift "+std::to_string(state.camp.day)+"   /   "+weather(state.camp.day));
            }
            return true;
        }
        break;
    case Page::Bench:
        if(key==Button::Make) return spend(id,Deal::Make,arg,revision);
        break;
    case Page::Orders:
        if(key==Button::CollectField || key==Button::Train)
        {
            if(revision!=state.camp.revision) {p.message(report(Result::Stale));return false;}
            auto next=state.camp;
            const bool collect=key==Button::CollectField;
            const auto outcome=collect?claimField(land,next,arg):study(next,Skill(arg));
            if(outcome!=Result::Good) {p.message(report(outcome));return false;}
            if(!store(std::move(next))) {p.message(report(Result::Offline));return false;}
            effect(Cue::Trade,p.at,p.at,id);
            p.message(collect?"Field pay  +"+std::to_string(fieldJobs()[arg].reward)+" marks":
                      std::string("Crew learned  /  ")+lesson(Skill(arg)).name);
            return true;
        }
        if(key==Button::Accept) return spend(id,Deal::Accept,arg,revision);
        if(key==Button::Submit) return spend(id,Deal::Submit,arg,revision);
        break;
    case Page::Stall:
        if(key==Button::Buy) return spend(id,Deal::Buy,arg,revision);
        if(key==Button::Sell) return spend(id,Deal::Sell,arg,revision);
        break;
    case Page::Travel:
        if(key==Button::Travel && arg==4 && !unlocked(state.camp,arg))
        {
            if(!state.camp.done(12)) {p.message("Finish Lights upstream first");return false;}
            if(!state.camp.stock[Key]) {p.message("Bank a service key or recover one from the Matron");return false;}
            if(!spend(id,Deal::Switch,7,revision)) return false;
        }
        if(key==Button::Travel && unlocked(state.camp,arg)) return begin(p,Task::Return,arg,1.7f);
        break;
    case Page::Clinic:
        if(land.sites[p.site].kind!=Site::Clinic) return false;
        if(key==Button::Rally && !arg)
        {
            p.clinic=p.site;
            p.message(std::string("Return set  /  ")+land.sites[p.site].name);
            effect(Cue::Aid,p.at,p.at,id);
            return true;
        }
        if(key==Button::Heal)
        {
            restore(p);
            effect(Cue::Aid,p.at,p.at,id);
            p.message("Rested and resupplied");
            close(p);
            return true;
        }
        break;
    default: break;
    }
    return false;
}
}
