#include "ReachView.h"
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;
int main()
{
    for(auto scene:{Zone::Lowlands,Zone::Condenser,Zone::PressureVault,Zone::Headland,Zone::Glacier,Zone::Tollwater,Zone::Dock})
        for(float width:{27.f,40.f,60.f,82.f})
            for(float ratio:{1.3333f,1.7778f,2.4f})
            {
                const auto box=extent(scene);
                const Vec span{width,width/(ratio*.72f)};
                for(float x:{0.4f,1.f,6.f,16.f,24.f,45.f})
                    for(float y:{.4f,3.8f,12.f,35.f,52.f})
                        for(float side:{-1.f,1.f})
                        {
                            const Vec at=side>0?box.high-Vec{x,y}:box.low+Vec{x,y};
                            for(Vec lead:{Vec{0,6},Vec{0,-6},Vec{6,0},Vec{-6,0}})
                            {
                                const Vec view=constrainCamera(box,span,at,at+lead);
                                const float u=.5f+(at.x-view.x)/span.x;
                                const float v=.516f+(at.y-view.y)/span.y;
                                assert(u>.23f && u<.77f && v>.29f && v<.75f);
                            }
                        }
            }
    const auto box=extent(Zone::Condenser);
    const auto intro=constrainCamera(box,{40,31},Sump,Sump+Vec{1.5f,0});
    assert(intro.x>=196 && intro.x<198);
    const Vec point{212,27};
    const Vec ahead=point+Vec{3,5};
    assert(constrainCamera(box,{40,31},point,ahead)==ahead);
    const Vec runner{109.7f,181.52f},auger{125,195},span{32,25};
    const auto offset=auger-runner;
    for(float lead:{1.55f,5.8f})
    {
        const auto aim=offset.unit()*lead;
        const auto wide=frameDuel(span,aim,offset);
        const Vec room=span*wide.width;
        const auto center=constrainCamera(extent(Zone::Glacier),room,runner,runner+wide.lead);
        const float u=.5f+(auger.x-center.x)/room.x;
        const float v=.516f+(auger.y-center.y)/room.y;
        assert(u>.5f && u<.82f && v>.51f && v<.76f);
        assert(.516f+(runner.y-center.y)/room.y>.31f);
        const auto away=frameDuel(span,aim,offset*(-1));
        const auto close=frameDuel(span,aim,aim);
        const auto distant=frameDuel(span,aim,offset*2);
        for(auto original:{away,close,distant,frameDuel(span,aim,{})})
            assert(original.lead==aim && original.width==1);
    }
    std::puts("Camera insets at the perimeter and keeps free aiming across wide and tall displays.");
}
