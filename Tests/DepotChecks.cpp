#include "Depot.h"
#include "SalvageBench.h"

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
        const auto KitBefore = Trip.Contents();
        Check(Trip.Act(Who,Here,{What,Before},Time,Log) == Expected);
        Check(Trip.Shelf() == Log.Replay());
        if (Expected == Response::Applied)
        {
            Check(Trip.Revision() == Before + 1);
            Check(Trip.Act(Who,Here,{What,Before},Time,Log) == Response::Stale);
            Check(Trip.Act(Partner,Here,{Intent::Lift,Before},Time,Log) == Response::Stale);
        }
        else Check(Trip.Cargo() == LoadBefore && Trip.Contents() == KitBefore && Trip.Revision() == Before);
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

void OldJournal()
{
    Disk Store;
    Store.Entries = {
        {1,1,Kind(0),{-1},0},
        {2,1,Kind(1),Courier,2},
        {3,1,Kind(2),Partner,2},
        {4,1,Kind(3),Courier,2},
        {5,1,Kind(4),Courier,2},
        {6,1,Kind(3),Partner,2},
        {7,1,Kind(5),Partner,2},
        {8,1,Kind(6),{-1},2,7},
        {9,1,Kind(3),Courier,2},
        {10,1,Kind(7),Courier,2}
    };
    auto Restored = Store.Replay();
    Check(Restored.First(State::Clean,Gear::Filter) == 2);
    Check(Restored.Find(2)->BroughtBy == Courier && Restored.Find(2)->Maker == Partner);
    Check(!Restored.Post({11,1,Kind::BankPlate,Partner,11}));
    Check(Restored.Post({11,11,Kind::Start,{-1},0}));
    Check(Restored.Post({12,11,Kind(8),Partner,12}));
    Check(!Restored.Post({13,11,Kind::Bank,Courier,13}));
    Check(!Restored.Post({13,11,Kind::BankPlate,Partner,13}));
    Check(Restored.First(State::Raw,Gear::Plate) == 12 && Restored.Revision() == 12);
}

