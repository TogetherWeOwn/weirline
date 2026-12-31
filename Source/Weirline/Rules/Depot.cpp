#include "Depot.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace Weirline::Store
{
const Unit* Locker::Find(Number Id) const
{
    for (const auto& Piece : Stock) if (Piece.Id == Id) return &Piece;
    return nullptr;
}

Number Locker::First(State What, Player WornBy) const
{
    for (const auto& Piece : Stock)
        if (Piece.Status == What && Piece.User == WornBy) return Piece.Id;
    return 0;
}

Number Locker::First(State What, Gear Kit, Player WornBy) const
{
    for (const auto& Piece : Stock)
        if (Piece.Status == What && Piece.User == WornBy && Piece.Kit == Kit) return Piece.Id;
    return 0;
}

int Locker::Count(State What) const
{
    return static_cast<int>(std::count_if(Stock.begin(), Stock.end(),
        [What](const Unit& Piece) { return Piece.Status == What; }));
}

int Locker::Count(State What, Gear Kit) const
{
    return static_cast<int>(std::count_if(Stock.begin(), Stock.end(),
        [What, Kit](const Unit& Piece) { return Piece.Status == What && Piece.Kit == Kit; }));
}

bool Locker::Post(Receipt Entry)
{
    if (Last >= std::numeric_limits<Number>::max()-1 || Entry.Serial != Last + 1 ||
        (Entry.Link != 0 && Entry.What != Kind::Restore)) return false;
    if (Entry.What == Kind::Start)
    {
        if (Entry.Trip != Entry.Serial || Entry.Who.Id != -1 || Entry.Item) return false;
        for (auto& Piece : Stock)
        {
            if (Piece.Status != State::Worn) continue;
            Piece.Status = State::Clean;
            Piece.User = {-1};
        }
        Trip = Entry.Trip;
        Banked = false;
    }
    else if (!Trip || Entry.Trip != Trip) return false;
    else if (Entry.What == Kind::Bank || Entry.What == Kind::BankPlate)
    {
        if (Banked || Entry.Item != Entry.Serial || Entry.Who.Id < 0) return false;
        Stock.push_back({Entry.Item, Entry.Who});
        if (Entry.What == Kind::BankPlate) Stock.back().Kit = Gear::Plate;
        if (Stage == Cooling::Online && Stock.back().Kit == Request)
        {
            ++Balance;
            Request = Request == Gear::Filter ? Gear::Plate : Gear::Filter;
        }
        Banked = true;
    }
    else
    {
        auto It = std::find_if(Stock.begin(), Stock.end(), [&](const Unit& U) { return U.Id == Entry.Item; });
        if (It == Stock.end() || (Entry.What == Kind::Restore ? Entry.Who.Id != -1 : Entry.Who.Id < 0))
            return false;
        auto& Piece = *It;
        switch (Entry.What)
        {
        case Kind::Refit:
            if (Piece.Status != State::Raw) return false;
            Piece.Status = State::Clean;
            Piece.Maker = Entry.Who;
            if (Stage == Cooling::Idle)
                Stage = Piece.Kit == Gear::Plate ? Cooling::NeedsFilter : Cooling::NeedsPlate;
            else if ((Stage == Cooling::NeedsPlate && Piece.Kit == Gear::Plate) ||
                     (Stage == Cooling::NeedsFilter && Piece.Kit == Gear::Filter))
                Stage = Cooling::Online;
            break;
        case Kind::Service:
            if (!Balance || Piece.Status != State::Spent) return false;
            --Balance;
            Piece.Status = State::Clean;
            Piece.UsedAt = 0;
            break;
        case Kind::Wear:
            if (Piece.Status != State::Clean || First(State::Worn,Entry.Who)) return false;
            Piece.Status = State::Worn;
            Piece.User = Entry.Who;
            break;
        case Kind::Return:
        case Kind::Recall:
        case Kind::Spend:
            if (Piece.Status != State::Worn || Piece.User != Entry.Who) return false;
            Piece.Status = Entry.What == Kind::Spend ? State::Spent : State::Clean;
            Piece.UsedAt = Entry.What == Kind::Spend ? Entry.Serial : 0;
            Piece.User = {-1};
            break;
        case Kind::Restore:
            if (Piece.Status != State::Spent || !Entry.Link || Piece.UsedAt != Entry.Link) return false;
            Piece.Status = State::Clean;
            Piece.UsedAt = 0;
            break;
        default: return false;
        }
    }
    Last = Entry.Serial;
    return true;
}

bool Journey::Save(Kind Operation, Player Who, Number Item, Journal& History)
{
    if (Inventory.Revision() >= std::numeric_limits<Number>::max()-1) return false;
    const auto Next = Inventory.Revision() + 1;
    const Receipt Entry{Next, Operation == Kind::Start ? Next : Inventory.Journey(), Operation, Who, Item};
    Locker Candidate = Inventory;
    if (!Candidate.Post(Entry) || !History.Append(Entry)) return false;
    Inventory = std::move(Candidate);
    ++Version;
    return true;
}

bool Journey::Begin(Locker Restored, Journal& History)
{
    if (Version != 0) return false;
    Inventory = std::move(Restored);
    return Save(Kind::Start, {-1}, 0, History);
}

bool Journey::AwaitingCargo() const
{
    return Version && !Inventory.Paid() && std::holds_alternative<Gone>(Core);
}

bool Journey::Issue(const Ward::Record& Round)
{
    if (!AwaitingCargo() || Round.At != Ward::Phase::Finished || Round.Decision == Ward::Outcome::None)
        return false;
    Core = AtRest{Pump};
    ++Version;
    return true;
}

bool Journey::OpenCache(const Weirline::State& Yard)
{
    if (!AwaitingCargo() || !std::holds_alternative<Installed>(Yard.Cargo)) return false;
    Core = Choice{};
    ++Version;
    return true;
}

bool Journey::Carrying(Player Who) const
{
    const auto* Held = std::get_if<InTransit>(&Core);
    return Held && Held->Carrier == Who;
}

bool Journey::Release(Player Who, Point Here)
{
    if (!Carrying(Who)) return false;
    const auto Origin = std::get<InTransit>(Core).Origin;
    Core = AtRest{InYard(Here) ? Here : Origin};
    ++Version;
    return true;
}

Response Journey::Act(Player Who, Point Here, Order Request, double Now, Journal& History)
{
    if (!Version || Who.Id < 0 || !InYard(Here) || !std::isfinite(Now)) return Response::Unavailable;
    if (Request.Seen != Version) return Response::Stale;
    const auto Commit = [&](Kind What, Number Id)
    {
        if (!Id) return Response::Unavailable;
        if (What == Kind::Wear && Inventory.First(State::Worn, Who)) return Response::Occupied;
        return Save(What, Who, Id, History) ? Response::Applied : Response::Failed;
    };
    if (Request.What == Intent::TakeCore || Request.What == Intent::TakePlate)
    {
        if (!Choosing()) return Response::Unavailable;
        if (!InReach(Here, Pump)) return Response::TooFar;
        Kit = Request.What == Intent::TakePlate ? Gear::Plate : Gear::Filter;
        Core = InTransit{Who, Pump};
        ++Version;
        return Response::Applied;
    }
    if (Request.What == Intent::Lower) return Release(Who,Here) ? Response::Applied : Response::Unavailable;
    if (Request.What == Intent::Lift)
    {
        const auto* Ground = std::get_if<AtRest>(&Core);
        if (!Ground) return Response::Occupied;
        if (!InReach(Here, Ground->Where)) return Response::TooFar;
        if (Signal == Effect::Released && Now < Burst + Cooldown(Inventory.Project())) return Response::Hot;
        const auto Origin = Ground->Where;
        Core = InTransit{Who, Origin};
        ++Version;
        return Response::Applied;
    }
    if (!InReach(Here, Depot)) return Response::TooFar;
    if (Request.What == Intent::Deposit)
    {
        if (!Carrying(Who)) return Response::Unavailable;
        const Number Id = Inventory.Revision()+1;
        const auto Result = Commit(Kit == Gear::Plate ? Kind::BankPlate : Kind::Bank, Id);
        if (Result == Response::Applied) Core = Delivered{Id};
        return Result;
    }
    if (Carrying(Who)) return Response::Occupied;
    switch (Request.What)
    {
    case Intent::Rebuild: return Commit(Kind::Refit, Inventory.First(State::Raw, Gear::Filter));
    case Intent::RefitPlate: return Commit(Kind::Refit, Inventory.First(State::Raw, Gear::Plate));
    case Intent::Equip: return Commit(Kind::Wear, Inventory.First(State::Clean, Gear::Filter));
    case Intent::WearPlate: return Commit(Kind::Wear, Inventory.First(State::Clean, Gear::Plate));
    case Intent::ServiceFilter:
    case Intent::ServicePlate:
        if (!Inventory.Credits()) return Response::Unavailable;
        return Commit(Kind::Service, Inventory.First(State::Spent,
            Request.What == Intent::ServicePlate ? Gear::Plate : Gear::Filter));
    case Intent::Remove: return Commit(Kind::Return, Inventory.First(State::Worn,Who));
    default: return Response::Unavailable;
    }
}

Response Journey::BlockHit(Player Who, Journal& History)
{
    if (!Version || Who.Id < 0) return Response::Unavailable;
    const auto Id = Inventory.First(State::Worn, Gear::Plate, Who);
    if (!Id) return Response::Unavailable;
    return Save(Kind::Spend, Who, Id, History) ? Response::Applied : Response::Failed;
}

Effect Journey::Advance(Player Who, Point Here, double Now, Journal& History)
{
    if (!std::isfinite(Now) || !InYard(Here) || !Carrying(Who)) return Effect::None;
    if (Signal == Effect::None && Here.X <= Sensor && Here.X >= -NorthLimit)
    {
        Burst = Now + Whistle;
        Signal = Effect::Warning;
        return Signal;
    }
    if (Signal != Effect::Warning || Now < Burst) return Effect::None;
    if (Now >= Burst + VentSeconds || std::abs(Here.Y) > EastLimit || std::abs(Here.X) > NorthLimit)
        Signal = Effect::Missed;
    else if (const Number Id = Inventory.First(State::Worn, Gear::Filter, Who))
    {
        if (!Save(Kind::Spend, Who, Id, History)) return Effect::Fault;
        Signal = Effect::Protected;
    }
    else
    {
        Release(Who, Here);
        Signal = Effect::Released;
    }
    return Signal;
}

bool Journey::Leave(Player Who, Point LastKnown, Journal& History)
{
    const auto Id = Inventory.First(State::Worn,Who);
    const bool Dropped = Release(Who, LastKnown);
    return Id ? Save(Kind::Recall, Who, Id, History) : Dropped;
}
}
