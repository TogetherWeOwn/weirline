#include "Run.h"

#include <iostream>
#include <sstream>
#include <string>

namespace
{
using namespace Weirline;

void Snapshot(const State& Current, const char* Reason)
{
    std::cout << "S " << Current.Version.Value << ' ';
    if (const auto* Rest = std::get_if<AtRest>(&Current.Cargo))
    {
        std::cout << "0 -1 " << Rest->Where.X << ' ' << Rest->Where.Y;
    }
    else if (const auto* Held = std::get_if<InTransit>(&Current.Cargo))
    {
        std::cout << "1 " << Held->Carrier.Id << " 0 0";
    }
    else
    {
        std::cout << "2 " << std::get<Installed>(Current.Cargo).DeliveredBy.Id
                  << ' ' << Pump.X << ' ' << Pump.Y;
    }
    std::cout << ' ' << Reason << '\n';
}
}

int Playback()
{
    using namespace Weirline;
    Run Session;
    Snapshot(Session.Read(), "start");

    std::string Line;
    while (std::getline(std::cin, Line))
    {
        std::istringstream Input(Line);
        char Kind;
        Player Who{};
        Point Here{};
        if (!(Input >> Kind >> Who.Id))
        {
            return 2;
        }
        if (Kind == 'O')
        {
            int Intent;
            Revision Seen{};
            if (!(Input >> Intent >> Seen.Value >> Here.X >> Here.Y) || Intent < 0 || Intent > 255)
            {
                return 2;
            }
            const auto Outcome = Session.Apply(Who, Here, {static_cast<Action>(Intent), Seen});
            std::cout << "O " << int(Outcome) << '\n';
            if (Outcome == Result::Applied)
            {
                Snapshot(Session.Read(), "order");
            }
        }
        else if (Kind == 'R')
        {
            if (!(Input >> Here.X >> Here.Y) || !Session.Release(Who, Here))
            {
                return 2;
            }
            std::cout << "R\n";
            Snapshot(Session.Read(), "release");
        }
        else
        {
            return 2;
        }
        if (!(Input >> std::ws).eof())
        {
            return 2;
        }
    }
    return std::cin.eof() ? 0 : 2;
}
