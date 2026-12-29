#pragma once

#include "ReachGame.h"

namespace Weirline::Reach
{
using Bytes=std::vector<std::uint8_t>;
struct Frame
{
    int owner=-1;
    State state;
};
Bytes encode(const State& state,int owner);
bool decode(std::span<const std::uint8_t> data,const Land& land,Frame& out);
}
