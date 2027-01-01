#include "FieldKit.h"

#include "WeirlineSite.h"

#include <bit>
#include <cmath>
#include <cstring>

namespace Weirline
{
namespace
{
using Word = std::uint32_t;
using Bytes = std::span<const std::uint8_t>;
static_assert(std::endian::native == std::endian::little && sizeof(float) == 4 && sizeof(Light) == 28);

class Cursor
{
public:
    explicit Cursor(Bytes Data) : Rest(Data) {}

    bool End() const { return Rest.empty(); }

    template<class T>
    bool Take(T& Out)
    {
        if (Rest.size() < sizeof(T))
        {
            return false;
        }
        std::memcpy(&Out, Rest.data(), sizeof(T));
        Rest = Rest.subspan(sizeof(T));
        return true;
    }

    bool Picture(Bitmap& Image)
    {
        if (!Take(Image.Width) || !Take(Image.Height) || Image.Width == 0 || Image.Width > 4096 ||
            Image.Height == 0 || Image.Height > 4096)
        {
            return false;
        }
        const auto Count = Image.Width * Image.Height * 4;
        if (Rest.size() < Count)
        {
            return false;
        }
        Image.Bgra = Rest.first(Count);
        Rest = Rest.subspan(Count);
        return true;
    }

    bool Surface(Panel& Part, bool Ground, Word& Budget)
    {
        Word Faces{};
        if (!Picture(Part.Texture) || !Take(Part.Left) || !Take(Part.Top) || !Take(Part.Density) ||
            !Take(Faces) || Faces > Budget || (Faces == 0) != Ground ||
            !(std::abs(Part.Left) <= 80 && std::abs(Part.Top) <= 80 &&
              Part.Density >= 8 && Part.Density <= 240))
        {
            return false;
        }
        if (Ground)
        {
            return Part.Left == -30 && Part.Top == 30 && Part.Texture.Width == Part.Texture.Height &&
                   Part.Density * 60 == float(Part.Texture.Width);
        }
        Budget -= Faces;
        const std::size_t Length = Faces * 9 * sizeof(float);
        if (Rest.size() < Length)
        {
            return false;
        }
        Part.Geometry = Rest.first(Length);
        for (std::size_t I = 0; I < Length; I += 3 * sizeof(float))
        {
            float P[3];
            std::memcpy(P, Part.Geometry.data() + I, sizeof(P));
            const double U = (double(P[0]) - Part.Left) * Part.Density;
            const double V = (Part.Top - P[1] * Foreshortening - P[2] * Rise) * Part.Density;
            if (!(std::abs(P[0]) <= 80 && std::abs(P[1]) <= 80 && std::abs(P[2]) <= 30 &&
                  U >= 0 && U < Part.Texture.Width && V >= 0 && V < Part.Texture.Height))
            {
                return false;
            }
        }
        Rest = Rest.subspan(Length);
        return true;
    }

private:
    Bytes Rest;
};

bool AcceptLight(const Light& L)
{
    return std::abs(L.East) <= 80 && std::abs(L.North) <= 80 && std::abs(L.Height) <= 30 &&
        L.Radius > 0 && L.Radius <= 10 && L.Red >= 0 && L.Red <= 5 && L.Green >= 0 && L.Green <= 5 &&
        L.Blue >= 0 && L.Blue <= 5;
}
}

std::optional<FieldKit> ReadFieldKit(std::span<const std::uint8_t> BytesIn)
{
    Cursor Reader(BytesIn);
    FieldKit Kit{};
    std::array<char, 4> Id{};
    Word Layout{}, Images{}, Parts{}, Lights{};
    if (BytesIn.size() > MaxKitBytes || !Reader.Take(Id) || Id != std::array{'W','L','Y','2'} ||
        !Reader.Take(Layout) || Layout != SiteLayout || !Reader.Take(Images) || Images != Kit.Sheets.size() ||
        !Reader.Take(Parts) || Parts < 2 || Parts > 96 || !Reader.Take(Lights) || Lights > 64)
    {
        return std::nullopt;
    }
    constexpr Word Dimensions[][2] = {
        {3456,1920}, {3456,1920}, {192,192}, {384,384}, {384,384}, {384,384},
        {384,384}, {384,128}, {1024,512}
    };
    static_assert(std::size(Dimensions) == std::size_t(Sheet::Count));
    for (Word I = 0; I < Images; ++I)
    {
        auto& SheetImage = Kit.Sheets[I];
        if (!Reader.Picture(SheetImage) || SheetImage.Width != Dimensions[I][0] ||
            SheetImage.Height != Dimensions[I][1])
        {
            return std::nullopt;
        }
    }
    Kit.Scene.resize(Parts);
    Word FaceBudget = 500000;
    for (Word I = 0; I < Parts; ++I)
    {
        if (!Reader.Surface(Kit.Scene[I], I == 0, FaceBudget))
        {
            return std::nullopt;
        }
    }
    Kit.Lamps.resize(Lights);
    for (auto& Lamp : Kit.Lamps)
    {
        if (!Reader.Take(Lamp) || !AcceptLight(Lamp))
        {
            return std::nullopt;
        }
    }
    if (!Reader.End())
    {
        return std::nullopt;
    }
    return Kit;
}

Pose Facing(double Yaw, int Frame, bool Loaded)
{
    const double Direction = std::remainder(Yaw, 360.0);
    const int Sector = int(std::round(std::abs(Direction) / 45.0));
    return {4 - Sector + (Loaded ? 5 : 0), Frame, Direction < 0 && Sector != 0 && Sector != 4};
}

int Stride(double CmPerSecond, double Steps, double Rest)
{
    if (CmPerSecond < 10)
    {
        return int(std::fmod(Rest, 2.) >= 1);
    }
    return (CmPerSecond >= 340 ? 10 : 2) + int(std::fmod(Steps, 1.) * 8.0);
}
}
