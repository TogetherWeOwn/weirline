#include "Depot.h"

#include <cstdlib>
#include <iostream>

namespace
{
using namespace Weirline::Store;
using Weirline::Depot;
using Weirline::Pump;
using Weirline::Point;
using Weirline::Player;
constexpr Player Courier{81};
constexpr Player Partner{94};
constexpr Weirline::Ward::Record Finished{Weirline::Ward::Phase::Finished, true,
    Weirline::Ward::Lead::Cup, Weirline::Ward::Outcome::Reserve, Partner};

void Check(bool Good)
{
    if (!Good) std::abort();
}

struct Disk final : Journal
{
    bool Offline = false;
    std::vector<Receipt> Entries;

    bool Append(Receipt Next) override
    {
        if (Offline || Next.Serial != Number(Entries.size())+1) return false;
        Entries.push_back(Next);
        return true;
    }

    Locker Replay() const
    {
        Locker Copy;
        for (auto Entry : Entries) Check(Copy.Post(Entry));
        return Copy;
    }
};

struct Run
{
    Disk& Log;
    Journey Trip;

    explicit Run(Disk& Store) : Log(Store)
    {
        Check(Trip.Begin(Log.Replay(),Log));
        Check(!Trip.Begin({},Log));
    }

    void Ask(Player Who, Point Here, Intent What, Response Expected, double Time = 0.)
    {
        const auto Before = Trip.Revision();
        const auto LoadBefore = Trip.Cargo();
        Check(Trip.Act(Who,Here,{What,Before},Time,Log) == Expected);
        Check(Trip.Shelf() == Log.Replay());
        if (Expected == Response::Applied)
        {
            Check(Trip.Revision() == Before + 1);
            Check(Trip.Act(Who,Here,{What,Before},Time,Log) == Response::Stale);
            Check(Trip.Act(Partner,Here,{Intent::Lift,Before},Time,Log) == Response::Stale);
        }
        else Check(Trip.Cargo() == LoadBefore && Trip.Revision() == Before);
    }
};

void ReturnTrip()
{
    Disk Store;
    Run First(Store);
    Check(!First.Trip.Issue({}));
    First.Ask(Courier,Pump,Intent::Lift,Response::Occupied);
    Check(First.Trip.Issue(Finished));
    Check(!First.Trip.Issue(Finished));
    First.Ask(Courier,Depot,Intent::Lift,Response::TooFar);
    First.Ask(Courier,Pump,Intent::Lift,Response::Applied);
    First.Ask(Partner,Pump,Intent::Lift,Response::Occupied);
    First.Ask(Partner,Pump,Intent::Lower,Response::Unavailable);
    First.Ask(Courier,Pump,Intent::Deposit,Response::TooFar);
    Check(First.Trip.Leave(Courier,{-9999,0},Store));
    Check(!First.Trip.Leave(Courier,Pump,Store));
    First.Ask(Partner,Pump,Intent::Lift,Response::Applied);
    Check(First.Trip.Advance(Courier,{0,0},1.,Store) == Effect::None);
    Check(First.Trip.Advance(Partner,{615,0},2.,Store) == Effect::Warning);
    Check(First.Trip.Advance(Partner,{255,164},3.64,Store) == Effect::None);
    Check(First.Trip.Advance(Partner,{255,164},3.65,Store) == Effect::Released);
    First.Ask(Partner,{255,164},Intent::Lift,Response::Hot,4.);
    First.Ask(Courier,{255,164},Intent::Lift,Response::Applied,5.2);
    First.Ask(Partner,Depot,Intent::Deposit,Response::Unavailable);
    First.Ask(Courier,Depot,Intent::Rebuild,Response::Occupied);
    Store.Offline = true;
    First.Ask(Courier,Depot,Intent::Deposit,Response::Failed);
    Check(First.Trip.Carrying(Courier));
    Store.Offline = false;
    First.Ask(Courier,Depot,Intent::Deposit,Response::Applied);
    First.Ask(Courier,Depot,Intent::Deposit,Response::Unavailable);
    Check(!First.Trip.Issue(Finished));
    Check(First.Trip.Shelf().Count(State::Raw) == 1 && Store.Entries.size() == 2);
    Check(First.Trip.Shelf().Find(2)->BroughtBy == Courier);
    First.Ask(Partner,Depot,Intent::Equip,Response::Unavailable);
    First.Ask(Partner,Pump,Intent::Rebuild,Response::TooFar);
    First.Ask(Partner,Depot,Intent::Rebuild,Response::Applied);
    First.Ask(Partner,Depot,Intent::Rebuild,Response::Unavailable);
    Check(First.Trip.Shelf().Find(2)->Maker == Partner);
    First.Ask(Courier,Depot,Intent::Equip,Response::Applied);
    First.Ask(Partner,Depot,Intent::Remove,Response::Unavailable);

    Run Second(Store);
    Check(Second.Trip.Shelf().Count(State::Clean)==1);
    Second.Ask(Partner,Depot,Intent::Equip,Response::Applied);
    Check(Second.Trip.Leave(Partner,Pump,Store));
    Check(!Second.Trip.Leave(Partner,Pump,Store));
    Second.Ask(Courier,Depot,Intent::Equip,Response::Applied);
    Second.Ask(Courier,Depot,Intent::Remove,Response::Applied);
    Second.Ask(Courier,Depot,Intent::Equip,Response::Applied);
    Check(Second.Trip.Issue(Finished));
    Second.Ask(Courier,Pump,Intent::Lift,Response::Applied);
    Check(Second.Trip.Advance(Courier,{580,90},2.,Store)==Effect::Warning);
    Store.Offline = true;
    Check(Second.Trip.Advance(Courier,{0,90},4.,Store)==Effect::Fault);
    Check(Second.Trip.Shelf().Count(State::Worn) == 1);
    Store.Offline = false;
    Check(Second.Trip.Advance(Courier,{0,90},4.1,Store)==Effect::Protected);
    Check(Second.Trip.Advance(Courier,{0,90},4.2,Store)==Effect::None);
    Check(Second.Trip.Carrying(Courier));
    const auto Used = Store.Entries.back();
    Check(Used.What==Kind::Spend && Used.Item==2 && Used.Who==Courier);
    Second.Ask(Courier,Depot,Intent::Deposit,Response::Applied);
    auto Audit = Store.Replay();
    Check(Audit.Count(State::Raw)==1 && Audit.Count(State::Spent)==1 && !Audit.Post(Used));
    Receipt Restore{Audit.Revision()+1, Audit.Journey(), Kind::Restore, {-1}, Used.Item, Used.Serial};
    auto Wrong = Restore;
    --Wrong.Link;
    Check(!Audit.Post(Wrong));
    Wrong = Restore;
    Wrong.Who = Partner;
    Check(!Audit.Post(Wrong));
    Check(Audit.Post(Restore) && Store.Append(Restore));
    ++Restore.Serial;
    Check(!Audit.Post(Restore) && Audit.Count(State::Clean)==1 && Audit==Store.Replay());
    Check(!Audit.Post({Restore.Serial,Used.Trip,Kind::Bank,Courier,Restore.Serial}));
    for (std::size_t I=0; I<Store.Entries.size(); ++I)
    {
        Locker Copy;
        for (std::size_t J=0; J<I; ++J) Check(Copy.Post(Store.Entries[J]));
        Receipt Bad = Store.Entries[I];
        ++Bad.Serial;
        Check(!Copy.Post(Bad));
        Check(Copy.Post(Store.Entries[I]));
        Check(!Copy.Post(Store.Entries[I]));
    }
}

void Detour()
{
    Disk Store;
    Run Trip(Store);
    Check(Trip.Trip.Issue(Finished));
    Trip.Ask(Courier,Pump,Intent::Lift,Response::Applied);
    Check(Trip.Trip.Advance(Courier,{600,-220},5.,Store) == Effect::Warning);
    Check(Trip.Trip.Advance(Courier,{0,-165},6.7,Store) == Effect::Missed);
    Trip.Ask(Courier,{0,-165},Intent::Lower,Response::Applied);
    Trip.Ask(Partner,{0,-165},Intent::Lift,Response::Applied);
    Check(Trip.Trip.Leave(Partner,{-350,-136},Store));
    Check(std::get<Weirline::AtRest>(Trip.Trip.Cargo()).Where == Point{-350,-136});
    Run Restart(Store);
    Check(Restart.Trip.Shelf().Count(State::Raw)==0);
    Check(std::holds_alternative<Gone>(Restart.Trip.Cargo()));
}
}

int main()
{
    ReturnTrip();
    Detour();
    std::cout << "Depot checks passed\n";
}
