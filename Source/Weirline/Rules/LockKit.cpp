#include "LockKit.h"
#include "WeirlineSite.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace Weirline::Crossing
{
namespace
{
constexpr int Cells = 6;
constexpr std::size_t Header = 16;
constexpr std::size_t WatchBytes = 1152 * 960 * 4;
constexpr std::size_t SparkBytes = 576 * 576 * 4;
static_assert(std::endian::native == std::endian::little);

std::uint32_t Number(const std::uint8_t* P)
{
    std::uint32_t Word;
    std::memcpy(&Word, P, sizeof(Word));
    return Word;
}

bool Complete(const Bitmap& Sheet)
{
    const auto Side = Sheet.Width / Cells;
    for (unsigned Row = 0; Row < Sheet.Height; Row += Side)
    {
        for (unsigned Col = 0; Col < Sheet.Width; Col += Side)
        {
            unsigned Ink = 0;
            for (unsigned Y = Row; Y < Row + Side; ++Y)
            {
                for (unsigned X = Col; X < Col + Side; ++X)
                {
                    if (Sheet.Bgra[4 * (X + Y * Sheet.Width) + 3] > 16) ++Ink;
                }
            }
            if (Ink < 12 || Ink == Side * Side) return false;
        }
    }
    return true;
}

float Protect(float Value)
{
    if (std::abs(Value) <= .85f) return Value;
    return std::copysign(.85f + .14f * std::tanh((std::abs(Value) - .85f) / .14f), Value);
}
}

std::optional<LockKit> ReadLockKit(std::span<const std::uint8_t> Bytes)
{
    if (Bytes.size() < Header + WatchBytes + SparkBytes || Bytes.size() > MaxTrialBytes ||
        std::memcmp(Bytes.data(), "WLS1", 4) != 0 || Number(Bytes.data()+4) != SiteLayout ||
        Number(Bytes.data()+8) != 48000 || Number(Bytes.data()+12) != SlotCount) return {};
    LockKit Art;
    Art.Watch = {1152,960,Bytes.subspan(Header,WatchBytes)};
    Art.Sparks = {576,576,Bytes.subspan(Header+WatchBytes,SparkBytes)};
    Bytes = Bytes.subspan(Header + WatchBytes + SparkBytes);
    for (auto& Clip : Art.Clips)
    {
        if (Bytes.size() < 4) return {};
        const auto Frames = Number(Bytes.data());
        Bytes = Bytes.subspan(4);
        if (Frames < 960 || Frames > 86400 || Frames * 2 > Bytes.size()) return {};
        Clip.resize(Frames);
        std::memcpy(Clip.data(), Bytes.data(), Frames * 2);
        Bytes = Bytes.subspan(Frames * 2);
        if (std::abs(int(Clip.back())) > 2 ||
            std::none_of(Clip.begin(), Clip.end(), [](auto V) { return std::abs(int(V)) > 50; })) return {};
    }
    if (!Bytes.empty() || !Complete(Art.Watch) || !Complete(Art.Sparks)) return {};
    return Art;
}

Returns::Returns(int OutputRate) : Step(48000. / std::clamp(OutputRate, 16000, 192000)) {}

void Returns::Fire(const Waves& Sounds, Cue Event)
{
    if (Event.Kind >= Sample::Count) return;
    Play(Sounds[Repeats * static_cast<std::size_t>(Event.Kind) + Event.Index % Repeats],
         Event.Gain, Event.Pan, Event.Delay);
}

void Returns::Play(std::span<const std::int16_t> Clip, float Level, float Pan, float StartAfter)
{
    if (Clip.empty() || !std::isfinite(Pan) || !std::isfinite(Level) ||
        !std::isfinite(StartAfter) || Level <= 0) return;
    auto& V = Live[(Next++) % Live.size()];
    V.Clip = Clip;
    V.At = -48000. * std::clamp(StartAfter, 0.f, .2f);
    const float Gain = std::min(Level, 1.f) / 32768.f;
    V.Left = Gain * (1.f - std::clamp(Pan, 0.f, .95f));
    V.Right = Gain * (1.f - std::clamp(-Pan, 0.f, .95f));
}

void Returns::Mix(std::span<float> Stereo)
{
    bool Active = false;
    for (auto& V : Live)
    {
        if (V.Clip.empty()) continue;
        Active = true;
        for (std::size_t I = 0; I + 1 < Stereo.size(); I += 2, V.At += Step)
        {
            if (V.At < 0) continue;
            const auto J = static_cast<std::size_t>(V.At);
            if (J + 1 >= V.Clip.size())
            {
                V.Clip = {};
                break;
            }
            const float Fraction = float(V.At - double(J));
            const float S = V.Clip[J] + Fraction * (V.Clip[J+1] - V.Clip[J]);
            Stereo[I] += S * V.Left;
            Stereo[I+1] += S * V.Right;
        }
    }
    if (Active)
    {
        for (auto& Value : Stereo) Value = Protect(Value);
    }
}
}
