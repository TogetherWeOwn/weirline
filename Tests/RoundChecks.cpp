#include "Round.h"

#include <array>
#include <cstdlib>
#include <iostream>

namespace
{
using namespace Weirline::Ward;
using Weirline::Player;
using Weirline::Pump;
constexpr Player Courier{53};
constexpr Player Partner{82};

void Check(bool Good)
{
    if (!Good) std::abort();
}

void Play(bool Loose, bool Cup, bool Reserve)
{
    Weirline::Run Yard;
    Round Shift;
    auto Request = [&](Action Intent)
    {
        return Shift.Apply(Yard.Read(), Courier, Pump, Phase::Dry, Intent);
    };
    Check(Request(Action::Open) == Reply::Inactive);
    Check(Yard.Apply(Courier, Weirline::Depot, {Weirline::Action::Take, {0}}) == Weirline::Result::Applied);
    Check(Request(Action::Open) == Reply::Inactive);
    Check(Yard.Apply(Courier, Pump, {Weirline::Action::Install, {1}}) == Weirline::Result::Applied);
    Check(Shift.Apply(Yard.Read(), {-1}, Pump, Phase::Dry, Action::Open) == Reply::Inactive);
    Check(Shift.Read() == Record{});
    const std::array Path{Action::Open, Action::Fill, Loose ? Action::Ease : Action::Seal, Action::Sign,
                          Action::Lock, Action::Read, Cup ? Action::Inspect : Action::Trace,
                          Reserve ? Action::Reserve : Action::Recount};
    const std::array Stops{Stop::Taps, Stop::Taps, Stop::Cot, Stop::Desk, Stop::Landing,
                           Stop::Desk, Cup ? Stop::Cot : Stop::Taps, Stop::Desk};
    const std::array Allowed{1,1,2,1,1,1,2,2,0};
    for (std::size_t I = 0; I <= Path.size(); ++I)
    {
        const auto Before = Shift.Read();
        Check(Before.At == static_cast<Phase>(I));
        int Accepted = 0;
        for (int Code = 0; Code < 256; ++Code)
        {
            Round Copy = Shift;
            const auto Trial = static_cast<Action>(Code);
            const auto Result = Copy.Apply(Yard.Read(), Partner, Pump, Before.At, Trial);
            if (Result == Reply::Accepted) ++Accepted;
            else Check(Result == Reply::Invalid && Copy.Read() == Before);
        }
        Check(Accepted == Allowed[I]);
        if (I == Path.size()) break;
        Check(Destination(Path[I]) == Stops[I]);
        const Player Who = I % 2 ? Partner : Courier;
        Check(Shift.Apply(Yard.Read(), Who, {950,186}, Before.At, Path[I]) == Reply::TooFar);
        Check(Shift.Apply(Yard.Read(), Who, Pump, static_cast<Phase>(255), Path[I]) == Reply::Stale);
        Check(Shift.Read() == Before);
        Check(Shift.Apply(Yard.Read(), Who, {950,185}, Before.At, Path[I]) == Reply::Accepted);
        const auto After = Shift.Read();
        Check(After.Last == Who);
        Check(Shift.Apply(Yard.Read(), Courier, Pump, Before.At, Path[I]) == Reply::Stale);
        Check(Shift.Apply(Yard.Read(), Partner, Pump, Before.At, Action::Recount) == Reply::Stale);
        Check(Shift.Read() == After);
    }
    const auto Result = Shift.Read();
    Check(Result.Loose == Loose && Result.Source == (Cup ? Lead::Cup : Lead::Pipe));
    Check(Result.Decision == (Reserve ? Outcome::Reserve : Outcome::Recount));
    Check(!Task(Result.At) && !Task(static_cast<Phase>(255)));
    Check(std::get<Weirline::Installed>(Yard.Read().Cargo).DeliveredBy == Courier);
}
}

int main()
{
    for (int Mask = 0; Mask < 8; ++Mask) Play(Mask & 1, Mask & 2, Mask & 4);
    std::cout << "Round checks passed\n";
}
