#pragma once

#include "Run.h"

#include <optional>
#include <span>

namespace Weirline::Crossing
{
inline constexpr Point Lookout{250, 142};
inline constexpr int Capacity = 5;
inline constexpr int FocusHeight = 166;
inline constexpr double RecoverySeconds = .86;
inline constexpr double ChangeSeconds = 1.30;
inline constexpr double ShotInterval = .315;
inline constexpr double NoticeSeconds = 1.18;
inline constexpr double HoldSeconds = .36;

enum class Contact : std::uint8_t { Flash, Steel, Silt, Coat, Water, Wood };
enum class Answer : std::uint8_t { Wait, Hands, Full, Reload, Empty, Shot, Ready, Flinch };
enum class Sample : std::uint8_t
{
    Close, Obstructed, Distant, Empty, Steel, Silt, Coat, Water, Wood, Ready, Reload, Count
};

struct Strike
{
    Point End;
    Contact On;
    bool Blocked;
};

enum class Bank : std::uint8_t { Stores, Sandbags, Pipes, Unknown };
Bank BankAt(Point Impact);

struct Traveler
{
    Player Who;
    Point Where;
};

struct Warning
{
    Player Who;
    Point Mark;
    double FireAt;
};

struct Retort
{
    Player Who;
    Strike Contacted;
};

// The game supplies yard positions, identity and its own monotonic clock.
std::optional<Strike> Sight(Point Origin, Point Aim, std::optional<Point> Target);
bool Exposed(Point Here);

class Sentry
{
public:
    int Remaining() const { return Resolve; }
    const std::optional<Warning>& Foreshadow() const { return Tell; }
    std::optional<Retort> Advance(double Now, std::span<const Traveler> Seen);
    std::optional<Strike> Shoot(double Now, Point Here, Point Aim);
    void Leave(Player Who);
    void Withdraw();

private:
    int Resolve = 2;
    double RestUntil = 0;
    std::optional<Warning> Tell;
};

enum class Treatment : std::uint8_t { Healthy, Hands, Return, Dressed, Supplied };

class FirstAid
{
public:
    bool Injured() const { return Status == Condition::Wounded || Status == Condition::NeedsDepot; }
    bool HasWrap() const { return Status == Condition::Ready || Status == Condition::Wounded; }
    void Hit() { Status = Status == Condition::Ready ? Condition::Wounded : Condition::NeedsDepot; }
    Treatment Treat(Point Here, bool Carrying);

private:
    enum class Condition : std::uint8_t { Ready, Wounded, Dressed, NeedsDepot };
    Condition Status = Condition::Ready;
};

struct Tuning
{
    int Rounds;
    double Interval;
    double Reload;
};

inline constexpr Tuning Standard{Capacity, ShotInterval, ChangeSeconds};
inline constexpr Tuning Compact{3, .20, .80};

class Carbine
{
public:
    bool CanSwitch() const { return Next == 0 && HitUntil == 0; }
    bool SwitchKit();
    bool ShortKit() const { return Short; }
    Tuning Setup() const { return Short ? Compact : Standard; }
    Answer Trigger(double Now, bool Carrying, bool Reload);
    void Stagger(double Now);
    void Advance(double Now);
    bool CanLift(double Now) const;
    int Count() const { return Remaining; }
    double Loading() const { return ReloadAt; }
    double Stunned() const { return HitUntil; }

private:
    bool Short = false;
    int Remaining = Capacity;
    double ReloadAt = 0;
    double HitUntil = 0;
    double Next = 0;
};
}
