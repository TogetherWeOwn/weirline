#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Weirline::Input
{
enum class Layer : std::uint8_t { Field, Clinic, Rescue, Lost };
enum class Button : std::uint8_t
{
    South, East, West, North, LeftShoulder, RightTrigger, Up, Down, Left, Right,
    RightShoulder, LeftTrigger, LeftStick, RightStick, View, Menu, Count
};
enum class Command : std::uint8_t
{
    Use, Back, Reload, Pack, Sprint, Fire, Closer, Wider, Refit, Depart,
    Desk, Landing, Cot, Taps, First, Second, Treat, Tow, Feedback, Options, Idle
};

constexpr int Slots = int(Button::Count);
constexpr int Configurable = int(Button::Menu);
constexpr int LayerCount = 4;
constexpr int DeadMin = 5;
constexpr int DeadMax = 40;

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
