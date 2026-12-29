#include "ReachGame.h"

namespace Weirline::Reach
{
bool Rail::contains(Vec p) const
{
    const auto d=p-at;
    return std::abs(d.x)<=half.x && std::abs(d.y)<=half.y;
}

int Rail::untilPulse(int time) const
{
    constexpr int period=150;
    return (period-(time+lead)%period)%period;
}

bool liveRail(const Land& land,const Camp& camp,int rail)
{
    return !camp.visited.test(land.isolators[rail]);
}

int liveCount(const Land& land,const Camp& camp)
{
    int total=0;
    for(int id:land.isolators) if(!camp.visited.test(id)) ++total;
    return total;
}

bool weigherAlive(const Land& land,const Camp& camp)
{
    for(int i=0;i<int(land.spawns.size());++i)
        if(land.spawns[i].type==Hostile::Weighmaster) return !camp.cleared.test(i);
    return false;
}

void Land::tollwater()
{
    auto districtPoint=[](float x,float y){return MarketOrigin+Vec{x,y};};
    auto cover=[&](int art,float x,float y,float width,float depth,bool sight=true)
    {
        walls.push_back({districtPoint(x,y),{width*.5f,depth*.5f},art,width,sight});
    };
    auto stop=[&](const char* title,Site kind,float x,float y,int art,int group=0)
    {
        const auto at=districtPoint(x,y);
        sites.push_back({title,at,kind,art,group,{},at});
    };
    auto supply=[&](const char* name,float x,float y,int type)
    {
        stop(name,Site::Cache,x,y,24,type);
    };
    auto trip=[&](const char* name,float x,float y,int circuit)
    {
        isolators[circuit]=int(sites.size());
        stop(name,Site::Survey,x,y,MarketArt+40,circuit);
    };
    auto patrol=[&](Hostile kind,float x,float y,int level){spawns.push_back({districtPoint(x,y),kind,level});};
    for(auto marker:{Sign{{13,85},"SOUTH QUAY"},Sign{{16,26},"LODGINGS"},Sign{{30,54},"SHUNT HOUSE"},
                     Sign{{65,41},"GLASS MARKET"},Sign{{67,79},"DISPENSARY"},Sign{{68,55},"LAST TRAM"},
                     Sign{{111,32},"WEIGHBRIDGE"},Sign{{112,78},"EAST DISPATCH"}})
        signs.push_back({marker.at+MarketOrigin,marker.label});

    cover(Bank,44,10,8,20,false);
    cover(Bank,44,39,8,22,false);
    cover(Bank,44,70,8,18,false);
    cover(Bank,44,91,8,10,false);

    cover(800,13,74,8,5);
    cover(815,27,73,9,6);
    cover(838,6,91,6,2,false);
    cover(825,31,83,2,2);
    cover(839,5,72,4,2,false);
    cover(834,30,91,4,2);
    stop("South Quay locker",Site::Store,10,79,39);
    stop("Tide office",Site::Orders,15,79,36);
    stop("Quay transfer",Site::Ferry,9,85,MarketArt+42);
    stop("Quay boat",Site::Mooring,17,85,34);
    stop("Canal infirmary",Site::Clinic,20,79,25);
    supply("Rail fitter's roll",33,79,20);
    supply("Quay provisions",25,88,21);

    cover(807,27,46,7,4);
    cover(809,10,46,5,4);
    cover(801,15,52,11,3);
    cover(812,34,52,4,3);
    cover(833,17,62,4,1.5f);
    cover(837,7,61,4,2,false);
    cover(830,33,40,3,2);
    trip("Canal breaker",27,50,0);
    supply("Signalman's tools",10,42,20);
    supply("Maintenance trolley",21,61,22);
    cover(806,24,10,12,8);
    cover(803,7,12,10,7);
    cover(804,20,32,8,5);
    cover(808,8,31,12,5);
    cover(814,34,16,7,5);
    cover(839,23,20,4,2,false);
    cover(805,9,24,6,4);
    cover(831,36,33,2,2);
    supply("Hotel kitchen",17,17,21);
    supply("Floodgate cabinet",35,22,22);
    supply("Recovery trunk",15,35,23);

    cover(810,56,9,10,5);
    cover(813,72,9,10,6);
    cover(835,84,11,6,1);
    cover(836,51,16,1,6);
    cover(836,86,24,1,6);
    cover(836,51,34,1,6);
    cover(836,86,39,1,6);
    cover(821,56,19,4,1.8f);
    cover(821,64,19,4,1.8f);
    cover(822,74,18,4,2,false);
    cover(823,81,18,3,2);
    cover(820,57,27,5,1.6f);
    cover(820,67,27,5,1.6f);
    cover(820,77,27,5,1.6f);
    cover(824,56,38,3,1.6f,false);
    cover(824,82,35,3,1.6f,false);
    cover(825,74,36,2,2);
    cover(830,64,38,3,2);
    cover(823,59,45,3,2);
    cover(822,72,45,4,2,false);
    cover(834,81,45,4,2);
    trip("Arcade breaker",64,41,1);
    supply("Freezer door",59,16,21);
    supply("Till drawer",80,21,20);
    supply("Dry goods",62,29,21);
    supply("Market freight",79,37,23);
    supply("Dispatch tools",69,45,22);

    cover(812,53,52,4,3);
    cover(801,69,52,11,3);
    cover(812,85,52,4,3);
    cover(833,80,62,4,1.5f);
    cover(804,55,66,8,5);
    cover(828,64,66,4,2);
    cover(829,78,69,3,2);
    cover(827,58,77,2,1,false);
    cover(826,66,76,5,1.6f);
    cover(826,78,78,5,1.6f);
    cover(808,65,87,12,5);
    cover(805,82,87,6,4);
    supply("Tram inspector",77,56,22);
    supply("Saline tank",54,73,21);
    supply("Clinical store",62,80,23);
    supply("Pathology cooler",81,72,23);
    supply("Ambulance box",73,87,20);

    cover(812,100,52,4,3);
    cover(801,115,52,11,3);
    cover(807,94,63,7,4);
    cover(814,118,69,7,5);
    cover(802,106,65,11,7);
    cover(828,97,81,4,2);
    cover(834,96,89,4,2);
    cover(825,122,84,2,2);
    trip("Freight breaker",94,67,2);
    stop("Dispatch skiff",Site::Ferry,109,80,MarketArt+42);
    stop("Dispatch hoist",Site::Mooring,116,79,34);
    stop("Freight broker",Site::Trader,112,74,38);
    supply("Freight siding",101,56,22);
    supply("Cold wagon",101,73,21);
    supply("Courier's trunk",120,88,23);

    cover(811,112,7,8,5);
    cover(802,96,9,11,7);
    cover(834,122,14,4,2);
    cover(832,101,21,3,2,false);
    cover(837,94,36,4,2,false);
    cover(832,110,39,3,2,false);
    cover(830,122,33,3,2);
    cover(803,119,44,10,7);
    cover(825,101,42,2,2);
    supply("Bonded safe",112,13,24);
    supply("Customs freight",95,14,20);
    supply("Weigher's office",120,37,22);

    patrol(Hostile::FloodDog,21,67,3);
    patrol(Hostile::YardScout,8,57,3);
    patrol(Hostile::FloodDog,34,37,3);
    patrol(Hostile::Breaker,20,41,4);
    patrol(Hostile::YardScout,7,19,3);
    patrol(Hostile::FloodDog,30,28,3);
    patrol(Hostile::Breaker,24,16,4);
    patrol(Hostile::YardScout,55,25,4);
    patrol(Hostile::FloodDog,69,34,4);
    patrol(Hostile::Breaker,70,16,4);
    patrol(Hostile::YardScout,82,30,4);
    patrol(Hostile::FloodDog,56,43,3);
    patrol(Hostile::YardScout,64,56,4);
    patrol(Hostile::Breaker,85,58,4);
    patrol(Hostile::FloodDog,56,80,3);
    patrol(Hostile::YardScout,74,72,4);
    patrol(Hostile::FloodDog,77,84,4);
    patrol(Hostile::Breaker,92,76,4);
    patrol(Hostile::YardScout,96,57,4);
    patrol(Hostile::FloodDog,122,60,4);
    patrol(Hostile::YardScout,107,88,4);
    patrol(Hostile::FloodDog,98,41,4);
    patrol(Hostile::YardScout,99,15,4);
    patrol(Hostile::Breaker,119,30,5);
    patrol(Hostile::Weighmaster,111,24,5);
}
}
