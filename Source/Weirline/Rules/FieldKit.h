#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Weirline
{
enum class Sheet : std::size_t
{
    Boots, Coat, Motor, Shadow, Halo, Lens, Vignette, Stencil, Signs, Count
};

struct Bitmap
{
    std::uint32_t Width;
    std::uint32_t Height;
    std::span<const std::uint8_t> Bgra;
};

struct Panel
{
    Bitmap Texture;
    float Left;
    float Top;
    float Density;
    std::span<const std::uint8_t> Geometry;
};

struct Light
{
    float East, North, Height, Radius;
    float Red, Green, Blue;
};

struct FieldKit
{
    std::array<Bitmap, static_cast<std::size_t>(Sheet::Count)> Sheets;
    std::vector<Panel> Scene;
    std::vector<Light> Lamps;
};

inline constexpr std::size_t MaxKitBytes = 384 * 1024 * 1024;
inline constexpr double Foreshortening = 0.715;
inline constexpr double Rise = 0.6991244524403363;

// Views borrow the file until the render resources have been created.
std::optional<FieldKit> ReadFieldKit(std::span<const std::uint8_t> Bytes);

struct Pose
{
    int Row;
    int Frame;
    bool Mirror;
    bool operator==(const Pose&) const = default;
};

Pose Facing(double Yaw, int Frame, bool Loaded);
int Stride(double CmPerSecond, double Steps, double Rest);
}
