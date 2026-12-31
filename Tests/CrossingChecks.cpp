#include "Crossing.h"

#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace Weirline;
using namespace Weirline::Crossing;

namespace
{
void Require(bool Good, const char* What)
{
    if (!Good)
    {
        std::cerr << "FAIL " << What << '\n';
        std::exit(1);
    }
}

void Angles()
{
    const Point Lane{-390,-90};
    const Point Shelter{-390,-532};
    Require(!Exposed(Depot) && Exposed(Lane) && !Exposed(Shelter), "read the two approaches");
    Require(!Sight(Lane, Lane, Lookout), "zero aim");
    Require(!Sight({1900,0}, Lookout, Lookout), "sender off the map");
    Require(!Sight(Lane, {std::numeric_limits<int>::max(),0}, Lookout), "bad aim");
    Require(!Sight(Lane, Lookout, Point{2000,0}), "target off map");
    const auto Clear = Sight(Lane, Lookout, Lookout);
    Require(Clear && Clear->On == Contact::Coat && !Clear->Blocked, "clear shot");
    const auto Bags = Sight(Shelter, Lookout, Lookout);
    Require(Bags && Bags->Blocked && Bags->On == Contact::Silt && Bags->End.Y < -305, "bank blocks");
    Require(BankAt({0,0}) == Bank::Unknown, "open lane is not cover");
    for (const int North : {-459, 0, 459})
    {
        for (const int East : {-530, -90})
        {
            const auto Stop = Sight({North, East}, {North, -375}, {});
            const auto Expected = North < 0 ? Bank::Stores : North > 0 ? Bank::Pipes : Bank::Sandbags;
            Require(Stop && Stop->Blocked && Stop->On == Contact::Silt && BankAt(Stop->End) == Expected,
                    "identify west cover from either side");
        }
    }
    const auto Relay = Sight({250, 760}, {250, 13}, Lookout);
    Require(Relay && Relay->Blocked && Relay->On == Contact::Steel && Relay->End.Y > 500, "first steel contact");
    const auto Passage = Sight({-385,531}, {0,531}, Point{0,531});
    Require(Passage && Passage->On == Contact::Coat && !Passage->Blocked, "clear oil tank passage");
    const auto Tank = Sight({-155,385}, {-155,725}, Point{-155,725});
    Require(Tank && Tank->Blocked && Tank->On == Contact::Steel && Tank->End.Y == 571, "solid oil tank");
    const auto Shed = Sight({-920,0}, {-920,623}, Lookout);
    Require(Shed && Shed->Blocked && Shed->On == Contact::Wood && Shed->End.Y < 410, "shed blocks");
    const auto Off = Sight({1000,-600}, {1000,-750}, Lookout);
    Require(Off && !Off->Blocked && Off->On == Contact::Water && Off->End.Y == -920, "open water");
    const auto Short = Sight({-900,-80},{700,-80},Lookout);
    Require(Short && !Short->Blocked && Short->On == Contact::Silt, "wide shot stops at range");
    Require(Sight({0,0},{-180,0},Lookout)->On != Contact::Coat, "no backward hits");
    const Point First{-230,-90};
    Require(Sight(Lane,{40,-90},First)->On==Contact::Coat, "target before further cover");
    for (int X=-1300; X<=1000; X+=37)
    {
        for (int Y=-850; Y<=850; Y+=31)
        {
            const Point P{X,Y};
            const auto To = Sight(P,Lookout,Lookout);
            const auto From = Sight(Lookout,P,P);
            Require(To && From && InYard(To->End) && InYard(From->End), "contacts stay in yard");
            if (Exposed(P)) Require(!To->Blocked && !From->Blocked, "cover works both ways");
        }
    }
}

void Cycle()
{
    for (double After : {0., .03, .124, .126, .314, .315, .410})
    {
        Carbine Early;
        Require(Early.Trigger(1,false,false)==Answer::Shot, "start recovery");
        Require(Early.Trigger(1+After,false,true)==Answer::Reload, "one press after a shot starts a change");
        const double Ready = 1 + (After < .315 ? .315 : After) + ChangeSeconds;
        Require(Early.Trigger(1+After+.01,false,true)==Answer::Wait, "no second change");
        Require(!Early.CanLift(Ready-.001) && Early.Trigger(Ready-.001,false,false)==Answer::Wait &&
            Early.Count()==Capacity-1, "preserve recovery and full change time");
        Require(Early.Trigger(Ready+.001,false,false)==Answer::Shot && Early.Count()==Capacity-1,
            "one press fills the magazine before the next shot");
    }
    Carbine Interrupted;
    Require(Interrupted.Trigger(0,false,false)==Answer::Shot &&
        Interrupted.Trigger(.015,true,true)==Answer::Hands && !Interrupted.Loading(), "no change with a load");
    Require(Interrupted.Trigger(.03,false,true)==Answer::Reload, "start early change");
    Interrupted.Stagger(.24);
    Require(Interrupted.Trigger(.4,false,true)==Answer::Wait, "stagger blocks a fresh change");
    Interrupted.Advance(3.);
    Require(!Interrupted.Loading() && Interrupted.Count()==Capacity-1, "interrupted change stays cancelled");
    Carbine Rifle;
    Require(Rifle.Trigger(0,true,false)==Answer::Hands && Rifle.Count()==5, "motor needs both hands");
    Require(Rifle.Trigger(.5,false,true)==Answer::Full, "no reload at capacity");
    for (int I=0; I<Capacity; ++I)
    {
        const double Now = 1. + I*.4;
        Require(Rifle.Trigger(Now,false,false)==Answer::Shot, "fire at cadence");
        Require(Rifle.Trigger(Now+.03,false,false)==Answer::Wait, "no extra round");
    }
    Require(Rifle.Count()==0 && Rifle.Trigger(3.1,false,false)==Answer::Empty,"empty report");
    Require(Rifle.Trigger(3.5,false,true)==Answer::Reload && !Rifle.CanLift(3.6), "start reload");
    Require(Rifle.Trigger(4.7,false,false)==Answer::Wait && Rifle.Count()==0, "cannot fire during change");
    Rifle.Stagger(4.75);
    Rifle.Advance(4.93);
    Require(!Rifle.CanLift(4.93) && Rifle.Count()==0 && !Rifle.Loading(), "hit cancels change");
    Require(Rifle.Trigger(6,false,true)==Answer::Reload, "restart interrupted reload");
    Rifle.Advance(7.31);
    Require(Rifle.CanLift(7.31) && Rifle.Count()==Capacity, "reload completed");
    Require(Rifle.Trigger(7.32,false,false)==Answer::Shot && Rifle.Count()==4, "first new round");
}

void ShortKit()
{
    Carbine Rifle;
    Require(Rifle.SwitchKit() && Rifle.Count() == 3, "take a short magazine");
    Require(Rifle.SwitchKit() && Rifle.Count() == 5, "undo before departure");
    Require(Rifle.SwitchKit() && Rifle.Trigger(1.,false,false) == Answer::Shot, "first compact round");
    Require(!Rifle.SwitchKit() && Rifle.Count() == 2, "switch cannot supply free rounds");
    Require(Rifle.Trigger(1.19,false,false) == Answer::Wait, "respect compact cadence");
    Require(Rifle.Trigger(1.21,false,false) == Answer::Shot, "fast second shot");
    Require(Rifle.Trigger(1.42,false,false) == Answer::Shot, "last round");
    Require(Rifle.Trigger(1.63,false,false) == Answer::Empty, "short kit runs dry first");
    Require(Rifle.Trigger(1.88,false,true) == Answer::Reload, "reload short magazine");
    Require(!Rifle.SwitchKit() && !Rifle.CanLift(2.67), "no shortening an active reload");
    Rifle.Advance(2.69);
    Require(Rifle.Count() == 3 && !Rifle.SwitchKit(), "reloading preserves kit and lock");
    Require(Rifle.Trigger(3.,false,false) == Answer::Shot, "fire after reload");
    Require(Rifle.Trigger(3.1,false,true) == Answer::Reload, "queue short reload");
    Rifle.Stagger(3.4);
    Rifle.Advance(5.);
    Require(Rifle.Count() == 2, "interrupted reload cannot create ammunition");
}

void FieldCare()
{
    FirstAid Untreated;
    Untreated.Hit();
    Untreated.Hit();
    Require(Untreated.Injured() && !Untreated.HasWrap(), "two untreated hits require depot care");
    Require(Untreated.Treat({0,0},false) == Treatment::Return, "no field treatment after two hits");
    Require(Untreated.Treat(Depot,false) == Treatment::Supplied, "recover from repeated hits");
    Untreated.Hit();
    Require(Untreated.Treat({0,0},false) == Treatment::Dressed, "depot restored the dressing");

    FirstAid Kit;
    Require(!Kit.Injured() && Kit.HasWrap(), "start with a field dressing");
    Require(Kit.Treat({0,0},false) == Treatment::Healthy, "do not waste a dressing");
    Kit.Hit();
    Require(Kit.Injured() && Kit.HasWrap(), "unprotected hit blocks sprint");
    Require(Kit.Treat({0,0},true) == Treatment::Hands, "set down cargo first");
    Require(Kit.Injured() && Kit.HasWrap(), "refused use preserves dressing");
    Require(Kit.Treat({0,0},false) == Treatment::Dressed, "apply wrap in field");
    Require(!Kit.Injured() && !Kit.HasWrap(), "sprint again after dressing");
    Require(Kit.Treat({0,0},false) == Treatment::Healthy, "repeat input is harmless");
    Kit.Hit();
    Kit.Hit();
    Require(Kit.Treat({Depot.X+ReachCm+1,0},false) == Treatment::Return, "stay hurt outside depot");
    Require(Kit.Injured() && !Kit.HasWrap(), "a second injury needs depot care");
    Require(Kit.Treat(Depot,true) == Treatment::Hands, "no treatment while carrying at depot");
    Require(Kit.Treat({Depot.X+ReachCm,0},false) == Treatment::Supplied, "depot treats at edge");
    Require(!Kit.Injured() && Kit.HasWrap(), "depot replenishes field dressing");
    Kit.Hit();
    Require(Kit.Treat(Depot,false) == Treatment::Supplied && Kit.HasWrap(), "use depot stock first");
}

void Returns()
{
    Sentry Watch;
    std::array<Traveler,2> Team{{{{28},{-430,-540}},{{41},{-390,-90}}}};
    Require(!Watch.Advance(.1,Team) && Watch.Foreshadow() && Watch.Foreshadow()->Who==Player{41},
        "warn visible traveler");
    const auto Due=Watch.Foreshadow()->FireAt;
    Team[1].Where={-280,-90};
    Require(!Watch.Advance(Due-.51,Team) && Watch.Foreshadow()->Mark==Team[1].Where, "track until lock");
    Team[1].Where={-280,90};
    Require(!Watch.Advance(Due-.20,Team) && Watch.Foreshadow()->Mark==Point{-280,-90}, "aim has committed");
    const auto Evaded=Watch.Advance(Due+.01,Team);
    Require(Evaded && Evaded->Contacted.On!=Contact::Coat, "a sidestep works");
    Require(!Watch.Advance(Due+.15,Team) && !Watch.Foreshadow(), "recovery interval");
    Watch.Advance(4,Team);
    Require(Watch.Foreshadow().has_value(),"new target");
    Watch.Leave(Player{41});
    Require(!Watch.Foreshadow() && !Watch.Advance(6,{}) && !Watch.Foreshadow(),"leaving cancels a shot");
    Watch.Advance(7,Team);
    const auto Fired=Watch.Advance(8.35,Team);
    Require(Fired && Fired->Who==Player{41} && Fired->Contacted.On==Contact::Coat, "standing still is costly");
    Watch.Advance(10,Team);
    Require(Watch.Foreshadow().has_value(), "warn again");
    const auto Blocked=Watch.Shoot(10.03,Team[0].Where,Lookout);
    Require(Blocked && Blocked->Blocked && Watch.Remaining()==2, "cannot fire through cover");
    const auto Hit=Watch.Shoot(10.04,Team[1].Where,Lookout);
    Require(Hit && Hit->On==Contact::Coat && Watch.Remaining()==1 && !Watch.Foreshadow(),"interrupt a shot");
    const auto Clear=Watch.Shoot(10.54,Team[1].Where,Lookout);
    Require(Clear && Watch.Remaining()==0, "watcher retreats");
    Require(!Watch.Advance(24,Team) && !Watch.Foreshadow(),"no warning after retreat");
    const auto Late=Watch.Shoot(24,Team[1].Where,Lookout);
    Require(Late && Late->On!=Contact::Coat, "retired watcher leaves no target");
}
}
int main()
{
    Angles();
    Cycle();
    FieldCare();
    ShortKit();
    Returns();
    std::cout << "Crossing checks passed\n";
}
