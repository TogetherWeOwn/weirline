#pragma once

#include "../Rules/ReachMenu.h"
#include <algorithm>
#include <optional>
#include <string_view>

namespace Weirline::Reach::checks
{
struct Position
{
    int tab,row;
    bool alternate;
    bool confirm;
};
inline std::optional<Position> findOption(const Land& land,const State& state,int owner,Button b,int id)
{
    int count=1;
    for(int tab=0;tab<count;++tab)
    {
        const auto page=menu(land,state,owner,tab,{});
        count=int(page.tabs.size());
        for(int i=0;i<int(page.rows.size());++i)
        {
            const auto& row=page.rows[i];
            for(auto* op:{&row.primary,&row.secondary})
                if(op->kind==Local::Action && op->button==b && op->arg==id)
                    return Position{tab,i,op==&row.secondary,op->confirm};
        }
    }
    return {};
}

enum class Status { Move, Press, Capture, Failed, Done };
struct Order
{
    Status status=Status::Move;
    Input steer{};
    Button key=Button::Close;
    int value=0;
    const char* sample="";
};
inline Order key(Button b,int id=0) { return {Status::Press,{},b,id}; }
inline Order image(const char* label) { return {Status::Capture,{},Button::Close,0,label}; }
inline Order fail(const char* why) { return {Status::Failed,{},Button::Close,0,why}; }

enum class Itinerary { Turbine, Coast, Field, Winter, Tollwater, Market, Dock, SplitDock, Complete };
class Voyage
{
    enum class Kind { Visit, Approach, Push, Photo };
    struct Stop
    {
        Kind kind;
        const char* label;
        Button button=Button::Use;
        int id=0;
    };
    std::vector<Stop> schedule;
    std::vector<Vec> route;
    int leg=0;
    int started=0;
    int target=-1;
    bool arrival=false;
    bool ambush=false;
    bool fight=false;
    bool crossing=false, lighthouse=false, drilling=false, weighbridge=false, riveting=false;
    const Itinerary journey;

