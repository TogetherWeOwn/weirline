#include "ReachEconomy.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace Weirline::Reach
{
namespace
{
constexpr Good Catalog[]={
    {"Braided line",520,9,"Winch cable or pack straps"},
    {"Scrap iron",680,7,"Stock metal for the machine shop"},
    {"Linen",140,6,"Field dressings and reinforced cloth"},
    {"Copper coil",450,18,"Power and radio components"},
    {"Antiseptic",240,12,"Mix with linen for field dressings"},
    {"Charcoal",300,7,"Fuel for the kiln"},
    {"Brass gear",240,15,"A machined gearbox part"},
    {"Power cell",380,20,"Charges expedition equipment"},
    {"Ceramic tile",440,21,"Heat shielding and armor"},
    {"Sealed bearing",560,28,"A dry running axle fitting"},
    {"Resin",220,9,"Bonds wood and fabric"},
    {"Quartz lens",170,24,"An optical sight component"},
    {"Precision valve",360,34,"Controls water pressure"},
    {"Coolant",590,32,"Keeps a turbine running"},
    {"Turbine heart",3300,140,"Carries a high current. Heavy.",1},
    {"Relay chip",70,60,"Recovered from an elite patrol"},
    {"Dressing",90,8,"Treat bleeding and restore 32 health"},
    {"Trauma pack",420,25,"Restore 75 health and stop bleeding",3},
    {"Carbine rounds",15,2,"Fits the lever rifle and repeater",36},
    {"Buckshot",36,3,"Fits the twin barrel",16},
    {"Gauge rounds",42,5,"Fits the long rifle",12},
    {"Scale vest",1800,85,"Absorbs damage on each departure",1},
    {"Oilskin pack",800,65,"15 pockets and an 18 kg limit",1},
    {"Armorer's kit",1400,95,"Improve weapon handling",1},
    {"Latch carbine",2400,0,"Lever action | balanced at mid range",1},
    {"Weaver",2800,130,"Automatic | trades precision for speed",1},
    {"Twin barrel",3100,150,"Two close-range clouds of shot",1},
    {"Railglass",3600,225,"Slow, accurate, long-range fire",1},
    {"Baffle",330,70,"Cuts the distance a patrol hears",1},
    {"Box magazine",210,75,"More rounds between reloads",1},
    {"Prism sight",190,105,"Adds range and closer aim",1},
    {"Shoulder stock",630,90,"Tighter spread and faster recovery",1},
    {"Bridge winch",0,0,"Open the center span across the Cut"},
    {"Receiver",0,0,"Show close threats on the chart"},
    {"Distiller",0,0,"Leave home with clean water"},
    {"Machine table",0,0,"Build advanced equipment"},
    {"Clinic cot",0,0,"Improves field care and supplies"},
    {"Deep locker",0,0,"Store up to 9,999 of each supply"},
    {"Salt kiln",0,0,"Fire ceramic and forge bearings"},
    {"Dynamo",0,0,"Power the vault's main turbine"},
    {"Work slip",10,0,"A signed supply order"},
    {"Marks",0,0,"Trade at a canal stall"},
    {"Chart",0,0,"Plan a route to the next landing"},
    {"Hurricane lamp",250,14,"A bright pool of light"},
    {"Fish stew",390,18,"Restores health and endurance",3},
    {"River perch",420,10,"Cook a meal at the hideout"},
    {"Water flask",520,8,"Recover stamina and hydration",3},
    {"Service key",95,36,"After Lights upstream, unlock a coast route at the skiff"},
    {"Diving helmet",1410,110,"In your pack, cuts incoming harpoon and lightning damage in half",1},
    {"Tide survey",160,44,"Shows patrols on the coast map, even without a receiver",1},
    {"Ballast gauge",250,47,"Gives early warning of offshore storms on the coast",1},
    {"Amber coil",2380,280,"Energy from the observatory. Carry this to an extraction.",1},
    {"Kelp",210,16,"Brew a tonic at the distiller"},
    {"Brine tonic",320,25,"Stops bleeding. Restores 35 health, hydration and stamina.",3},
    {"Gimbal lamp",400,80,"In your pack, lights a wide area in the dark",1},
    {"Signal flare",440,55,"From a field pack, call a surface rescue. Stay still for five seconds.",2},
    {"Wool overcoat",1780,82,"Wear it from your pack. Cuts heat loss by half in the high basin.",1},
    {"Hot broth",330,23,"Restore 60 warmth and recover some health and water.",4},
    {"Ice axe",1080,110,"Strike for twice the usual melee damage. Quickly open the drill spindle.",1},
    {"Cold cell",2320,350,"The power source of the Auger. Carry it home from the spindle.",1},
    {"Quartz blossom",180,38,"Glacial quartz. Craft a wind-up heater or sell it at a stall."},
    {"Glass insulator",310,29,"Protects fine wiring. Use one in a heater."},
    {"Lining roll",420,60,"Carry in the pack for 30% less heat loss. Works with a coat.",1},
    {"Wind-up heater",650,144,"In your pack the valve holds pressure for 26 seconds instead of 17.",1},
    {"Freight seal",740,0,"Freight proof from the bonded safe. Extract and deliver it to open East Dispatch.",1},
    {"Porcelain fuse",140,34,"A spare from a tram cabinet. Carry one to disconnect a live rail in one second.",4},
    {"Magnet wire",410,39,"A heavy copper reel. Fit one to a clacker or take it to market.",4},
    {"Salt cake",250,22,"From market cold stores. Preserve a fish for the road.",5},
    {"Pitch block",360,31,"Binder for rubber overboots. Salvage at the quay or a rail depot.",4},
    {"Rubber overboots",880,119,"Carry in the pack to cut the damage from live rails by three quarters.",1},
    {"Tin clacker",210,29,"Toss in the direction you face. The noise draws nearby idle patrols.",3},
    {"Cured fish",180,38,"Recover 22 health and all stamina. Costs 10 water.",4},
    {"Bronze cam",1350,0,"Drain the west bay. Fit this cam to the left socket at the north press.",1},
    {"Drive spindle",1820,0,"Drain the east bay. Fit this spindle to the right socket at the north press.",1},
    {"Lift regulator",2450,0,"Extract and deliver for A faster lift. Every hoist runs 0.8 seconds faster.",1},
    {"Cork block",180,28,"Buoyant stock from the dock. Cut into gaiters at a bench.",5},
    {"Seal grease",255,46,"Pack two tins into an oiler to quiet the pump.",4},
    {"Cork gaiters",540,138,"Carry to wade nearly at walking speed and muffle splashes.",1},
    {"Pump oiler",390,145,"Carry to drain a bay quietly in one second.",1},
    {"Rescue sling",460,130,"Carry to move faster with a wounded partner or sealed pack.",1}
};
static_assert(std::size(Catalog)==Goods);
constexpr Recipe Blueprints[]={
    {Winch,{Cable,1},{Scrap,2}},
    {Pack,{Cloth,2},{Cable,2}},
    {Wrap,{Cloth,1},{Spirit,1},-1,3},
    {Stew,{Fish,1},{Coal,1},-1,2},
    {RifleAmmo,{Scrap,1},{Coal,1},-1,16},
    {Bench,{Scrap,3},{Cog,1}},
    {Radio,{Copper,2},{Cell,1}},
    {Still,{Copper,1},{Scrap,2}},
    {Cot,{Cloth,3},{Spirit,2}},
    {Locker,{Scrap,4},{Cable,2}},
    {Furnace,{Coal,3},{Scrap,3},Bench},
    {Ceramic,{Coal,1},{Resin,1},Furnace,2},
    {Bearing,{Cog,1},{Scrap,2},Furnace},
    {Armor,{Ceramic,2},{Cloth,2},Bench},
    {Trauma,{Wrap,1},{Resin,1},Cot},
    {Automatic,{Cog,2},{Copper,1},Bench},
    {Scattergun,{Scrap,4},{Resin,2},Bench},
    {Shells,{Scrap,1},{Coal,1},Bench,8},
    {Longshot,{Lens,2},{Bearing,1},Bench},
    {HeavyAmmo,{Scrap,2},{Copper,1},Bench,8},
    {Silencer,{Cloth,3},{Scrap,1},Bench},
    {Magazine,{Scrap,3},{Cog,1},Bench},
    {Scope,{Lens,1},{Copper,1},Bench},
    {Stock,{Resin,2},{Cable,1},Bench},
    {Tools,{Bearing,1},{Cog,2},Bench},
    {Dynamo,{Valve,1},{Cell,2},Furnace},
    {Helm,{Ceramic,2},{Lens,1},Bench},
    {TideBook,{Chip,1},{Cloth,1},Radio},
    {Gauge,{Copper,1},{Bearing,1},Bench},
    {Tonic,{Kelp,2},{Flask,1},Still,2},
    {Gimbal,{Lantern,1},{Lens,1},Bench},
    {Flare,{Coal,2},{Chip,1},Furnace},
    {Coat,{Cloth,3},{Cable,1},Bench},
    {Broth,{Fish,1},{Flask,1},Furnace,2},
    {IceAxe,{Scrap,3},{Bearing,1},Bench},
    {Insulator,{Lens,1},{Ceramic,1},Furnace},
    {Lining,{Cloth,2},{Resin,1},Bench},
    {Heater,{Quartz,2},{Insulator,1},Bench},
    {Boots,{Pitch,2},{Lining,1},Bench},
    {Rattle,{Spool,1},{Scrap,1},-1,2},
    {Ration,{Salt,1},{Fish,1},-1,2},
    {Gaiters,{Cork,3},{Cloth,1}},
    {Oiler,{Grease,2},{Scrap,1}},
    {Sling,{Cork,2},{Cable,1}},
    {Fuse,{Ceramic,1},{Copper,1},Bench,2}
};
constexpr Job Board[]={
    {"Splice the line","Recover line at the Low Moor trunk east of home.",{Cable,1},22,{Cable,1}},
    {"Sterile stores","Bring disinfectant from the Rushbank clinic.",{Spirit,2},36,{Wrap,3}},
    {"Clear the quay","Find copper in the Drowned Wharf wrecks.",{Copper,2},44,{Cell,1}},
    {"Boiler fuel","Gather charcoal along the east bank.",{Coal,3},31,{Scrap,2}},
    {"Meals for four","Fish traps are on the western shore.",{Fish,3},38,{Flask,2}},
    {"Night watch","Collect cells from the rail depot.",{Cell,2},68,{Lens,1}},
    {"Millwright","Search the Needlewood mill for gears.",{Cog,2},48,{Resin,2}},
    {"Ash glaze","Check the east gardens or fire your own tiles.",{Ceramic,3},63,{Bearing,1}},
    {"Clear glass","Look for lenses in the orchards and glassworks.",{Lens,2},74,{Valve,1}},
    {"Dry bearings","Salvage or forge a pair of dry bearings.",{Bearing,2},92,{HeavyAmmo,10}},
    {"Under pressure","Enter the condenser below Kiln Row.",{Coolant,2},116,{Trauma,2}},
    {"Signal theft","Search the wardens at the pressure works.",{Chip,2},150,{Valve,2}},
    {"Lights upstream","Restart the deep turbine. Return its heart.",{Core,1},400,{Key,1}},
    {"Mist clearance","Power the headland receivers, defeat the Lamplighter and run the big lens.",{Helix,1},590,{Flare,2}},
    {"Green water","Recover kelp near the coast salt pans.",{Kelp,5},105,{Tonic,2}},
    {"Deep sounding","Build a ballast gauge and bring it to the board.",{Gauge,1},120,{Helm,1}},
    {"Beacon fuel","Bring spare lamps from the lowland wrecks or the coast.",{Lantern,2},79,{Flask,2}},
    {"Rescue stock","Assemble spare signal flares in the kiln.",{Flare,2},130,{Chip,1}},
    {"Break the ice","Use the well to heat High Signal, then defeat the Auger and lift its cell.",{Battery,1},760,{Heater,1}},
    {"Cut glass","Find quartz in the mineral spring and the high basin.",{Quartz,4},170,{Broth,4}},
    {"Outfit the line","Stitch coats at your bench for the tram crew.",{Coat,2},165,{IceAxe,1}},
    {"Hot work","Take two wind-up heaters to the board.",{Heater,2},310,{Flare,4}},
    {"Freight release","Trip all three breakers in Tollwater. Stop the Weighmaster and bring the seal home.",{FreightSeal,1},725,{Spool,3}},
    {"Late service","Recover magnet wire from tram stores and the market.",{Spool,4},250,{Fuse,4}},
    {"Night rations","Cure fish with salt from the cold stores.",{Ration,4},226,{Rattle,3}},
    {"Dry crossing","Make overboots from pitch and insulated lining.",{Boots,2},385,{Tonic,5}},
    {"A faster lift","Take the steps at East Dispatch. Drain each bay, defeat the Riveter and fit both parts at the north press.",{Regulator,1},875,{Sling,1}},
    {"Quiet shift","Make two pump oilers with grease from the dock chests.",{Oiler,2},312,{Gaiters,1}},
    {"Carry team","Weave two rescue slings from cork and cable.",{Sling,2},284,{Grease,3}}
};
static_assert(Board[LiftJob].delivery.kind==Regulator);
constexpr int JobCount=int(std::size(Board));
constexpr int Limit=1000000000;
}
const Good& good(int id) { return Catalog[id]; }
std::span<const Recipe> plans() { return Blueprints; }
std::span<const Job> jobs() { return Board; }
const Recipe* plan(int product)
{
    for(const auto& row:Blueprints) if(row.product==product) return &row;
    return nullptr;
}

int Bag::weight() const
{
    int n=0;
    for(int i=0;i<Goods;++i) n+=count[i]*Catalog[i].grams;
    return n;
}
int Bag::slots() const
{
    int n=0;
    for(int i=0;i<Goods;++i) n+=(count[i]+Catalog[i].stack-1)/Catalog[i].stack;
    return n;
}
bool Bag::put(int item,int qty,const Camp& c)
{
    if(item<0 || item>=Goods || qty<=0 || qty>9999 || kit(item) || !good(item).grams) return false;
    count[item]+=qty;
    if(weight()<=capacity(c) && slots()<=pockets(c)) return true;
    count[item]-=qty;
    return false;
}

std::string pack(const Camp& c)
{
    const bool extended=!c.partial.empty() || c.visited.extended() || c.cleared.extended() || c.signal>=bit(7);
    auto suppliesFrom=[&](int first)
    {
        auto contains=[&](const Pile& stock)
        {
            return std::any_of(stock.begin()+first,stock.end(),[](int n){return n!=0;});
        };
        return contains(c.stock) ||
            std::any_of(c.partial.begin(),c.partial.end(),[&](const auto& pair){return contains(pair.second);});
    };
    const bool dock=c.rig!=DockRig{} || c.paid>=bit(22) || (c.accepted|c.finished)>=bit(LiftJob) || suppliesFrom(Cam);
    const bool market=dock || c.paid>=bit(18) || (c.accepted|c.finished)>=bit(22) || suppliesFrom(FreightSeal);
    const bool winter=market || c.signal>=bit(12) || c.paid>=bit(14) || (c.accepted|c.finished)>=bit(18) || suppliesFrom(Coat);
    const bool training=winter || c.paid || c.skills;
    const bool coastal=training || suppliesFrom(Helm);
    const int count=dock?Goods:market?Cam:winter?FreightSeal:coastal?Coat:Helm;
    std::string out=dock?"WL7/":market?"WL6/":winter?"WL5/":training?"WL4/":coastal?"WL3/":extended?"WL2/":"WL1/";
    auto emit=[&](auto v){out+=std::to_string(v); out+='/';};
    emit(c.revision); emit(c.coins); emit(c.day); emit(c.renown);
    emit(c.deliveries); emit(c.downs); emit(c.built); emit(c.accepted);
    emit(c.finished); emit(c.visited.segments[0]); emit(c.cleared.segments[0]); emit(c.signal);
    for(int i=0;i<Helm;++i) emit(c.stock[i]);
    for(int n:c.makers) emit(n);
    for(int i=Helm;i<count;++i) emit(c.stock[i]);
    if(extended || coastal)
        for(const auto* index:{&c.visited,&c.cleared})
            for(int i=1;i<4;++i) emit(index->segments[i]);
    if(extended || coastal)
    {
        emit(c.partial.size());
        for(const auto& [site,row]:c.partial)
        {
            emit(site);
            for(int i=0;i<Goods;++i) if(row[i]) {emit(i);emit(row[i]);}
            emit(count);
        }
    }
    if(training) {emit(c.paid);emit(c.skills);}
    if(dock)
    {
        emit(int(c.rig.drained));
        emit(int(c.rig.fitted[0])+2*int(c.rig.fitted[1]));
        const auto& dawn=c.rig.bankedAtDawn;
        emit(int(dawn[0])+2*int(dawn[1])+4*int(dawn[2]));
    }
    return out;
}

std::optional<Camp> unpack(const std::string& data)
{
    const bool dock=data.starts_with("WL7/");
    const bool market=dock || data.starts_with("WL6/");
    const bool winter=market || data.starts_with("WL5/");
    const bool training=winter || data.starts_with("WL4/");
    const bool coastal=training || data.starts_with("WL3/");
    const bool extended=coastal || data.starts_with("WL2/");
    if((!extended && !data.starts_with("WL1/")) || data.size()>RecordLimit) return {};
    Camp c;
    auto p=data.data()+4;
    const auto end=data.data()+data.size();
    auto read=[&](auto& value)
    {
        const auto result=std::from_chars(p,end,value);
        if(result.ec!=std::errc{} || result.ptr==end || *result.ptr!='/') return false;
        p=result.ptr+1;
        return true;
    };
    for(int* n:{&c.revision,&c.coins,&c.day,&c.renown,&c.deliveries,&c.downs})
        if(!read(*n) || *n<0 || *n>Limit) return {};
    for(auto* mask:{&c.built,&c.accepted,&c.finished,&c.visited.segments[0],&c.cleared.segments[0],&c.signal})
        if(!read(*mask)) return {};
    if(!c.has(Carbine) || c.day==0 || c.built>=bit(Dynamo+1) || (c.built&(bit(Armor)-1)) ||
       (c.accepted|c.finished)>=bit(dock?JobCount:market?LiftJob:winter?22:18) || (c.accepted&c.finished) ||
       c.signal>=bit(winter?14:extended?12:7)) return {};
    auto supplies=[&](int begin,int endItem)
    {
        for(int i=begin;i<endItem;++i) if(!read(c.stock[i]) || c.stock[i]<0 || c.stock[i]>c.room()) return false;
        return true;
    };
    if(!supplies(0,Helm)) return {};
    for(int& n:c.makers) if(!read(n) || n<0 || n>Limit) return {};
    const int endOfPile=dock?Goods:market?Cam:winter?FreightSeal:coastal?Coat:Helm;
    if(!supplies(Helm,endOfPile)) return {};
    if(extended)
        for(auto* index:{&c.visited,&c.cleared})
        {
            for(int i=1;i<4;++i) if(!read(index->segments[i])) return {};
            if(index->segments[3]&bit(63)) return {};
        }
    if(extended)
    {
        int count=0,last=-1;
        if(!read(count) || count<0 || count>Locations::limit) return {};
        for(int i=0;i<count;++i)
        {
            int site=0;
            if(!read(site) || site<=last || site>=Locations::limit || c.visited.test(site)) return {};
            last=site;
            auto& row=c.partial[site];
            int previous=-1,groups=0;
            for(;;)
            {
                int item=0;
                if(!read(item) || item<=previous || item>endOfPile) return {};
                if(item==endOfPile) break;
                if(++groups>4 || kit(item) || !good(item).grams || !read(row[item]) ||
                   row[item]<1 || row[item]>99) return {};
                previous=item;
            }
            if(!groups) return {};
        }
    }
    if(training && (!read(c.paid) || !read(c.skills) || c.paid>=bit(dock?FieldCount:market?22:winter?18:14) ||
       c.skills>=bit(int(Skill::Count)) || !(winter || c.paid || c.skills))) return {};
    if(dock)
    {
        unsigned bay=0,parts=0,dawn=0;
        if(!read(bay) || bay>unsigned(Bay::East) || !read(parts) || parts>3 || !read(dawn) || dawn>7) return {};
        c.rig={Bay(bay),{(parts&1)!=0,(parts&2)!=0},{(dawn&1)!=0,(dawn&2)!=0,(dawn&4)!=0}};
        if(c.rig!=DockRig{} && !c.dispatchOpen()) return {};
    }
    if(p!=end) return {};
    return c;
}

namespace
{
Result propose(Camp& c,Bag& bag,Request r)
{
    const int id=r.id;
    if(id<0 || id>=Goods || r.actor<=0 || r.actor>Limit) return Result::Invalid;
    auto& pile=c.stock;
    switch(r.action)
    {
    case Deal::Bank:case Deal::SignalRescue:
        if(bag.empty()) return Result::Short;
        if(r.action==Deal::SignalRescue)
        {
            if(!bag.count[Flare]) return Result::Short;
            --bag.count[Flare];
        }
        for(int i=0;i<Goods;++i)
        {
            pile[i]+=bag.count[i];
            if(pile[i]>c.room()) return Result::Space;
        }
        bag={};
        ++c.deliveries;
        break;
    case Deal::Make:
    {
        const Recipe* recipe=plan(id);
        if(!recipe) return Result::Invalid;
        if(c.has(id)) return Result::Known;
        if(recipe->requiresKit>=0 && !c.has(recipe->requiresKit)) return Result::Locked;
        for(auto part:{recipe->one,recipe->two})
        {
            if(pile[part.kind]<part.amount) return Result::Short;
            pile[part.kind]-=part.amount;
        }
        if(kit(id))
        {
            c.built|=bit(id);
            c.makers[id-Armor]=r.actor;
        }
        else
        {
            pile[id]+=recipe->quantity;
            if(pile[id]>c.room()) return Result::Space;
        }
        break;
    }
    case Deal::Accept:
        if(id>=JobCount) return Result::Invalid;
        if(c.done(id) || c.signedUp(id)) return Result::Known;
        c.accepted|=bit(id);
        break;
    case Deal::Submit:
    {
        if(id>=JobCount) return Result::Invalid;
        if(!c.signedUp(id)) return Result::Locked;
        const auto& job=Board[id];
        if(pile[job.delivery.kind]<job.delivery.amount) return Result::Short;
        pile[job.delivery.kind]-=job.delivery.amount;
        if(pile[job.bonus.kind]+job.bonus.amount>c.room()) return Result::Space;
        pile[job.bonus.kind]+=job.bonus.amount;
        c.coins+=job.reward;
        c.renown+=job.reward;
        c.accepted&=~bit(id);
        c.finished|=bit(id);
        break;
    }
    case Deal::Buy:
        if(!onShelf(id)) return Result::Invalid;
        if(c.coins<Catalog[id].price) return Result::Money;
        if(pile[id]>=c.room()) return Result::Space;
        c.coins-=Catalog[id].price;
        ++pile[id];
        break;
    case Deal::Sell:
        if(!Catalog[id].price || kit(id)) return Result::Invalid;
        if(!pile[id]) return Result::Short;
        c.coins+=std::max(1,Catalog[id].price/2);
        --pile[id];
        break;
    case Deal::Withdraw:
        if(!pile[id]) return Result::Short;
        if(!bag.put(id,1,c)) return Result::Space;
        --pile[id];
        break;
    case Deal::PackStack:
    {
        if(pile[id]<=0) return Result::Short;
        int taken=0;
        while(taken<good(id).stack && pile[id]>0 && bag.put(id,1,c))
        {
            --pile[id];
            ++taken;
        }
        if(!taken) return Result::Space;
        break;
    }
    case Deal::Rest:
        ++c.day;
        c.visited={};
        c.paid=0;
        c.rig.drained=Bay::None;
        c.rig.bankedAtDawn={pile[Cam]>0,pile[Spindle]>0,pile[Regulator]>0};
        c.partial.clear();
        c.cleared={};
        break;
    case Deal::Drain:
        if(id!=int(Bay::West) && id!=int(Bay::East)) return Result::Invalid;
        if(!c.dispatchOpen()) return Result::Locked;
        if(c.rig.drained==Bay(id)) return Result::Known;
        c.rig.drained=Bay(id);
        break;
    case Deal::FitPart:
    {
        if(id!=0 && id!=1) return Result::Invalid;
        if(!c.dispatchOpen()) return Result::Locked;
        if(c.rig.fitted[id]) return Result::Known;
        const int part=id==0?Cam:Spindle;
        if(!bag.count[part]) return Result::Short;
        --bag.count[part];
        c.rig.fitted[id]=true;
        break;
    }
    case Deal::Switch:
        if(id<1 || id==6 || id>11) return Result::Invalid;
        if(c.signal&bit(id)) return Result::Known;
        if(id==7)
        {
            if(!c.done(12)) return Result::Locked;
            if(!pile[Key]) return Result::Short;
            --pile[Key];
        }
        if(id>=8 && !(c.signal&bit(7))) return Result::Locked;
        if(id==11)
        {
            if((c.signal&0x700)!=0x700) return Result::Locked;
            if(!bag.put(Helix,1,c)) return Result::Space;
            c.renown+=148;
        }
        c.signal|=bit(id);
        c.renown+=12;
        break;
    case Deal::Link:
        if(!c.done(13)) return Result::Locked;
        if(c.signal&bit(12)) return Result::Known;
        c.signal|=bit(12);
        c.renown+=90;
        break;
    case Deal::ReleaseCell:
        if(!(c.signal&bit(12))) return Result::Locked;
        if(c.signal&bit(13)) return Result::Known;
        if(!bag.put(Battery,1,c)) return Result::Space;
        c.signal|=bit(13);
        c.renown+=218;
        break;
    case Deal::Restart:
        if(c.signal&bit(6)) return Result::Known;
        if(!c.has(Dynamo) || (c.signal&48)!=48) return Result::Locked;
        if(!bag.put(Core,1,c)) return Result::Space;
        c.signal|=bit(6);
        c.renown+=100;
        break;
    default: return Result::Invalid;
    }
    return Result::Good;
}
}

Result transact(Camp& camp,Bag& bag,Register& ledger,Request r)
{
    if(r.seen!=camp.revision) return Result::Stale;
    Camp next=camp;
    Bag carried=bag;
    const Result verdict=propose(next,carried,r);
    if(verdict!=Result::Good) return verdict;
    ++next.revision;
    if(next.revision>Limit || next.coins>Limit || next.day>Limit || next.renown>Limit ||
       next.deliveries>Limit || !ledger.write(next)) return Result::Offline;
    camp=next;
    bag=carried;
    return Result::Good;
}

const char* report(Result r)
{
    switch(r)
    {
    case Result::Good: return "Done";
    case Result::Short: return "More supplies needed in the locker";
    case Result::Space: return "No room left";
    case Result::Known: return "Already complete";
    case Result::Money: return "Not enough marks";
    case Result::Locked: return "Requirements not met";
    case Result::Stale: return "Stock changed. Check again";
    case Result::Offline: return "Save failed. Supplies unchanged";
    default: return "Unavailable";
    }
}
}
