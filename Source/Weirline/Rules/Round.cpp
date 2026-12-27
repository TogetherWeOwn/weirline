#include "Round.h"

#include <array>

namespace Weirline::Ward
{
namespace
{
constexpr std::array<Options, static_cast<std::size_t>(Phase::Finished)> Schedule{{
    {Stop::Taps, Action::Open, {}},
    {Stop::Taps, Action::Fill, {}},
    {Stop::Cot, Action::Ease, Action::Seal},
    {Stop::Desk, Action::Sign, {}},
    {Stop::Landing, Action::Lock, {}},
    {Stop::Desk, Action::Read, {}},
    {Stop::Taps, Action::Trace, Action::Inspect},
    {Stop::Desk, Action::Reserve, Action::Recount}
}};
}

std::optional<Options> Task(Phase At)
{
    const auto Index = static_cast<std::size_t>(At);
    if (Index >= Schedule.size()) return {};
    return Schedule[Index];
}

Stop Destination(Action What)
{
    if (What == Action::Inspect) return Stop::Cot;
    for (const auto& Entry : Schedule)
    {
        if (What == Entry.First || What == Entry.Second) return Entry.Where;
    }
    return Stop::Landing;
}

Reply Round::Apply(const State& Yard, Player Who, Point Here, Phase Seen, Action Intent)
{
    if (Who.Id < 0 || !std::holds_alternative<Installed>(Yard.Cargo)) return Reply::Inactive;
    if (!InReach(Here, Pump)) return Reply::TooFar;
    if (Current.At != Seen) return Reply::Stale;
    const auto Next = Task(Current.At);
    if (!Next || (Intent != Next->First && Intent != Next->Second)) return Reply::Invalid;
    switch (Intent)
    {
    case Action::Ease: Current.Loose = true; break;
    case Action::Trace: Current.Source = Lead::Pipe; break;
    case Action::Inspect: Current.Source = Lead::Cup; break;
    case Action::Reserve: Current.Decision = Outcome::Reserve; break;
    case Action::Recount: Current.Decision = Outcome::Recount; break;
    default: break;
    }
    Current.Last = Who;
    Current.At = static_cast<Phase>(static_cast<std::uint8_t>(Current.At) + 1);
    return Reply::Accepted;
}
}
