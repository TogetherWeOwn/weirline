#include "Recovery.h"

#include <iostream>
#include <sstream>
#include <string>

namespace
{
using namespace Weirline;
using namespace Weirline::Recovery;

void Freight(const State& StateNow, const char* Reason)
{
    std::cout << "S " << StateNow.Version.Value;
    if (const auto* P = std::get_if<AtRest>(&StateNow.Cargo))
        std::cout << " 0 -1 " << P->Where.X << ' ' << P->Where.Y;
    else if (const auto* T = std::get_if<InTransit>(&StateNow.Cargo))
        std::cout << " 1 " << T->Carrier.Id << " 0 0";
    else
        std::cout << " 2 " << std::get<Installed>(StateNow.Cargo).DeliveredBy.Id << ' ' << Pump.X << ' ' << Pump.Y;
    std::cout << ' ' << Reason << '\n';
}

struct Place
{
    Point Site;
    Player Carrier;
};

Place Location(const auto& Body)
{
    if (const auto* P = std::get_if<AtRest>(&Body)) return {P->Where, {-1}};
    if (const auto* T = std::get_if<InTransit>(&Body)) return {T->Origin, T->Carrier};
    return {Pump, {-1}};
}

void Incident(const Report& Case, int Last)
{
    const auto Display = [&](int Stage, Player Owner, Place Where, bool Open = false, bool Up = false,
                             int StateOfPack = 0, Place Bag = {{0,0},{-1}})
    {
        std::cout << "I " << Case.Version.Value << ' ' << Stage << ' ' << Owner.Id << ' ' << Where.Carrier.Id
                  << ' ' << Where.Site.X << ' ' << Where.Site.Y << ' ' << Open << ' ' << Up << ' '
                  << StateOfPack << ' ' << Bag.Carrier.Id << ' ' << Bag.Site.X << ' ' << Bag.Site.Y << ' ' << Last << '\n';
    };
    if (const auto* Help = std::get_if<Down>(&Case.Subject))
        Display(1, Help->Patient, Location(Help->Position));
    else if (const auto* Awake = std::get_if<Treated>(&Case.Subject))
        Display(2, Awake->Patient, {Awake->Where, {-1}});
    else if (const auto* Lost = std::get_if<Loss>(&Case.Subject))
    {
        const Place Body = Location(Lost->Body);
        const auto Gear = [&](int Stage, Place Where)
        {
            Display(std::holds_alternative<CheckedIn>(Lost->Body) ? 4 : 3, Lost->Owner, Body,
                    Lost->Rules == Region::Contested, Lost->Restart.has_value(), Stage, Where);
        };
        if (std::holds_alternative<Attached>(Lost->Pack)) Gear(0, {Body.Site, {-1}});
        else if (const auto* Bank = std::get_if<Deposited>(&Lost->Pack)) Gear(3, {Pump, Bank->Recipient});
        else Gear(std::holds_alternative<AtRest>(Lost->Pack) ? 1 : 2, Location(Lost->Pack));
    }
}
}

int main()
{
    using namespace Weirline;
    using namespace Weirline::Recovery;
    Exercise Session;
    Freight(Session.Read(), "start");
    std::string Line;
    bool Started = false;
    while (std::getline(std::cin, Line))
    {
        std::istringstream Row(Line);
        char Kind;
        Player Who{};
        Point Here{};
        if (!(Row >> Kind >> Who.Id) || Who.Id < 0) return 2;
        if (Kind == 'B')
        {
            std::string Mode;
            if (!(Row >> Mode) || Started || !Session.Injure(Who, {-506,0})) return 2;
            if (Mode == "protected" || Mode == "contested")
            {
                if (!Session.RecordLoss(Mode == "contested" ? Region::Contested : Region::Protected)) return 2;
            }
            else if (Mode != "aid") return 2;
            Started = true;
            Incident(Session.ReadCase(), 255);
        }
        else if (!Started) return 2;
        else if (Kind == 'D' || Kind == 'R')
        {
            if (!(Row >> Here.X >> Here.Y)) return 2;
            const auto Version = Session.ReadCase().Version;
            if (!Session.Release(Who, Here)) return 2;
            if (Session.ReadCase().Version == Version)
            {
                std::cout << "R\n";
                Freight(Session.Read(), "release");
            }
            else
            {
                std::cout << "D\n";
                Incident(Session.ReadCase(), int(Intent::SetDown));
            }
        }
        else
        {
            int Which;
            Revision Seen{};
            if (!(Row >> Which >> Seen.Value >> Here.X >> Here.Y) || Which < 0 || Which > 255) return 2;
            if (Kind == 'O')
            {
                const auto Outcome = Session.Apply(Who, Here, {Action(Which), Seen});
                std::cout << "O " << int(Outcome) << '\n';
                if (Outcome == Result::Applied) Freight(Session.Read(), "order");
            }
            else if (Kind == 'A')
            {
                const auto Outcome = Session.Act({Who, Here, Relation::Partner}, {Intent(Which), Seen});
                std::cout << "A " << int(Outcome) << '\n';
                if (Outcome == Reply::Applied) Incident(Session.ReadCase(), Which);
            }
            else return 2;
        }
        if (!(Row >> std::ws).eof()) return 2;
    }
    return Started ? 0 : 2;
}
