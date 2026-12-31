#pragma once

#include <cstdint>
#include <variant>

namespace Weirline
{
struct Point
{
    std::int32_t X;
    std::int32_t Y;
    bool operator==(const Point&) const = default;
};

struct Player
{
    std::int32_t Id;
    bool operator==(const Player&) const = default;
};

struct Revision
{
    std::int64_t Value;
    bool operator==(const Revision&) const = default;
};

struct AtRest
{
    Point Where;
    bool operator==(const AtRest&) const = default;
};

struct InTransit
{
    Player Carrier;
    Point Origin;
    bool operator==(const InTransit&) const = default;
};

struct Installed
{
    Player DeliveredBy;
    bool operator==(const Installed&) const = default;
};

using Motor = std::variant<AtRest, InTransit, Installed>;

inline constexpr Point Depot{-950, 0};
inline constexpr Point Pump{950, 0};
inline constexpr int ReachCm = 185;
inline constexpr int WalkSpeed = 300;
inline constexpr int SprintSpeed = 540;
inline constexpr int CarrySprintSpeed = 375;

enum class Action : std::uint8_t { Take, Drop, Install };
enum class Result : std::uint8_t
{
    Applied, Stale, OutOfReach, Occupied, NotCarrier, Complete, Invalid
};

struct Request
{
    Action Intent;
    Revision Seen;
};

struct State
{
    Revision Version{0};
    Motor Cargo{AtRest{Depot}};
    bool operator==(const State&) const = default;
};

bool InYard(Point P);
bool InReach(Point A, Point B);
bool Carries(const State& Current, Player Who);
enum class Pace : std::uint8_t { Legacy, Free, Full, Short };
constexpr bool Timed(Pace Mode) { return Mode == Pace::Full || Mode == Pace::Short; }
int Speed(bool Carrying, bool Sprinting, Pace Mode);

class Breath
{
public:
    void Advance(double Seconds, Pace Mode, bool Carrying, bool Moving, bool SprintHeld, bool CanSprint = true);
    bool Winded() const { return Resting; }
    std::uint8_t Percent() const;

private:
    double Energy = 1.;
    double Coast = 0.;
    bool Resting = false;
};

class Run
{
public:
    const State& Read() const { return Current; }
    Result Apply(Player Who, Point Here, Request Order);
    bool Release(Player Who, Point LastKnown);

private:
    void Commit(Motor Next);
    State Current;
};
}
