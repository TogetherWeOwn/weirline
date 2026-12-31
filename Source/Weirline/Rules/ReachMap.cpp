#include "ReachMap.h"
#include <algorithm>
#include <array>
#include <functional>
#include <queue>
#include <utility>

namespace Weirline::Reach
{
const char* district(Vec p)
{
    if(zone(p)==Zone::Dock)
    {
        const auto t=p-DockOrigin;
        if(t.y>60 && t.x>35 && t.x<61) return "Latch Gate";
        if(t.y<23 && t.x>30 && t.x<66) return "Rivet Press";
        if(t.y<27) return t.x<48?"Old ways":"Chain yard";
        if(t.x<36) return "West bay";
        if(t.x>60) return "East bay";
        return "Pump spine";
    }
    if(zone(p)==Zone::Tollwater)
    {
        const auto t=p-MarketOrigin;
        if(t.y>49 && t.y<61) return "Last Tram";
        if(t.x<40) return t.y<33?"The Lodgings":t.y<65?"Shunt House":"South Quay";
        if(t.x<48) return "Flood Cut";
        if(t.x<89) return t.y<49?"Glass Market":"The Dispensary";
        return t.y<49?"Weighbridge":"East Dispatch";
    }
    if(zone(p)==Zone::Glacier)
    {
        const float y=p.y-GlacierY;
        if(p.x<46) return y<36?"Rime Camp":y<72?"West Bore":"Stone Tram";
        if(p.x<55) return "Fir Cut";
        if(p.x<94) return y<35?"High Signal":y<75?"Glacial Well":"Old Baths";
        if(p.x<105) return "Drill Rift";
        return y<22?"Summit Line":y<50?"Spindle Yard":y<85?"East Forge":"Blue Dome";
    }
    if(zone(p)==Zone::Headland)
    {
        const float x=p.x-CoastX;
        if(x<52) return p.y<35?"Gull Camp":p.y<65?"The Wheals":"Keel Yard";
        if(x<64) return "Sound Cut";
        if(p.y<38) return x>101?"Storm Tower":"The Oculus";
        return p.y<68?"Tram Spur":x>97?"Cove Nine":"Shingle Bank";
    }
    if(p.x>=260) return "Pressure Vault";
    if(p.x>=180) return "Condenser Hall";
    if(p.x>=74 && p.x<=86) return "The Cut";
    if(p.x<74)
    {
        if(p.y<38) return "Needlewood";
        if(p.y<71) return p.x<37?"Rushbank":"Drowned Wharf";
        return p.x<46?"Ropewalk":"Low Moor";
    }
    if(p.y<46) return p.x<119?"Switchback":"Kiln Row";
    if(p.y<85) return "Saltglass";
    return p.x<116?"Burnt Ferry":"Ash Gardens";
}

bool sheltered(Vec p)
{
    if(zone(p)==Zone::Dock) return distance(p,DockEntry)<7;
    if(zone(p)==Zone::Tollwater) return distance(p,SouthQuay)<9 || distance(p,Dispatch)<7;
    if(zone(p)==Zone::Glacier) return distance(p,Alpine)<9 || distance(p,Summit)<7;
    if(zone(p)==Zone::Headland) return distance(p,Harbour)<8 || distance(p,Refuge)<8;
    return (p.x>=17 && p.x<=43 && p.y>=82 && p.y<=102) ||
           (p.x>=125 && p.x<=143 && p.y>=69 && p.y<=81);
}

Land::Land()
{
    auto wall=[&](int art,float x,float y,float w,float h,float width=0,bool solid=true)
    {
        walls.push_back({{x,y},{w/2,h/2},art,width>0?width:w,solid});
    };
    auto building=[&](int id,float x,float south,float w,float depth)
    {
        wall(100+id,x,south-depth/2,w,depth,w*1.17f);
    };
    auto site=[&](const char* name,Vec p,Site kind,int sprite,int group=0,Vec to=Vec{})
    { sites.push_back({name,p,kind,sprite,group,to,p}); };
    auto box=[&](const char* name,float x,float y,int tier,int art=24)
    { site(name,{x,y},Site::Cache,art,tier); };
    auto enemy=[&](Hostile h,float x,float y,int level){spawns.push_back({{x,y},h,level});};
    signs={{{32,86},"ROPEWALK"},{{57,78},"LOW MOOR"},{{19,43},"RUSHBANK"},{{56,45},"DROWNED WHARF"},
           {{31,12},"NEEDLEWOOD"},{{105,13},"SWITCHBACK"},{{135,17},"KILN ROW"},{{133,65},"SALTGLASS"},
           {{101,97},"BURNT FERRY"},{{138,99},"ASH GARDENS"},{{209,10},"CONDENSER HALL"},{{296,10},"PRESSURE VAULT"}};

    wall(Bank,80,8.5f,12,17,0,false);
    wall(Bank,80,52,12,58,0,false);
    wall(Drawbridge,80,84,12,6,0,false);
    wall(Bank,80,95.5f,12,17,0,false);
    wall(Bank,80,115,12,10,0,false);
    building(0,31,82,11,7);
    building(1,19,88,7,6);
    building(3,41,88,6,4);
    building(2,23,105,6,5);
    building(4,36,105,7,5);
    site("Home locker",{29,88},Site::Store,39);
    site("Machine bench",{23,91},Site::Workbench,35);
    site("Contract board",{35,88},Site::Orders,36);
    site("Nessa  /  Provisions",{40,90},Site::Trader,38);
    site("Field infirmary",{24,97},Site::Clinic,25);
    site("Ropewalk hoist",WestLock,Site::Mooring,34);
    site("Slipway",{32,98},Site::Ferry,40);
    sites.back().display={29.45f,101.45f};
    wall(Bank,29.45f,109.7f,5.9f,20.6f,0,false);
    wall(26,18,95,1,1,2);
    wall(22,45,87,0.6f,4,2);
    wall(22,45,98,0.6f,5,2);
    wall(27,39,96,2,2,3);

    building(7,57,79,8,6);
    building(6,69,99,8,5);
    box("Line crew's trunk",54,91,0,29);
    box("Dredge lockbox",64,89,1);
    box("Mooring locker",62,101,2,39);
    box("Flotsam",51,74,3,28);
    site("Lower crossing",{70,84},Site::Beacon,35,0);
    wall(20,50,87,3.8f,1,4.6f);
    wall(23,59,86,4,1,5);
    wall(42,57,95,2,1.3f,3.2f);
    wall(41,49,102,4,2.4f,5.6f);
    wall(18,65,81,4,1,5);
    wall(16,54,112,3.5f,2,4);
    enemy(Hostile::Forager,66,92,1);
    enemy(Hostile::Skitter,57,72,1);
    enemy(Hostile::Rifle,71,109,1);

    building(2,20,47,10,6);
    building(0,9,57,8,6);
    building(8,28,63,9,5);
    building(6,54,47,12,7);
    building(5,68,54,5,4);
    building(11,45,61,11,7);
    building(9,52,32,12,7);
    building(10,65,34,8,3);
    building(8,22,18,10,7);
    building(5,39,14,5,4);
    box("Ambulance case",19,51,2,25);
    box("Canvas satchel",11,63,3,31);
    box("Timber rack",28,66,0,27);
    box("Barge hold",55,51,4);
    box("Electrician's case",64,57,1,29);
    box("Signal relay",68,49,5,30);
    box("Salvage heap",44,64,3,28);
    box("Parcel van",51,34,4,27);
    box("Tool roll",63,37,5,38);
    box("Lookout's chest",34,17,4);
    box("Mill supplies",21,21,0,27);
    box("Fisher's seat",9,28,3,44);
    site("Marsh barge",{10,47},Site::Mooring,40);
    sites.back().display={6.5f,47.55f};
    wall(Bank,4.6f,47,9.2f,6,0,false);
    site("Relay A",{41,16},Site::Beacon,33,1);
    site("Breakwater radio",{67,59},Site::Beacon,47,2);
    wall(41,23,54,4,2,5);
    wall(21,32,48,1,6,2);
    wall(23,42,44,5,1,6);
    wall(27,49,49,2,2,3);
    wall(26,62,52,1,1,1.8f);
    wall(19,63,66,6,1,6.6f);
    wall(20,52,57,3,1,4);
    wall(20,60,24,4,1,5);
    wall(43,38,28,4,2.5f,5);
    wall(27,28,24,2.5f,2,3.9f);
    wall(16,16,30,4,2,5);
    enemy(Hostile::Skitter,28,72,1);
    enemy(Hostile::Forager,23,61,1);
    enemy(Hostile::Rifle,16,49,1);
    enemy(Hostile::Skitter,11,31,1);
    enemy(Hostile::Skitter,24,27,1);
    enemy(Hostile::Brute,41,22,2);
    enemy(Hostile::Forager,56,60,1);
    enemy(Hostile::Rifle,60,48,2);
    enemy(Hostile::Forager,66,39,2);
    enemy(Hostile::Rifle,55,22,2);
    enemy(Hostile::Brute,70,19,2);

    building(4,99,102,9,6);
    building(11,109,93,9,6);
    building(12,134,106,10,7);
    building(17,148,94,11,7);
    building(13,123,95,10,7);
    building(16,134,69,10,6);
    building(3,142,73,5,5);
    building(0,125,72,6,6);
    building(15,100,73,10,6);
    building(9,110,58,12,6);
    building(17,142,54,11,8);
    building(14,101,28,10,7);
    building(10,94,13,9,3);
    building(7,110,14,8,6);
    building(23,121,26,8,7);
    building(12,135,23,8,7);
    building(14,146,34,12,7);
    box("Ferry stores",101,105,2,39);
    box("Furnace ash",113,98,6,26);
    box("Kiln man's tools",135,110,6);
    box("Glazier's locker",149,97,5,39);
    box("Seed stores",120,98,3,31);
    box("Greenhouse chest",127,98,7);
    box("Porcelain cases",100,76,6,27);
    box("Foundry cache",110,61,4);
    box("Medic chest",140,57,2,25);
    box("Railman's kit",93,16,5,28);
    box("Control loom",110,17,7,30);
    box("Armory crate",103,32,8,39);
    box("Firebox",135,26,6,26);
    box("Upper forge",146,37,8);
    site("Glass market",{141,76},Site::Trader,38);
    site("Saltglass clinic",{126,75},Site::Clinic,25);
    site("Glassworks orders",{135,72},Site::Orders,36);
    site("East ferry",{136,79},Site::Mooring,34);
    site("Relay B",{149,43},Site::Beacon,33,3);
    site("Hoist to the condenser",Lift,Site::Ladder,20,0,Sump);
    site("Canal skiff",{93,32},Site::Mooring,40);
    sites.back().display={89.4f,32.5f};
    wall(Bank,89.15f,32,6.3f,5.6f,0,false);
    wall(20,97,109,4,1,5);
    wall(23,104,101,1,5,2);
    wall(41,117,105,4,2,5.2f);
    wall(27,131,94,2,2,3);
    wall(16,143,102,4,2,4.5f);
    wall(19,98,88,6,1,6.6f);
    wall(23,113,79,1,6,2);
    wall(27,108,72,3,2,4);
    wall(43,134,55,3,2,4);
    wall(20,121,48,5,1,6);
    wall(20,106,39,5,1,6);
    wall(21,95,26,1,8,2);
    wall(23,117,33,4,1,4.5f);
    wall(26,128,31,1,1,1.8f);
    wall(20,139,37,4,1,4.3f);
    enemy(Hostile::Forager,97,104,2);
    enemy(Hostile::Skitter,114,106,2);
    enemy(Hostile::Brute,122,102,2);
    enemy(Hostile::Smelter,142,98,3);
    enemy(Hostile::Rifle,105,83,2);
    enemy(Hostile::Forager,105,64,2);
    enemy(Hostile::Rifle,114,62,2);
    enemy(Hostile::Skitter,138,58,2);
    enemy(Hostile::Brute,146,44,2);
    enemy(Hostile::Rifle,100,35,2);
    enemy(Hostile::Smelter,111,25,3);
    enemy(Hostile::Forager,116,17,3);
    enemy(Hostile::Warden,128,36,3);
    enemy(Hostile::Rifle,139,28,3);
    enemy(Hostile::Skitter,89,18,2);

    // Hollows are separated in space so a partner can stay on the surface.
    for(const int base:{180,260})
    {
        const float x=float(base);
        wall(Bulkhead,x+15,12,1,24);
        wall(Bulkhead,x+15,49,1,30);
        wall(Bulkhead,x+32,19,1,29);
        wall(Bulkhead,x+32,57,1,14);
        wall(Bulkhead,x+49,10,1,20);
        wall(Bulkhead,x+49,42,1,29);
        wall(Bulkhead,x+23,45,15,1);
        wall(Bulkhead,x+40,26,10,1);
        wall(Bulkhead,x+58,40,12,1);
        building(18,x+7,17,8,5);
        building(19,x+7,53,8,7);
        building(21,x+24,21,7,5);
        building(22,x+24,39,6,5);
        building(18,x+42,13,7,5);
        building(19,x+41,49,7,5);
        building(21,x+56,31,7,5);
        wall(19,x+37,38,4,1,5);
        wall(27,x+26,26,2,2,3);
        wall(26,x+55,52,1.5f,1.5f,2);
        wall(20,x+18,31,3,1,3.8f);
    }
    site("Kiln Row stairs",Sump,Site::Ladder,20,0,Lift);
    site("Pressure doors",{239,33},Site::Ladder,20,1,Deep);
    site("Condenser stairs",Deep,Site::Ladder,20,0,{239,33});
    site("Service shaft",{187,56},Site::Mooring,34);
    site("Emergency lift",{318,55},Site::Mooring,34);
    site("Drain switch",{189,21},Site::Beacon,30,4);
    site("Pressure switch",{223,16},Site::Beacon,30,5);
    site("Main turbine",{318,10},Site::Engine,35);
    box("Pump supplies",203,29,7,39);
    box("Capacitors",204,52,7,30);
    box("Cooling tank",219,53,9,26);
    box("Bearing press",235,20,9);
    box("Airlock",269,21,2,25);
    box("Relay cabinet",284,24,9,30);
    box("Security safe",300,41,8,39);
    box("Core chamber",318,16,10);
    enemy(Hostile::Skitter,198,26,3);
    enemy(Hostile::Rifle,207,31,3);
    enemy(Hostile::Smelter,205,48,3);
    enemy(Hostile::Brute,221,36,3);
    enemy(Hostile::Forager,220,18,3);
    enemy(Hostile::Warden,236,23,3);
    enemy(Hostile::Skitter,237,53,3);
    enemy(Hostile::Skitter,275,29,3);
    enemy(Hostile::Rifle,282,30,4);
    enemy(Hostile::Warden,289,41,4);
    enemy(Hostile::Smelter,300,18,4);
    enemy(Hostile::Brute,301,37,4);
    enemy(Hostile::Matron,314,17,5);
    enemy(Hostile::Skitter,319,35,4);
    headland();
    constexpr int Tripod=LittoralArt+46;
    site("North tide gauge",{70,20},Site::Survey,Tripod);
    site("Weir tide gauge",{90,84},Site::Survey,Tripod);
    site("South tide gauge",{69,107},Site::Survey,Tripod);
    site("Shaft sensor",{192,16},Site::Survey,Tripod);
    site("Outflow sensor",{228,54},Site::Survey,Tripod);
    site("Pressure inlet",{272,48},Site::Survey,Tripod);
    site("East governor",{310,29},Site::Survey,Tripod);
    site("Yard wind meter",{374,80},Site::Survey,Tripod);
    site("Tram wind meter",{406,68},Site::Survey,Tripod);
    site("Cape wind meter",{405,10},Site::Survey,Tripod);
    glacier();
    tollwater();
    dock();
}

Vec Land::entry(Vec p) const
{
    if(zone(p)==Zone::Dock) return DockEntry;
    if(zone(p)==Zone::Tollwater) return SouthQuay;
    if(zone(p)==Zone::Glacier) return Alpine;
    if(zone(p)==Zone::Headland) return Harbour;
    if(zone(p)==Zone::PressureVault) return Deep;
    if(zone(p)==Zone::Condenser) return Sump;
    return Home;
}

bool Land::open(Vec p,bool bridge) const
{
    const auto box=extent(zone(p));
    if(!(p.x>=box.low.x+Radius && p.x<=box.high.x-Radius &&
         p.y>=box.low.y+Radius && p.y<=box.high.y-Radius)) return false;
    for(const auto& block:walls)
    {
        if(block.art==Drawbridge && bridge) continue;
        if(std::abs(block.at.x-p.x)<block.half.x+Radius &&
           std::abs(block.at.y-p.y)<block.half.y+Radius) return false;
    }
    return true;
}

float Land::ray(Vec a, Vec b, bool feet,bool bridge) const
{
    const Vec d=b-a;
    const float r=feet?Radius:0.f;
    float first=1;
    const Vec low{std::min(a.x,b.x)-r,std::min(a.y,b.y)-r};
    const Vec high{std::max(a.x,b.x)+r,std::max(a.y,b.y)+r};
    for(const auto& w:walls)
    {
        if((!feet && !w.sight) || (bridge && w.art==Drawbridge)) continue;
        const Vec l=w.at-w.half,h=w.at+w.half;
        if(h.x<=low.x || l.x>=high.x || h.y<=low.y || l.y>=high.y) continue;
        float start=0,end=first;
        auto slab=[&](float at,float v,float lo,float hi)
        {
            if(std::abs(v)<0.00001f) return at>lo-r && at<hi+r;
            float one=(lo-r-at)/v, two=(hi+r-at)/v;
            if(one>two) std::swap(one,two);
            start=std::max(start,one);
            end=std::min(end,two);
            return start<end;
        };
        if(slab(a.x,d.x,l.x,h.x) && slab(a.y,d.y,l.y,h.y)) first=start;
    }
    return first;
}

Vec Land::move(Vec a,Vec delta,bool bridge) const
{
    Vec p=a;
    if(sweep(p,{a.x+delta.x,a.y},bridge)) p.x+=delta.x;
    if(sweep(p,{p.x,p.y+delta.y},bridge)) p.y+=delta.y;
    return p;
}

std::vector<Vec> Land::path(Vec from,Vec to,bool bridge) const
{
    if(zone(from)!=zone(to) || !open(from,bridge) || !open(to,bridge)) return {};
    if(sweep(from,to,bridge)) return {to};
    const auto bounds=extent(zone(from));
    const int width=int(bounds.high.x-bounds.low.x);
    const int height=int(bounds.high.y-bounds.low.y);
    const auto point=[&](int i){return bounds.low+Vec{float(i%width)+.5f,float(i/width)+.5f};};
    const auto cell=[&](Vec p){return int(p.y-bounds.low.y)*width+int(p.x-bounds.low.x);};
    const int root=cell(from);
    using Node=std::pair<float,int>;
    std::priority_queue<Node,std::vector<Node>,std::greater<Node>> frontier;
    std::vector<int> via(width*height,-1);
    std::vector<float> cost(width*height,1e9f);
    auto add=[&](int parent,int n,float g)
    {
        via[n]=parent;
        cost[n]=g;
        frontier.push({g+distance(point(n),to),n});
    };
    for(int dy=-1;dy<=1;++dy)
        for(int dx=-1;dx<=1;++dx)
        {
            const int n=root+dx+width*dy;
            if(n>=0 && n<width*height && distance(from,point(n))<2.2f && sweep(from,point(n),bridge))
                add(-2,n,distance(from,point(n)));
        }
    while(!frontier.empty())
    {
        const auto [score,i]=frontier.top();
        frontier.pop();
        Vec p=point(i);
        if(score>cost[i]+distance(p,to)+.001f) continue;
        if(distance(p,to)<1.9f && sweep(p,to,bridge))
        {
            std::vector<Vec> result{to};
            for(int j=i;j>=0;j=via[j]) result.push_back(point(j));
            std::reverse(result.begin(),result.end());
            std::vector<Vec> simple;
            for(std::size_t k=0;k<result.size();)
            {
                std::size_t last=k;
                while(last+1<result.size() && sweep(from,result[last+1],bridge)) ++last;
                from=result[last];
                simple.push_back(from);
                k=last+1;
            }
            return simple;
        }
        for(const int other:{i-1,i+1,i-width,i+width,i-width-1,i-width+1,i+width-1,i+width+1})
        {
            if(other<0 || other>=width*height) continue;
            const Vec next=point(other);
            const float edge=distance(p,next);
            if(edge>1.5f || cost[i]+edge>=cost[other] || !sweep(p,next,bridge)) continue;
            add(i,other,cost[i]+edge);
        }
    }
    return {};
}
}
