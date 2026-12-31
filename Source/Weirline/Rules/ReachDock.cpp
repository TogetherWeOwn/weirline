#include "ReachMap.h"

namespace Weirline::Reach
{
void Land::dock()
{
    auto point=[](float x,float y){return DockOrigin+Vec{x,y};};
    auto cover=[&](int art,float x,float y,float width,float depth,bool sight=true)
    {
        walls.push_back({point(x,y),{width*.5f,depth*.5f},art,width,sight});
    };
    auto stop=[&](const char* title,Site kind,float x,float y,int art,int group=0,Vec to=Vec{})
    {
        const auto at=point(x,y);
        sites.push_back({title,at,kind,art,group,to,at});
        auto& station=sites.back();
        const Vec half=station.fixtureHalfSize();
        if(half.x>0)
        {
            station.at.y+=1.f;
            walls.push_back({station.contact(),half,-1,0,false});
        }
    };
    auto supply=[&](const char* name,float x,float y,int type=Chandler){stop(name,Site::Cache,x,y,24,type);};
    auto patrol=[&](Hostile kind,float x,float y,int level){spawns.push_back({point(x,y),kind,level});};
    for(auto marker:{Sign{{48,73},"LATCH GATE"},Sign{{48,48},"PUMP SPINE"},Sign{{20,44},"WEST BAY"},
                     Sign{{77,44},"EAST BAY"},Sign{{17,13},"OLD WAYS"},Sign{{81,13},"CHAIN YARD"},Sign{{48,12},"RIVET PRESS"}})
        signs.push_back({marker.at+DockOrigin,marker.label});

    const Vec passage{298,234};
    sites.push_back({"Dock passage",passage,Site::Ladder,20,2,DockEntry,passage});
    stop("East Dispatch steps",Site::Ladder,43,70,20,3,Dispatch);
    stop("Latch hoist",Site::Mooring,53,70,34);
    stop("Gate locker",Site::Store,48,66,39);
    stop("Fitters' bench",Site::Workbench,53,66,35);
    stop("Dock contracts",Site::Orders,43,66,36);
    cover(902,39,75,10,5);
    cover(902,54,76,11,4);
    cover(905,33,66,3,12);
    cover(903,62,70,4,7);
    cover(904,41,61,3,2,false);
    cover(907,58,61,4,3);
    cover(901,22,68,7,6);
    cover(900,9,65,11,4);
    cover(904,12,74,4,2,false);
    cover(902,76,72,12,7);
    cover(903,71,62,3,4);
    cover(905,88,67,3,13);
    supply("Gasket box",27,61);
    supply("Sail loft",7,71);
    supply("Diver's crate",78,65);
    supply("Hook tender",91,74);

    stop("West drain",Site::Pump,43,44,DockArt,int(Bay::West));
    stop("East drain",Site::Pump,53,44,DockArt,int(Bay::East));
    cover(901,48,39,6,5);
    cover(905,38,34,2,10);
    cover(905,58,51,2,9);
    cover(904,48,55,4,2,false);
    cover(907,54,31,3,4);
    cover(903,42,26,4,2);
    cover(900,15,34,12,4);
    cover(904,10,42,2,3,false);
    cover(903,30,39,4,3);
    cover(900,24,51,11,4);
    cover(907,7,53,4,3);
    cover(905,4,31,2,13);
    supply("West cam cradle",19,42,WestCradle);
    supply("Draught board",32,30);
    supply("Shore locker",10,48);
    cover(900,68,37,4,12);
    cover(907,84,33,4,3);
    cover(904,78,49,4,2,false);
    cover(900,87,51,4,9);
    cover(903,65,53,4,2);
    cover(905,92,37,2,14);
    supply("East spindle crate",77,42,EastCrate);
    supply("Oiler's case",72,31);
    supply("Line spool",83,54);

    cover(901,14,9,8,7);
    cover(900,22,21,17,5);
    cover(903,7,17,3,4);
    cover(905,29,9,2,12);
    cover(904,35,17,4,2,false);
    cover(902,75,9,12,6);
    cover(907,90,12,5,4);
    cover(905,66,18,3,10);
    cover(901,80,22,7,5);
    cover(903,90,24,4,3);
    supply("Slipway coffer",21,13);
    supply("Crane operator",73,17);
    supply("Chain bin",86,18);
    cover(906,48,3,12,4);
    cover(901,37,7,5,6);
    cover(904,58,15,4,2,false);
    cover(905,53,24,7,2);
    stop("Cam socket",Site::Socket,44,9,DockArt+2,0);
    stop("Spindle socket",Site::Socket,52,9,DockArt+4,1);
    supply("Regulator cradle",48,6,RegulatorCradle);
    stop("Crane hoist",Site::Mooring,61,10,34);

    patrol(Hostile::TowRat,40,56,4);
    patrol(Hostile::TowRat,19,59,4);
    patrol(Hostile::TorchHand,28,72,4);
    patrol(Hostile::HullGuard,66,66,5);
    patrol(Hostile::TowRat,83,60,4);
    patrol(Hostile::TorchHand,54,49,4);
    patrol(Hostile::HullGuard,25,42,5);
    patrol(Hostile::TorchHand,14,48,4);
    patrol(Hostile::TowRat,23,29,4);
    patrol(Hostile::TowRat,62,43,4);
    patrol(Hostile::HullGuard,75,36,5);
    patrol(Hostile::TorchHand,83,46,5);
    patrol(Hostile::TorchHand,42,33,5);
    patrol(Hostile::TowRat,58,25,4);
    patrol(Hostile::HullGuard,19,15,5);
    patrol(Hostile::TorchHand,28,24,4);
    patrol(Hostile::HullGuard,82,16,5);
    patrol(Hostile::TowRat,71,22,4);
    patrol(Hostile::Riveter,48,16,6);
}
}
