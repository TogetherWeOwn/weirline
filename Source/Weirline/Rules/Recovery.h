#pragma once

#include "Run.h"

#include <optional>

namespace Weirline::Recovery
{
// One casualty per exercise. Only the server knows which loss rules apply.
enum class Region : std::uint8_t { Protected, Contested };
enum class Relation : std::uint8_t { Visitor, Partner };
enum class Intent : std::uint8_t
{
    Treat, Haul, SetDown, Admit, TakePack, Deposit, ReturnToDepot, ReturnToClinic
};
enum class Reply : std::uint8_t
{
    Applied, Stale, Invalid, Unable, Occupied, Unavailable, TooFar, Denied
};

struct Order
{
    Intent Action;
    Revision Seen;
};

struct Actor
{
    Player Who;
    Point Here;
    Relation Role;
};

struct CheckedIn
{
    Player Helper;
    bool operator==(const CheckedIn&) const = default;
};

struct Attached
{
    bool operator==(const Attached&) const = default;
};

struct Deposited
{
    Player Recipient;
    bool operator==(const Deposited&) const = default;
};

struct Down
{
    Player Patient;
    std::variant<AtRest, InTransit> Position;
    bool operator==(const Down&) const = default;
};

struct Treated
{
    Player Patient;
    Point Where;
    bool operator==(const Treated&) const = default;
};

struct Loss
{
    Player Owner;
    Region Rules;
    std::variant<AtRest, InTransit, CheckedIn> Body;
    std::variant<Attached, AtRest, InTransit, Deposited> Pack;
    std::optional<Point> Restart;
    bool operator==(const Loss&) const = default;
};

using Case = std::variant<std::monostate, Down, Treated, Loss>;

struct Report
{
    Revision Version{0};
    Case Subject;
    bool operator==(const Report&) const = default;
};

class Exercise
{
public:
    const State& Read() const { return Freight.Read(); }
    const Report& ReadCase() const { return Current; }
    bool Able(Player Who) const;
    bool Hauling(Player Who) const;
    Result Apply(Player Who, Point Here, Request Order);
    bool Release(Player Who, Point LastKnown);
    bool Injure(Player Who, Point Here);
    bool RecordLoss(Region AtLoss);
    Reply Act(Actor Person, Order Request);

private:
    Run Freight;
    Report Current;
    Reply Transfer(Actor Person, Intent Action);
};
}
