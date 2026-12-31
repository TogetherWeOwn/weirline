#pragma once

#include "Depot.h"

namespace Weirline::Store
{
enum class BenchAction
{
    Unavailable, Take, Repair, ReadyNextTrip, PutAway, Restore, NeedsCredit, Empty, OtherGearWorn, Wear
};

struct BenchCard
{
    bool Raw = false;
    bool Ready = false;
    bool Worn = false;
    bool Spent = false;
};

struct SalvageBench
{
    BenchCard Filter;
    BenchCard Plate;
    Gear Delivered = Gear::Filter;
    bool Banked = false;
    bool Cache = false;
    bool Fault = false;
    bool HasCredit = false;

    BenchAction Task(Gear Kit) const
    {
        if (Fault) return BenchAction::Unavailable;
        if (Cache) return BenchAction::Take;
        const auto& Card = Kit == Gear::Plate ? Plate : Filter;
        if (Card.Raw && (Banked || !Card.Ready)) return BenchAction::Repair;
        if (Banked && Card.Ready) return BenchAction::ReadyNextTrip;
        if (!Banked && Card.Worn) return BenchAction::PutAway;
        if (!Card.Ready && Card.Spent)
            return HasCredit ? BenchAction::Restore : BenchAction::NeedsCredit;
        if (!Card.Ready) return BenchAction::Empty;
        if (Plate.Worn || Filter.Worn) return BenchAction::OtherGearWorn;
        return BenchAction::Wear;
    }

    Gear InitialGear() const
    {
        if (Banked) return Delivered;
        if (Plate.Worn) return Gear::Plate;
        if (Filter.Worn) return Gear::Filter;
        if (Task(Gear::Filter) == BenchAction::Repair) return Gear::Filter;
        if (Task(Gear::Plate) == BenchAction::Repair) return Gear::Plate;
        const bool PlateOnly = !Filter.Raw && !Filter.Ready &&
            (Plate.Raw || Plate.Ready || (Plate.Spent && HasCredit));
        return PlateOnly ? Gear::Plate : Gear::Filter;
    }

    BenchAction InitialTask() const { return Task(InitialGear()); }
};
}
