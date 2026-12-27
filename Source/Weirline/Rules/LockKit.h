#pragma once

#include "Crossing.h"
#include "FieldKit.h"

namespace Weirline::Crossing
{
inline constexpr std::size_t Repeats = 4;
inline constexpr std::size_t SlotCount = Repeats * static_cast<std::size_t>(Sample::Count);
inline constexpr std::size_t MaxTrialBytes = 16 * 1024 * 1024;
using Waves = std::array<std::vector<std::int16_t>, SlotCount>;

struct LockKit
{
    Bitmap Watch;
    Bitmap Sparks;
    Waves Clips;
};

// The bitmaps borrow the input. The clips survive the file and remain read only during play.
std::optional<LockKit> ReadLockKit(std::span<const std::uint8_t> Bytes);

struct Cue
{
    Sample Kind;
    std::uint32_t Index;
    float Gain;
    float Pan;
    float Delay;
};

class Returns
{
public:
    explicit Returns(int OutputRate);
    void Fire(const Waves& Sounds, Cue Event);
    void Play(std::span<const std::int16_t> Clip, float Gain, float Pan, float StartAfter);
    void Mix(std::span<float> Stereo);

private:
    struct Voice
    {
        std::span<const std::int16_t> Clip;
        double At = 0;
        float Left = 0;
        float Right = 0;
    };

    double Step;
    std::size_t Next = 0;
    std::array<Voice, 24> Live{};
};
}
