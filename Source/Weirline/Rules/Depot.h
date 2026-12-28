#pragma once

#include "Round.h"
#include <vector>

namespace Weirline::Store
{
using Number = std::int64_t;
enum class Kind : std::uint8_t { Start, Bank, Refit, Wear, Return, Spend, Restore, Recall, BankPlate, Service };
enum class State : std::uint8_t { Raw, Clean, Worn, Spent };
enum class Gear : std::uint8_t { Filter, Plate };

enum class Cooling : std::uint8_t { Idle, NeedsPlate, NeedsFilter, Online };

struct Receipt
{
    Number Serial;
    Number Trip;
    Kind What;
    Player Who;
    Number Item;
    Number Link = 0;
    bool operator==(const Receipt&) const = default;
};

struct Unit
{
    Number Id;
    Player BroughtBy;
    Player Maker{-1};
    Player User{-1};
    State Status = State::Raw;
    Number UsedAt = 0;
    Gear Kit = Gear::Filter;
    bool operator==(const Unit&) const = default;
};

class Locker
{
public:
    bool Post(Receipt Entry);
    Number Revision() const { return Last; }
    Cooling Project() const { return Stage; }
    Number Credits() const { return Balance; }
    Gear Wanted() const { return Request; }
    Number Journey() const { return Trip; }
    bool Paid() const { return Banked; }
    const Unit* Find(Number Id) const;
    Number First(State What, Player WornBy = {-1}) const;
    Number First(State What, Gear Kit, Player WornBy = {-1}) const;
    int Count(State What) const;
    int Count(State What, Gear Kit) const;
    bool operator==(const Locker&) const = default;

private:
    Number Last = 0;
    Number Trip = 0;
    bool Banked = false;
    Cooling Stage = Cooling::Idle;
    Gear Request = Gear::Filter;
    Number Balance = 0;
    std::vector<Unit> Stock;
};

struct Gone { bool operator==(const Gone&) const = default; };
struct Delivered { Number Item; bool operator==(const Delivered&) const = default; };
struct Choice { bool operator==(const Choice&) const = default; };
using Load = std::variant<Gone,AtRest,InTransit,Delivered,Choice>;
enum class Intent : std::uint8_t
{
    Lift, Lower, Deposit, Rebuild, Equip, Remove, TakeCore, TakePlate, RefitPlate, WearPlate,
    ServiceFilter, ServicePlate
};
enum class Response : std::uint8_t { Applied, Stale, TooFar, Hot, Occupied, Unavailable, Failed };
enum class Effect : std::uint8_t { None, Warning, Missed, Released, Protected, Fault };

struct Order
{
    Intent What;
    Number Seen;
};

struct Journal
{
    virtual bool Append(Receipt Next) = 0;
    virtual ~Journal() = default;
};

inline constexpr double Whistle = 1.65;
inline constexpr double VentSeconds = 1.45;
constexpr double Cooldown(Cooling Stage)
{
    return Stage == Cooling::Online ? .60 : VentSeconds;
}

inline constexpr int NorthLimit = 255;
inline constexpr int EastLimit = 164;
inline constexpr int Sensor = 615;

class Journey
{
public:
    bool Begin(Locker Restored, Journal& History);
    bool Issue(const Ward::Record& Round);
    bool OpenCache(const Weirline::State& Yard);
    Response Act(Player Who, Point Here, Order Request, double Now, Journal& History);
    Response BlockHit(Player Who, Journal& History);
    Effect Advance(Player Who, Point Here, double Now, Journal& History);
    bool Leave(Player Who, Point LastKnown, Journal& History);
    const Locker& Shelf() const { return Inventory; }
    const Load& Cargo() const { return Core; }
    bool Choosing() const { return std::holds_alternative<Choice>(Core); }
    Gear Contents() const { return Kit; }
    bool Carrying(Player Who) const;
    Number Revision() const { return Version; }
    double Strike() const { return Burst; }
    Effect LastEffect() const { return Signal; }

private:
    Locker Inventory;
    Number Version = 0;
    Load Core;
    Gear Kit = Gear::Filter;
    double Burst = 0.;
    Effect Signal = Effect::None;
    bool Save(Kind Operation, Player Who, Number Item, Journal& History);
    bool AwaitingCargo() const;
    bool Release(Player Who, Point Here);
};
}
