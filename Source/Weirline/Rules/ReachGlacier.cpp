#include "ReachMap.h"
#include <array>

namespace Weirline::Reach
{
void Land::glacier()
{
    auto snow=[](float x,float y){return Vec{x,GlacierY+y};};
    auto fissure=[&](float x1,float y1,float x2,float y2)
    {
        walls.push_back({snow((x1+x2)/2,(y1+y2)/2),{(x2-x1)/2,(y2-y1)/2},Bank,0,false});
    };
    auto place=[&](int sprite,float x,float y,float width,float depth,float size,bool solid=true)
    {
        walls.push_back({snow(x,y-depth/2),{width/2,depth/2},AlpineArt+sprite,size,solid});
    };
    auto stop=[&](const char* title,Site kind,float x,float y,int sprite,int group=0)
    {
        const auto at=snow(x,y);
        sites.push_back({title,at,kind,AlpineArt+sprite,group,{},at});
    };
    auto box=[&](const char* title,float x,float y,int group){stop(title,Site::Cache,x,y,30,group);};
    auto patrol=[&](Hostile kind,float x,float y,int level){spawns.push_back({snow(x,y),kind,level});};
    for(auto marker:{Sign{{13,92},"STONE TRAM"},Sign{{16,52},"WEST BORE"},Sign{{23,11},"RIME CAMP"},
                     Sign{{72,16},"HIGH SIGNAL"},Sign{{74,55},"GLACIAL WELL"},Sign{{72,92},"OLD BATHS"},
                     Sign{{132,9},"SUMMIT LINE"},Sign{{122,26},"SPINDLE YARD"},Sign{{123,67},"EAST FORGE"},
                     Sign{{128,91},"BLUE DOME"}})
        signs.push_back({marker.at+Vec{0,GlacierY},marker.label});
    fissure(46,0,55,23);
    fissure(46,30,55,70);
    fissure(46,77,55,89);
    fissure(94,19,105,40);
    fissure(94,47,105,84);
    fissure(94,91,105,112);

    place(0,12,91,7,3,8.5f);
    place(7,4.7f,98,4,3,6.8f);
    place(11,21,92,4,2.4f,5.1f);
    stop("Stone Tram descent",Site::Mooring,10,101,1);
    stop("Ropeway exchange",Site::Trader,7,94,37);
    stop("Ropeway jobs",Site::Orders,17,93,42);
    stop("Rescue hut",Site::Clinic,20,96,39);
    box("Stoker's footlocker",26,96,14);
    place(13,25,90,4.6f,1.9f,5.1f);
    place(12,32,104,4,3,5);
    place(18,16,107,1.4f,1,6);
    place(2,38,95,5,2,6);
    box("Ice cutters' cache",41,101,15);
    place(3,14,57,9,4,11);
    place(41,7,61,6,3,8.4f);
    place(13,24,61,6,2,7);
    place(10,30,48,5,4,7);
    place(12,36,55,4,2,5);
    stop("Bore fire",Site::Stove,16,61,24,0);
    stop("Drift gauge",Site::Survey,11,45,46);
    box("West bore reserve",9,64,16);
    box("Sawmill's box",23,52,15);
    box("Hunter's steel case",36,45,17);
    box("Waiting room bench",42,70,14);
    place(9,24,14,5,3,7);
    place(10,14,18,6,3,8);
    place(11,31,20,6,3,7);
    place(8,38,17,3,2,6);
    place(13,23,27,5,2,6);
    stop("Camp fire",Site::Stove,24,19,24,1);
    box("Lookout's trunk",13,23,18);
    box("Hunter's stash",29,14,17);
    box("Frostbite kit",7,8,14);
    place(8,70,17,6,3,8);
    place(9,87,14,4,3,7);
    place(12,60,30,4,3,5);
    place(15,77,31,4,2,5);
    place(2,86,26,6,2,7);
    stop("High Signal array",Site::MastHead,72,22,28);
    stop("Signal fire",Site::Stove,81,18,24,2);
    box("Signal relay",65,15,16);
    box("Topside lab",86,19,15);
    place(4,74,56,6,3,10);
    place(2,65,58,8,2,8);
    place(12,84,66,4,3,5);
    place(14,79,47,2,2,4.8f);
    place(15,61,48,5,3,6);
    place(12,67,70,3,2,4);
    stop("Glacial well",Site::Source,74,61,26);
    stop("Hothouse fire",Site::Stove,66,62,24,3);
    stop("Ice pressure",Site::Survey,84,52,46);
    box("Meltwater stores",61,60,14);
    box("Pipewright's case",81,60,16);
    box("Crystallizer",73,71,18);
    place(7,70,95,8,4,10);
    place(2,83,98,7,3,8);
    place(15,57,105,4,2,6);
    place(14,88,84,2,2,4.9f);
    stop("Bath house fire",Site::Stove,71,101,24,4);
    box("Bath house locker",63,97,15);
    box("Mineral spring",81,101,18);
    place(0,134,11,7,4,9);
    place(11,141,16,3,2,4);
    stop("Summit tram",Site::Mooring,135,13,1);
    stop("Summit clinic",Site::Clinic,140,19,39);
    place(6,123,24,9,4,11);
    place(2,118,39,6,1.8f,7);
    place(12,111,30,4,3,5);
    place(15,133,36,4,3,5);
    place(14,119,17,2,2,4.3f);
    stop("Drill spindle",Site::Engine,123,31,4,2);
    box("Refrigerated cell",127,27,19);
    box("Survey tent",113,9,15);
    place(6,122,69,10,4,12);
    place(8,111,60,4,1.9f,7);
    place(2,124,80,5,2,7);
    place(12,135,72,4,3,5);
    place(10,134,60,7,4,8);
    stop("Casting fire",Site::Stove,122,73,24,5);
    box("Annealing tank",129,70,16);
    box("Spark arrestor",110,63,18);
    box("Smuggler's pit",138,57,17);
    place(4,128,92,8,3,10);
    place(41,115,98,6,3,8);
    place(12,137,104,4,2,5);
    stop("Starlight gauge",Site::Survey,128,97,46);
    box("Stargazer's tools",120,96,15);
    box("Observatory reserve",134,99,14);

    for(Vec v:std::array<Vec,24>{{{5,82},{11,78},{26,74},{37,83},{42,59},{5,40},{18,35},{35,35},
          {6,25},{40,6},{59,9},{89,37},{88,58},{58,83},{80,87},{92,108},
          {111,18},{138,31},{123,53},{113,79},{137,89},{110,105},{38,108},{31,66}}})
        place(int(v.x)%4+16,v.x,v.y,1.5f,1,5.6f);
    for(Vec v:std::array<Vec,14>{{{16,73},{37,67},{31,26},{89,73},{61,41},{69,36},{57,59},
                                  {34,82},{56,90},{107,49},{113,45},{137,80},{121,87},{67,106}}})
        place(int(v.x)%2+14,v.x,v.y,2.6f,1.5f,4.4f);

    patrol(Hostile::Lynx,34,91,3);
    patrol(Hostile::Hunter,13,71,4);
    patrol(Hostile::Ox,28,69,3);
    patrol(Hostile::Lynx,21,42,4);
    patrol(Hostile::Hunter,34,51,3);
    patrol(Hostile::Ox,20,24,4);
    patrol(Hostile::Lynx,12,12,3);
    patrol(Hostile::Hunter,38,31,4);
    patrol(Hostile::Lynx,41,77,3);
    patrol(Hostile::Ox,56,21,4);
    patrol(Hostile::Hunter,74,10,5);
    patrol(Hostile::Ox,87,30,4);
    patrol(Hostile::Lynx,65,39,4);
    patrol(Hostile::Hunter,60,63,3);
    patrol(Hostile::Lynx,80,65,4);
    patrol(Hostile::Ox,79,74,4);
    patrol(Hostile::Hunter,82,91,4);
    patrol(Hostile::Lynx,65,102,4);
    patrol(Hostile::Hunter,110,23,4);
    patrol(Hostile::Lynx,116,34,4);
    patrol(Hostile::Auger,125,35,5);
    patrol(Hostile::Ox,116,53,4);
    patrol(Hostile::Lynx,136,50,5);
    patrol(Hostile::Hunter,127,75,5);
    patrol(Hostile::Ox,109,91,5);
    patrol(Hostile::Hunter,122,102,4);
    patrol(Hostile::Lynx,134,95,4);
}
}
