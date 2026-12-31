#pragma once

#include "ReachMap.h"
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>

namespace Weirline::Reach
{
enum Item : int
{
    Cable, Scrap, Cloth, Copper, Spirit, Coal, Cog, Cell,
    Ceramic, Bearing, Resin, Lens, Valve, Coolant, Core, Chip,
    Wrap, Trauma, RifleAmmo, Shells, HeavyAmmo, Armor, Pack, Tools,
    Carbine, Automatic, Scattergun, Longshot, Silencer, Magazine, Scope, Stock,
    Winch, Radio, Still, Bench, Cot, Locker, Furnace, Dynamo,
    Ticket, Token, Compass, Lantern, Stew, Fish, Flask, Key,
    Helm, TideBook, Gauge, Helix, Kelp, Tonic, Gimbal, Flare,
    Coat, Broth, IceAxe, Battery, Quartz, Insulator, Lining, Heater,
    FreightSeal, Fuse, Spool, Salt, Pitch, Boots, Rattle, Ration,
    Cam, Spindle, Regulator, Cork, Grease, Gaiters, Oiler, Sling, Goods
};
struct Good
{
    const char* name;
    int grams;
    int price;
    const char* use;
    int stack=6;
};
const Good& good(int id);
struct Part { int kind=0, amount=0; };
struct Recipe
{
    int product;
    Part one, two;
    int requiresKit=-1;
    int quantity=1;
};
struct Job
{
    const char* title;
    const char* hint;
    Part delivery;
    int reward;
    Part bonus;
};
std::span<const Recipe> plans();
std::span<const Job> jobs();
const Recipe* plan(int product);
constexpr bool kit(int id) { return id>=Armor && id<=Dynamo; }
constexpr bool onShelf(int id)
{
    return id==Scrap || id==Cloth || id==Wrap || id==Trauma || id==Cable || id==Fish || id==Flask ||
           id==RifleAmmo || id==Shells || id==HeavyAmmo || id==Spirit || id==Resin || id==Coal;
}
using Pile=std::array<int,Goods>;
constexpr std::uint64_t bit(int id) { return id>=0 && id<64 ? std::uint64_t(1)<<id : 0; }

struct Locations
{
    static constexpr int limit=255;
    std::array<std::uint64_t,4> segments{};
    bool test(int index) const
    {
        return index>=0 && index<limit && (segments[index/64]&bit(index%64));
    }
    void mark(int index)
    {
        if(index>=0 && index<limit) segments[index/64]|=bit(index%64);
    }
    bool extended() const { return (segments[1]|segments[2]|segments[3])!=0; }
    bool operator==(const Locations&) const=default;
};

enum class Skill : std::uint8_t { Wayfinding, Triage, Portage, Locksmith, BoatDrill, SteadyHands, Count };
inline constexpr int FieldCount=25;
inline constexpr int LiftJob=26;
struct DockRig
{
    Bay drained=Bay::None;
    std::array<bool,2> fitted{};
    std::array<bool,3> bankedAtDawn{};
    bool assembled() const { return fitted[0] && fitted[1]; }
    bool wet(Vec at) const { const auto b=bayAt(at); return b!=Bay::None && b!=drained; }
    bool operator==(const DockRig&) const=default;
};
inline constexpr int RecordLimit=16384;
struct Camp
{
    int revision=0, coins=24, day=1, renown=0;
    int deliveries=0, downs=0;
    std::uint64_t built=bit(Carbine);
    std::uint64_t accepted=0, finished=0, signal=0;
    std::uint64_t paid=0, skills=0;
    bool trained(Skill id) const { return (skills&bit(int(id)))!=0; }
    DockRig rig;
    Locations visited{}, cleared{};
    std::map<int,Pile> partial;
    Pile stock{};
    std::array<int,Dynamo-Armor+1> makers{};
    bool has(int id) const { return kit(id) && (built&bit(id)); }
    bool done(int id) const { return (finished&bit(id))!=0; }
    bool dispatchOpen() const { return done(18) && done(22); }
    bool reserved(int item) const
    {
        if(item<Cam || item>Regulator) return false;
        const int offset=item-Cam;
        const bool installed=item==Regulator?done(LiftJob):rig.fitted[offset];
        return installed || stock[item] || rig.bankedAtDawn[offset];
    }
    float liftSeconds() const { return (trained(Skill::BoatDrill)?2.f:2.7f)-(done(LiftJob)?.8f:0.f); }
    bool signedUp(int id) const { return (accepted&bit(id))!=0; }
    int room() const { return has(Locker)?9999:240; }
    bool operator==(const Camp&) const=default;
};
std::string pack(const Camp& src);
std::optional<Camp> unpack(const std::string& data);

struct Bag
{
    Pile count{};
    int weight() const;
    int slots() const;
    int capacity(const Camp& c) const { return (c.has(Pack)?18000:9500)+(c.trained(Skill::Portage)?2500:0); }
    int pockets(const Camp& c) const { return (c.has(Pack)?15:9)+(c.trained(Skill::Portage)?2:0); }
    bool put(int item,int qty,const Camp& c);
    bool empty() const { return count==Pile{}; }
    bool operator==(const Bag&) const=default;
};
class Register
{
public:
    virtual bool write(const Camp& next)=0;
    virtual ~Register()=default;
};
enum class Deal : std::uint8_t { Bank, Make, Accept, Submit, Buy, Sell, Withdraw, PackStack, Rest, Switch, Restart, SignalRescue, Link, ReleaseCell, Drain, FitPart };
enum class Result : std::uint8_t { Good, Known, Short, Space, Money, Locked, Stale, Invalid, Offline };
struct Request
{
    int seen;
    Deal action;
    int id;
    int actor;
};
Result transact(Camp& camp,Bag& bag,Register& ledger,Request r);
const char* report(Result r);
}