void Salvage()
{
    Disk Store;
    Run First(Store);
    Weirline::Run Yard;
    Check(!First.Trip.OpenCache(Yard.Read()));
    First.Ask(Courier,Pump,Intent::TakeCore,Response::Unavailable);
    Check(Yard.Apply(Courier,Depot,{Weirline::Action::Take,{0}}) == Weirline::Result::Applied);
    Check(!First.Trip.OpenCache(Yard.Read()));
    Check(Yard.Apply(Courier,Pump,{Weirline::Action::Install,{1}}) == Weirline::Result::Applied);
    const auto& Installed = Yard.Read();
    Check(!Journey{}.OpenCache(Installed));
    const auto Before = First.Trip.Revision();
    Check(First.Trip.OpenCache(Installed) && First.Trip.Choosing());
    Check(First.Trip.Revision() == Before + 1);
    Check(!First.Trip.OpenCache(Installed) && !First.Trip.Issue(Finished));
    First.Ask(Courier,Pump,Intent::Lift,Response::Occupied);
    First.Ask(Courier,Depot,Intent::TakePlate,Response::TooFar);
    First.Ask(Partner,{Pump.X-Weirline::ReachCm-1,0},Intent::TakeCore,Response::TooFar);
    First.Ask({-1},Pump,Intent::TakeCore,Response::Unavailable);
    const auto Seen = First.Trip.Revision();
    First.Ask(Courier,{Pump.X-Weirline::ReachCm,0},Intent::TakePlate,Response::Applied);
    Check(First.Trip.Act(Partner,Pump,{Intent::TakeCore,Seen},0.,Store) == Response::Stale);
    Check(!First.Trip.Choosing() && First.Trip.Carrying(Courier) && First.Trip.Contents() == Gear::Plate);
    First.Ask(Partner,Pump,Intent::TakeCore,Response::Unavailable);
    First.Ask(Partner,Pump,Intent::Lower,Response::Unavailable);
    First.Ask(Partner,Depot,Intent::Deposit,Response::Unavailable);
    First.Ask(Courier,{650,0},Intent::Lower,Response::Applied);
    Check(!First.Trip.OpenCache(Installed));
    First.Ask(Partner,Pump,Intent::TakeCore,Response::Unavailable);
    First.Ask(Partner,Pump,Intent::Lift,Response::TooFar);
    First.Ask(Partner,{650,0},Intent::Lift,Response::Applied);
    Check(First.Trip.Leave(Partner,{-9999,0},Store));
    First.Ask(Courier,{650,0},Intent::Lift,Response::Applied);
    Store.Offline = true;
    First.Ask(Courier,Depot,Intent::Deposit,Response::Failed);
    Check(First.Trip.Carrying(Courier) && !First.Trip.Shelf().Paid());
    Store.Offline = false;
    First.Ask(Courier,Depot,Intent::Deposit,Response::Applied);
    Check(!First.Trip.OpenCache(Installed) && !First.Trip.Issue(Finished));
    Check(Store.Entries.back() == Receipt{2,1,Kind::BankPlate,Courier,2});
    First.Ask(Partner,Depot,Intent::Rebuild,Response::Unavailable);
    First.Ask(Partner,Depot,Intent::WearPlate,Response::Unavailable);
    First.Ask(Partner,Depot,Intent::RefitPlate,Response::Applied);
    First.Ask(Courier,Depot,Intent::Equip,Response::Unavailable);
    First.Ask(Courier,Depot,Intent::WearPlate,Response::Applied);
    First.Ask(Partner,Depot,Intent::Remove,Response::Unavailable);
    Check(First.Trip.Shelf().First(State::Worn,Gear::Plate,Courier) == 2);

    {
        Disk Crossing = Store;
        Run Armored(Crossing);
        Armored.Ask(Courier,Depot,Intent::WearPlate,Response::Applied);
        Check(Armored.Trip.Shelf().Count(State::Worn,Gear::Filter) == 0);
        Weirline::Run Motor;
        Check(Motor.Apply(Courier,Depot,{Weirline::Action::Take,{0}}) == Weirline::Result::Applied);
        const auto Hit = [&] {
            if (Armored.Trip.BlockHit(Courier,Crossing) != Response::Applied)
                Check(Motor.Release(Courier,{0,0}));
        };
        Hit();
        Check(Weirline::Carries(Motor.Read(),Courier));
        Check(Crossing.Replay().Count(State::Spent,Gear::Plate) == 1);
        Hit();
        Check(!Weirline::Carries(Motor.Read(),Courier));
        Check(std::get<Weirline::AtRest>(Motor.Read().Cargo).Where == Point{0,0});
    }

    Run Second(Store);
    Check(Second.Trip.Shelf().Count(State::Clean,Gear::Plate) == 1);
    Check(Second.Trip.Shelf().Count(State::Clean,Gear::Filter) == 0);
    Second.Ask(Courier,Depot,Intent::WearPlate,Response::Applied);
    Check(Second.Trip.OpenCache(Installed));
    Second.Ask(Courier,Pump,Intent::TakeCore,Response::Applied);
    Check(Second.Trip.Contents() == Gear::Filter && Second.Trip.Carrying(Courier));
    Check(Second.Trip.Advance(Courier,{600,0},1.,Store) == Effect::Warning);
    Check(Second.Trip.Advance(Courier,{0,0},3.,Store) == Effect::Released);
    Check(Second.Trip.Shelf().First(State::Worn,Gear::Plate,Courier) == 2);
    Second.Ask(Partner,{0,0},Intent::Lift,Response::Hot,3.);
    Second.Ask(Partner,{0,0},Intent::Lift,Response::Hot,4.09);
    Second.Ask(Partner,{0,0},Intent::Lift,Response::Applied,5.);
    Second.Ask(Partner,Depot,Intent::Deposit,Response::Applied);
    Check(Store.Entries.back().What == Kind::Bank && Store.Entries.back().Who == Partner);
    Second.Ask(Partner,Depot,Intent::RefitPlate,Response::Unavailable);
    Check(Store.Replay().Project() == Cooling::NeedsFilter);
    Store.Offline = true;
    Second.Ask(Partner,Depot,Intent::Rebuild,Response::Failed);
    Check(Second.Trip.Shelf().Project() == Cooling::NeedsFilter);
    Store.Offline = false;
    Second.Ask(Partner,Depot,Intent::Rebuild,Response::Applied);
    Check(Store.Replay().Project() == Cooling::Online);
    Second.Ask(Courier,Depot,Intent::Equip,Response::Occupied);
    Second.Ask(Courier,Depot,Intent::Remove,Response::Applied);
    Second.Ask(Partner,Depot,Intent::Equip,Response::Applied);
    Second.Ask(Partner,Depot,Intent::WearPlate,Response::Occupied);
    Second.Ask(Courier,Depot,Intent::WearPlate,Response::Applied);
    Check(Second.Trip.Shelf().Count(State::Worn) == 2);
    Check(Second.Trip.BlockHit(Partner,Store) == Response::Unavailable);
    const auto Worn = Second.Trip.Revision();
    Store.Offline = true;
    Check(Second.Trip.BlockHit(Courier,Store) == Response::Failed);
    Check(Second.Trip.Revision() == Worn && Second.Trip.Shelf() == Store.Replay());
    Store.Offline = false;
    Check(Second.Trip.BlockHit(Courier,Store) == Response::Applied);
    Check(Second.Trip.BlockHit(Courier,Store) == Response::Unavailable);
    Check(Second.Trip.Revision() == Worn + 1 && Second.Trip.Shelf() == Store.Replay());
    const auto Spent = Store.Entries.back();
    Check(Spent.What == Kind::Spend && Spent.Item == 2 && Spent.Who == Courier);
    Check(Second.Trip.Shelf().First(State::Worn,Gear::Filter,Partner) != 0);

    Run Third(Store);
    const auto* Plate = Third.Trip.Shelf().Find(2);
    Check(Plate && Plate->Kit == Gear::Plate && Plate->Status == State::Spent && Plate->UsedAt == Spent.Serial);
    Check(Plate->BroughtBy == Courier && Plate->Maker == Partner);
    Third.Ask(Courier,Depot,Intent::WearPlate,Response::Unavailable);
    Third.Ask(Courier,Depot,Intent::Equip,Response::Applied);
    Check(Third.Trip.OpenCache(Installed));
    Third.Ask(Courier,Pump,Intent::TakePlate,Response::Applied);
    Check(Third.Trip.Advance(Courier,{600,0},1.,Store) == Effect::Warning);
    Check(Third.Trip.Advance(Courier,{0,0},3.,Store) == Effect::Protected);
    Check(Third.Trip.Carrying(Courier) && Third.Trip.Contents() == Gear::Plate);
    Run Interrupted(Store);
    Check(std::holds_alternative<Gone>(Interrupted.Trip.Cargo()));
    Check(Interrupted.Trip.Shelf().Count(State::Raw) == 0);
    Check(Interrupted.Trip.Shelf().Count(State::Spent,Gear::Filter) == 1);
    Check(Interrupted.Trip.Shelf().Count(State::Spent,Gear::Plate) == 1);
    Check(Interrupted.Trip.OpenCache(Installed));
    Interrupted.Ask(Courier,Pump,Intent::TakePlate,Response::Applied);
    Check(Interrupted.Trip.Advance(Courier,{600,0},1.,Store) == Effect::Warning);
    Check(Interrupted.Trip.Advance(Courier,{0,0},2.7,Store) == Effect::Released);
    Interrupted.Ask(Courier,{0,0},Intent::Lift,Response::Hot,3.24);
    Interrupted.Ask(Courier,{0,0},Intent::Lift,Response::Applied,3.25);
    Interrupted.Ask(Courier,Depot,Intent::Deposit,Response::Applied);
    Check(Store.Replay().Credits() == 0 && Store.Replay().Wanted() == Gear::Filter);
    Interrupted.Ask(Courier,Depot,Intent::ServicePlate,Response::Unavailable);

    Run Abandoned(Store);
    Check(Abandoned.Trip.OpenCache(Installed));
    Abandoned.Ask(Courier,Pump,Intent::TakeCore,Response::Applied);
    Check(Store.Replay().Credits() == 0);

    Run Delivery(Store);
    Check(Delivery.Trip.OpenCache(Installed));
    Delivery.Ask(Courier,Pump,Intent::TakeCore,Response::Applied);
    Store.Offline = true;
    Delivery.Ask(Courier,Depot,Intent::Deposit,Response::Failed);
    Check(Delivery.Trip.Shelf().Credits() == 0);
    Store.Offline = false;
    Delivery.Ask(Courier,Depot,Intent::Deposit,Response::Applied);
    Delivery.Ask(Courier,Depot,Intent::Deposit,Response::Unavailable);
    Check(Store.Replay().Credits() == 1 && Store.Replay().Wanted() == Gear::Plate);

    Run Trade(Store);
    Trade.Ask(Courier,Pump,Intent::ServicePlate,Response::TooFar);
    Store.Offline = true;
    Trade.Ask(Courier,Depot,Intent::ServicePlate,Response::Failed);
    Check(Trade.Trip.Shelf().Credits() == 1);
    Store.Offline = false;
    Trade.Ask(Courier,Depot,Intent::ServicePlate,Response::Applied);
    Check(Store.Replay().Credits() == 0);
    Trade.Ask(Courier,Depot,Intent::ServiceFilter,Response::Unavailable);
    Trade.Ask(Courier,Depot,Intent::WearPlate,Response::Applied);
    Check(Trade.Trip.BlockHit(Courier,Store) == Response::Applied);
    Check(Trade.Trip.OpenCache(Installed));
    Trade.Ask(Courier,Pump,Intent::TakePlate,Response::Applied);
    Trade.Ask(Courier,Depot,Intent::Deposit,Response::Applied);
    Check(Store.Replay().Credits() == 1 && Store.Replay().Wanted() == Gear::Filter);
    Trade.Ask(Courier,Depot,Intent::ServiceFilter,Response::Applied);
    Check(Store.Replay().Credits() == 0);
    Run Equipped(Store);
    Equipped.Ask(Courier,Depot,Intent::Equip,Response::Applied);
}

