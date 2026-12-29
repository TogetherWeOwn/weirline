#include "ReachNetwork.h"

#include <algorithm>
#include <bit>
#include <utility>

namespace Weirline::Reach
{
namespace
{
struct Output
{
    Bytes data;
    void byte(int n) { data.push_back(std::uint8_t(n)); }
    void word(int n) { byte(n);byte(n>>8); }
    void number(int n) { word(n);word(n>>16); }
    void position(Vec v)
    {
        for(float axis:{v.x,v.y})
        {
            const auto bits=std::bit_cast<std::uint32_t>(axis);
            word(int(bits&65535u));
            word(int(bits>>16));
        }
    }
    void point(Vec v)
    {
        word(std::lround((v.x+128.f)*100.f));
        word(std::lround((v.y+128.f)*100.f));
    }
    void unit(Vec v)
    {
        byte(std::lround(v.x*125.f)+125);
        byte(std::lround(v.y*125.f)+125);
    }
    void fine(float x) { word(std::lround(x*100.f)); }
    void stride(float x) { fine(std::fmod(x,256.f)); }
    void pile(const Pile& values)
    {
        for(int i=0;i<Goods;++i) if(values[i]) {byte(i);word(values[i]);}
        byte(Goods);
    }
    void text(const std::string& str)
    {
        word(int(str.size()));
        data.insert(data.end(),str.begin(),str.end());
    }
    void runner(const Runner& p,bool self,const Camp& camp)
    {
        byte(p.here);
        if(!p.here) return;
        position(p.at);unit(p.aim);
        byte(p.moving);byte(p.sprint);byte(p.focus);
        fine(p.hp);fine(p.warmth);fine(p.fallen);fine(p.hurt);stride(p.stride);
        byte(p.gun);byte(p.outfit);byte(int(p.task));
        fine(p.remaining);fine(p.duration);byte(p.rescuer+1);
        if(!self) {byte(fittingMask(camp,p,p.gun));return;}
        fine(p.vest);fine(p.stamina);fine(p.water);fine(p.bleeding);
        fine(p.reload);fine(p.cooldown);fine(p.recovery);fine(p.confirmed);fine(p.invulnerable);
        byte(p.clip);byte(p.reserve);byte(p.dressings);number(p.kills);
        pile(p.bag.count);byte(int(p.panel));byte(p.site+1);byte(p.target+1);byte(p.clinic+1);word(p.removed);
        pile(p.contents);fine(p.noteTime);text(p.noteTime>0?p.note:"");
    }
};
struct InputStream
{
    std::span<const std::uint8_t> data;
    bool ok=true;
    int byte(int max=255)
    {
        if(data.empty()) {ok=false;return 0;}
        const int n=data.front();
        data=data.subspan(1);
        if(n>max) {ok=false;return 0;}
        return n;
    }
    int word()
    {
        int n=byte();
        return n+byte()*256;
    }
    int number()
    {
        const int n=word();
        const int high=word();
        if(high>32767) {ok=false;return 0;}
        return n+high*65536;
    }
    float coordinate()
    {
        const auto low=std::uint32_t(word());
        const float value=std::bit_cast<float>(low|(std::uint32_t(word())<<16));
        if(!std::isfinite(value) || value<0 || value>512) {ok=false;return 0;}
        return value;
    }
    Vec position() { return {coordinate(),coordinate()}; }
    Vec point() { return {word()*.01f-128.f,word()*.01f-128.f}; }
    Vec unit() { return {(byte(250)-125)/125.f,(byte(250)-125)/125.f}; }
    float fine() { return word()*.01f; }
    void pile(Pile& storage)
    {
        for(int below=-1;ok;)
        {
            const int type=byte(Goods);
            if(type==Goods) return;
            if(type<=below) {ok=false;return;}
            int qty=word();
            if(qty<=0 || qty>9999) {ok=false;return;}
            storage[type]=qty;
            below=type;
        }
    }
    std::string text(int max)
    {
        const int n=word();
        if(n>max || n>int(data.size())) {ok=false;return {};}
        std::string value(data.begin(),data.begin()+n);
        data=data.subspan(n);
        return value;
    }
    void runner(Runner& p,bool self,const Land& land)
    {
        p.here=byte(1)!=0;
        if(!p.here) return;
        p.at=position();p.aim=unit();
        p.moving=byte(1)!=0;p.sprint=byte(1)!=0;p.focus=byte(1)!=0;
        p.hp=fine();p.warmth=fine();p.fallen=fine();p.hurt=fine();p.stride=fine();
        p.gun=byte(Longshot);p.outfit=byte(Wardrobe-1);p.task=Task(byte(int(Task::Fit)));
        p.remaining=fine();p.duration=fine();p.rescuer=byte(CrewSize)-1;
        if(p.gun<Carbine || p.hp>100 || p.warmth>100) ok=false;
        if(!self) {p.visibleParts=byte(15);return;}
        p.vest=fine();p.stamina=fine();p.water=fine();p.bleeding=fine();
        p.reload=fine();p.cooldown=fine();p.recovery=fine();p.confirmed=fine();p.invulnerable=fine();
        p.clip=byte();p.reserve=byte();p.dressings=byte();p.kills=number();
        pile(p.bag.count);p.panel=Page(byte(int(Page::Guide)));
        p.site=byte(int(land.sites.size()))-1;p.target=byte()-1;
        p.clinic=byte(int(land.sites.size()))-1;
        p.removed=std::uint16_t(word());
        if(p.clinic>=0 && land.sites[p.clinic].kind!=Site::Clinic) ok=false;
        pile(p.contents);p.noteTime=fine();p.note=text(256);
    }
};
constexpr int WireVersion=13;
}
Bytes encode(const State& state,int owner)
{
    if(owner<0 || owner>=CrewSize || !state.crew[owner].here) return {};
    const auto& player=state.crew[owner];
    Output out;
    out.data.reserve(800);
    out.byte(WireVersion);
    out.byte(owner);
    out.byte(checkCrew(state,owner));
    out.number(state.frame);
    out.word(state.time);
    out.word(state.heat.pressure);
    for(int ticks:state.heat.fires) out.word(ticks);
    out.text(pack(state.camp));
    const auto close=[&](Vec at)
    {
        return zone(at)==zone(player.at) && distance(at,player.at)<48;
    };
    for(int id=0;id<CrewSize;++id) out.runner(state.crew[id],id==owner,state.camp);
    for(int id=0;id<int(state.threats.size());++id)
    {
        const Foe& f=state.threats[id];
        if(!close(f.at) || f.hp<=0) continue;
        out.byte(id);out.position(f.at);out.byte(int(f.stance));out.fine(f.wait);
        if(f.stance==Stance::Windup) out.position(f.marked);
        else out.unit(f.aim);
        out.word(int(std::ceil(f.hp)));out.fine(f.hurt);out.stride(f.stride);out.byte(f.moving);
    }
    out.byte(255);
    for(const auto& d:state.drops)
    {
        if(!d.active() || (!d.sealed && !close(d.at))) continue;
        out.byte(d.owner+1);out.position(location(state,d));out.byte(d.sealed);out.byte(d.carrier+1);
        if(!d.sealed || d.owner==owner) out.pile(d.load.count);
    }
    out.byte(255);
    for(const auto& e:state.effects)
    {
        if(!close(e.from) && !close(e.to)) continue;
        out.byte(int(e.kind));out.byte(state.frame-e.born);
        out.point(e.from);out.point(e.to);out.byte(e.source+1);
    }
    out.byte(255);
    return std::move(out.data);
}

bool decode(std::span<const std::uint8_t> data,const Land& land,Frame& out)
{
    if(data.empty() || data.size()>65535) return false;
    InputStream in{data};
    if(in.byte()!=WireVersion) return false;
    Frame local;
    local.owner=in.byte(CrewSize-1);
    auto& s=local.state;
    s.crewCheckPending=in.byte(1)!=0;
    s.frame=in.number();
    s.time=in.word();
    s.heat.pressure=in.word();
    if(s.heat.pressure>Heat::assisted) return false;
    for(int& ticks:s.heat.fires)
    {
        ticks=in.word();
        if(ticks>Heat::burn) return false;
    }
    const auto c=unpack(in.text(RecordLimit));
    if(!in.ok || !c || s.time>=32400) return false;
    s.camp=*c;
    for(int id=0;id<CrewSize;++id) in.runner(s.crew[id],id==local.owner,land);
    if(!in.ok || !s.crew[local.owner].here) return false;
    for(int id=0;id<CrewSize;++id)
    {
        const auto& p=s.crew[id];
        if(p.rescuer<0) continue;
        const auto& helper=s.crew[p.rescuer];
        if(!helper.here || helper.hp<=0 || p.hp>0 || helper.at!=p.at || wounded(s,p.rescuer)!=id) return false;
    }
    s.threats.resize(land.spawns.size());
    while(in.ok)
    {
        int id=in.byte();
        if(id==255) break;
        if(id>=int(s.threats.size()) || s.threats[id].hp>0) return false;
        auto& f=s.threats[id];
        f.at=in.position();
        f.stance=Stance(in.byte(int(Stance::Dead)));
        f.wait=in.fine();
        if(f.stance==Stance::Windup) f.windUp(in.position(),f.wait);
        else f.aim=in.unit();
        f.hp=float(in.word());f.hurt=in.fine();f.stride=in.fine();f.moving=in.byte(1)!=0;
        if(f.hp<=0) return false;
    }
    while(in.ok)
    {
        int key=in.byte();
        if(key==255) break;
        if(key>CrewSize) return false;
        Pickup d;
        d.owner=key-1;d.at=in.position();d.sealed=in.byte(1)!=0;d.carrier=in.byte(CrewSize)-1;
        if(!in.ok) return false;
        if(d.carrier>=0 && (!d.sealed || d.carrier==d.owner || !s.crew[d.carrier].here ||
            carriedBy(s,d.carrier)>=0 || wounded(s,d.carrier)>=0)) return false;
        if(!d.sealed || d.owner==local.owner)
        {
            in.pile(d.load.count);
            if(d.load.empty()) return false;
        }
        s.drops.push_back(d);
    }
    while(in.ok)
    {
        int kind=in.byte();
        if(kind==255) break;
        if(kind>int(Cue::Weight)) return false;
        Effect e;
        e.kind=Cue(kind);e.born=s.frame-in.byte(cueFrames(e.kind));
        e.from=in.point();e.to=in.point();e.source=in.byte(CrewSize)-1;
        s.effects.push_back(e);
    }
    if(!in.ok || !in.data.empty()) return false;
    out=std::move(local);
    return true;
}
}
