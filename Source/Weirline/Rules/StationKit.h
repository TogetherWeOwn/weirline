#pragma once

#include "FieldKit.h"

namespace Weirline::Recovery
{
enum class Voice : std::uint8_t { Pouch, Strip, Wrap, Buckle, Tow, Rise, Count };
inline constexpr std::size_t Variants = 3;
inline constexpr std::size_t Takes = static_cast<std::size_t>(Voice::Count) * Variants;
inline constexpr std::size_t Samples = 57600;
inline constexpr std::size_t Tile = 128;
inline constexpr std::size_t StationBytes = 16 + 4*100*Tile*Tile + 2*Takes*Samples;
using Recordings = std::array<std::vector<std::int16_t>,Takes>;

struct StationKit
{
    Bitmap Poses;
    Bitmap Equipment;
    Recordings Audio;
};

// Keep the bytes alive while uploading the sheets. The mixer owns its samples.
std::optional<StationKit> ReadStation(std::span<const std::uint8_t> Bytes);
}
