#include "ReachMap.h"

namespace Weirline::Reach
{
void Land::headland()
{
    auto coast=[](float x,float y){return Vec{x+CoastX,y};};
    auto water=[&](float x1,float y1,float x2,float y2)
    {
        walls.push_back({coast((x1+x2)/2,(y1+y2)/2),{(x2-x1)/2,(y2-y1)/2},Bank,0,false});
    };
    auto place=[&](int sprite,float x,float y,float width,float depth,float size,bool solid=true)
    {
        walls.push_back({coast(x,y-depth/2),{width/2,depth/2},LittoralArt+sprite,size,solid});
    };
    auto stop=[&](const char* title,Site kind,float x,float y,int sprite,int group=0)
    {
        const auto at=coast(x,y);
        sites.push_back({title,at,kind,LittoralArt+sprite,group,{},at});
    };
    auto box=[&](const char* title,float x,float y,int group){stop(title,Site::Cache,x,y,30,group);};
    auto patrol=[&](Hostile kind,float x,float y,int level){spawns.push_back({coast(x,y),kind,level});};
    for(auto marker:{Sign{{12,76},"KEEL YARD"},Sign{{26,49},"THE WHEALS"},Sign{{14,15},"GULL CAMP"},
                     Sign{{85,53},"TRAM SPUR"},Sign{{88,21},"THE OCULUS"},Sign{{110,17},"STORM TOWER"},
                     Sign{{110,76},"COVE NINE"},Sign{{77,76},"SHINGLE BANK"}})
        signs.push_back({marker.at+Vec{CoastX,0},marker.label});
    water(52,20,64,32);
    water(52,39,64,68);
    water(52,74,64,88);
    water(0,88,10.125f,96);
    water(13.875f,88,108.375f,96);
    water(111.625f,88,128,96);
    water(10.125f,93,13.875f,96);
    water(108.375f,92,111.625f,96);

    place(2,12,76,8,5,9.3f);
    place(9,5,81,3,1.7f,4.2f);
    place(3,24,85,8,4,10.2f);
    place(12,21,75,5,1.4f,6);
    place(23,9,87,1.1f,1.4f,3.8f);
    stop("Keel Yard mooring",Site::Mooring,12,86,45);
    stop("Net shed",Site::Trader,7,78,36);
    stop("Harbour orders",Site::Orders,17,78,33);
    box("Hold of the Dace",22,80,11);
    box("Salvage cart",42,73,4);
    place(10,38,72,5,3,6.6f);
    place(20,46,66,2.4f,1.4f,4.2f);
    place(14,32,63,3.1f,2,5);
    place(13,16,63,4.6f,1.8f,5.9f);
    place(1,21,51,5,4,9);
    place(8,33,58,5.5f,4,6.4f,false);
    place(8,17,55,4,2.7f,5,false);
    place(12,25,60,6,1.4f,7);
    place(16,6,48,3,2,4.4f);
    stop("Salt pan sounder",Site::Beacon,26,54,24,8);
    box("Mill cot",17,47,2);
    box("Drying racks",37,53,12);
    box("Sluice tenders",49,44,5);
    place(14,45,38,3,1.6f,4.5f);
    place(15,35,34,2,2,3.3f);
    place(16,28,33,4,2,5);
    place(7,14,16,6,4,7.8f);
    place(18,9,21,2.4f,2.5f,6.2f);
    place(19,23,10,3.4f,2,5);
    place(13,20,24,5.5f,1.5f,6.4f);
    place(21,36,17,2,1.2f,4);
    box("Cliff path crate",32,13,11);
    box("Watcher stores",14,18,8);
    box("Chalk sink",49,10,7);
    place(14,50,16,3,2,5);
    place(16,61,9,4,2,5.8f);
    place(21,72,18,2,1,4);

    place(4,88,16,9,5,11);
    place(11,74,24,4,2.2f,5);
    place(11,102,24,4,2.2f,5);
    place(12,94,34,6,1.5f,7);
    place(14,82,34,3,2,4.8f);
    place(0,110,18,6,5,11.4f);
    place(6,119,27,6,4,8);
    place(19,114,10,3,2,5);
    place(16,107,32,4,2,5.8f);
    stop("Storm tower receiver",Site::Beacon,110,21,26,10);
    stop("Observatory lens",Site::Engine,88,17.8f,46,1);
    box("Lens chamber",83,16,13);
    box("Tower footlocker",119,30,9);
    box("Foghorn battery",123,14,5);
    box("Gull watch",68,29,8);
    place(16,69,39,3,1.7f,4);
    place(11,78,47,3,2,4.4f);
    place(10,101,46,5.6f,2.5f,6.5f);
    place(6,85,53,7,5,8.5f);
    place(13,75,62,4,2,5.6f);
    place(10,92,63,5.5f,2.2f,6.2f);
    place(14,115,55,4,2.5f,6);
    place(12,85,70,6,1.8f,6.7f);
    stop("Tram line sounder",Site::Beacon,85,57,24,9);
    box("Switch house",91,54,1);
    box("East road cache",119,54,12);
    box("Mail truck",96,42,11);
    box("Water wreck",71,61,6);
    place(9,99,82,3,1.7f,4.2f);
    place(7,110,76,7,4.5f,8.2f);
    place(23,113,87,1,1,3.8f);
    place(3,80,86,7,3,9);
    place(19,94,76,2,1.5f,4);
    place(13,70,76,5,2,6);
    stop("Cove Nine launch",Site::Mooring,110,86,45);
    stop("Coast infirmary",Site::Clinic,105,79,34);
    stop("Pier exchange",Site::Trader,115,79,36);
    box("Flare locker",83,81,11);
    box("Pylon spares",96,69,4);
    box("Signal flags",120,72,0);

    patrol(Hostile::Hound,34,76,3);
    patrol(Hostile::Rockback,42,63,3);
    patrol(Hostile::Forager,24,66,3);
    patrol(Hostile::Spear,28,50,3);
    patrol(Hostile::Hound,39,47,3);
    patrol(Hostile::Rifle,41,38,3);
    patrol(Hostile::Rockback,10,36,3);
    patrol(Hostile::Hound,16,25,4);
    patrol(Hostile::Warden,31,14,4);
    patrol(Hostile::Spear,50,9,4);
    patrol(Hostile::Skitter,57,17,3);
    patrol(Hostile::Rockback,69,25,4);
    patrol(Hostile::Warden,77,11,4);
    patrol(Hostile::Hound,73,36,4);
    patrol(Hostile::Lamplighter,88,22,6);
    patrol(Hostile::Spear,110,25,4);
    patrol(Hostile::Rockback,120,14,4);
    patrol(Hostile::Skitter,120,37,4);
    patrol(Hostile::Spear,95,47,4);
    patrol(Hostile::Rockback,116,60,4);
    patrol(Hostile::Brute,84,59,3);
    patrol(Hostile::Rifle,73,64,3);
    patrol(Hostile::Hound,76,78,4);
    patrol(Hostile::Hound,96,79,3);
}
}
