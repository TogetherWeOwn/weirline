#pragma once

#include "Run.h"
#include <optional>

namespace Weirline::Ward
{
enum class Phase : std::uint8_t { Dry, Running, Full, Served, Filed, Dawn, Compared, Evidence, Finished };
enum class Action : std::uint8_t { Open, Fill, Ease, Seal, Sign, Lock, Read, Trace, Inspect, Reserve, Recount };
enum class Stop : std::uint8_t { Landing, Taps, Cot, Desk };
enum class Lead : std::uint8_t { None, Pipe, Cup };
enum class Outcome : std::uint8_t { None, Reserve, Recount };
enum class Reply : std::uint8_t { Accepted, Inactive, TooFar, Stale, Invalid };

struct Record
{
    Phase At = Phase::Dry;
    bool Loose = false;
    Lead Source = Lead::None;
    Outcome Decision = Outcome::None;
    Player Last{-1};
    bool operator==(const Record&) const = default;
};

struct Options
{
    Stop Where;
    Action First;
    std::optional<Action> Second;
};

std::optional<Options> Task(Phase At);
Stop Destination(Action What);

class Round
{
public:
    const Record& Read() const { return Current; }
    Reply Apply(const State& Yard, Player Who, Point Here, Phase Seen, Action Intent);

private:
    Record Current;
};
}
