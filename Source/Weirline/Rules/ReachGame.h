#pragma once

#include "ReachEconomy.h"
#include "ReachMap.h"

namespace Weirline::Reach
{
inline constexpr float Tick=1.f/30;
inline constexpr int CrewSize=4;
inline constexpr float Interact=2.3f;
enum class Page : std::uint8_t { Field, Bag, Chart, Loot, Store, Bench, Orders, Stall, Clinic, Travel, Guide };
enum class Button : std::uint8_t
{
    Use, Close, Bag, Map, Guide, TakeAll, Take, Drop, Consume, Treat, Reload, Melee,
    Bank, Rest, Make, Accept, Submit, Buy, Sell, Withdraw, PackStack, Equip, Heal, Travel, Recall, Outfit, CollectField, Train,
    Rally, SetDown, Attach, Detach, LoadKit, Lift
};
enum class Task : std::uint8_t { Free, Open, Extract, Descend, Revive, Return, Dress, Signal, Restart, Rescue, Survey, Stoke, Prime, Link, Divert, Fit };
enum class Cue : std::uint8_t { Shot, Burst, Blast, Enemy, Hit, Fall, Alert, Lift, Trade, Collect, Reload, Aid, Step, Swing, Fracture, Steam, Ignite, Clatter, Arc, Weight };
constexpr int cueFrames(Cue cue) { return cue==Cue::Clatter?42:12; }
struct Input
{
    Vec move{}, aim{};
    bool sprint=false, fire=false, focus=false;
};
struct Weapon
{
    int ammo, capacity, start, pellets;
    float damage, range, spread, cycle, reload;
};
struct Species
{
    const char* name;
    float hp, speed, reach, damage, warn, interval, detect;
    bool ranged;
};
const Weapon& weapon(int id);
const Species& species(Hostile id);
inline float maxHealth(const Nest& nest)
{
    return species(nest.type).hp*(1.f+.15f*(nest.level-1));
}
int magazine(const Camp& camp,int id);
inline float reloadSeconds(const Camp& camp,int id)
{
    return weapon(id).reload*(camp.has(Tools)?.74f:1.f)*(camp.trained(Skill::SteadyHands)?.85f:1.f);
}
int cacheSupply(int group,int item);
const char* activity(Task task);
const char* weather(int day);
float sunlight(int frame,int day);
inline constexpr const char* Outfits[]={"Ranger","Salvage diver","Winter guide","Storm keeper"};
inline constexpr int Wardrobe=int(std::size(Outfits));
struct Runner
{
    bool here=false, moving=false, sprint=false, focus=false;
    Vec at=Home, aim{1,0};
    float hp=100, vest=0, stamina=100, water=100, warmth=100, bleeding=0, fallen=0;
    float reload=0, cooldown=0, recovery=0, hurt=0, confirmed=0, stride=0, invulnerable=0;
    int gun=Carbine, clip=0, reserve=0, dressings=0, kills=0, outfit=0;
    std::uint16_t removed=0;
    int visibleParts=-1;
    Bag bag{};
    Page panel=Page::Field;
    Task task=Task::Free;
    float remaining=0, duration=0;
    int site=-1, target=-1, clinic=-1, rescuer=-1;
    Pile contents{};
    std::string note;
    float noteTime=0;
    void message(const std::string& text,float time=3.0f);
};
constexpr int fittingBit(int gun,int part)
{
    return gun<Carbine || gun>Longshot || part<Silencer || part>Stock?0:1<<((gun-Carbine)*4+part-Silencer);
}
int fittingMask(const Camp& camp,const Runner& p,int gun);
inline bool fitted(const Camp& camp,const Runner& p,int part)
{
    return camp.has(part) && !(p.removed & fittingBit(p.gun,part));
}
int capacity(const Camp& camp,const Runner& p,int gun);
int fieldReserve(const Camp& camp,const Runner& p);
enum class Stance : std::uint8_t { Roam, Listen, Chase, Windup, Recover, Dead };
struct Foe
{
    Vec at{}, aim{1,0}, destination{}, marked{};
    float hp=0, memory=0, wait=0, hurt=0, stride=0;
    Stance stance=Stance::Dead;
    int target=-1;
    bool moving=false;

