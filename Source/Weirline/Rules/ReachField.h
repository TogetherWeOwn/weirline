#pragma once

#include "ReachEconomy.h"
#include "ReachMap.h"

namespace Weirline::Reach
{
enum class Subject { Survey, Caches, Hunt };
struct FieldJob
{
    const char* name;
    const char* instructions;
    Zone area;
    Subject subject;
    int amount, reward, icon;
    Hostile hunt=Hostile::Forager;
};
struct Lesson
{
    const char* name;
    const char* instructions;
    int cost, renown, icon;
};
std::span<const FieldJob> fieldJobs();
const Lesson& lesson(Skill skill);
bool matches(const FieldJob& job,const Station& site);
bool matches(const FieldJob& job,const Nest& nest);
int progress(const FieldJob& job,const Land& land,const Camp& c);
Result claimField(const Land& land,Camp& c,int id);
Result study(Camp& c,Skill skill);
}
