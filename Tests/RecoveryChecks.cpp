#include "Recovery.h"

#include <cstdlib>
#include <iostream>
#include <source_location>

namespace
{
using namespace Weirline;
using namespace Weirline::Recovery;
constexpr Player Owner{9}, Partner{3}, Visitor{5};
constexpr Point Bend{-265,180}, Outside{-5000,0};

void Require(bool Good, const char* What)
{
    if (!Good)
    {
        std::cerr << "FAIL " << What << '\n';
        std::exit(1);
    }
}

void Injury()
{
    Exercise E;
    Require(E.Apply(Owner, Depot, {Action::Take,{0}}) == Result::Applied, "lift first");
    Require(E.Injure(Owner, Bend), "down");
    Require(E.Read() == State{{2},AtRest{Bend}}, "release the load at the casualty");
    Require(!E.Able(Owner), "cannot act while down");
    Require(E.Apply(Owner, Bend, {Action::Take,{2}}) == Result::Occupied, "cannot reclaim while down");
    Require(!E.Injure(Partner, Bend) && !E.Injure(Owner, Bend), "one case");
    Require(E.ReadCase() == Report{{1},Down{Owner,AtRest{Bend}}}, "patient retained");
}

const Loss& LossOf(const Exercise& E) { return std::get<Loss>(E.ReadCase().Subject); }

Actor At(Player P, Point Location)
{
    return {P, Location, P == Partner ? Relation::Partner : Relation::Visitor};
}

void Try(Exercise& E, Actor Who, Intent A, Reply Expected,
         std::source_location AtLine = std::source_location::current())
{
    const auto Before = E.ReadCase();
    const auto Motor = E.Read();
    const Order Ask{A, Before.Version};
    const auto Answer = E.Act(Who, Ask);
    if (Answer != Expected)
        std::cerr << "Line " << AtLine.line() << " got " << int(Answer) << " expected " << int(Expected) << '\n';
    Require(Answer == Expected, "unexpected aid response");
    if (Expected == Reply::Applied)
    {
        const auto After = E.ReadCase();
        Require(After.Version.Value == Before.Version.Value + 1, "one change");
        Require(E.Act(Who, Ask) == Reply::Stale && E.ReadCase() == After, "duplicate command");
    }
    else Require(E.ReadCase() == Before, "rejected command changed custody");
    Require(E.Read() == Motor, "a different load disappeared");
}

void Living()
{
    Exercise E;
    Require(!E.Injure(Owner, Outside) && !E.Injure({-1}, Depot) && !E.RecordLoss(Region::Contested), "bad start");
    Require(E.Injure(Owner, Bend), "down without motor");
    Try(E, At(Visitor, Bend), Intent::Treat, Reply::Denied);
    Try(E, At(Owner, Bend), Intent::Treat, Reply::Unable);
    Try(E, At(Partner, Depot), Intent::Treat, Reply::TooFar);
    Try(E, At(Partner, Bend), Intent::TakePack, Reply::Unavailable);
    Try(E, At(Partner, Bend), Intent::ReturnToClinic, Reply::Unavailable);
    Try(E, At(Owner, Bend), Intent::ReturnToDepot, Reply::Unavailable);
    Try(E, At(Partner, Outside), Intent::Treat, Reply::Invalid);
    Try(E, At(Partner, Bend), static_cast<Intent>(255), Reply::Invalid);
    Exercise saved = E;
    Try(saved, At(Partner, Bend), Intent::Treat, Reply::Applied);
    Require(std::get<Treated>(saved.ReadCase().Subject) == Treated{Owner, Bend}, "treat here");
    Require(saved.Able(Owner) && !saved.RecordLoss(Region::Protected), "patient responsive");
    Require(saved.Apply(Owner, Depot, {Action::Take,{0}}) == Result::Applied, "resume play");
    Require(E.Apply(Partner, Depot, {Action::Take,{0}}) == Result::Applied, "pick freight");
    Try(E, At(Partner, Bend), Intent::Haul, Reply::Occupied);
    Try(E, At(Partner, Bend), Intent::Treat, Reply::Occupied);
    Require(E.Release(Partner, Bend), "lay motor aside");
    Try(E, At(Partner, Bend), Intent::Haul, Reply::Applied);
    Require(E.Hauling(Partner) && E.Apply(Partner, Bend, {Action::Take,{2}}) == Result::Occupied, "hands full");
    Try(E, At(Partner, Bend), Intent::Admit, Reply::TooFar);
    Try(E, At(Visitor, Pump), Intent::Admit, Reply::Unavailable);
    Try(E, At(Partner, Pump), Intent::Admit, Reply::Applied);
    Require(!E.Release(Partner, Depot) && !E.Hauling(Partner) && E.Able(Owner), "no second release");
    Require(std::get<Treated>(E.ReadCase().Subject) == Treated{Owner, Pump}, "clinic");
    Try(E, At(Partner, Pump), Intent::Treat, Reply::Unavailable);
}

void Rights(Region Site, bool BeforeLift)
{
    Exercise E;
    const bool Open = Site == Region::Contested;
    Require(E.Injure(Owner, Bend), "prepare incident");
    if (!BeforeLift) Try(E, At(Partner, Bend), Intent::Haul, Reply::Applied);
    Require(!E.RecordLoss(static_cast<Region>(255)) && E.RecordLoss(Site), "record the loss");
    Require(!E.RecordLoss(Region::Contested), "no change of region");
    if (BeforeLift) Try(E, At(Partner, Bend), Intent::Haul, Reply::Applied);
    Try(E, At(Owner, Bend), Intent::TakePack, Reply::Unable);
    Try(E, At(Visitor, Bend), Intent::TakePack, Open ? Reply::Unavailable : Reply::Denied);
    Try(E, At(Partner, Bend), Intent::TakePack, Reply::Occupied);
    Try(E, At(Visitor, Bend), Intent::ReturnToDepot, Reply::Denied);
    Try(E, At(Partner, Bend), Intent::SetDown, Reply::Applied);
    Try(E, At(Partner, Bend), Intent::Treat, Reply::Unavailable);
    Exercise loose = E;
    Try(loose, At(Visitor, Bend), Intent::TakePack, Open ? Reply::Applied : Reply::Denied);
    if (Open)
    {
        Try(loose, At(Partner, Bend), Intent::Haul, Reply::Applied);
        Require(loose.Hauling(Visitor) && loose.Hauling(Partner), "separate baggage");
        Require(loose.Release(Visitor, Depot) && !loose.Release(Visitor, Bend), "lose pack carrier");
        Require(loose.Hauling(Partner), "other carrier unaffected");
        Try(loose, At(Partner, Pump), Intent::Admit, Reply::Applied);
        Require(std::get<AtRest>(LossOf(loose).Pack).Where == Depot, "separated pack stayed behind");
        Try(loose, At(Visitor, Pump), Intent::TakePack, Reply::TooFar);
        Try(loose, At(Visitor, Depot), Intent::TakePack, Reply::Applied);
        Try(loose, At(Visitor, Pump), Intent::Deposit, Reply::Applied);
        Try(loose, At(Owner, Bend), Intent::ReturnToClinic, Reply::Applied);
        Try(loose, At(Owner, Pump), Intent::TakePack, Reply::Unavailable);
    }
    Try(E, At(Partner, Bend), Intent::Haul, Reply::Applied);
    Try(E, At(Partner, Pump), Intent::Admit, Reply::Applied);
    const auto& R = LossOf(E);
    Require(R.Owner == Owner && R.Rules == Site && std::holds_alternative<Attached>(R.Pack), "no title from transport");
    Require(std::get<CheckedIn>(R.Body).Helper == Partner && !E.Able(Owner), "transfer and restart differ");
    Try(E, At(Owner, Bend), Intent::ReturnToDepot, Reply::Applied);
    Require(LossOf(E).Restart == Depot && E.Able(Owner), "choice of return site");
    Try(E, At(Owner, Depot), Intent::ReturnToClinic, Reply::Unavailable);
    Try(E, At(Owner, Depot), Intent::TakePack, Reply::TooFar);
    Try(E, At(Visitor, Pump), Intent::TakePack, Open ? Reply::Applied : Reply::Denied);
    if (!Open) Try(E, At(Partner, Pump), Intent::TakePack, Reply::Denied);
    const Player Winner = Open ? Visitor : Owner;
    Try(E, At(Owner, Pump), Intent::TakePack, Open ? Reply::Unavailable : Reply::Applied);
    Try(E, At(Winner, Depot), Intent::Deposit, Reply::TooFar);
    Try(E, At(Winner, Pump), Intent::Deposit, Reply::Applied);
    Require(std::get<Deposited>(LossOf(E).Pack).Recipient == Winner, "only earned baggage");
    Require(!E.Release(Winner, Bend), "deposited pack cannot drop");
    Try(E, At(Winner, Pump), Intent::Deposit, Reply::Unavailable);
    Try(E, At(Owner, Pump), Intent::TakePack, Reply::Unavailable);
}

void Departures()
{
    for (int kind = 0; kind < 3; ++kind)
    {
        Exercise Source;
        Require(Source.Injure(Owner, Bend), "prepare loss");
        if (kind) Require(Source.RecordLoss(Region::Contested), "prepare body");
        const auto Take = kind == 2 ? Intent::TakePack : Intent::Haul;
        const auto Finish = kind == 2 ? Intent::Deposit : Intent::Admit;
        const auto OrderBefore = Source.ReadCase().Version;
        Require(!Source.Release(Partner, Bend), "disconnect before pickup");
        Try(Source, At(Partner, Bend), Take, Reply::Applied);
        const auto Held = Source.ReadCase().Version;
        for (const Point Where : {Outside, Depot})
        {
            auto Dropped = Source;
            Require(Dropped.Release(Partner, Where) && !Dropped.Release(Partner, Where), "exactly one drop");
            Require(!Dropped.Hauling(Partner), "disconnected hands");
            Require(Dropped.Act(At(Partner, Pump), {Finish,Held}) == Reply::Stale, "late delivery");
            Require(Dropped.Act(At(Partner, Bend), {Take,OrderBefore}) == Reply::Stale, "late pickup");
            Try(Dropped, At(Partner, InYard(Where) ? Bend : Depot), Take, Reply::TooFar);
            Try(Dropped, At(Partner, InYard(Where) ? Where : Bend), Take, Reply::Applied);
            Try(Dropped, At(Partner, Pump), Finish, Reply::Applied);
            Require(!Dropped.Release(Partner, Where) && !Dropped.Hauling(Partner), "disconnect after settlement");
        }
    }
}

// Try a departure at both sides of each transfer. Moving the motor, bag
// and patient on the same tick must preserve all three identities.
void SplitLoad()
{
    Exercise E;
    Require(E.Apply(Owner, Depot, {Action::Take,{0}}) == Result::Applied, "initial load");
    Require(E.Injure(Owner, Bend) && E.RecordLoss(Region::Contested), "three loads");
    Try(E, At(Visitor, Bend), Intent::TakePack, Reply::Applied);
    Try(E, At(Partner, Bend), Intent::Haul, Reply::Applied);
    Try(E, At(Owner, Bend), Intent::ReturnToClinic, Reply::Applied);
    Require(E.Apply(Owner, Bend, {Action::Take,{2}}) == Result::Applied, "load remains available");
    for (unsigned Mask = 0; Mask < 8; ++Mask)
    {
        Exercise Copy = E;
        if (Mask & 1u) Require(Copy.Release(Partner, Pump), "lose sled at station");
        if (Mask & 2u) Require(Copy.Release(Visitor, Depot), "lose pack at depot");
        if (Mask & 4u) Require(Copy.Release(Owner, Outside), "lose freight without position");
        Require(Copy.Hauling(Partner) == !(Mask & 1u) && Copy.Hauling(Visitor) == !(Mask & 2u) &&
                Carries(Copy.Read(), Owner) == !(Mask & 4u), "only affected loads");
        if (Mask & 1u) Try(Copy, At(Partner, Pump), Intent::Haul, Reply::Applied);
        if (Mask & 2u) Try(Copy, At(Visitor, Depot), Intent::TakePack, Reply::Applied);
        if (Mask & 4u)
            Require(Copy.Apply(Owner, Bend, {Action::Take,{4}}) == Result::Applied, "find freight again");
        Try(Copy, At(Partner, Pump), Intent::Admit, Reply::Applied);
        Try(Copy, At(Visitor, Pump), Intent::Deposit, Reply::Applied);
        Require(Copy.Apply(Owner, Pump, {Action::Install,Copy.Read().Version}) == Result::Applied,
                "install remaining motor");
        Require(std::get<CheckedIn>(LossOf(Copy).Body).Helper == Partner &&
                std::get<Deposited>(LossOf(Copy).Pack).Recipient == Visitor &&
                std::get<Installed>(Copy.Read().Cargo).DeliveredBy == Owner, "three receipts");
        for (auto Person : {Partner, Visitor, Owner})
            Require(!Copy.Release(Person, Depot), "nothing drops after delivery");
    }
}
}

int main()
{
    Injury();
    Living();
    Departures();
    SplitLoad();
    for (const auto Zone : {Region::Contested, Region::Protected})
        for (bool BeforeLift : {false,true}) Rights(Zone, BeforeLift);
    std::cout << "Recovery checks passed\n";
}
