#pragma once

#include "ReachMap.h"
#include <algorithm>

namespace Weirline::Reach
{
struct Framing
{
    Vec lead;
    float width=1;
};

inline Framing frameDuel(Vec span,Vec lead,Vec toBoss)
{
    const float facing=std::clamp((lead.unit().dot(toBoss.unit())-.5f)*3.f,0.f,1.f);
    const float weight=facing*std::clamp((27.f-toBoss.size())/5.f,0.f,1.f);
    if(weight<=0) return {lead};
    const float across=std::abs(toBoss.x)/(.51f*span.x);
    const float along=std::abs(toBoss.y)/((toBoss.y>0?.43f:.365f)*span.y);
    const float width=1+weight*(std::clamp(std::max(across,along),1.f,1.34f)-1);
    const auto room=span*width;
    const Vec both{std::clamp(lead.x,toBoss.x-.26f*room.x,toBoss.x+.26f*room.x),
                   std::clamp(lead.y,toBoss.y-.23f*room.y,toBoss.y+.155f*room.y)};
    return {lead+(both-lead)*weight,width};
}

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