    void go(const char* name) { schedule.push_back({Kind::Visit,name}); }
    void inspect(const char* name,const char* sample)
    {
        schedule.push_back({Kind::Approach,name});
        photo(sample);
    }
    void photo(const char* name) { schedule.push_back({Kind::Photo,name}); }
    void push(Button b,int id) { schedule.push_back({Kind::Push,"",b,id}); }
    void craft(int item) { go("Machine bench");push(Button::Make,item); }
    void supplies(int coal,int scrap)
    {
        go("Nessa  /  Provisions");
        for(int i=0;i<coal;++i) push(Button::Buy,Coal);
        for(int i=0;i<scrap;++i) push(Button::Buy,Scrap);
    }
    void load(const char* cache,const char* lift="Ropewalk hoist")
    {
        go(cache);
        push(Button::TakeAll,0);
        go(lift);
    }
    void freight()
    {
        go("Contract board");push(Button::Accept,22);
        supplies(16,16);
        for(int i=0;i<3;++i) push(Button::Buy,Trauma);
        craft(RifleAmmo);
        for(int i=1;i<16;++i) push(Button::Make,RifleAmmo);
        go("Home locker");
        if(journey==Itinerary::Market)
        {
            push(Button::Equip,Automatic);
            push(Button::Attach,Stock);
            photo("restored");
        }
        push(Button::Withdraw,Helm);
        for(int i=0;i<8;++i) push(Button::PackStack,RifleAmmo);
        push(Button::PackStack,Trauma);
        go("Slipway");photo("skiffs");push(Button::Travel,8);photo("quay");
        go("Rail fitter's roll");photo("supply");push(Button::TakeAll,0);
        go("Canal breaker");photo("canal");
        go("Arcade breaker");photo("arcade");
        go("Freight breaker");photo("freight");
        go("Bonded safe");photo("safeopen");push(Button::TakeAll,0);photo("seal");
        go("Dispatch hoist");photo("banked");
        go("Contract board");push(Button::Submit,22);photo("released");
        go("Slipway");push(Button::Travel,9);photo("dispatch");
    }
    void dock()
    {
        const bool split=journey==Itinerary::SplitDock;
        go("Contract board");push(Button::Accept,LiftJob);photo("liftjob");
        supplies(19,20);
        push(Button::Buy,Cloth);
        for(int i=0;i<3;++i) push(Button::Buy,Trauma);
        craft(RifleAmmo);
        for(int i=1;i<19;++i) push(Button::Make,RifleAmmo);
        go("Home locker");
        push(Button::Equip,Automatic);
        push(Button::Attach,Stock);
        for(int i=0;i<8;++i) push(Button::PackStack,RifleAmmo);
        push(Button::PackStack,Trauma);
        go("Slipway");push(Button::Travel,9);photo("steps");
        go("Dock passage");photo("gate");
        if(split) inspect("West cam cradle","westflood");
        go("West drain");photo("drywest");
        if(split) inspect("West cam cradle","westfloor");
        go("West cam cradle");photo("camopen");push(Button::Take,Cam);
        if(split)
        {
            for(auto name:{"Draught board","Gasket box"})
            {
                go(name);
                push(Button::Take,Cork);push(Button::Take,Cork);push(Button::Take,Grease);
            }
            go("Latch hoist");photo("cambanked");
            craft(Gaiters);push(Button::Make,Oiler);
            go("Home locker");
            for(int item:{Cam,Oiler,Gaiters}) push(Button::Withdraw,item);
            for(int i=0;i<8;++i) push(Button::PackStack,RifleAmmo);
            push(Button::PackStack,Trauma);
            photo("drainkit");
            go("Slipway");push(Button::Travel,9);
            go("Dock passage");
        }
        if(split) inspect("East spindle crate","eastflood");
        go("East drain");photo("dryeast");
        if(split) inspect("East spindle crate","eastfloor");
        go("East spindle crate");photo("spindleopen");push(Button::Take,Spindle);
        go("Cam socket");photo("leftsocket");
        go("Spindle socket");photo("assembled");
        go("Regulator cradle");photo("regulator");push(Button::Take,Regulator);
        go("Crane hoist");photo("liftbanked");
        go("Contract board");push(Button::Submit,LiftJob);photo("reward");
        go("Ropewalk hoist");photo("fastlift");
    }
    void onward(int frame)
    {
        ++step;
        target=-1;
        route.clear();
        leg=0;
        arrival=false;
        started=frame;
    }

public:
    std::optional<Order> defend(const Land& land,const State& s,const Runner& p)
    {
        int enemy=-1;
        float range=weapon(p.gun).range*(fitted(s.camp,p,Scope)?1.18f:1.f)-1;
        for(int i=0;i<int(s.threats.size());++i)
        {
            const auto& f=s.threats[i];
            float d=distance(f.at,p.at);
            if(f.hp>0 && d<range && land.visible(p.at,f.at)) {range=d;enemy=i;}
        }
        Vec dodge{};
        bool nearImpact=false;
        float best=0;
        for(int i=0;i<int(s.threats.size());++i)
        {
            const auto& f=s.threats[i];
            if(f.stance!=Stance::Windup || zone(f.at)!=zone(p.at)) continue;
            const auto kind=land.spawns[i].type;
            const auto shape=blast(kind,f);
            if(!shape.count) continue;
            float margin=100;
            for(int j=0;j<shape.count;++j) margin=std::min(margin,distance(p.at,shape.centers[j]));
            if(margin<shape.radius+.85f) nearImpact=true;
            if(margin>shape.radius+.36f) continue;
            for(int ray=0;ray<20;++ray)
            {
                const float angle=ray*.31415927f;
                Vec dir{std::cos(angle),std::sin(angle)};
                Vec clear=p.at+dir*std::clamp(f.wait*3.35f,.2f,2.85f);
                if(!land.sweep(p.at,clear,s.camp.has(Winch))) continue;
                float gain=100;
                for(int j=0;j<shape.count;++j) gain=std::min(gain,distance(clear,shape.centers[j])-margin);
                if(gain>best)
                {
                    best=gain;
                    dodge=dir;
                }
            }
        }
        if(!dodge.size())
        {
            for(int i=0;i<int(s.threats.size());++i)
            {
                const auto& f=s.threats[i];
                const auto kind=land.spawns[i].type;
                if(f.stance!=Stance::Windup || !species(kind).ranged || blast(kind,f).count ||
                    distance(p.at,f.marked)>1.2f) continue;
                const Vec side{-f.aim.y,f.aim.x};
                for(Vec dir:{side,side*(-1.f)})
                    if(land.sweep(p.at,p.at+dir*1.35f,s.camp.has(Winch)) &&
                       (p.at-f.marked).dot(dir)>=-.05f) {dodge=dir;break;}
            }
        }
        if(enemy<0)
        {
            if(dodge.size() || nearImpact) return Order{Status::Move,{dodge,p.aim}};
            if(p.hp<72 && (p.dressings || p.bag.count[Wrap] || p.bag.count[Trauma])) return key(Button::Treat);
            return {};
        }
        Vec aim=(s.threats[enemy].at-p.at).unit();
        if(!dodge.size() && !nearImpact && (zone(p.at)==Zone::Tollwater || zone(p.at)==Zone::Dock))
        {
            const auto& f=s.threats[enemy];
            const auto kind=land.spawns[enemy].type;
            const auto& role=species(kind);
            if(!role.ranged && f.stance!=Stance::Recover && range<role.reach+1.f)
            {
                const Vec side{-aim.y,aim.x};
                const bool rush=chargeRadius(kind)>0 && f.stance==Stance::Windup;
                const Vec away=aim*(-1.f);
                for(Vec dir:{rush?side:away,rush?side*(-1.f):side,rush?away:side*(-1.f)})
                    if(land.sweep(p.at,p.at+dir*1.6f,s.camp.has(Winch))) {dodge=dir;break;}
            }
        }
        if(p.clip+p.reserve+p.bag.count[weapon(p.gun).ammo]==0)
        {
            if(dodge.size() || nearImpact) return Order{Status::Move,{dodge,aim}};
            if(range>1.8f) return Order{Status::Move,{aim,aim,true,false,false}};
            if(p.cooldown>0 || p.reload>0 || p.recovery>0) return Order{Status::Move,{{},aim}};
            auto melee=key(Button::Melee);melee.steer.aim=aim;return melee;
        }
        Order o{Status::Move,{dodge,aim,false,true,dodge.size()==0}};
        if(!ambush && p.confirmed>0 && zone(p.at)==Zone::Lowlands)
        {
            ambush=true;
            o.status=Status::Capture;o.sample="skirmish";
        }
        else if(!fight && land.spawns[enemy].type==Hostile::Matron &&
                s.threats[enemy].stance==Stance::Windup)
        {
            fight=true;
            o.status=Status::Capture;o.sample="matron";
        }
        else if(!lighthouse && land.spawns[enemy].type==Hostile::Lamplighter &&
                s.threats[enemy].stance==Stance::Windup)
        {
            lighthouse=true;
            o.status=Status::Capture;o.sample="light";
        }
        else if(!drilling && land.spawns[enemy].type==Hostile::Auger &&
                s.threats[enemy].stance==Stance::Windup)
        {
            drilling=true;
            o.status=Status::Capture;o.sample="auger";
        }
        else if(!weighbridge && land.spawns[enemy].type==Hostile::Weighmaster &&
                s.threats[enemy].stance==Stance::Windup)
        {
            weighbridge=true;
            o.status=Status::Capture;o.sample="weigher";
        }
        else if(!riveting && land.spawns[enemy].type==Hostile::Riveter &&
                s.threats[enemy].stance==Stance::Windup)
        {
            riveting=true;
            o.status=Status::Capture;o.sample="riveter";
        }
        return o;
    }
    int step=0;
    explicit Voyage(Itinerary destination=Itinerary::Turbine) : journey(destination)
    {
        if(journey==Itinerary::Market) {freight();return;}
        if(journey==Itinerary::Dock || journey==Itinerary::SplitDock) {dock();return;}
        go("Contract board");photo("contracts");push(Button::Accept,0);
        load("Line crew's trunk");
        go("Contract board");push(Button::Submit,0);
        craft(Winch);photo("winch");
        if(journey==Itinerary::Field)
        {
            go("South tide gauge");photo("south");
            go("Weir tide gauge");photo("sluice");
            go("North tide gauge");photo("north");
            go("Ropewalk hoist");
            go("Contract board");push(Button::CollectField,0);photo("earnings");
            push(Button::Train,int(Skill::Wayfinding));photo("trained");
            return;
        }
        load("Dredge lockbox");
        load("Mooring locker");
        load("Barge hold");
        craft(Bench);
        load("Timber rack","Marsh barge");
        craft(Pack);
        load("Porcelain cases","East ferry");
        craft(Furnace);
        load("Greenhouse chest","East ferry");
        craft(Armor);
        load("Furnace ash","East ferry");
        load("Firebox","Canal skiff");
        load("Foundry cache","East ferry");
        craft(Automatic);photo("armory");
        go("Home locker");push(Button::Equip,Automatic);
        load("Railman's kit","Canal skiff");
        go("Hoist to the condenser");photo("condenser");
        go("Drain switch");go("Pressure switch");photo("switches");
        go("Cooling tank");photo("valve");push(Button::TakeAll,0);
        go("Service shaft");
        craft(Dynamo);photo("dynamo");
        for(int i=0;i<4;++i) push(Button::Make,RifleAmmo);
        go("Home locker");push(Button::PackStack,RifleAmmo);push(Button::PackStack,RifleAmmo);
        go("Contract board");push(Button::Accept,12);
        go("Hoist to the condenser");
        go("Pressure doors");photo("vault");
        go("Main turbine");photo("turbine");
        go("Emergency lift");photo("safe");
        go("Contract board");push(Button::Submit,12);photo("complete");
        if(journey==Itinerary::Turbine) return;
        push(Button::Accept,13);
        supplies(11,12);
        for(int i=0;i<2;++i) push(Button::Buy,Cable);
        craft(Locker);
        push(Button::Make,Magazine);
        for(int mod:{Stock,Tools,Scope,Ceramic,Helm}) push(Button::Make,mod);
        for(int i=0;i<14;++i) push(Button::Make,RifleAmmo);
        go("Home locker");
        push(Button::Withdraw,Helm);
        for(int i=0;i<7;++i) push(Button::PackStack,RifleAmmo);
        photo("supplied");
        push(Button::Detach,Scope);photo("fittings");
        push(Button::Attach,Scope);photo("fitted");
        go("Slipway");photo("passage");push(Button::Travel,4);photo("harbour");
        go("Hold of the Dace");push(Button::TakeAll,0);
        go("Salt pan sounder");photo("sounder");
        go("Tram line sounder");photo("tram");
        go("Storm tower receiver");photo("tower");
        go("Observatory lens");photo("lens");
        go("Cove Nine launch");photo("coilsafe");
        go("Contract board");push(Button::Submit,13);photo("clear");
        if(journey==Itinerary::Coast) return;
        push(Button::Accept,18);
        supplies(16,14);
        for(int i=0;i<3;++i) push(Button::Buy,Cloth);
        push(Button::Buy,Cable);
        craft(Coat);
        for(int i=0;i<14;++i) push(Button::Make,RifleAmmo);
        go("Home locker");
        for(int item:{Helm,Coat,Coal,Coal}) push(Button::Withdraw,item);
        for(int i=0;i<7;++i) push(Button::PackStack,RifleAmmo);
        photo("outfit");
        go("Slipway");push(Button::Travel,6);photo("highland");
        go("Hothouse fire");photo("hearth");
        go("Ice pressure");go("Signal fire");photo("relay");
        go("Glacial well");photo("pressure");
        go("High Signal array");photo("summit");
        go("Drill spindle");photo("cell");
        go("Summit tram");photo("coldhome");
        go("Contract board");push(Button::Submit,18);photo("finish");
        go("Home locker");push(Button::Detach,Stock);photo("outfitted");
        if(journey==Itinerary::Tollwater || journey==Itinerary::Complete)
        {
            push(Button::Attach,Stock);
            freight();
            if(journey==Itinerary::Complete) {go("Dispatch hoist");dock();}
        }
    }
    Order next(const Land& land,const State& s,int me)
    {
        const auto& p=s.crew[me];
        if(!p.here || p.hp<=0 || s.frame-started>3000) return fail("stalled");
        if(p.task!=Task::Free) return {};
        if(step>=int(schedule.size()))
        {
            if(journey==Itinerary::Field)
                return (s.camp.paid&1) && s.camp.trained(Skill::Wayfinding) ?
                    Order{Status::Done}:fail("fieldwork");
            const bool dockRun=journey==Itinerary::Dock || journey==Itinerary::SplitDock || journey==Itinerary::Complete;
            if(dockRun && (!s.camp.rig.assembled() || !s.camp.done(LiftJob) || riveterAlive(land,s.camp) ||
                           s.camp.stock[Regulator] || !p.bag.empty() || distance(p.at,Home)>1.f)) return fail("dock");
            const bool market=journey==Itinerary::Tollwater || journey==Itinerary::Market || dockRun;
            if(market && (!unlocked(s.camp,9) || !s.camp.done(22) || liveCount(land,s.camp) ||
                          weigherAlive(land,s.camp) || p.bag.count[FreightSeal] || s.camp.stock[FreightSeal] ||
                          (!dockRun && distance(p.at,landing(9))>1.f))) return fail("freight");
            const bool climbed=(!market && journey!=Itinerary::Winter) ||
                (s.camp.done(18) && unlocked(s.camp,7) && !augerAlive(land,s) && !s.camp.stock[Battery]);
            const bool destination=journey!=Itinerary::Turbine ? s.camp.done(13) && unlocked(s.camp,5) && !lamplighterAlive(land,s)
                                             && !s.camp.stock[Key] : s.camp.stock[Key]>0;
            return s.camp.done(12) && s.camp.has(Winch) && destination && climbed && !matronAlive(land,s) ?
                Order{Status::Done}:fail("outcome");
        }
        const auto& stop=schedule[step];
        if(stop.kind==Kind::Push)
        {
            if((journey==Itinerary::Market || journey==Itinerary::Dock || journey==Itinerary::SplitDock || journey==Itinerary::Complete) &&
               p.panel==Page::Store &&
               ((stop.button==Button::Equip && p.gun==stop.id) ||
                (stop.button==Button::Attach && fitted(s.camp,p,stop.id))))
            {
                onward(s.frame);
                return {};
            }
            if(!findOption(land,s,me,stop.button,stop.id)) return fail("unavailable choice");
            onward(s.frame);
            return key(stop.button,stop.id);
        }
        if(stop.kind==Kind::Photo)
        {
            onward(s.frame);
            return image(stop.label);
        }
        if(arrival)
        {
            const auto& item=land.sites[target];
            if((item.kind==Site::Survey && !s.camp.visited.test(target)) ||
               (item.kind==Site::Cache && p.panel!=Page::Loot) ||
               (item.kind==Site::Pump && s.camp.rig.drained!=Bay(item.group)) ||
               (item.kind==Site::Socket && !s.camp.rig.fitted[item.group]) ||
               (item.kind==Site::Mooring && (distance(Home,p.at)>1.f || !p.bag.empty())) ||
               (item.kind==Site::Ladder && distance(p.at,item.to)>1.f) ||
               (item.kind==Site::Beacon && !(s.camp.signal&bit(item.group))) ||
               (item.kind==Site::Stove && !s.heat.fires[item.group]) ||
               (item.kind==Site::Source && !s.heat.pressure) ||
               (item.kind==Site::MastHead && !(s.camp.signal&bit(12))) ||
               (item.kind==Site::Engine && !p.bag.count[item.group==2?Battery:item.group?Helix:Core]))
            {
                if(p.hurt<=0 || p.panel!=Page::Field) return fail(stop.label);
                arrival=false;
                target=-1;
                leg=0;
                return {};
            }
            onward(s.frame);
            return {};
        }
        if(p.panel!=Page::Field) return key(Button::Close);
        const bool available=s.camp.has(Winch);
        if(target<0)
        {
            for(int i=0;i<int(land.sites.size());++i)
                if(std::string_view(stop.label)==land.sites[i].name) {target=i;break;}
            if(target<0) return fail("unknown goal");
            route=land.path(p.at,land.sites[target].at,available);
            if(route.empty()) return fail(stop.label);
        }
        if(auto protection=defend(land,s,p)) return *protection;
        if(land.sites[target].kind==Site::Socket && riveterAlive(land,s.camp))
        {
            const auto mark=pressTarget(land,s,p.at);
            if(distance(mark,p.at)<.35f) return {};
            const auto hunt=land.path(p.at,mark,available);
            if(hunt.empty()) return fail("press approach");
            const auto direction=(hunt.front()-p.at).unit();
            return {Status::Move,{direction,direction}};
        }
        while(leg<int(route.size()) && distance(route[leg],p.at)<.13f) ++leg;
        if(leg<int(route.size()))
        {
            const Vec goal=route[leg];
            Vec move=goal-p.at;
            if(!land.sweep(p.at,goal,available))
            {
                auto detour=land.path(p.at,goal,available);
                if(detour.empty()) return fail("detour");
                move=detour.front()-p.at;
            }
            move=move.size()>.22f?move.unit():move*4.f;
            Order o{Status::Move,{move,move,true,false,false}};
            if(!crossing && p.at.x>78 && p.at.x<82 && p.at.y>81 && p.at.y<87)
            {
                o.status=Status::Capture;o.sample="span";
                crossing=true;
            }
            return o;
        }
        if(p.cooldown>0 || p.reload>0) return {};
        if(closest(land,p.at)!=target) return fail("wrong site");
        if(stop.kind==Kind::Approach)
        {
            onward(s.frame);
            return {};
        }
        if(fieldUse(land,s,me).kind==UseKind::Recover) return key(Button::Use);
        arrival=true;
        return key(Button::Use);
    }
};
}