void LockerFocus()
{
    const auto Expect = [](const SalvageBench& Bench, Gear Focus, BenchAction Action, const char* Case)
    {
        if (Bench.InitialGear() == Focus && Bench.InitialTask() == Action) return;
        std::cerr << "Locker focus failed: " << Case << '\n';
        std::abort();
    };

    for (const auto Delivered : {Gear::Filter, Gear::Plate})
    {
        const auto Other = Delivered == Gear::Plate ? Gear::Filter : Gear::Plate;
        SalvageBench Bench{};
        auto& Card = Delivered == Gear::Plate ? Bench.Plate : Bench.Filter;
        auto& OtherCard = Delivered == Gear::Plate ? Bench.Filter : Bench.Plate;
        Bench.Delivered = Delivered;
        Bench.Banked = true;
        Card.Raw = true;
        OtherCard.Worn = true;
        Expect(Bench,Delivered,BenchAction::Repair,"reopen with opposite gear worn");
        Card.Ready = true;
        Expect(Bench,Delivered,BenchAction::Repair,"banked repair with ready stock");
        Card.Raw = false;
        OtherCard.Raw = true;
        Expect(Bench,Delivered,BenchAction::ReadyNextTrip,"delivered card after repair");

        Bench = {};
        Card.Raw = true;
        OtherCard.Ready = true;
        Expect(Bench,Delivered,BenchAction::Repair,"new trip with opposite gear ready");
        OtherCard.Raw = true;
        Expect(Bench,Delivered,BenchAction::Repair,"opposite raw stock has a ready spare");
        Card.Ready = true;
        Expect(Bench,Gear::Filter,BenchAction::Wear,"both ready cards block repair on a new trip");
        Bench = {};
        Card.Worn = true;
        OtherCard.Spent = true;
        Bench.HasCredit = true;
        Check(Bench.Task(Other) == BenchAction::Restore);
        Expect(Bench,Delivered,BenchAction::PutAway,"worn card with opposite restoration available");
        Card.Worn = false;
        Expect(Bench,Other,BenchAction::Restore,"only restorable gear");
    }

    SalvageBench Both{};
    Both.Filter.Raw = Both.Plate.Raw = true;
    Expect(Both,Gear::Filter,BenchAction::Repair,"both cards can repair");
}

}

int main()
{
    ReturnTrip();
    Detour();
    OldJournal();
    Salvage();
    LockerFocus();
    std::cout << "Depot checks passed\n";
}
