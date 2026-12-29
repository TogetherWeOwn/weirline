#include "ReachMenu.h"
#include "ReachField.h"

#include <algorithm>
#include <optional>
#include <utility>
namespace Weirline::Reach
{
namespace
{
using std::string;
using std::to_string;
Option action(const char* label,Button button,int id=0,bool confirm=false)
{
    return {label,Local::Action,button,id,confirm};
}
Option pin(int id) {return {"Mark route",Local::Pin,Button::Close,id};}
string quantity(int n) {return "x "+to_string(n);}
string marks(int n) {return to_string(n)+" mk";}
string on(bool b) {return b?"ON":"OFF";}
string need(const Camp& c,const Part& part)
{
    return to_string(c.stock[part.kind])+" / "+to_string(part.amount);
}
int findSite(const Land& land,Site kind,int group=-1)
{
    for(int i=0;i<int(land.sites.size());++i)
        if(land.sites[i].kind==kind && (group<0 || land.sites[i].group==group)) return i;
    return -1;
}
}
bool Focus::active(const State& s) const
{
    if(method==Local::Pin) return id>=0;
    if(method==Local::TrackField) return id>=0 && id<FieldCount && !(s.camp.paid&bit(id));
    if(method==Local::TrackContract) return id>=0 && id<int(jobs().size()) && s.camp.signedUp(id);
    return method==Local::TrackRecipe && plan(id) && !s.camp.has(id);
}

namespace
{
float travel(Vec a,Vec b,bool span)
{
    if(zone(a)==Zone::Glacier || zone(a)==Zone::Dock) return distance(a,b);
    if(zone(a)==Zone::Tollwater)
    {
        const float cut=MarketOrigin.x+44;
        if((a.x-cut)*(b.x-cut)>=0) return distance(a,b);
        auto cross=[&](float y){const Vec at{cut,MarketOrigin.y+y};return distance(a,at)+distance(b,at);};
        return std::min({cross(24),cross(55),cross(82)});
    }
    const bool shore=zone(a)==Zone::Headland;
    const float cut=shore?CoastX+58:80;
    if((a.x-cut)*(b.x-cut)>=0) return distance(a,b);
    auto through=[&](float y){return distance(a,{cut,y})+distance(b,{cut,y});};
    if(shore) return std::min({through(17),through(35.5f),through(71)});
    float around=std::min(through(20),through(107));
    return span?std::min(through(84),around):around;
}

struct Directions
{
    const Land& land;
    const State& state;
    const Runner& p;
    Zone area;
    int who;
    const Camp& camp=state.camp;
    bool contains(int index,int material) const
    {
        const auto& t=land.sites[index];
        if(t.kind!=Site::Cache || camp.visited.test(index)) return false;
        if(material<0) return true;
        if(camp.reserved(material) || !cacheSupply(t.group,material)) return false;
        auto it=camp.partial.find(index);
        return it==camp.partial.end() || it->second[material]>0;
    }
    int nearest(Site kind,int group=-1,int material=-1) const
    {
        float best=1e6f;
        int choice=-1;
        for(int i=0;i<int(land.sites.size());++i)
        {
            const auto& t=land.sites[i];
            if(t.kind!=kind || zone(t.at)!=area || (group>=0 && t.group!=group)) continue;
            if(kind==Site::Survey && camp.visited.test(i)) continue;
            if(kind==Site::Cache && t.group>=WestCradle && group<0 && actionAt(land,state,who,i).blocked) continue;
            if(kind==Site::Cache && t.group==24 && group!=24 && (liveCount(land,camp) || weigherAlive(land,camp))) continue;
            if(kind==Site::Cache && (!contains(i,material) ||
               (t.group==10 && !(camp.signal&bit(6))) || (t.group==13 && !(camp.signal&bit(11))) || (t.group==19 && !(camp.signal&bit(13))))) continue;
            const float length=travel(p.at,t.at,camp.has(Winch));
            if(length<best) {best=length;choice=i;}
        }
        return choice;
    }
    int hoist() const { return nearest(Site::Mooring); }
    std::optional<Route> recovery(int item=-1) const
    {
        int pack=-1;
        float best=1e6f;
        for(int i=0;i<int(state.drops.size());++i)
        {
            const auto& d=state.drops[i];
            const bool loosePart=!d.sealed && (item==Cam || item==Spindle || item==Regulator);
            if((!loosePart && (!d.sealed || d.owner!=who)) || (item>=0 && !d.load.count[item])) continue;
            const auto here=location(state,d);
            if(zone(here)!=area)
            {
                if(pack<0) pack=i;
                continue;
            }
            const auto gap=distance(p.at,here);
            if(gap<best) {best=gap;pack=i;}
        }
        if(pack<0) return {};
        Route route{-1};
        route.pack=pack;
        const auto target=location(state,state.drops[pack]);
        const auto there=zone(target);
        if(there==area) return route;
        if(area==Zone::Tollwater && there==Zone::Dock)
            route.site=nearest(Site::Ladder,2);
        else if(area==Zone::Dock && there==Zone::Tollwater)
            route.site=nearest(Site::Ladder,3);
        else if(area==Zone::Lowlands && (there==Zone::Condenser || there==Zone::PressureVault))
            route.site=nearest(Site::Ladder);
        else if(area==Zone::Lowlands)
        {
            route.passage=nearestLanding(camp,target);
            if(route.passage<0) return {};
            route.site=nearest(Site::Ferry);
        }
        else if(area==Zone::Condenser && there==Zone::PressureVault) route.site=deeper();
        else if(area==Zone::PressureVault && there==Zone::Condenser) route.site=nearest(Site::Ladder);
        else route.site=hoist();
        if(route.site<0) return {};
        return route;
    }
    int summit() const
    {
        if(area!=Zone::Glacier)
        {
            if(area!=Zone::Lowlands) return hoist();
            return camp.done(13)?nearest(Site::Ferry):headland();
        }
        if(p.bag.count[Battery]) return hoist();
        if(!(camp.signal&bit(12))) return nearest(state.heat.pressure?Site::MastHead:Site::Source);
        if(!(camp.signal&bit(13))) return nearest(Site::Engine);
        int chest=nearest(Site::Cache,19,Battery);
        return chest>=0?chest:hoist();
    }
    int freight() const
    {
        if(area!=Zone::Tollwater)
        {
            if(area!=Zone::Lowlands) return hoist();
            if(!camp.done(18)) return camp.stock[Battery]?nearest(Site::Orders):summit();
            return nearest(Site::Ferry);
        }
        if(p.bag.count[FreightSeal]) return hoist();
        if(liveCount(land,camp)) return nearest(Site::Survey);
        int safe=nearest(Site::Cache,24,FreightSeal);
        return safe>=0?safe:hoist();
    }
    int toDock() const
    {
        if(!camp.dispatchOpen()) return freight();
        if(area==Zone::Tollwater) return nearest(Site::Ladder,2);
        if(area==Zone::Lowlands) return nearest(Site::Ferry);
        return hoist();
    }
    Route dock() const
    {
        if(!camp.done(18)) return contract(18);
        if(!camp.done(22)) return contract(22);
        if(p.bag.count[Regulator] || carriedBy(state,who)>=0 || wounded(state,who)>=0) return hoist();
        const int board=nearest(Site::Orders);
        if(camp.stock[Regulator]) return {board>=0?board:hoist(),board>=0?RouteHint::LiftContract:RouteHint::None};
        for(int item:{Regulator,Cam,Spindle})
            if(auto pack=recovery(item)) return *pack;
        if(!camp.signedUp(LiftJob) && area==Zone::Lowlands) return {board,RouteHint::LiftContract};
        const bool available[2]={camp.rig.fitted[0] || p.bag.count[Cam]>0,camp.rig.fitted[1] || p.bag.count[Spindle]>0};
        const int locker=nearest(Site::Store);
        if(locker>=0)
        {
            if(!available[0] && camp.stock[Cam]) return {locker,RouteHint::PackCam};
            if(!available[1] && camp.stock[Spindle]) return {locker,RouteHint::PackSpindle};
        }
        if(area==Zone::Lowlands)
        {
            if((!available[0] && exhausted(Cam)) || (!available[1] && exhausted(Spindle)) ||
               (camp.rig.assembled() && exhausted(Regulator))) return emptySource();
            Route route{toDock()};
            route.passage=9;
            return route;
        }
        if(area==Zone::Tollwater) return {toDock(),RouteHint::TakeSteps};
        if(area!=Zone::Dock) return hoist();
        const auto dry=camp.rig.drained;
        const int first=dry==Bay::East?1:0;
        for(int n:{first,1-first})
        {
            if(available[n]) continue;
            const auto part=n==0?Cam:Spindle;
            const auto source=nearest(Site::Cache,n==0?WestCradle:EastCrate,part);
            if(source<0) continue;
            const auto bay=n==0?Bay::West:Bay::East;
            if(dry==bay) return source;
            return nearest(Site::Pump,int(bay));
        }
        const auto guard=riveterAlive(land,camp)?RouteHint::Challenge:RouteHint::None;
        for(int n:{0,1})
            if(!camp.rig.fitted[n] && available[n]) return {nearest(Site::Socket,n),guard};
        if(camp.rig.assembled())
        {
            const int cradle=nearest(Site::Cache,RegulatorCradle,Regulator);
            if(cradle>=0) return {cradle,guard};
        }
        return {hoist(),RouteHint::CheckCrew};
    }
    int field(int id) const
    {
        const auto& job=fieldJobs()[id];
        if(progress(job,land,camp)>=job.amount)
        {
            int board=nearest(Site::Orders);
            return board>=0?board:hoist();
        }
        if(job.area!=area)
        {
            if(job.area==Zone::Dock) return toDock();
            if(area==Zone::Dock) return hoist();
            if(job.area==Zone::Tollwater) return freight();
            if(area==Zone::Tollwater) return hoist();
            if(job.area==Zone::Glacier) return summit();
            if(area==Zone::Glacier) return hoist();
            if(job.area==Zone::Headland) return headland();
            if(area==Zone::Headland || job.area==Zone::Lowlands) return hoist();
            if(area==Zone::PressureVault) return nearest(Site::Ladder);
            return deeper();
        }
        if(job.subject==Subject::Survey) return nearest(Site::Survey);
        if(job.subject==Subject::Caches) return nearest(Site::Cache);
        float shortest=1e6f;
        Vec range=p.at;
        for(int i=0;i<int(land.spawns.size());++i)
        {
            const auto& n=land.spawns[i];
            if(camp.cleared.test(i) || !matches(job,n)) continue;
            const float length=travel(p.at,n.at,camp.has(Winch));
            if(length<shortest) {shortest=length;range=n.at;}
        }
        int landmark=-1;
        float offset=1e6f;
        for(int i=0;i<int(land.sites.size());++i)
        {
            const auto& t=land.sites[i];
            if(zone(t.at)!=area) continue;
            const float d=distance(range,t.at);
            if(d<offset) {offset=d;landmark=i;}
        }
        return landmark;
    }
    int headland() const
    {
        if(area!=Zone::Headland)
        {
            if(area!=Zone::Lowlands) return hoist();
            if(!camp.done(12)) return nearest(Site::Orders);
            if(!(camp.signal&bit(7)) && !camp.stock[Key])
            {
                if(p.bag.count[Key]) return hoist();
                return deeper();
            }
            return nearest(Site::Ferry);
        }
        if(p.bag.count[Helix]) return hoist();
        for(int i:{8,9,10}) if(!(camp.signal&bit(i))) return nearest(Site::Beacon,i);
        if(!(camp.signal&bit(11))) return nearest(Site::Engine);
        int chest=nearest(Site::Cache,13,Helix);
        return chest>=0?chest:hoist();
    }
    int deeper() const
    {
        if(area==Zone::Headland || area==Zone::Glacier || area==Zone::Tollwater || area==Zone::Dock) return hoist();
        if(area==Zone::Lowlands) return nearest(Site::Ladder);
        if(area==Zone::Condenser)
        {
            for(int i:{4,5}) if(!(camp.signal&bit(i))) return nearest(Site::Beacon,i);
            return nearest(Site::Ladder,1);
        }
        if(!(camp.signal&bit(6))) return nearest(Site::Engine);
        int chest=nearest(Site::Cache,10,Core);
        return chest>=0?chest:hoist();
    }
    int supplies(int id) const
    {
        if(p.bag.count[id]) return hoist();
        if(id==FreightSeal) return freight();
        if(id==Battery) return summit();
        if(id==Core) return deeper();
        if(id==Helix) return headland();
        const int inArea=nearest(Site::Cache,-1,id);
        if(inArea>=0) return inArea;
        if(id>=Cam) return toDock();
        if(area!=Zone::Lowlands) return hoist();
        if(id>=FreightSeal) return freight();
        if(id>=Coat) return summit();
        if(id==Kelp || id==Flare || id==Tonic) return headland();
        for(int i=0;i<int(land.sites.size());++i)
        {
            const auto& t=land.sites[i];
            if(t.kind==Site::Cache && (zone(t.at)==Zone::Condenser || zone(t.at)==Zone::PressureVault) && t.group!=10 &&
               !camp.visited.test(i) && cacheSupply(t.group,id)) return deeper();
        }
        return nearest(onShelf(id)?Site::Trader:Site::Store);
    }
    int assembly(int item) const
    {
        const auto* recipe=plan(item);
        while(recipe && recipe->requiresKit>=0 && !camp.has(recipe->requiresKit)) recipe=plan(recipe->requiresKit);
        if(!recipe) return -1;
        for(const auto& part:{recipe->one,recipe->two})
            if(camp.stock[part.kind]<part.amount && p.bag.count[part.kind]) return hoist();
        for(const auto& part:{recipe->one,recipe->two})
            if(camp.stock[part.kind]<part.amount) return supplies(part.kind);
        return area==Zone::Lowlands || area==Zone::Dock?nearest(Site::Workbench):hoist();
    }
    bool exhausted(int item) const
    {
        if(item==Key) return !matronAlive(land,state);
        if(item!=Core && item!=Helix && item!=Battery && item!=FreightSeal && item!=Cam && item!=Spindle && item!=Regulator) return false;
        for(int i=0;i<int(land.sites.size());++i)
            if(contains(i,item)) return false;
        return true;
    }
    bool checkCrew() const
    {
        const bool cargo=std::any_of(state.drops.begin(),state.drops.end(),[](const Pickup& d){return d.active();});
        const bool crew=std::any_of(state.crew.begin(),state.crew.end(),[&](const Runner& mate){
            return &mate!=&p && mate.here && !readyForShift(mate);
        });
        return cargo || crew || !state.allCargoVisible;
    }
    Route emptySource() const
    {
        if(!p.bag.empty() || carriedBy(state,who)>=0 || wounded(state,who)>=0) return hoist();
        if(auto pack=recovery()) return *pack;
        return {nearest(Site::Store),checkCrew()?RouteHint::CheckCrew:RouteHint::NextShift};
    }
    Route contract(int j) const
    {
        if(j==LiftJob) return dock();
        auto need=jobs()[j].delivery;
        if(camp.stock[need.kind]>=need.amount) return area==Zone::Lowlands?nearest(Site::Orders):hoist();
        if(need.kind==Core && !p.bag.count[Core] && !camp.has(Dynamo)) return assembly(Dynamo);
        if(p.bag.count[need.kind]) return hoist();
        if(need.kind==Coat || need.kind==Heater || need.kind==Gauge || need.kind==Flare || need.kind==Boots || need.kind==Ration ||
           need.kind==Oiler || need.kind==Sling)
            return assembly(need.kind);
        int item=need.kind;
        if(item==Helix && camp.done(12) && !(camp.signal&bit(7)) && !camp.stock[Key])
        {
            if(p.bag.count[Key]) return hoist();
            item=Key;
        }
        if(auto pack=recovery(item)) return *pack;
        if(area==Zone::Lowlands && exhausted(item)) return emptySource();
        return supplies(need.kind);
    }
};
}

const char* dockCargo(const Land& land,const State& s,int who,Bay side)
{
    if(side==Bay::None) return "";
    const auto& p=s.crew[who];
    const int part=side==Bay::West?Cam:Spindle;
    if(s.camp.rig.fitted[part-Cam]) return "FITTED";
    if(p.bag.count[part]) return "IN PACK";
    if(s.camp.stock[part]) return "STORED";
    const Directions route{land,s,p,zone(p.at),who};
    if(route.recovery(part)) return "RECOVER";
    if(!route.exhausted(part)) return part==Cam?"CAM":"SPINDLE";
    return route.checkCrew()?"CHECK CREW":"NEXT SHIFT";
}

Route guidance(const Land& land,const State& s,int who,Focus focus)
{
    const Camp& c=s.camp;
    const auto& p=s.crew[who];
    const auto area=zone(p.at);
    const Directions d{land,s,p,area,who};
    if(area==Zone::Glacier && s.heat.pressure) return d.summit();
    if(focus.active(s))
    {
        if(focus.method==Local::Pin && focus.id<int(land.sites.size()) && zone(land.sites[focus.id].at)==area)
            return focus.id;
        if(focus.method==Local::TrackField) return d.field(focus.id);
        if(focus.method==Local::TrackContract) return d.contract(focus.id);
        if(focus.method==Local::TrackRecipe) return d.assembly(focus.id);
    }
    if(carriedBy(s,who)>=0 || wounded(s,who)>=0) return d.hoist();
    if(p.bag.count[Battery] || p.bag.count[Core] || p.bag.count[Helix] || p.bag.count[FreightSeal] || p.bag.count[Regulator] || p.bag.slots()>=p.bag.pockets(c) ||
       5*p.bag.weight()>=4*p.bag.capacity(c)) return d.hoist();
    if(auto pack=d.recovery()) return *pack;
    if(area==Zone::Dock || (area==Zone::Tollwater && c.dispatchOpen())) return c.done(LiftJob)?Route(d.hoist()):d.dock();
    if(area==Zone::Tollwater) return d.freight();
    if(area==Zone::Glacier) return c.done(18)?d.hoist():d.summit();
    if(area==Zone::Headland) return c.done(13)?d.hoist():d.headland();
    if(area==Zone::PressureVault) return c.has(Dynamo)?d.deeper():d.hoist();
    if(area==Zone::Condenser)
    {
        if(p.bag.count[Valve] && !c.has(Dynamo)) return d.hoist();
        if((c.signal&48)!=48 || c.has(Dynamo)) return d.deeper();
        return c.stock[Valve]?d.hoist():d.supplies(Valve);
    }
    if(!c.has(Winch)) return d.assembly(Winch);
    for(int j=0;j<int(jobs().size());++j)
        if(c.signedUp(j) && c.stock[jobs()[j].delivery.kind]>=jobs()[j].delivery.amount)
            return j==LiftJob?d.dock():Route(d.nearest(Site::Orders));
    for(int j=0;j<int(jobs().size());++j)
        if(c.signedUp(j)) return d.contract(j);
    for(int i=Cable;i<=Chip;++i) if(p.bag.count[i]) return d.hoist();
    if(!c.done(12) && c.has(Dynamo)) return d.contract(12);
    if(!c.done(12)) return d.nearest(Site::Orders);
    for(int j:{13,18,22,LiftJob}) if(!c.done(j)) return d.contract(j);
    for(int k=1;k<=3;++k) if(!unlocked(c,k)) return d.nearest(Site::Beacon,k);
    return -1;
}
Menu menu(const Land& land,const State& s,int who,int tab,const Preferences& prefs)
{
    Menu m;
    const auto& c=s.camp;
    const Runner& p=s.crew[who];
    auto& rows=m.rows;
    auto add=[&](Row row){rows.push_back(std::move(row));};
    auto equipment=[&]()
    {
        for(int i=Carbine;i<=Longshot;++i)
        {
            if(!c.has(i)) continue;
            const auto& w=weapon(i);
            const string data=string(good(i).use)+". "+to_string(capacity(c,p,i))+" in the magazine. Uses "+
                good(w.ammo).name+". Change weapons in a settlement.";
            add({i,good(i).name,i==p.gun?"EQUIPPED":"READY",data,
                i!=p.gun && sheltered(p.at)?action("Equip",Button::Equip,i):Option{}});
        }
        for(int i=0;i<Wardrobe;++i)
        {
            auto change=action("Wear",Button::Outfit,i);
            if(i==p.outfit || !sheltered(p.at)) change.kind=Local::None;
            add({Armor,Outfits[i],i==p.outfit?"WORN":"OUTFIT",
                 "Change clothes in a settlement. Your protection comes from the fitted vest. The crew can see your choice.",change});
        }
        for(int i=Silencer;i<=Stock;++i)
        {
            if(!c.has(i)) continue;
            const bool put=fitted(c,p,i);
            const string on=string(good(p.gun).name)+"  /  ";
            const string detail=i==Magazine && p.gun==Scattergun?"Extra shells ride on the stock. Both barrels stay loaded.":
                good(i).use;
            add({i,good(i).name,put?"FITTED":"STOWED",on+detail+". Move to a shelter to change parts.",
                sheltered(p.at)?action(put?"Remove":"Fit",put?Button::Detach:Button::Attach,i):Option{}});
        }
        for(int i=Armor;i<=Tools;++i)
            if(c.has(i)) add({i,good(i).name,"FITTED",good(i).use});
    };
    auto contracts=[&](bool readonly)
    {
        for(int j=0;j<int(jobs().size());++j)
        {
            if(readonly && !c.signedUp(j)) continue;
            const auto& job=jobs()[j];
            Option take;
            if(!c.done(j) && !readonly) take=c.signedUp(j)?action("Deliver",Button::Submit,j):action("Accept",Button::Accept,j);
            add({job.delivery.kind,job.title,c.done(j)?"PAID":c.signedUp(j)?need(c,job.delivery):marks(job.reward),
                job.hint,take,c.signedUp(j)?Option{"Track job",Local::TrackContract,Button::Close,j}:Option{},-1,j});
        }
    };
    auto fieldwork=[&](bool readonly)
    {
        for(int j=0;j<FieldCount;++j)
        {
            const auto& job=fieldJobs()[j];
            const bool paid=(c.paid&bit(j))!=0;
            const int count=std::min(job.amount,progress(job,land,c));
            const bool ready=count>=job.amount;
            const auto track=Option{"Track area",Local::TrackField,Button::Close,j};
            const auto reward=marks(job.reward)+" and "+to_string(job.reward)+" renown. ";
            const string status=paid?"PAID":ready?"READY":to_string(count)+" / "+to_string(job.amount);
            const string detail=paid?"Paid. Available again next shift. ":
                ready?"Claim at a contract board. ":job.subject==Subject::Hunt?"Track the nearest hunting ground. ":"";
            add({job.icon,job.name,status,reward+job.instructions+" "+detail,
                 paid?Option{}:ready && !readonly?action("Collect",Button::CollectField,j):track,{},-1,-1,j});
        }
    };
    auto training=[&]()
    {
        for(int i=0;i<int(Skill::Count);++i)
        {
            const auto& course=lesson(Skill(i));
            const bool trained=c.trained(Skill(i)), known=c.renown>=course.renown;
            const auto description=to_string(c.renown)+" / "+to_string(course.renown)+" renown. "+
                marks(course.cost)+". "+course.instructions+" Permanent for the crew.";
            add({course.icon,course.name,trained?"LEARNED":!known?"LOCKED":marks(course.cost),description,
                !trained && known && c.coins>=course.cost?action("Train crew",Button::Train,i,true):Option{}});
        }
    };
    switch(p.panel)
    {
    case Page::Loot:
        m.title=p.site>=0?land.sites[p.site].name:"Salvage";
        for(int i=0;i<Goods;++i)
            if(p.contents[i]) add({i,good(i).name,quantity(p.contents[i]),good(i).use,
                action("Take all",Button::TakeAll),action("Take one",Button::Take,i)});
        break;
    case Page::Bag:
        m.title="Field pack";
        m.tabs={"Cargo","Equipment","Journal","Fieldwork"};
        if(tab==1) equipment();
        else if(tab==2) contracts(true);
        else if(tab==3) fieldwork(true);
        else
        {
            for(int i=0;i<Goods;++i)
            {
                if(!p.bag.count[i]) continue;
                const bool use=i==Wrap || i==Trauma || i==Stew || i==Flask || i==Tonic || i==Broth || i==Ration;
                add({i,good(i).name,quantity(p.bag.count[i]),good(i).use,
                    i==Rattle?action("Toss ahead",Button::Consume,i):
                    i==Flare?action("Call skiff",Button::Consume,i,true):use?action("Use one",Button::Consume,i):Option{},action("Drop stack",Button::Drop,i,true)});
            }
            if(wounded(s,who)>=0)
                add({Trauma,"Carry partner","AID","Take your partner to a hoist or the home locker. The rescue timer will resume if you set them down.",
                    action("Set down",Button::SetDown,0,true)});
            if(carriedBy(s,who)>=0)
                add({Pack,"Slung rescue pack","SEALED","Take it to a hoist or the home locker. Its owner can claim it from you. Set it down to sprint.",
                    action("Set down",Button::SetDown,0,true)});
            if(rows.empty()) add({Pack,"Empty pack","0 kg","Check a case in the field. Your cargo is at risk until you reach a hoist or bank it at home."});
        }
        break;
    case Page::Store:
        m.title="Home locker";
        m.tabs={"Supplies","Equipment","Shift"};
        if(tab==1) equipment();
        else if(tab==2)
        {
            add({Cot,"Next shift","DAY "+to_string(c.day+1),
                "Refresh patrols and supplies. "+to_string(openRescues(s))+
                " sealed packs remain. All unclaimed cargo will be lost. Bring the crew home and bank all packs.",
                action("Start shift",Button::Rest,0,true)});
            if(c.done(LiftJob)) add({Regulator,"Lift regulator","FITTED","All hoists run 0.8 seconds faster. Stacks with Boat drill."});
            for(int i=Winch;i<=Dynamo;++i) if(c.has(i)) add({i,good(i).name,"BUILT",good(i).use});
        }
        else
        {
            add({Locker,wounded(s,who)>=0?"Admit partner and bank":carriedBy(s,who)>=0?"Bank both packs":"Bank the whole pack",quantity(p.bag.slots()),
                "All carried supplies stay here for the crew. Cargo left in the field is lost if the host closes.",
                p.bag.empty() && carriedBy(s,who)<0 && wounded(s,who)<0?Option{}:action("Bank all",Button::Bank)});
            for(int i=0;i<Goods;++i) if(c.stock[i]) add({i,good(i).name,quantity(c.stock[i]),good(i).use,
                action("Pack one",Button::Withdraw,i),action("Pack stack",Button::PackStack,i)});
        }
        break;
    case Page::Bench:
        m.title="Machine bench";
        m.tabs={"Settlement","Field kit","Armory"};
        for(auto& recipe:plans())
        {
            const int i=recipe.product;
            const int cat=i>=Winch && i<=Dynamo?0:i>=Carbine && i<=Stock?2:1;
            if(tab!=cat) continue;
            const bool locked=recipe.requiresKit>=0 && !c.has(recipe.requiresKit);
            const bool funded=c.stock[recipe.one.kind]>=recipe.one.amount && c.stock[recipe.two.kind]>=recipe.two.amount;
            add({i,good(i).name,c.has(i)?"BUILT":locked?"LOCKED":funded?"READY":"NEED PARTS",
                good(i).use,c.has(i)?Option{}:action("Craft",Button::Make,i),c.has(i)?Option{}:Option{"Find parts",Local::TrackRecipe,Button::Close,i},i});
        }
        break;
    case Page::Orders:
        m.title="Contract board";
        m.tabs={"Contracts","Fieldwork","Training"};
        if(tab==1) fieldwork(false);
        else if(tab==2) training();
        else contracts(false);
        break;
    case Page::Stall:
        m.title="Provisions";
        m.tabs={"Buy","Sell"};
        for(int i=0;i<Goods;++i)
        {
            if(!tab && onShelf(i))
                add({i,good(i).name,marks(good(i).price),good(i).use,action("Buy to locker",Button::Buy,i)});
            if(tab && c.stock[i] && good(i).price)
                add({i,good(i).name,marks(std::max(1,good(i).price/2)),good(i).use,action("Sell one",Button::Sell,i)});
        }
        break;
    case Page::Clinic:
        m.title="Infirmary";
        add({Trauma,"Treat and resupply","FREE","Restore health, clean water and the standard field kit. An unlocked vest is repaired here.",
             action("Recover",Button::Heal)});
        add({Cot,"Return here if wounded",p.site==rescuePoint(land,p)?"SET":"AVAILABLE",
             "If nobody revives you, wake up here wounded. Your pack stays sealed in the field. This choice lasts one shift.",
             action("Set return",Button::Rally)});
        break;
    case Page::Travel:
        m.title="Skiffs and trams";
        for(int i=1;i<=3;++i)
            add({Compass,landingName(i),unlocked(c,i)?"OPEN":"DARK","Activate the marked relay in the field to open this skiff route.",
                 unlocked(c,i)?action("Sail",Button::Travel,i):Option{},pin(findSite(land,Site::Beacon,i))});
        if(unlocked(c,4))
            add({Key,landingName(4),"OPEN","Cross to the western headland. A skiff can take you back from either sheltered harbor.",action("Sail",Button::Travel,4)});
        else
            add({Key,landingName(4),c.done(12)?"1 KEY":"LOCKED",
                "Complete Lights upstream. Spend one service key from the locker for permanent passage to the headland.",
                c.done(12) && c.stock[Key]?action("Unlock & sail",Button::Travel,4,true):Option{}});
        add({Helix,landingName(5),unlocked(c,5)?"OPEN":"LOCKED","Complete Mist clearance to sail directly to the eastern headland.",
            unlocked(c,5)?action("Sail",Button::Travel,5):Option{}});
        add({Coat,landingName(6),unlocked(c,6)?"OPEN":"LOCKED",
            "Complete Mist clearance to ride the mountain tram. Pack charcoal, a coat and broth. Use a stove to get warm.",
            unlocked(c,6)?action("Ride",Button::Travel,6):Option{}});
        add({Battery,landingName(7),unlocked(c,7)?"OPEN":"LOCKED",
            "Restart the glacial well and charge High Signal while the pressure holds to reach the summit directly.",
            unlocked(c,7)?action("Ride",Button::Travel,7):Option{}});
        add({Fuse,landingName(8),unlocked(c,8)?"OPEN":"LOCKED",
            "Deliver the cold cell to open Tollwater. Carry spare fuses. Disconnect the three live rail sections to reach the bonded safe.",
            unlocked(c,8)?action("Ride",Button::Travel,8):Option{}});
        add({FreightSeal,landingName(9),unlocked(c,9)?"OPEN":"LOCKED",
            "Deliver the bonded seal under Freight release. The steps east of the broker lead into Graving Dock.",
            unlocked(c,9)?action("Ride",Button::Travel,9):Option{}});
        for(const auto& pack:s.drops)
        {
            if(!pack.sealed || pack.owner!=who) continue;
            const auto target=location(s,pack);
            if(zone(target)==Zone::Lowlands) continue;
            const int stop=nearestLanding(c,target);
            for(auto& row:rows)
                if(row.primary.button==Button::Travel && row.primary.arg==stop) row.status="YOUR PACK";
        }
        break;
    case Page::Chart:
        m.title="Field chart";
        m.tabs={"Services","Caches","Passages"};
        for(int i=0;i<int(land.sites.size());++i)
        {
            const auto& site=land.sites[i];
            if(zone(site.at)!=zone(p.at)) continue;
            const bool cache=site.kind==Site::Cache;
            const int cat=cache?1:site.kind==Site::Beacon || site.kind==Site::Engine || site.kind==Site::Ladder ||
                site.kind==Site::MastHead || site.kind==Site::Source || site.kind==Site::Survey ||
                site.kind==Site::Pump || site.kind==Site::Socket?2:0;
            if(tab!=cat) continue;
            const bool dock=site.kind==Site::Pump || site.kind==Site::Socket || (cache && site.group>=WestCradle) ||
                (site.kind==Site::Ladder && site.group>=2);
            const auto use=actionAt(land,s,who,i);
            const int icon=site.kind==Site::Socket?(site.group==0?Cam:Spindle):site.kind==Site::Pump?Oiler:
                cache?Pack:site.kind==Site::Mooring?Winch:Compass;
            add({icon,site.name,
                dock && use.blocked?use.label:
                site.kind==Site::Survey && c.visited.test(i)?"RECORDED":
                cache && c.visited.test(i)?"EMPTY":cache && c.partial.contains(i)?"PARTIAL":to_string(int(distance(p.at,site.at)))+" m",
                dock && use.blocked?use.blocked:district(site.at),pin(i)});
        }
        break;
    case Page::Guide:
        m.title="Field manual";
        m.tabs={"Expeditions","Controls","Settings","Leave"};
        if(tab==0)
        {
            add({Winch,"Restore the bridge","01","Walk east from Ropewalk. Search the line crew's trunk. Carry one line and two scrap to the hoist. Craft the winch west of the compass rose."});
            add({Ticket,"Take contracts","02","Accept work at any board. Deliver from the locker for marks, renown and supplies. Marks pay for provisions."});
            add({Compass,"Follow a job or recipe","ROUTE","At the bench, select Find parts. At the board or in your Journal, track a signed job. Choose the same route again to clear it."});
            add({Bench,"Build the machine table","03","Look for gears in barge holds. Craft a machine table, then a salt kiln. Use Equipment to choose your weapon. Fit or remove each upgrade in shelter."});
            add({Radio,"Open the skiff routes","04","Activate three surface relays. Leave from the skiff south of the lodge. A receiver reveals nearby patrols on your chart."});
            add({Valve,"Open the pressure doors","05","Ride the lift at Kiln Row. Activate both switches inside the condenser. Recover a valve. A service shaft takes you home."});
            add({Core,"Light the turbine","06","Build the dynamo, defeat the Matron below the condenser, then bring the turbine heart home. Sign Lights upstream at the board."});
            add({Key,"Sail out to sea","07","Trade the service key from Lights upstream at the skiff for permanent passage. At Keel Yard take Mist clearance and pack extra ammunition."});
            add({Helix,"Bring the lens online","08","Power the salt pan, tram and tower receivers. Dodge the Lamplighter's three circles. Align the lens and extract the amber coil."});
            add({Gauge,"Read the squalls","STORM","At the coast, get clear of the lit bands before lightning strikes. A ballast gauge shows the forecast. Helmets halve lightning and harpoon damage."});
            add({Flare,"Call a rescue","FIELD","Carry a signal flare. Use from your pack outside shelter in the lowlands or at the coast. Stay still for five seconds to escape with your cargo. Fire, injury or movement cancels the call."});
            add({Coat,"Ride to the high basin","09","Finish Mist clearance. Take a wool coat, charcoal and broth. Board at the slipway. Tram stops shelter you from the cold. Whiteouts steal warmth faster."});
            add({Coal,"Keep the crew warm","HEAT","Feed a stove with charcoal from your pack. Stay nearby to get warm. A coat and thermal lining work together. Drink broth to warm up on the move."});
            add({Heater,"Charge High Signal","10","Clear the route north first. Pump at the glacial well and reach the array in 17 seconds. Carry a heater for 9 more seconds. A crewmate can work the array."});
            add({Battery,"Break the ice","11","Step sideways out of the Auger's strike. At the drill spindle take its battery to the tram and deliver it to the board. Lost a cell? Open the refrigerated case."});
            add({Fuse,"Ride to Tollwater","12","Deliver the cold cell. At South Quay, mark the three breakers from Passages on your chart. Each one makes a flooded rail crossing safe for the rest of the shift."});
            add({Rattle,"Divert a patrol","FIELD","Face an open lane. In the pack, toss a tin clacker. Idle patrols investigate the sound when it lands. Enemies already chasing you stay on target."});
            add({FreightSeal,"Stop the Weighmaster","13","Step back from the fork of three impacts. With all breakers off and the Weighmaster down, open the bonded safe. Extract and deliver the seal."});
            add({Cam,"Enter Graving Dock","14","Take the steps east of the Dispatch broker. On the central walkway, drain the west bay for a cam and the east bay for a spindle. Clear the first bay before opening the second drain."});
            add({Oiler,"Choose your load","DOCK","The gate locker holds your banked parts. Carry a pump oiler for a quiet diversion and cork gaiters for speed in water. Bank the first part for safety or take both north."});
            add({Regulator,"A faster lift","15","Move between the Riveter's corner strikes. Fit both parts at the north press. Take the regulator to a hoist and deliver at a board. Every hoist is now 0.8 seconds faster."});
            add({Cot,"Begin another shift","16","Bank cargo first. Next shift replenishes cases and patrols, restores live rails and floods both bays. Fitted parts, upgrades and unlocked routes persist."});
            add({Wrap,"Rescue a partner","CREW","Revive a partner or use X or R to carry them home. Bring a sealed pack to its owner or a hoist. You cannot sprint while hauling it. Set it down in your pack."});
        }
        else if(tab==1)
        {
            add({Compass,"Move and aim","01","WASD or left stick to walk. Aim with mouse or right stick. Shift or left stick click to sprint. Hold right mouse or LT for steady aim."});
            add({Carbine,"Fire and treat","02","Left mouse or RT to fire. R or X to reload. V or right stick click to strike. C or D-pad left to treat wounds."});
            add({Pack,"Search and pack","03","E or A to interact. Tab or Y for your pack. M or View for the chart. Escape or B to cancel. F1 or Menu for this manual."});
            add({Ticket,"Choose a row","04","W and S or D-pad move. Q and E or bumpers change tabs. Enter or A takes the main action. R or X takes the alternate action."});
        }
        else if(tab==2)
        {
            add({Compass,"Swap sticks",on(prefs.mirror),"Exchange the movement and aim sticks.",{"Toggle",Local::Swap}});
            add({Pack,"Toggle sprint",on(prefs.sprint),"Tap once to run instead of holding the sprint button.",{"Toggle",Local::Sprint}});
            add({Scope,"Controller aim assist",on(prefs.assist),"Nudge the reticle toward a visible target close to your aim.",{"Toggle",Local::Assist}});
            add({Tools,"Stick dead zone",to_string(prefs.dead)+"%","Raise the threshold to stop unwanted stick drift.",{"Cycle",Local::Deadzone}});
            add({Lens,"Camera scale",to_string(prefs.zoom)+"%","Change world magnification. You can also use the mouse wheel.",{"Cycle",Local::Zoom}});
            add({Radio,"Mute sound",on(prefs.silence),"Silence the environment and action sounds.",{"Toggle",Local::Audio}});
        }
        else
            add({Locker,"Close Weirline",p.bag.empty()?"":"PACK AT RISK",
                "Banked supplies and upgrades are saved. Unbanked cargo can be lost when you leave.",
                {"Quit game",Local::Quit,Button::Close,0,true}});
        break;
    default:break;
    }
    if(m.rows.empty() && p.panel!=Page::Field)
        add({Ticket,"Nothing here","","Choose another tab or return to the field."});
    return m;
}
}