    void windUp(Vec point,float delay)
    {
        marked=point;
        aim=(marked-at).unit();
        stance=Stance::Windup;
        wait=delay;
    }
};
struct Blast
{
    std::array<Vec,5> centers{};
    int count=0;
    float radius=0;
    bool hits(Vec p) const;
};
Blast blast(Hostile kind,const Foe& foe);

struct Squall
{
    static constexpr float interval=16, width=4;
    int warning=0, pulse=-1;
    float first=0;
    bool exposed(Vec p) const;
};
Squall squall(int time);

struct Pickup
{
    Vec at{};
    Bag load{};
    int owner=-1;
    bool sealed=false;
    int carrier=-1;
    bool active() const { return sealed || !load.empty(); }
};
struct Effect
{
    int born=0;
    Cue kind{};
    Vec from{},to{};
    int source=-1;
};
struct Heat
{
    static constexpr int burn=30*90, pump=30*17, assisted=30*26;
    std::array<int,6> fires{};
    int pressure=0;
    bool warm(const Land& land,Vec p) const;
    void tick();
};
bool whiteout(int time);
struct State
{
    Heat heat{};
    Camp camp{};
    std::array<Runner,CrewSize> crew{};
    std::vector<Foe> threats;
    std::vector<Pickup> drops;
    std::vector<Effect> effects;
    int frame=0, time=0;
    bool crewCheckPending=false;
};
int closest(const Land& land,Vec p);
struct SiteAction
{
    const char* label;
    const char* blocked=nullptr;
};
SiteAction actionAt(const Land& land,const State& state,int who,int site);
int patient(const State& state,const Land& land,int id);
int carriedBy(const State& state,int who);
int wounded(const State& state,int who);
Vec location(const State& state,const Pickup& pack);
enum class UseKind { None, Revive, Recover, Operate, MakeSpace };
struct FieldUse
{
    UseKind kind;
    int index=-1;
};
FieldUse fieldUse(const Land& land,const State& state,int who);
int rescuePoint(const Land& land,const Runner& p);
bool readyForShift(const Runner& runner);
bool checkCrew(const State& state,int who);
int openRescues(const State& state);
bool near(const Land& land,Vec from,Vec to);
bool lamplighterAlive(const Land& land,const State& state);
bool matronAlive(const Land& land,const State& state);
bool augerAlive(const Land& land,const State& state);
bool weigherAlive(const Land& land,const Camp& camp);
bool riveterAlive(const Land& land,const Camp& camp);
Vec pressTarget(const Land& land,const State& state,Vec from);
SiteAction pumpAction(const State& state,int who,Bay target);
SiteAction socketAction(const Land& land,const State& state,int who,int socket);
struct Rail
{
    Vec at,half;
    int lead;
    bool contains(Vec p) const;
    int untilPulse(int time) const;
};
inline constexpr Rail Rails[]={
    {{224,215},{4,3.8f},0},{{251,226},{6,2},63},{{272,189},{3.5f,6},93}
};
bool liveRail(const Land& land,const Camp& camp,int rail);
int liveCount(const Land& land,const Camp& camp);
bool unlocked(const Camp& camp,int destination);
int nearestLanding(const Camp& camp,Vec target);
Vec landing(int destination);
const char* landingName(int destination);

class Game
{
public:
    Game(Register& save,const Camp& start);
    Land land;
    State state;
    int join();
    void leave(int id);
    void input(int id,Input in);
    bool act(int id,Button key,int arg=0,int revision=-1);
    void tick();
private:
    struct Order
    {
        Input in{};
        int age=0;
        bool exhausted=false, restored=false;
    };
    Register& save;
    std::array<Order,CrewSize> orders{};
    std::vector<Pile> caches;
    std::vector<Vec> paths;
    std::uint32_t dice=81677;
    float random();
    bool valid(int id) const;
    void restore(Runner& p);
    void populate();
    void populateRegion(Zone territory);
    void close(Runner& p);
    void effect(Cue what,Vec at,Vec to,int who);
    void drop(const Bag& bag,Vec at,int owner,bool sealed=false);
    bool setDown(int id);
    bool lift(int id);
    bool landCrew(int id,Deal op);
    bool retrieve(int id,int index);
    bool fit(int id,Button key,int arg);
    void evacuate(int id);
    bool use(int id);
    bool begin(Runner& p,Task task,int index,float seconds);
    void finish(int id);
    bool claim(int id,int item);
    void refresh(int index);
    bool spend(int id,Deal op,int item,int revision);
    bool store(Camp next);
    bool consume(int id,int item);
    void advance(int id);
    void temperature(int id);
    void strike(int id,bool melee);
    void noise(Vec from,float radius);
    void harm(int id,float damage,bool bleed);
    void defeat(int index,int by);
    void pursue(int index);
    void moveFoe(int index,Vec goal,float speed);
};
}
