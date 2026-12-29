#pragma once

#include "ReachMap.h"
#include <algorithm>

namespace Weirline::Reach
{
inline Vec constrainCamera(Fence box,Vec span,Vec at,Vec wanted)
{
    auto inset=[](float target,float low,float high,float across)
    {
        if(high-low<across) return .5f*(low+high);
        return std::clamp(target,low+.5f*across,high-.5f*across);
    };
    float x=inset(wanted.x,box.low.x,box.high.x,span.x);
    float y=inset(wanted.y-.016f*span.y,box.low.y,box.high.y,span.y)+.016f*span.y;
    return {std::clamp(x,at.x-.25f*span.x,at.x+.25f*span.x),
            std::clamp(y,at.y-.21f*span.y,at.y+.20f*span.y)};
}
}
