#include "Run.h"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>

using namespace Weirline;

namespace
{
constexpr Player A{1};
constexpr Player B{2};

void Expect(bool Satisfied, const char* What)
{
    if (!Satisfied)
    {
        std::cerr << "FAIL " << What << '\n';
        std::exit(1);
    }
}

void Rejected(Run& Game, Player Who, Point Here, Request Order, Result Why)
{
    const auto Before = Game.Read();
    Expect(Game.Apply(Who, Here, Order) == Why, "wrong reason for rejection");
    Expect(Game.Read() == Before, "rejected request changed public state");
}

void Contest(Player First, Player Second)
{
    Run Game;
    const Request Claim{Action::Take, {0}};
    Expect(Game.Apply(First, Depot, Claim) == Result::Applied, "first claim");
    Rejected(Game, Second, Depot, Claim, Result::Stale);
    Rejected(Game, First, Depot, Claim, Result::Stale);
    Rejected(Game, Second, Depot, {Action::Take, {1}}, Result::Occupied);
    Rejected(Game, Second, Pump, {Action::Install, {1}}, Result::NotCarrier);
    Rejected(Game, Second, Depot, {Action::Drop, {1}}, Result::NotCarrier);
    Rejected(Game, First, Depot, {Action::Install, {1}}, Result::OutOfReach);
    Expect(!Game.Release(Second, Pump), "bystander released cargo");
    Expect(Game.Read() == State{{1}, InTransit{First, Depot}}, "one winner");
    Expect(Speed(Carries(Game.Read(), First), false, true) == 300, "walking penalty");
    Expect(Speed(Carries(Game.Read(), First), true, true) == 375, "carrier sprint");
    Expect(Speed(Carries(Game.Read(), First), true, false) == 540, "control sprint");
    Expect(Speed(Carries(Game.Read(), Second), true, true) == 540, "bystander sprint");

    const Point Exit{-300, 225};
    Expect(Game.Release(First, Exit), "carrier disconnect");
    Expect(!Game.Release(First, Pump), "duplicate disconnect");
    Expect(Game.Read() == State{{2}, AtRest{Exit}}, "recoverable at last position");
    Rejected(Game, Second, Depot, {Action::Take, {2}}, Result::OutOfReach);
    Rejected(Game, Second, Exit, Claim, Result::Stale);
    Expect(Game.Apply(Second, Exit, {Action::Take, {2}}) == Result::Applied, "recovery");
    Expect(!Game.Release(First, Depot), "old disconnect after recovery");
    const Request Finish{Action::Install, {3}};
    Expect(Game.Apply(Second, Pump, Finish) == Result::Applied, "delivery");
    Rejected(Game, Second, Pump, Finish, Result::Stale);
    for (const auto ActionType : {Action::Take, Action::Install, Action::Drop})
    {
        Rejected(Game, Second, Pump, {ActionType, {4}}, Result::Complete);
    }
    Expect(!Game.Release(Second, Depot), "delivery undone by logout");
    Expect(Game.Read() == State{{4}, Installed{Second}}, "single delivery");
}

void Solo()
{
    Run Game;
    Rejected(Game, {-1}, Depot, {Action::Take, {0}}, Result::Invalid);
    Rejected(Game, A, Depot, {static_cast<Action>(255), {0}}, Result::Invalid);
    Rejected(Game, A, Depot, {Action::Take, {-1}}, Result::Stale);
    Rejected(Game, A, Depot, {Action::Take, {1}}, Result::Stale);
    Rejected(Game, A, {std::numeric_limits<int>::max(), 0}, {Action::Take, {0}}, Result::Invalid);
    Rejected(Game, A, {-764, 0}, {Action::Take, {0}}, Result::OutOfReach);
    Rejected(Game, A, {-765, 1}, {Action::Take, {0}}, Result::OutOfReach);
    Expect(Game.Apply(A, {-765, 0}, {Action::Take, {0}}) == Result::Applied, "reach boundary");
    const Point At{0, -100};
    Expect(Game.Apply(A, At, {Action::Drop, {1}}) == Result::Applied, "voluntary drop");
    Expect(Game.Read() == State{{2}, AtRest{At}}, "dropped location");
    Expect(Game.Apply(A, At, {Action::Take, {2}}) == Result::Applied, "retake");
    Expect(Game.Release(A, {-9000, 0}), "off-map release");
    Expect(Game.Read() == State{{4}, AtRest{At}}, "last good origin");
    Expect(Game.Apply(A, At, {Action::Take, {4}}) == Result::Applied, "second recovery");
    Rejected(Game, A, {764, 0}, {Action::Install, {5}}, Result::OutOfReach);
    Expect(Game.Apply(A, {765, 0}, {Action::Install, {5}}) == Result::Applied, "solo delivery");
    Expect(Game.Read() == State{{6}, Installed{A}}, "solo final state");
}

void Replay()
{
    struct Event
    {
        Player Who;
        Point Where;
        Request Order;
    };
    constexpr Event History[] = {
        {A, Depot, {Action::Take, {0}}}, {B, Depot, {Action::Take, {0}}},
        {A, {400, 300}, {Action::Drop, {1}}}, {A, Depot, {Action::Take, {2}}},
        {B, {400, 300}, {Action::Take, {2}}}, {B, Pump, {Action::Install, {3}}},
        {B, Pump, {Action::Install, {3}}}
    };
    Run All;
    Run Accepted;
    for (const auto& Entry : History)
    {
        const auto Outcome = All.Apply(Entry.Who, Entry.Where, Entry.Order);
        if (Outcome == Result::Applied)
        {
            Expect(Accepted.Apply(Entry.Who, Entry.Where, Entry.Order) == Result::Applied,
                   "replay rejected an accepted event");
        }
        Expect(Accepted.Read() == All.Read(), "replaying accepted commands diverged");
    }
    Expect(Accepted.Read() == State{{4}, Installed{B}}, "replay lost the delivered item");
}
}

int Playback();

int main(int Argc, char** Argv)
{
    if (Argc == 2 && std::string_view(Argv[1]) == "--replay")
    {
        return Playback();
    }
    Expect(Argc == 1, "unexpected arguments");
    Contest(A, B);
    Contest(B, A);
    Solo();
    Replay();
    std::cout << "PASS both claim orders, distance, disconnect, solo, burden and replay\n";
}
