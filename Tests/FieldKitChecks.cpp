#include "FieldKit.h"
#include "Run.h"
#include "WeirlineSite.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <numbers>
#include <string_view>

namespace
{
using namespace Weirline;
using Word = std::uint32_t;
using Buffer = std::vector<std::uint8_t>;

void RequireKit(bool Pass, const char* Message)
{
    if (!Pass)
    {
        std::cerr << "FAIL " << Message << "\n";
        std::exit(1);
    }
}

template<class T>
void Write(Buffer& Data, const T& Value)
{
    const auto Offset = Data.size();
    Data.resize(Offset + sizeof(T));
    std::memcpy(Data.data() + Offset, &Value, sizeof(T));
}

template<class T>
void RejectChange(Buffer& Data, std::size_t Index, T Bad, const char* Reason)
{
    std::array<std::uint8_t, sizeof(T)> Old;
    RequireKit(Index + sizeof(T) <= Data.size(), "invalid case");
    std::memcpy(Old.data(), Data.data() + Index, sizeof(T));
    std::memcpy(Data.data() + Index, &Bad, sizeof(T));
    RequireKit(!ReadFieldKit(Data), Reason);
    std::memcpy(Data.data() + Index, Old.data(), sizeof(T));
}

void Texture(Buffer& Data, Word Width, Word Height)
{
    Write(Data, Width);
    Write(Data, Height);
    Data.resize(Data.size() + std::size_t(Width) * Height * 4, 255);
}

void Structure()
{
    Buffer Data;
    Data.reserve(64*1024*1024);
    Write(Data, std::array{'W','L','Y','2'});
    Write(Data, SiteLayout);
    Write(Data, 9u);
    Write(Data, 2u);
    Write(Data, 1u);
    for (int I = 0; I < 2; ++I)
    {
        Texture(Data, 3456, 1920);
    }
    Texture(Data, 192, 192);
    for (int I = 0; I < 4; ++I)
    {
        Texture(Data, 384, 384);
    }
    Texture(Data, 384, 128);
    Texture(Data, 1024, 512);
    Texture(Data, 480, 480);
    Write(Data, std::array{-30.f, 30.f, 8.f});
    Write(Data, 0u);
    Texture(Data, 16, 16);
    const auto PanelHead = Data.size();
    Write(Data, std::array{0.f, 1.f, 8.f});
    Write(Data, 1u);
    Write(Data, std::array{0.f,0.f,0.f, 1.f,0.f,0.f, 0.f,1.f,0.f});
    Write(Data, Light{0,0,1,1,1,1,1});
    auto Model = ReadFieldKit(Data);
    RequireKit(Model && Model->Lamps.size() == 1 && Model->Scene.size() == 2 &&
               Model->Scene[1].Geometry.size() == 36 && Model->Sheets[2].Bgra[0] == 255, "good kit refused");
    RejectChange(Data, 0, 'Q', "unknown format accepted");
    RejectChange(Data, 4, SiteLayout ^ 1u, "old collision layout accepted");
    RejectChange(Data, 8, 8u, "missing sheet accepted");
    RejectChange(Data, 12, 0xffffffffu, "oversized scene accepted");
    RejectChange(Data, 16, 65u, "light budget ignored");
    RejectChange(Data, 20, 1u, "wrong cell dimensions accepted");
    RejectChange(Data, 24, 0x80000000u, "overflowing texture accepted");
    RejectChange(Data, PanelHead+8, 0.f, "invalid density accepted");
    RejectChange(Data, PanelHead+12, 0xffffffffu, "oversized mesh accepted");
    RejectChange(Data, PanelHead+16, -100.f, "off-sheet UV accepted");
    RejectChange(Data, PanelHead+28, std::numeric_limits<float>::quiet_NaN(), "invalid vertex accepted");
    RejectChange(Data, Data.size()-4, std::numeric_limits<float>::infinity(), "invalid light accepted");
    const auto Span = std::span(Data);
    for (const auto End : {std::size_t(0), std::size_t(27), PanelHead-1, PanelHead+28, Data.size()-1})
    {
        RequireKit(!ReadFieldKit(Span.first(End)), "truncated kit accepted");
    }
    RequireKit(ReadFieldKit(Data).has_value(), "bad case damaged control");
    Data.push_back(1);
    RequireKit(!ReadFieldKit(Data), "extra byte accepted");
}

void Locomotion()
{
    RequireKit(Facing(0,0,false) == Pose{4,0,false}, "north");
    RequireKit(Facing(90,3,false) == Pose{2,3,false}, "east");
    RequireKit(Facing(-135,10,true) == Pose{6,10,true}, "loaded southwest");
    RequireKit(Facing(360+180,7,true) == Pose{5,7,false}, "loaded south");
    RequireKit(Facing(315,4,false) == Pose{3,4,true}, "northwest");
    for (int I = 0; I < 8; ++I)
    {
        RequireKit(Stride(WalkSpeed,I/8.,0.) == I+2, "walking sequence");
        RequireKit(Stride(CarrySprintSpeed,I/8.,0.) == I+10, "laden running sequence");
        RequireKit(Stride(SprintSpeed,I/8.,0.) == I+10, "running sequence");
    }
    RequireKit(Stride(0,0.,.9) == 0 && Stride(0,0.,1.1) == 1, "idle breath");
    for (const auto& Piece : Site)
    {
        const double A = -Piece.Yaw * std::numbers::pi / 180.;
        for (const int Lane : {-92,0,92})
        {
            for (int X = Depot.X - 92; X <= Pump.X; ++X)
            {
                const double U = X-Piece.North;
                const double V = Lane-Piece.East;
                const double DX = std::max(0., std::abs(U*std::cos(A)-V*std::sin(A))-Piece.Depth/2.);
                const double DY = std::max(0., std::abs(U*std::sin(A)+V*std::cos(A))-Piece.Width/2.);
                RequireKit(DX*DX+DY*DY > 34.*34., "spawn or delivery lane obstructed");
            }
        }
    }
}
}

int main(int Argc, char** Argv)
{
    if (Argc == 2)
    {
        std::ifstream Input(Argv[1], std::ios::binary | std::ios::ate);
        const auto Size = Input.tellg();
        RequireKit(Size > 0 && std::size_t(Size) <= MaxKitBytes, "missing or excessive kit");
        Buffer Data(static_cast<std::size_t>(Size));
        Input.seekg(0);
        RequireKit(bool(Input.read(reinterpret_cast<char*>(Data.data()), std::streamsize(Size))), "read error");
        const auto Kit = ReadFieldKit(Data);
        RequireKit(Kit.has_value(), "candidate is incompatible");
        std::size_t Triangles = 0;
        for (const auto& P : Kit->Scene)
        {
            Triangles += P.Geometry.size() / 36;
        }
        std::cout << "PASS " << Kit->Scene.size() << " layers, " << Triangles
                  << " triangles, " << Kit->Lamps.size() << " lights\n";
        return 0;
    }
    RequireKit(Argc == 1, "pass zero arguments or a local kit");
    Structure();
    Locomotion();
    std::cout << "PASS field kit, pose selection and clear delivery lanes\n";
}
