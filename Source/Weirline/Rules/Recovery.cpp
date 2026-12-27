#include "Recovery.h"

namespace Weirline::Recovery
{
namespace
{
bool Held(const auto& Load, Player Who)
{
    const auto* Trip = std::get_if<InTransit>(&Load);
    return Trip && Trip->Carrier == Who;
}

bool Lower(auto& Load, Player Who, Point Here)
{
    if (!Held(Load, Who)) return false;
    const auto Origin = std::get<InTransit>(Load).Origin;
    Load = AtRest{InYard(Here) ? Here : Origin};
    return true;
}

Reply Lift(auto& Load, Actor Person)
{
    const auto* Ground = std::get_if<AtRest>(&Load);
    if (!Ground) return Reply::Unavailable;
    if (!InReach(Ground->Where, Person.Here)) return Reply::TooFar;
    Load = InTransit{Person.Who, Ground->Where};
    return Reply::Applied;
}

Reply TakeBag(Loss& Record, Actor Person)
{
    if (Record.Rules == Region::Protected && Person.Who != Record.Owner) return Reply::Denied;
    if (!std::holds_alternative<Attached>(Record.Pack)) return Lift(Record.Pack, Person);
    if (std::holds_alternative<InTransit>(Record.Body)) return Reply::Unavailable;
    const auto* Ground = std::get_if<AtRest>(&Record.Body);
    const Point BagPoint = Ground ? Ground->Where : Pump;
    if (!InReach(Person.Here, BagPoint)) return Reply::TooFar;
    Record.Pack = InTransit{Person.Who, BagPoint};
    return Reply::Applied;
}

bool ReleaseCase(Case& Situation, Player Who, Point Here)
{
    if (auto* Patient = std::get_if<Down>(&Situation)) return Lower(Patient->Position, Who, Here);
    auto* Record = std::get_if<Loss>(&Situation);
    return Record && (Lower(Record->Body, Who, Here) || Lower(Record->Pack, Who, Here));
}
}

bool Exercise::Able(Player Who) const
{
    if (Who.Id < 0) return false;
    if (const auto* Patient = std::get_if<Down>(&Current.Subject)) return Who != Patient->Patient;
    const auto* Record = std::get_if<Loss>(&Current.Subject);
    return !Record || Who != Record->Owner || Record->Restart.has_value();
}

bool Exercise::Hauling(Player Who) const
{
    if (const auto* Patient = std::get_if<Down>(&Current.Subject)) return Held(Patient->Position, Who);
    const auto* Record = std::get_if<Loss>(&Current.Subject);
    return Record && (Held(Record->Body, Who) || Held(Record->Pack, Who));
}

Result Exercise::Apply(Player Who, Point Here, Request Order)
{
    if (Who.Id < 0 || !InYard(Here)) return Result::Invalid;
    if (!Able(Who) || Hauling(Who)) return Result::Occupied;
    return Freight.Apply(Who, Here, Order);
}

bool Exercise::Release(Player Who, Point Here)
{
    if (Freight.Release(Who, Here)) return true;
    if (!ReleaseCase(Current.Subject, Who, Here)) return false;
    ++Current.Version.Value;
    return true;
}

bool Exercise::Injure(Player Who, Point Here)
{
    if (!std::holds_alternative<std::monostate>(Current.Subject) || !Able(Who) || !InYard(Here)) return false;
    Freight.Release(Who, Here);
    Current.Subject = Down{Who, AtRest{Here}};
    ++Current.Version.Value;
    return true;
}

bool Exercise::RecordLoss(Region AtLoss)
{
    const auto* Patient = std::get_if<Down>(&Current.Subject);
    if (!Patient || (AtLoss != Region::Protected && AtLoss != Region::Contested)) return false;
    Loss Record{Patient->Patient, AtLoss, AtRest{}, Attached{}, std::nullopt};
    std::visit([&Record](auto Place) { Record.Body = Place; }, Patient->Position);
    Current.Subject = Record;
    ++Current.Version.Value;
    return true;
}

Reply Exercise::Act(Actor Person, Order Request)
{
    if (Person.Who.Id < 0 || !InYard(Person.Here) ||
        (Person.Role != Relation::Partner && Person.Role != Relation::Visitor)) return Reply::Invalid;
    if (Request.Seen != Current.Version) return Reply::Stale;
    const auto Result = Transfer(Person, Request.Action);
    if (Result == Reply::Applied) ++Current.Version.Value;
    return Result;
}

Reply Exercise::Transfer(Actor Person, Intent Action)
{
    const auto [Who, Here, Role] = Person;
    auto* Patient = std::get_if<Down>(&Current.Subject);
    auto* Record = std::get_if<Loss>(&Current.Subject);
    if (Action == Intent::ReturnToDepot || Action == Intent::ReturnToClinic)
    {
        if (!Record || Record->Restart) return Reply::Unavailable;
        if (Who != Record->Owner) return Reply::Denied;
        Record->Restart = Action == Intent::ReturnToDepot ? Depot : Pump;
        return Reply::Applied;
    }
    if (!Able(Who)) return Reply::Unable;
    if (Action == Intent::SetDown)
        return ReleaseCase(Current.Subject, Who, Here) ? Reply::Applied : Reply::Unavailable;
    if (Action == Intent::Admit)
    {
        if (Patient && Held(Patient->Position, Who))
        {
            if (!InReach(Here, Pump)) return Reply::TooFar;
            Current.Subject = Treated{Patient->Patient, Pump};
            return Reply::Applied;
        }
        if (!Record || !Held(Record->Body, Who)) return Reply::Unavailable;
        if (!InReach(Here, Pump)) return Reply::TooFar;
        Record->Body = CheckedIn{Who};
        return Reply::Applied;
    }
    if (Action == Intent::Deposit)
    {
        if (!Record || !Held(Record->Pack, Who)) return Reply::Unavailable;
        if (!InReach(Here, Pump)) return Reply::TooFar;
        Record->Pack = Deposited{Who};
        return Reply::Applied;
    }
    if (Hauling(Who) || Carries(Read(), Who)) return Reply::Occupied;
    if (Action == Intent::TakePack) return Record ? TakeBag(*Record, Person) : Reply::Unavailable;
    if (Action != Intent::Treat && Action != Intent::Haul) return Reply::Invalid;
    if (Role != Relation::Partner) return Reply::Denied;
    if (Action == Intent::Treat)
    {
        if (!Patient) return Reply::Unavailable;
        const auto* Ground = std::get_if<AtRest>(&Patient->Position);
        if (!Ground) return Reply::Unavailable;
        if (!InReach(Here, Ground->Where)) return Reply::TooFar;
        Current.Subject = Treated{Patient->Patient, Ground->Where};
        return Reply::Applied;
    }
    if (Patient) return Lift(Patient->Position, Person);
    if (!Record) return Reply::Unavailable;
    if (Who == Record->Owner) return Reply::Denied;
    return Lift(Record->Body, Person);
}
}
