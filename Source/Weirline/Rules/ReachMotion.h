#pragma once

#include "ReachGame.h"
#include <optional>

namespace Weirline::Reach
{
class Motion
{
public:
    void update(const Land& land,const State& state,int owner,float seconds);
    void reset();
    std::optional<Vec> crew(int index) const;
    std::optional<Vec> threat(int index) const;
private:
    struct Track
    {
        std::optional<Vec> shown;
        Vec sample{};
        float hp=0, stride=0;
    };
    std::array<Track,CrewSize> runners{};
    std::vector<Track> foes;
    int lastFrame=-1, lastOwner=-1, lastDay=-1;
    Vec observer{};
    float remaining=0, age=0;
};
}
