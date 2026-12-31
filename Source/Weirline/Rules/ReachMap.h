#pragma once

#include <cmath>
#include <array>
#include <cstdint>
#include <vector>

namespace Weirline::Reach
{
struct Vec
{
    float x=0, y=0;
    Vec operator+(Vec b) const { return {x+b.x,y+b.y}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y}; }
    Vec operator*(float f) const { return {x*f,y*f}; }
    float dot(Vec b) const { return x*b.x+y*b.y; }
    float size() const { return std::sqrt(dot(*this)); }
    Vec unit() const { const float n=size(); return n>0.0001f ? (*this)*(1.f/n) : Vec{}; }
    bool operator==(const Vec&) const=default;
};
inline float distance(Vec a, Vec b) { return (a-b).size(); }
inline constexpr Vec Home{32,92};
inline constexpr Vec WestLock{42,92};
inline constexpr Vec Lift{121,30};
inline constexpr Vec Sump{187,32};
inline constexpr Vec Deep{267,32};
inline constexpr Vec Harbour{352,80};
inline constexpr Vec Refuge{450,80};
inline constexpr float CoastX=340;
inline constexpr int LittoralArt=300, AlpineArt=400;
inline constexpr float GlacierY=160;
inline constexpr Vec Alpine{13,GlacierY+96}, Summit{135,GlacierY+16};
inline constexpr Vec Well{74,GlacierY+61}, Mast{72,GlacierY+22};
inline constexpr Vec MarketOrigin{180,160},SouthQuay{193,242},Dispatch{292,238};
inline constexpr int MarketArt=800;
inline constexpr Vec DockOrigin{340,160}, DockEntry{388,230};
inline constexpr int DockArt=900;
inline constexpr int WestCradle=25, EastCrate=26, Chandler=27, RegulatorCradle=28;
enum class Bay : std::uint8_t { None, West, East };
inline constexpr float BaySide=28;
constexpr Vec bayCorner(Bay bay) { return {DockOrigin.x+(bay==Bay::West?8:60),DockOrigin.y+28}; }
constexpr Bay bayAt(Vec p)
{
    for(Bay bay:{Bay::West,Bay::East})
    {
        const auto corner=bayCorner(bay);
        if(p.x>=corner.x && p.x<=corner.x+BaySide && p.y>=corner.y && p.y<=corner.y+BaySide) return bay;
    }
    return Bay::None;
}
inline constexpr float Radius=.34f;
inline constexpr int Bank=200, Drawbridge=201, Bulkhead=202;

enum class Zone : std::uint8_t { Lowlands, Condenser, PressureVault, Headland, Glacier, Tollwater, Dock };
enum class Site : std::uint8_t
{
    Store, Workbench, Orders, Trader, Clinic, Mooring, Ladder, Cache, Beacon, Ferry, Engine, Survey, Stove, Source, MastHead, Pump, Socket
};
enum class Hostile : std::uint8_t { Forager, Rifle, Brute, Skitter, Warden, Smelter, Matron, Hound, Spear, Rockback, Lamplighter, Lynx, Hunter, Ox, Auger,
                                    FloodDog, YardScout, Breaker, Weighmaster, TowRat, TorchHand, HullGuard, Riveter };
constexpr bool boss(Hostile kind)
{
    return kind==Hostile::Matron || kind==Hostile::Lamplighter || kind==Hostile::Auger || kind==Hostile::Weighmaster || kind==Hostile::Riveter;
}
struct Station
{
    const char* name;
    Vec at;
    Site kind;
    int art;
    int group=0;
    Vec to{};
    Vec display{};

    Vec fixtureHalfSize() const
    {
        if(kind==Site::Cache && group>=WestCradle && group<=RegulatorCradle)
            return {group==EastCrate?1.14f:.93f,.75f};
        if(kind==Site::Pump) return {1.12f,.92f};
        if(kind==Site::Socket) return {1.32f,1.09f};
        return {};
    }
    Vec contact() const
    {
        const float depth=fixtureHalfSize().y;
        return depth>0 ? display+Vec{0,.17f-depth} : at;
    }
};
struct Obstacle
{
    Vec at;
    Vec half;
    int art;
    float width;
    bool sight;
};
constexpr float chargeRadius(Hostile kind)
{
    if(kind==Hostile::HullGuard) return 1.18f;
    if(kind==Hostile::TowRat) return .69f;
    if(kind==Hostile::Ox) return 1.05f;
    if(kind==Hostile::FloodDog) return .79f;
    if(kind==Hostile::Lynx || kind==Hostile::Hound) return .74f;
    return 0;
}
struct Nest { Vec at; Hostile type; int level; };
struct Sign { Vec at; const char* label; };
struct Fence { Vec low, high; };
constexpr Zone zone(Vec p)
{
    if(p.y>=140) return p.x<170?Zone::Glacier:p.x<324?Zone::Tollwater:Zone::Dock;
    return p.x<170?Zone::Lowlands:p.x<250?Zone::Condenser:p.x<332?Zone::PressureVault:Zone::Headland;
}
constexpr Fence extent(Zone z)
{
    if(z==Zone::Dock) return {DockOrigin,{436,240}};
    if(z==Zone::Glacier) return {{0,GlacierY},{144,GlacierY+112}};
    if(z==Zone::Tollwater) return {MarketOrigin,{308,256}};
    if(z==Zone::Headland) return {{340,0},{468,96}};
    if(z==Zone::Condenser) return {{180,0},{244,64}};
    if(z==Zone::PressureVault) return {{260,0},{324,64}};
    return {{0,0},{160,120}};
}
const char* district(Vec here);
bool sheltered(Vec p);

class Land
{
public:
    Land();
    std::vector<Station> sites;
    std::vector<Obstacle> walls;
    std::vector<Nest> spawns;
    std::vector<Sign> signs;
    std::array<int,3> isolators{};
    Vec entry(Vec at) const;
    bool open(Vec at, bool bridge=false) const;
    float ray(Vec from, Vec to, bool feet, bool bridge) const;
    bool visible(Vec a, Vec b) const { return zone(a)==zone(b) && ray(a,b,false,false)>=1.f; }
    bool sweep(Vec a,Vec b,bool bridge) const { return zone(a)==zone(b) && open(b,bridge) && ray(a,b,true,bridge)>=1.f; }
    Vec move(Vec a,Vec delta,bool bridge) const;
    std::vector<Vec> path(Vec from,Vec to,bool bridge) const;
private:
    void headland();
    void glacier();
    void tollwater();
    void dock();
};
}
