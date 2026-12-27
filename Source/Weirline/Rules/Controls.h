#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Weirline::Input
{
enum class Layer : std::uint8_t { Field, Clinic, Rescue, Lost, Count };
enum class Button : std::uint8_t
{
    South, East, West, North, LeftShoulder, RightTrigger, Up, Down, Left, Right,
    RightShoulder, LeftTrigger, LeftStick, RightStick, View, Menu, Count
};
enum class Command : std::uint8_t
{
#define WL_COMMAND(Name, Key, Handler) Name,
#include "Commands.inl"
#undef WL_COMMAND
    Options, Idle
};

constexpr int Slots = int(Button::Count);
constexpr int Configurable = int(Button::Menu);
constexpr int LayerCount = int(Layer::Count);
constexpr int DeadMin = 5;
constexpr int DeadMax = 40;

using ActionPage = std::array<Command,Slots>;
using ActionPages = std::array<ActionPage,LayerCount>;

constexpr bool Reachable(const ActionPages& Pages)
{
    std::array<bool,int(Command::Idle)> Assigned{};
    for (const auto& Row : Pages)
    {
        if (Row[int(Button::Menu)]!=Command::Options) return false;
        std::array<bool,int(Command::Idle)> Seen{};
        for (const auto What : Row)
        {
            if (What==Command::Idle) continue;
            if (What>Command::Idle || Seen[int(What)]) return false;
            Seen[int(What)]=Assigned[int(What)]=true;
        }
    }
    for (const bool Bound : Assigned) if (!Bound) return false;
    return true;
}

struct Stick
{
    double X = 0;
    double Y = 0;
    bool Active() const { return X != 0 || Y != 0; }
};
enum class StickUse : std::uint8_t { Move, Aim };
struct StickReading
{
    bool RightHand;
    int Dead;
    Stick Raw;
    Stick Output;
};
Stick Trim(Stick Raw, int Dead);
Stick Planar(Stick Screen, double Compression);
int Axis(double Amount);

class Bindings
{
public:
    Bindings();
    Command Read(Layer Where, Button Which) const;
    std::optional<Button> Find(Layer Where, Command What) const;
    bool Assign(Layer Where, Command What, Button New);
    StickReading Sample(StickUse Use, Stick Left, Stick Right) const;
    std::string Encode() const;
    static std::optional<Bindings> Decode(std::string_view Data);

    int WalkDead = 20;
    int AimDead = 22;
    bool SwapSticks = false;
    bool ReverseAimY = false;
    bool ToggleSprint = false;
    bool Shapes = false;
    bool operator==(const Bindings&) const = default;
private:
    std::array<std::array<Button,Configurable>,LayerCount> Layout;
};

const char* Glyph(Button Which, bool Shapes);
const char* Describe(Command What, Layer Where);
}
