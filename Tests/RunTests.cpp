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
    Expect(Speed(Carries(Game.Read(), First), false, Pace::Legacy) == 300, "walking penalty");
    Expect(Speed(Carries(Game.Read(), First), true, Pace::Legacy) == 375, "carrier sprint");
    Expect(Speed(Carries(Game.Read(), First), true, Pace::Free) == 540, "control sprint");
    Expect(Speed(Carries(Game.Read(), Second), true, Pace::Legacy) == 540, "bystander sprint");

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

void Endurance()
{
    for (const int Hz : {15, 30, 60, 120})
    {
        for (const auto Rate : {Pace::Full, Pace::Short})
        {
            for (const bool Laden : {false, true})
            {
                Breath Air;
                const double Dt = 1. / Hz;
                const double Limit = Laden && Rate == Pace::Short ? 1.7 : 4.8;
                Expect(Speed(Laden, false, Rate) == 300, "pace altered walking");
                Expect(Speed(Laden, true, Rate) == 540, "pace altered sprinting");
                Air.Advance(10., Rate, Laden, false, true);
                Expect(Air.Percent() == 100 && !Air.Winded(), "idle shift spent energy");
                Air.Advance(10., Rate, Laden, true, true, false);
                Expect(Air.Percent() == 100 && !Air.Winded(), "injured walk spent sprint energy");
                int Ticks = 0;
                while (Ticks < 6*Hz && !Air.Winded())
                {
                    Air.Advance(Dt, Rate, Laden, true, true);
                    ++Ticks;
                }
                Expect(Ticks*Dt >= Limit-1e-6 && Ticks*Dt < Limit + Dt, "wrong sprint duration");
                Expect(Air.Percent() == 0 && Air.Winded(), "empty sprint still enabled");
                Air.Advance(.30, Rate, !Laden, true, false);
                Expect(Air.Percent() == 0 && Air.Winded(), "switching load restored sprint");
                Air.Advance(.12, Rate, Laden, true, false);
                Expect(Air.Percent() > 0 && Air.Winded(), "partial recovery missing");
                Air.Advance(8, Rate, Laden, true, false);
                Expect(Air.Percent() == 100 && !Air.Winded(), "no recovery while moving");
                Air.Advance(5, Rate, Laden, true, true);
                Air.Advance(9, Rate, Laden, true, true, false);
                Expect(Air.Percent() == 100 && Air.Winded(), "injury acted as sprint release");
                Air.Advance(9, Rate, Laden, true, true);
                Expect(Air.Percent() == 100 && Air.Winded(), "auto sprint while shift stays held");
                Air.Advance(Dt, Rate, Laden, true, false);
                Expect(!Air.Winded(), "release failed to rearm sprint");
            }
        }
    }
    Breath Shared;
    Shared.Advance(.85, Pace::Short, true, true, true);
    Shared.Advance(1.2, Pace::Short, false, true, true);
    Expect(Shared.Percent() == 25, "load transition discarded effort");
    Shared.Advance(.80, Pace::Short, false, true, false);
    Expect(Shared.Percent() == 35, "recovery included initial delay");
    Shared.Advance(-1, Pace::Short, false, true, true);
    Shared.Advance(std::numeric_limits<double>::quiet_NaN(), Pace::Short, false, true, true);
    Expect(Shared.Percent() == 35, "invalid clock changed effort");
    for (const auto Rate : {Pace::Free, Pace::Legacy})
    {
        Breath Normal;
        Normal.Advance(20., Rate, true, true, true);
        Expect(!Normal.Winded() && Normal.Percent()==100, "limited unrestricted stamina");
    }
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
    Endurance();
    Solo();
    Replay();
    std::cout << "PASS both claim orders, distance, disconnect, solo, burden and replay\n";
}
