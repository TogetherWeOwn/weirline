#pragma once

#include "ReachGame.h"

namespace Weirline::Reach
{
enum class Local { None, Action, Pin, Swap, Sprint, Assist, Deadzone, Zoom, Audio, Quit };
struct Option
{
    std::string label;
    Local kind=Local::None;
    Button button=Button::Close;
    int arg=0;
    bool confirm=false;
};
struct Row
{
    int icon;
    std::string title, status, detail;
    Option primary{}, secondary{};
    int recipe=-1, job=-1;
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
int objective(const Land& land,const State& s,int who);
const char* verb(Site kind);
}
