#include "StationKit.h"
#include "LockKit.h"
#include "WeirlineSite.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>

namespace
{
using namespace Weirline::Recovery;
using Pixels = std::vector<std::uint8_t>;

void Require(bool Good, const char* What)
{
    if (Good) return;
    std::cerr << "FAIL " << What << '\n';
    std::exit(1);
}

Pixels Station()
{
    Pixels Data(StationBytes);
    std::memcpy(Data.data(), "WLR1", 4);
    const std::uint32_t Header[] = {Weirline::SiteLayout,48000,Takes};
    std::memcpy(Data.data()+4, Header, sizeof(Header));
    for (std::size_t I = 0; I < 100*Tile*Tile; ++I)
        if (I % Tile == 3 || I % Tile == 4) Data[16 + 4*I + 3] = 255;
    for (std::size_t I = 0; I < Takes; ++I)
        Data[16 + 4*100*Tile*Tile + I*Samples*2 + 17] = 45;
    return Data;
}

void Play(const Pixels& Data)
{
    auto Read = ReadStation(Data);
    Require(Read.has_value(), "station data");
    Require(Read->Poses.Width == 1536 && Read->Poses.Height == 1024 &&
            Read->Equipment.Width == 512 && Read->Equipment.Height == 128, "sheet bounds");
    Weirline::Crossing::Returns Player(48000);
    std::vector<float> Audio(2*Samples+512);
    for (const auto& Wave : Read->Audio)
    {
        std::fill(Audio.begin(), Audio.end(), 0.f);
        Player.Play(Wave, .67f, 0.f, 0.f);
        Player.Mix(Audio);
        float Peak = 0;
        for (std::size_t I = 0; I < Audio.size(); I += 2)
        {
            Require(Audio[I] == Audio[I+1] && std::abs(Audio[I]) < .7f, "centred safe voice");
            Peak = std::max(Peak,std::abs(Audio[I]));
        }
        Require(Peak > .002f && Audio.back() == 0, "station voice missing or leaking");
    }
}
}

int main(int argc, char** argv)
{
    if (argc > 1)
    {
        std::ifstream File(argv[1], std::ios::binary);
        Require(File.good(), "no station kit");
        Play(Pixels(std::istreambuf_iterator<char>(File),{}));
        std::cout << "PASS private relief kit and all voices\n";
        return 0;
    }
    Pixels Bytes = Station();
    Play(Bytes);
    for (int I : {0,4,8,12})
    {
        Bytes[I] ^= 0x40;
        Require(!ReadStation(Bytes), "bad header");
        Bytes[I] ^= 0x40;
    }
    Bytes.push_back(1);
    Require(!ReadStation(Bytes), "trailing data");
    Bytes.pop_back();
    Bytes.back() = 32;
    Require(!ReadStation(Bytes), "unfaded clip");
    Bytes.pop_back();
    Require(!ReadStation(Bytes), "short data");
    Bytes = Station();
    std::fill(Bytes.end()-Samples*2, Bytes.end(), std::uint8_t{0});
    Require(!ReadStation(Bytes), "silent clip");
    Bytes = Station();
    std::fill_n(Bytes.begin()+16, 12*Tile*Tile*4, std::uint8_t{0});
    Require(!ReadStation(Bytes), "missing pose");
    Bytes = Station();
    std::fill_n(Bytes.begin()+16+4*96*Tile*Tile, 4*4*Tile*Tile, std::uint8_t{255});
    Require(!ReadStation(Bytes), "opaque objects");
    std::cout << "PASS station sheets and playback\n";
}
