#include "StationKit.h"
#include "WeirlineSite.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace Weirline::Recovery
{
namespace
{
bool OccupiedCells(const Bitmap& Sheet)
{
    for (std::size_t Y = 0; Y < Sheet.Height; Y += Tile)
    {
        for (std::size_t X = 0; X < Sheet.Width; X += Tile)
        {
            std::size_t Ink = 0;
            for (std::size_t I = Y; I < Y + Tile; ++I)
                for (std::size_t J = X; J < X + Tile; ++J)
                    if (Sheet.Bgra[4*(I*Sheet.Width + J)+3] > 48) ++Ink;
            if (Ink <= 120 || Ink >= Tile*Tile - 50) return false;
        }
    }
    return true;
}
}

std::optional<StationKit> ReadStation(std::span<const std::uint8_t> Bytes)
{
    static_assert(std::endian::native == std::endian::little);
    const std::uint32_t Header[] = {SiteLayout,48000,Takes};
    if (Bytes.size() != StationBytes || std::memcmp(Bytes.data(), "WLR1", 4) != 0 ||
        std::memcmp(Bytes.data() + 4, Header, sizeof(Header)) != 0) return {};
    constexpr std::size_t Pixels = Tile*Tile*4;
    StationKit Art;
    Art.Poses = {12*Tile, 8*Tile, Bytes.subspan(16, 96*Pixels)};
    Art.Equipment = {4*Tile, Tile, Bytes.subspan(16 + 96*Pixels, 4*Pixels)};
    if (!OccupiedCells(Art.Poses) || !OccupiedCells(Art.Equipment)) return {};
    Bytes = Bytes.subspan(16 + 100*Pixels);
    for (auto& Sound : Art.Audio)
    {
        Sound.resize(Samples);
        std::memcpy(Sound.data(), Bytes.data(), Samples*2);
        Bytes = Bytes.subspan(Samples*2);
        if (std::abs(int(Sound.back())) > 2 ||
            std::none_of(Sound.begin(), Sound.end(), [](auto V) { return std::abs(int(V)) > 100; })) return {};
    }
    return Art;
}
}
