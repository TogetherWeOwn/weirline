#pragma once

#include "ReachGame.h"

namespace Weirline::Reach
{
enum class Local { None, Action, Pin, TrackContract, TrackRecipe, TrackField, Swap, Sprint, Assist, Deadzone, Zoom, Audio, Quit };
struct Option
{
    std::string label;
    Local kind=Local::None;
    Button button=Button::Close;
    int arg=0;
    bool confirm=false;
    bool operator==(const Option&) const=default;
};
struct Row
{
    int icon;
    std::string title, status, detail;
    Option primary{}, secondary{};
    int recipe=-1, job=-1, field=-1;
};
struct Menu
{
    std::string title;
    std::vector<std::string> tabs;
    std::vector<Row> rows;
};
struct Preferences
{
    bool mirror=false, sprint=false, assist=true, silence=false;
    int dead=19, zoom=100;
};
Menu menu(const Land& land,const State& s,int who,int tab,const Preferences& prefs);
struct Focus
{
    Local method=Local::None;
    int id=-1;
    bool matches(const Option& o) const {return method==o.kind && method!=Local::None && id==o.arg;}
    bool active(const State& s) const;
};
enum class RouteHint { None, NextShift, CheckCrew, PackCam, PackSpindle, Challenge, TakeSteps, LiftContract };
struct Route
{
    int site;
    RouteHint hint;
    int pack=-1;
    int passage=-1;
    Route(int destination,RouteHint reason=RouteHint::None):site(destination),hint(reason) {}
};
const char* dockCargo(const Land& land,const State& s,int who,Bay side);
Route guidance(const Land& land,const State& s,int who,Focus focus={});
inline int objective(const Land& land,const State& s,int who,Focus focus={})
{
    return guidance(land,s,who,focus).site;
}
}
