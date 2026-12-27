#include "Controls.h"

#include <algorithm>
#include <cmath>

namespace Weirline::Input
{
namespace
{
using enum Command;
using Set = std::array<Command, Slots>;
constexpr Set Yard{Use,Back,Reload,Pack,Sprint,Fire,Closer,Wider,Refit,Depart,Idle,Idle,Idle,Idle,Feedback,Options};
constexpr Set Clinic{Use,Back,First,Second,Idle,Idle,Desk,Landing,Cot,Taps,Idle,Idle,Idle,Idle,Feedback,Options};
constexpr Set Aid{Use,Back,Reload,Pack,Sprint,Fire,Closer,Wider,Treat,Tow,Idle,Idle,Idle,Idle,Feedback,Options};
constexpr Set Lost{Idle,Idle,First,Second,Idle,Idle,Closer,Wider,Idle,Idle,Idle,Idle,Idle,Idle,Feedback,Options};
constexpr std::array Defaults{Yard, Clinic, Aid, Lost};
static_assert(Defaults.size()==LayerCount);

constexpr bool Reachable()
{
    std::array<bool,int(Command::Idle)> Assigned{};
    for (const auto& Row : Defaults)
    {
        if (Row[int(Button::Menu)]!=Options) return false;
        std::array<bool,int(Command::Idle)> Seen{};
        for (const auto What : Row)
        {
            if (What==Idle) continue;
            if (Seen[int(What)]) return false;
            Seen[int(What)]=Assigned[int(What)]=true;
        }
    }
    return std::find(Assigned.begin(),Assigned.end(),false)==Assigned.end();
}
static_assert(Reachable(), "Every command needs a gamepad binding. Keep Menu for settings and assign each action once per context.");

constexpr std::array Xbox{"A","B","X","Y","LB","RT","UP","DN","LEFT","RIGHT","RB","LT","LS","RS","VIEW","MENU"};
constexpr std::array Symbols{"CROSS","O","SQ","TRI","L1","R2","UP","DN","LEFT","RIGHT","R1","L2","L3","R3","PAD","OPT"};
static_assert(Xbox.size()==Slots && Symbols.size()==Slots);

constexpr std::string_view Prefix = "WL01";
}

Stick Trim(Stick Raw, int Dead)
{
    if (!std::isfinite(Raw.X) || !std::isfinite(Raw.Y) || Dead < DeadMin || Dead > DeadMax) return {};
    Raw.X = std::clamp(Raw.X,-1.,1.);
    Raw.Y = std::clamp(Raw.Y,-1.,1.);
    const double Length = std::hypot(Raw.X,Raw.Y);
    const double Cut = Dead / 100.;
    if (Length <= Cut) return {};
    const double Response = (std::min(1.,Length) - Cut) / (1. - Cut);
    return {Response * Raw.X / Length,Response * Raw.Y / Length};
}

Stick Planar(Stick Screen, double Compression)
{
    if (!Screen.Active() || !(Compression > 0) || Compression > 1.) return {};
    const double North = Screen.Y / Compression;
    const double East = Screen.X;
    const double Scale = std::hypot(Screen.X,Screen.Y) / std::hypot(North,East);
    return {North*Scale,East*Scale};
}

StickReading Bindings::Sample(StickUse Use, Stick Left, Stick Right) const
{
    const bool Aim = Use == StickUse::Aim;
    const bool Hand = Aim != SwapSticks;
    const int Dead = Aim ? AimDead : WalkDead;
    Stick Raw = Hand ? Right : Left;
    if (!std::isfinite(Raw.X) || !std::isfinite(Raw.Y)) Raw = {};
    Stick Out = Trim(Raw,Dead);
    if (Aim && ReverseAimY) Out.Y = -Out.Y;
    return {Hand,Dead,Raw,Out};
}

int Axis(double Amount)
{
    return int(Amount > .02) - int(Amount < -.02);
}

Bindings::Bindings()
{
    for (auto& Row : Layout)
        for (int I=0; I<Configurable; ++I) Row[I]=Button(I);
}

Command Bindings::Read(Layer Where, Button Which) const
{
    if (int(Where)>=LayerCount || int(Which)>=Slots) return Idle;
    if (Which==Button::Menu) return Options;
    const Button Slot = Layout[int(Where)][int(Which)];
    return Defaults[int(Where)][int(Slot)];
}

std::optional<Button> Bindings::Find(Layer Where, Command What) const
{
    if (What != Idle)
        for (int I=0; I<Slots; ++I)
            if (Read(Where,Button(I))==What) return Button(I);
    return {};
}

bool Bindings::Assign(Layer Where, Command What, Button New)
{
    if (int(New)>=Configurable || What==Options) return false;
    const auto Old = Find(Where,What);
    if (!Old) return false;
    auto& Row = Layout[int(Where)];
    std::swap(Row[int(*Old)],Row[int(New)]);
    return true;
}

std::string Bindings::Encode() const
{
    std::string Buffer{Prefix};
    for (const int Dead : {WalkDead,AimDead})
    {
        if (Dead<DeadMin || Dead>DeadMax) return {};
        Buffer += char('0'+Dead/10);
        Buffer += char('0'+Dead%10);
    }
    for (const bool Enabled : {SwapSticks,ReverseAimY,ToggleSprint,Shapes})
        Buffer += Enabled ? '1' : '0';
    for (const auto& Row : Layout)
        for (Button Slot : Row) Buffer += char('A'+int(Slot));
    return Buffer;
}

std::optional<Bindings> Bindings::Decode(std::string_view Data)
{
    if (!Data.starts_with(Prefix) || Data.size()!=Prefix.size()+8+LayerCount*Configurable) return {};
    Bindings Result;
    auto I=Prefix.size();
    for (int* Dead : {&Result.WalkDead,&Result.AimDead})
    {
        const int Tens=Data[I++]-'0', Ones=Data[I++]-'0';
        if (Tens<0 || Tens>9 || Ones<0 || Ones>9) return {};
        *Dead=Tens*10+Ones;
        if (*Dead<DeadMin || *Dead>DeadMax) return {};
    }
    for (bool* Flag : {&Result.SwapSticks,&Result.ReverseAimY,&Result.ToggleSprint,&Result.Shapes})
    {
        const char Value=Data[I++];
        if (Value!='1' && Value!='0') return {};
        *Flag=Value=='1';
    }
    for (auto& Row : Result.Layout)
    {
        std::array<bool,Configurable> Used{};
        for (auto& Slot : Row)
        {
            const int Value=Data[I++]-'A';
            if (Value<0 || Value>=Configurable || Used[Value]) return {};
            Used[Value]=true;
            Slot=Button(Value);
        }
    }
    return Result;
}

const char* Glyph(Button Which, bool Shapes)
{
    return int(Which)<Slots ? (Shapes ? Symbols : Xbox)[int(Which)] : "?";
}

const char* Describe(Command What, Layer Where)
{
    switch (What)
    {
    case Use: return Where==Layer::Clinic ? "Approach or use" : "Motor or clinic";
    case Back: return Where==Layer::Clinic ? "Leave clinic" : "Set down";
    case Pack: return Where==Layer::Rescue ? "Take or bank pack" : "Core or filter";
    case First: return Where==Layer::Lost ? "Return to depot" : "First choice";
    case Second: return Where==Layer::Lost ? "Return to clinic" : "Second choice";
    case Sprint: return "Sprint";
    case Reload: return "Reload";
    case Fire: return "Fire";
    case Closer: return "Zoom in";
    case Wider: return "Zoom out";
    case Refit: return "Refit core";
    case Depart: return "Next trip";
    case Desk: return "Desk";
    case Landing: return "Landing";
    case Cot: return "Cot";
    case Taps: return "Taps";
    case Treat: return "Treat";
    case Tow: return "Tow or admit";
    case Feedback: return "Mark and feedback";
    case Options: return "Controller options";
    default: return "";
    }
}
}
