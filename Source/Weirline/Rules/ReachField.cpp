#include "ReachField.h"

namespace Weirline::Reach
{
namespace
{
constexpr FieldJob Work[]={
    {"High water","Take three tide readings near the lowland crossings. Stay still while the tripod locks.",Zone::Lowlands,Subject::Survey,3,68,Gauge},
    {"A clean start","Empty three lowland cases. A partly full case stays on the list.",Zone::Lowlands,Subject::Caches,3,38,Pack},
    {"Hard shell","Hunt two lowland Hammerbacks. Step aside when their arms rise.",Zone::Lowlands,Subject::Hunt,2,75,Armor,Hostile::Brute},
    {"Overwatch","Defeat five bank scouts on the surface. Break the line of fire when they take aim.",Zone::Lowlands,Subject::Hunt,5,116,Longshot,Hostile::Rifle},
    {"Shaft pressure","Listen at two gauges in Condenser Hall. The sound carries.",Zone::Condenser,Subject::Survey,2,104,Valve},
    {"Dry run","Empty three cases in Condenser Hall before the next shift.",Zone::Condenser,Subject::Caches,3,120,Coolant},
    {"Cold iron","Stop the Cinder keeper in the condenser. Step out of the hot zone before impact.",Zone::Condenser,Subject::Hunt,1,63,Furnace,Hostile::Smelter},
    {"Black current","Record both turbine readings inside the pressure vault.",Zone::PressureVault,Subject::Survey,2,132,Dynamo},
    {"Chain breaker","Defeat the Matron in the pressure vault. Move clear of the pulse.",Zone::PressureVault,Subject::Hunt,1,172,Core,Hostile::Matron},
    {"Weather line","Record the shore, the tram crossing and the north coast at the three survey tripods.",Zone::Headland,Subject::Survey,3,164,TideBook},
    {"Salvage rights","Empty four headland chests in one shift.",Zone::Headland,Subject::Caches,4,125,Flare},
    {"Trawl nets","Stop three harpooners on the headland. A diving helmet breaks the tether.",Zone::Headland,Subject::Hunt,3,174,Helm,Hostile::Spear},
    {"Reef walk","Hunt three Rockbacks. Get behind the shell or strike as they recover.",Zone::Headland,Subject::Hunt,3,180,Ceramic,Hostile::Rockback},
    {"Break the beam","Defeat the Lamplighter at the observatory. Run across the line of three circles.",Zone::Headland,Subject::Hunt,1,230,Helix,Hostile::Lamplighter},
    {"Snow line","Read the bore, well and Blue Dome gauges before the next shift.",Zone::Glacier,Subject::Survey,3,226,Insulator},
    {"Last freight","Clear five research cases in the high basin.",Zone::Glacier,Subject::Caches,5,205,Lining},
    {"Loose teams","Hunt three hearth oxen. Sidestep the charge, then close in.",Zone::Glacier,Subject::Hunt,3,240,Coat,Hostile::Ox},
    {"Break the drill","Disable the Auger. Move sideways across the path of its blasts.",Zone::Glacier,Subject::Hunt,1,325,IceAxe,Hostile::Auger},
    {"Cut the current","Disconnect all three rail breakers in Tollwater this shift.",Zone::Tollwater,Subject::Survey,3,242,Fuse},
    {"Last orders","Empty six market cases before the next shift.",Zone::Tollwater,Subject::Caches,6,238,Ration},
    {"Open the aisle","Stop three gate breakers. Hit them from the side or after a swing.",Zone::Tollwater,Subject::Hunt,3,313,Boots,Hostile::Breaker},
    {"Unbalanced","Disable the Weighmaster in the northeast. Back out of the fork of three impacts.",Zone::Tollwater,Subject::Hunt,1,395,FreightSeal,Hostile::Weighmaster},
    {"Bilge detail","Empty four cases in Graving Dock this shift.",Zone::Dock,Subject::Caches,4,270,Cork},
    {"Drop anchor","Stop two hull guards. Dodge the rush, then fire before they brace again.",Zone::Dock,Subject::Hunt,2,350,Sling,Hostile::HullGuard},
    {"Cold riveting","Beat the Riveter at the north press. Clear the central strike between the four corner marks.",Zone::Dock,Subject::Hunt,1,440,Regulator,Hostile::Riveter}
};
static_assert(std::size(Work)==FieldCount);
constexpr Lesson Courses[]={
    {"Wayfinding","Spend 25% less stamina while sprinting.",45,45,Compass},
    {"Triage","Restore 12 extra health per dressing. Revive partners in 1.2 seconds instead of 1.9.",70,100,Trauma},
    {"Portage","Fit two more stacks and 2.5 more kilograms in every pack.",96,155,Pack},
    {"Locksmith","Open cases and take survey readings in two thirds of the time.",135,230,Tools},
    {"Boat drill","Load a mooring in two seconds. A rescue skiff arrives a second faster.",190,355,Flare},
    {"Steady hands","Reload 15% faster. Cut the spread of moving shots and keep the rifle steady.",255,565,Stock}
};
static_assert(std::size(Courses)==int(Skill::Count));
}
std::span<const FieldJob> fieldJobs() {return Work;}
const Lesson& lesson(Skill skill) {return Courses[int(skill)];}
bool matches(const FieldJob& job,const Station& site)
{
    if(zone(site.at)!=job.area) return false;
    return (job.subject==Subject::Survey && site.kind==Site::Survey) ||
           (job.subject==Subject::Caches && site.kind==Site::Cache);
}
bool matches(const FieldJob& job,const Nest& nest)
{
    return job.subject==Subject::Hunt && zone(nest.at)==job.area && nest.type==job.hunt;
}
int progress(const FieldJob& job,const Land& land,const Camp& c)
{
    int total=0;
    for(int i=0;i<int(land.sites.size());++i)
        if(c.visited.test(i) && matches(job,land.sites[i])) ++total;
    for(int i=0;i<int(land.spawns.size());++i)
        if(c.cleared.test(i) && matches(job,land.spawns[i])) ++total;
    return total;
}
Result claimField(const Land& land,Camp& c,int id)
{
    if(id<0 || id>=FieldCount) return Result::Invalid;
    if(c.paid&bit(id)) return Result::Known;
    const auto& job=Work[id];
    if(progress(job,land,c)<job.amount) return Result::Locked;
    c.coins+=job.reward;
    c.renown+=job.reward;
    c.paid|=bit(id);
    return Result::Good;
}
Result study(Camp& c,Skill skill)
{
    if(skill>=Skill::Count) return Result::Invalid;
    if(c.trained(skill)) return Result::Known;
    const auto& course=lesson(skill);
    if(c.renown<course.renown) return Result::Locked;
    if(c.coins<course.cost) return Result::Money;
    c.coins-=course.cost;
    c.skills|=bit(int(skill));
    return Result::Good;
}
}
