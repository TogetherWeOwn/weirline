#include "ReachHUD.h"
#include "Rules/ReachAppearance.h"

#include "ReachMode.h"
#include "ReachPalette.h"
#include "Rules/ReachField.h"

using namespace ReachPalette;
namespace R=Weirline::Reach;
namespace
{
FString Kg(int32 Grams)
{
    return FString::Printf(TEXT("%.1f kg"),Grams*.001f);
}
FString TimeOfDay(int32 Time)
{
    const int32 Minutes=(420+int32(Time*1440.f/32400))%1440;
    return FString::Printf(TEXT("%02d:%02d"),Minutes/60,Minutes%60);
}
FString ItemName(int32 Id) {return Words(R::good(Id).name);}
int32 Attendant(const R::Runner& P)
{
    using Area=R::Zone;
    const auto In=R::zone(P.at);
    switch(P.panel)
    {
    case R::Page::Stall:
        if(In==Area::Glacier) return 8;
        if(In==Area::Headland) return 6;
        return P.at.x>80?4:0;
    case R::Page::Clinic:
        if(In==Area::Glacier) return P.at.y<220?10:9;
        if(In==Area::Headland) return 7;
        return P.at.x>80?5:2;
    case R::Page::Bench:return 1;
    case R::Page::Travel:return 3;
    case R::Page::Orders:return 11;
    default:return -1;
    }
}
}
void AReachHUD::FloodChart(R::Vec Low,float X,float Y,float Width,float Height,float Factor)
{
    if(R::zone(Walker->at)!=R::Zone::Dock) return;
    for(auto Side:{R::Bay::West,R::Bay::East})
    {
        const auto Corner=(R::bayCorner(Side)-Low)*Factor;
        const float L=FMath::Max(0.f,Corner.x),T=FMath::Max(0.f,Corner.y);
        const float U=FMath::Min(Width,Corner.x+R::BaySide*Factor);
        const float V=FMath::Min(Height,Corner.y+R::BaySide*Factor);
        if(L>=U || T>=V) continue;
        if(Side==Snapshot->camp.rig.drained)
            Fill(X+L,Y+T,U-L,V-T,Ink(0xDBAD72,.13f));
        else
        {
            Fill(X+L,Y+T,U-L,V-T,Ink(0x116584,.43f));
            for(float I=T+6;I<V-1;I+=8) Fill(X+L,Y+I,U-L,1,Ink(0x9DE6EC,.23f));
        }
    }
}
void AReachHUD::Compass(const R::Route& Destination)
{
    const float Size=164;
    const float X=W-Size-33,Y=32;
    PaneBox(X-6,Y-6,Size+12,Size+12,.92f);
    const auto Bounds=R::extent(R::zone(Walker->at));
    const float Radius=26;
    const float LowX=FMath::Clamp(Walker->at.x-Radius,Bounds.low.x,Bounds.high.x-2*Radius);
    const float LowY=FMath::Clamp(Walker->at.y-Radius,Bounds.low.y,Bounds.high.y-2*Radius);
    const float SX=Bounds.high.x-Bounds.low.x,SY=Bounds.high.y-Bounds.low.y;
    auto Surface=Terrain();
    DrawTexture(Atlas[int32(Surface)],X*K,Y*K,Size*K,Size*K,(LowX-Bounds.low.x)/SX,
        (LowY-Bounds.low.y)/SY,2*Radius/SX,2*Radius/SY,Ink(0xE2E1DB),BLEND_Translucent);
    float Factor=Size/(2*Radius);
    FloodChart({LowX,LowY},X,Y,Size,Size,Factor);
    auto In=[&](R::Vec P,float& U,float& V)
    {
        U=X+(P.x-LowX)*Factor;V=Y+(P.y-LowY)*Factor;
        return U>X+4 && U<X+Size-4 && V>Y+4 && V<Y+Size-4;
    };
    float U,V;
    for(int32 I=0;I<int32(Land->sites.size());++I)
    {
        const auto& Site=Land->sites[I];
        if(!In(Site.at,U,V)) continue;
        bool Cache=Site.kind==R::Site::Cache;
        if((Cache || Site.kind==R::Site::Survey) && Snapshot->camp.visited.test(I)) continue;
        bool Exit=Site.kind==R::Site::Mooring || Site.kind==R::Site::Ladder;
        if(Exit) Ring(U,V,5,1,1,Aqua,1.8f,10);
        Fill(U-2,V-2,4,4,Cache?Gold:Aqua);
    }
    for(const auto& D:Snapshot->drops)
        if(D.sealed && In(R::location(*Snapshot,D),U,V))
        {
            Ring(U,V,6,1,1,D.owner==MySeat?Gold:Aqua,2.4f,4);
            Fill(U-2,V-2,4,4,Milk);
        }
    if(Destination.site>=0 || Destination.pack>=0)
    {
        const auto Point=Destination.hint==R::RouteHint::Challenge?R::pressTarget(*Land,*Snapshot,Walker->at):
            Destination.site>=0?Land->sites[Destination.site].at:
            R::location(*Snapshot,Snapshot->drops[Destination.pack]);
        if(In(Point,U,V)) Ring(U,V,7+2*FMath::Sin(3*Now),1,1,Destination.pack>=0?Aqua:Gold,2,18);
    }
    if(Snapshot->camp.has(R::Radio) || (R::zone(Walker->at)==R::Zone::Headland && Walker->bag.count[R::TideBook]))
        for(const auto& F:Snapshot->threats)
            if(F.hp>0 && In(F.at,U,V)) Fill(U-2,V-2,4,4,Vermilion);
    for(const auto& P:Snapshot->crew)
        if(P.here && In(P.at,U,V))
        {
            const float Yaw=FMath::RadiansToDegrees(FMath::Atan2(P.aim.x,-P.aim.y));
            Glow(U,V,9,Ink(0x0C161B,.88f),3);
            Tile(EReachInk::Light,11,U-7,V-7,14,14,&P==Walker?Milk:Aqua,Yaw);
        }
    Fill(X+Size-22,Y,22,22,ChartInk);
    Label(TEXT("N"),X+Size-11,Y+3,16,Milk,1,.5f);
}
void AReachHUD::Guidance(const R::Route& Destination)
{
    int32 Goal=Destination.site;
    const auto Focus=Operator->RouteFocus;
    const bool Returning=Destination.pack>=0;
    const bool Nearby=Returning && Goal<0;
    const bool Hunting=Destination.hint==R::RouteHint::Challenge;
    R::Station Urgent{"Your sealed pack",{},R::Site::Cache,0};
    if(Nearby)
    {
        const auto& Pack=Snapshot->drops[Destination.pack];
        Urgent.at=R::location(*Snapshot,Pack);
        if(!Pack.sealed) Urgent.name="Dropped parts";
        else if(Pack.carrier>=0) Urgent.name="Collect from crewmate";
        Goal=-10-Destination.pack;
    }
    else if(Hunting)
    {
        Urgent.at=R::pressTarget(*Land,*Snapshot,Walker->at);
        Urgent.name="The Riveter";
        Goal=-2;
    }
    else if(Goal<0) return;
    const auto& Site=Nearby || Hunting?Urgent:Land->sites[Goal];
    if(Goal!=LastMark || Snapshot->frame-LastRoute>=(Hunting?6:22))
    {
        Route.Reset();
        for(auto Pt:Land->path(Walker->at,Site.at,Snapshot->camp.has(R::Winch))) Route.Add(Pt);
        LastRoute=Snapshot->frame;
        LastMark=Goal;
    }
    float Range=0;
    auto Prev=Walker->at;
    for(auto Pt:Route){Range+=R::distance(Prev,Pt);Prev=Pt;}
    if(Route.IsEmpty()) Range=R::distance(Walker->at,Site.at);
    const float Left=26,Top=106;
    const bool Manual=Focus.method==R::Local::Pin && Focus.id==Goal;
    FString Heading;
    auto Line=Words(Site.name);
    if(Destination.passage>=0)
        Line+=FString(TEXT("  /  "))+Words(R::landingName(Destination.passage));
    if(Returning) Heading=TEXT("RECOVER GEAR");
    else if(Hunting) Heading=TEXT("CLEAR THE PRESS");
    else if(Destination.hint==R::RouteHint::PackCam) Heading=TEXT("PACK BRONZE CAM");
    else if(Destination.hint==R::RouteHint::PackSpindle) Heading=TEXT("PACK SPINDLE");
    else if(Destination.hint==R::RouteHint::LiftContract) Heading=TEXT("A FASTER LIFT");
    else if(Destination.hint==R::RouteHint::TakeSteps) Heading=TEXT("ENTER GRAVING DOCK");
    else if(Manual) Heading=TEXT("MARKED");
    else if(Destination.hint==R::RouteHint::NextShift)
    {
        Heading=TEXT("CHOOSE NEXT SHIFT");
        Line+=TEXT("  /  Shift");
    }
    else if(Destination.hint==R::RouteHint::CheckCrew) Heading=TEXT("CHECK CREW AND PACKS");
    else if(Site.kind==R::Site::Mooring) Heading=TEXT("SECURE YOUR PACK");
    else if(Focus.method==R::Local::TrackField && Focus.active(*Snapshot))
    {
        const auto& Contract=R::fieldJobs()[Focus.id];
        const int32 Count=R::progress(Contract,*Land,Snapshot->camp);
        Heading=Count>=Contract.amount?TEXT("COLLECT AT BOARD"):
            Words(Contract.name).ToUpper()+TEXT("   ")+Number(Count)+TEXT(" / ")+Number(Contract.amount);
    }
    else if(Focus.method==R::Local::TrackContract && Focus.active(*Snapshot))
        Heading=Words(R::jobs()[Focus.id].title).ToUpper();
    else if(Focus.method==R::Local::TrackRecipe && Focus.active(*Snapshot))
        Heading=ItemName(Focus.id).ToUpper();
    else Heading=TEXT("SUGGESTED");
    const auto Meters=Number(FMath::RoundToInt(Range))+TEXT(" m");
    const auto Color=Manual || Returning?Aqua:Gold;
    PaneBox(Left,Top,300,65,.89f);
    Fill(Left,Top,3.5f,65,Color);
    Label(Heading,
        Left+16,Top+10,13,Color,1,0,180,1.65f);
    Label(Meters,Left+284,Top+9,16,Color,1,1);
    Label(Line,Left+16,Top+32,21,Milk,1,0,263);
    if(Range<2.1f) return;
    auto Pt=Route.IsEmpty()?Site.at:Route[0];
    float X,Y;Place(Pt,X,Y);
    float DX=X-AnchorX,DY=Y-AnchorY-PPM*.85f;
    float Length=FMath::Sqrt(DX*DX+DY*DY);
    if(Length<1) return;
    float U=AnchorX+DX/Length*FMath::Min(108.f,Length);
    float V=AnchorY+PPM*.85f+DY/Length*FMath::Min(89.f,Length);
    Glow(U,V,16,Ink(0x0D1A1D,.84f),2);
    Tile(EReachInk::Light,11,U-8,V-8,16,16,Color,FMath::RadiansToDegrees(FMath::Atan2(DX,-DY)));
}
void AReachHUD::BossPanel(const R::Duel& Fight,float X,float Y)
{
    const auto& Spawn=Land->spawns[Fight.id];
    const auto& F=Snapshot->threats[Fight.id];
    const auto& Stats=R::species(Spawn.type);
    const float Max=R::maxHealth(Spawn);
    const auto Accent=Fight.marked?Vermilion:Fight.tenths?Gold:Aqua;
    PaneBox(X,Y,462,52,.96f);
    Fill(X,Y,3,52,Accent);
    const R::Vec Origin{X+29,Y+26};
    const R::Vec Dir=R::Vec{Fight.toBoss.x,Fight.toBoss.y*R::tilt}.unit();
    const R::Vec Side{-Dir.y,Dir.x};
    Ring(Origin.x,Origin.y,15,1,1,PaleLine,1.7f,30);
    const auto Head=Origin+Dir*10;
    for(float Sign:{-1.f,1.f})
    {
        const auto End=Origin-Dir*5+Side*(7*Sign);
        Stroke(End.x,End.y,Head.x,Head.y,3,Accent);
    }
    const auto Name=Words(Stats.name)+TEXT("  ")+Number(Spawn.level);
    Label(Name,X+57,Y+10,18,Milk,1,0,164);
    Label(Number(FMath::RoundToInt(Fight.toBoss.size()))+TEXT(" m"),X+277,Y+13,14,Chalk,1,1,51);
    Bar(X+57,Y+35,220,5,F.hp/Max,Vermilion);
    Fill(X+294,Y+9,1,34,PaleLine);
    if(Fight.tenths)
    {
        Label(Fight.marked?TEXT("DODGE"):TEXT("IMPACT"),X+310,Y+13,15,Accent,1,0,76,1);
        Label(FString::Printf(TEXT("%.1f s"),Fight.tenths*.1f),X+446,Y+9,19,Milk,2,1,58);
        Bar(X+310,Y+35,136,5,F.wait/Stats.warn,Accent);
    }
    else
        Label(F.stance==R::Stance::Recover?TEXT("RECOVERING"):TEXT("PURSUIT"),
            X+378,Y+18,15,Chalk,1,.5f,136,1.15f);
}

void AReachHUD::Interface()
{
    const bool Pad=Operator->bPad;
    const auto& C=Snapshot->camp;
    const auto& P=*Walker;
    if(P.panel!=R::Page::Field) return;
    const float Mid=W*.5f;
    PaneBox(26,26,300,74,.92f);
    Glow(63,63,29,FLinearColor::White,8);
    Label(Words(R::district(P.at)),103,37,26,Milk,1,0,210);
    const bool bSquall=R::zone(P.at)==R::Zone::Headland && R::squall(Snapshot->time).pulse>=0;
    const bool bCold=R::zone(P.at)==R::Zone::Glacier;
    const auto Climate=bCold?FString(R::whiteout(Snapshot->time)?TEXT("WHITEOUT"):TEXT("SNOW")):
        bSquall?FString(TEXT("SQUALL")):Words(R::weather(C.day)).ToUpper();
    Label(TEXT("SHIFT ")+Number(C.day)+TEXT("   /   ")+TimeOfDay(Snapshot->time)+TEXT("   /   ")+Climate,
        104,70,13,Chalk,1,0,208,.72f);
    const auto Destination=R::guidance(*Land,*Snapshot,MySeat,Operator->RouteFocus);
    Guidance(Destination);
    Compass(Destination);
    if(bCold) MountainHazards();
    if(R::zone(P.at)==R::Zone::Dock)
    {
        PaneBox(26,177,300,65,.91f);
        for(int32 I=0;I<2;++I)
        {
            const auto Side=I?R::Bay::East:R::Bay::West;
            const bool Dry=C.rig.drained==Side;
            const bool Inside=R::bayAt(P.at)==Side;
            const auto Paint=Dry?Gold:Inside?Milk:Aqua;
            const float Start=26+I*150.f;
            const int32 Part=I?R::Spindle:R::Cam;
            Fill(Start,177,3.5f,65,Paint);
            Label(FString(I?TEXT("EAST"):TEXT("WEST"))+(Dry?TEXT("   DRY"):Inside?TEXT("   WADING"):TEXT("   WET")),
                Start+12,186,15,Paint,1,0,131,.92f);
            Tile(EReachInk::Items,Part,Start+9,204,32,32);
            const auto* Status=R::dockCargo(*Land,*Snapshot,MySeat,Side);
            Label(UTF8_TO_TCHAR(Status),Start+45,214,13,C.rig.fitted[I]?Aqua:Chalk,1,0,94,.85f);
        }
    }
    if(R::zone(P.at)==R::Zone::Tollwater)
    {
        const int32 Live=R::liveCount(*Land,C);
        FString StatusText=Live?Number(3-Live)+TEXT(" / 3  BREAKERS OFF"):TEXT("ALL RAILS SAFE");
        auto AlertColor=Live?Gold:Aqua;
        for(int32 I=0;I<int32(UE_ARRAY_COUNT(R::Rails));++I)
        {
            const auto& Rail=R::Rails[I];
            const auto D=P.at-Rail.at;
            if(FMath::Abs(D.x)>Rail.half.x+2.7f || FMath::Abs(D.y)>Rail.half.y+2.7f ||
               !R::liveRail(*Land,C,I)) continue;
            const int32 Ticks=Rail.untilPulse(Snapshot->time);
            const bool Inside=Rail.contains(P.at);
            StatusText=FString::Printf(TEXT("%s   /   %.1f s"),Inside?TEXT("LEAVE RAIL"):TEXT("LIVE RAIL"),Ticks*R::Tick);
            AlertColor=Inside || Ticks<=48?Vermilion:Gold;
        }
        PaneBox(26,177,300,42,.91f);
        Fill(26,177,3.5f,42,AlertColor);
        Label(StatusText,42,189,17,AlertColor,1,0,226,1.1f);
        if(P.bag.count[R::Boots]) Tile(EReachInk::Items,R::Boots,281,180,35,35);
    }
    const float Baseline=H-24;
    const float X=26,Y=Baseline-97;
    PaneBox(X,Y,343,97);
    const bool Hurt=P.bleeding>0 || P.hp<38;
    const auto Status=Hurt?Vermilion:Aqua;
    Label(Number(FMath::CeilToInt(P.hp)),X+17,Y+12,32,Status,2);
    Label(P.bleeding>0?TEXT("BLEEDING"):P.vest>0?TEXT("ARMORED"):TEXT("HEALTH"),X+91,Y+20,14,Status,1,0,115,1.4f);
    Tile(EReachInk::Items,R::Wrap,X+235,Y+9,28,28);
    Label(FString(Pad?TEXT("LEFT   "):TEXT("[C]  "))+Number(P.dressings+P.bag.count[R::Wrap]+P.bag.count[R::Trauma]),X+324,Y+17,16,Milk,1,1);
    Bar(X+18,Y+48,307,6,P.hp*.01f,Status);
    if(P.vest>0) Bar(X+18,Y+57,307,3,P.vest/65,Ink(0x97BADD));
    Label(TEXT("RUN"),X+17,Y+70,13,Chalk,1);
    Bar(X+53,Y+74,112,5,P.stamina*.01f,Gold);
    Label(TEXT("WATER"),X+180,Y+70,13,Chalk,1);
    Bar(X+237,Y+74,88,5,P.water*.01f,Aqua);
    const float GunX=W-427;
    const auto& Gun=R::weapon(P.gun);
    const float Readout=GunX+195;
    PaneBox(GunX,Y,401,97);
    Fill(GunX+11,Y+8,173,81,Ink(0x42484B,.72f));
    Tile(EReachInk::Plates,R::weaponModel(C,P,P.gun),GunX+10,Y+5,176,88);
    Label(ItemName(P.gun).ToUpper(),Readout,Y+13,16,Gold,1,0,191,1.1f);
    Label(Number(P.clip),Readout,Y+34,34,P.clip?Milk:Vermilion,2);
    Label(TEXT("/  ")+Number(P.reserve+P.bag.count[Gun.ammo]),Readout+51,Y+45,20,Chalk,1,0,62);
    Label(P.reload>0?TEXT("LOADING"):Pad?TEXT("X  RELOAD"):TEXT("R  RELOAD"),GunX+386,Y+48,13,P.reload>0?Gold:Chalk,1,1,74);
    const int32 Capacity=R::capacity(C,P,P.gun);
    if(P.reload>0) Bar(Readout,Y+76,191,5,1-P.reload/R::reloadSeconds(C,P.gun),Gold);
    else for(int32 I=0;I<Capacity;++I)
        Fill(Readout+191.f*I/Capacity,Y+76,191.f/Capacity-2,5,I<P.clip?Gold:Ink(0x484D51));
    const auto Cargo=Kg(P.bag.weight())+TEXT("  /  ")+Kg(P.bag.capacity(C));
    PaneBox(W-190,Y-39,164,34,.88f);
    Tile(EReachInk::Items,R::Pack,W-184,Y-37,29,29);
    Label(Cargo,W-38,Y-30,15,P.bag.empty()?Chalk:Gold,1,1,116);

    auto Controls=[&]()
    {
        PaneBox(Mid-231,Baseline-40,462,40,.87f);
        Label(Pad?TEXT("Y    PACK       VIEW    CHART       A    USE       MENU    HELP"):
            TEXT("TAB    PACK       M    CHART       E    USE       F1    HELP"),
            Mid,Baseline-27,15,Chalk,1,.5f,438,.8f);
    };
    if(P.hp<=0)
    {
        Controls();
        if(P.rescuer>=0)
        {
            PaneBox(Mid-254,H*.5f+74,508,98);
            Label(TEXT("CARRIED BY CREW  ")+Number(P.rescuer+1),Mid,H*.5f+94,22,Aqua,1,.5f);
            Label(Pad?TEXT("A   Leave for the clinic and drop pack"):TEXT("E   Leave for the clinic and drop pack"),
                Mid,H*.5f+139,17,Milk,1,.5f,465);
            return;
        }
        const int32 Clinic=R::rescuePoint(*Land,P);
        const auto Name=Clinic>=0?Words(Land->sites[Clinic].name):FString(TEXT("Ropewalk"));
        float Top=H*.5f+52;
        PaneBox(Mid-272,Top,544,143);
        Label(TEXT("WAIT FOR AID   /   ")+Number(FMath::CeilToInt(P.fallen))+TEXT(" s"),Mid,Top+16,23,Vermilion,1,.5f);
        Label(FString(Pad?TEXT("A   "):TEXT("E   "))+Name,Mid-236,Top+64,18,Milk,1,0,254);
        Label(Pad?TEXT("X   Ropewalk"):TEXT("R   Ropewalk"),Mid+230,Top+64,18,Chalk,1,1);
        Label(P.bag.empty()?TEXT("The clinic takes you back wounded"):TEXT("Your pack stays here, sealed until the end of the shift"),
            Mid,Top+104,16,Gold,0,.5f,500);
        return;
    }
    const bool Evac=R::wounded(*Snapshot,MySeat)>=0;
    if(Evac || R::carriedBy(*Snapshot,MySeat)>=0)
    {
        PaneBox(W-301,Y-84,275,39,.95f);
        Label(Evac?TEXT("CARRYING PARTNER"):TEXT("HAULING   /   NO SPRINT"),W-162,Y-71,14,Aqua,1,.5f,252,1.3f);
    }
    FString Prompt;
    bool bHint=false;
    const auto FieldChoice=R::fieldUse(*Land,*Snapshot,MySeat);
    if(FieldChoice.kind==R::UseKind::Revive)
        Prompt=Evac || R::carriedBy(*Snapshot,MySeat)>=0?TEXT("Revive crewmate"):
            Pad?TEXT("Revive     /     X   Carry"):TEXT("Revive     /     R   Carry");
    else if(FieldChoice.kind==R::UseKind::Recover)
    {
        const auto& D=Snapshot->drops[FieldChoice.index];
        Prompt=!D.sealed?TEXT("Collect supplies"):D.owner==MySeat?TEXT("Recover your gear"):TEXT("Carry sealed pack");
    }
    else if(FieldChoice.kind==R::UseKind::MakeSpace)
    {
        bHint=true;
        if(P.noteTime<=0 || P.note!="Make space in your pack") Prompt=TEXT("Make space in your pack");
    }
    else if(FieldChoice.kind==R::UseKind::Operate)
    {
        const int32 PlaceId=FieldChoice.index;
        const auto& S=Land->sites[PlaceId];
        const auto Offer=R::actionAt(*Land,*Snapshot,MySeat,PlaceId);
        if(!Offer.blocked)
            Prompt=Words(Offer.label)+TEXT("    /    ")+Words(S.name);
        else if(!(S.kind==R::Site::Source && Snapshot->heat.pressure) && (P.noteTime<=0 || P.note!=Offer.blocked))
        {
            bHint=true;
            Prompt=Words(Offer.blocked);
        }
    }
    const auto& Fight=Visuals.duel();
    if(P.task!=R::Task::Free)
    {
        if(!Fight)
        {
            const float CX=AnchorX,CY=AnchorY-PPM*2.35f;
            Ring(CX,CY,19,1,1,Coal,6);
            Ring(CX,CY,19,1,1-P.remaining/P.duration,Gold,4);
        }
        bHint=false;
        Prompt=Words(R::activity(P.task));
    }
    if(Fight) BossPanel(*Fight,Mid-231,Y);
    if(!Fight || Prompt.IsEmpty()) Controls();
    if(!Prompt.IsEmpty())
    {
        const float Width=Fight?462.f:FMath::Min(448.f,Measure(Prompt,18,1)+(bHint?38.f:70.f));
        const float Top=Fight?Baseline-43:FMath::Min(H-188.f,AnchorY+PPM*2.6f);
        const float Across=Fight?Mid:AnchorX;
        PaneBox(Across-Width*.5f,Top,Width,43);
        if(bHint) Label(Prompt,Across,Top+13,18,Chalk,1,.5f,Width-24);
        else
        {
            Fill(Across-Width*.5f+9,Top+8,28,27,Gold);
            Label(P.task==R::Task::Free?(Pad?TEXT("A"):TEXT("E")):(Pad?TEXT("B"):TEXT("ESC")),
                  Across-Width*.5f+23,Top+14,16,Coal,2,.5f,24);
            Label(Prompt,Across-Width*.5f+49,Top+13,18,Milk,1,0,Width-57);
            if(Fight && P.task!=R::Task::Free)
                Bar(Across-Width*.5f+49,Top+35,Width-62,3,1-P.remaining/P.duration,Gold);
        }
    }
    if(P.noteTime>0 && !P.note.empty())
    {
        const auto Text=Words(P.note);
        const float Size=FMath::Min(556.f,Measure(Text,18,1)+46);
        const float Top=bCold && Snapshot->heat.pressure?100.f:34.f;
        PaneBox(Mid-Size*.5f,Top,Size,46,.93f);
        Fill(Mid-Size*.5f,Top,3,46,Gold);
        Label(Text,Mid,Top+14,18,Milk,1,.5f,Size-32);
    }
    if(P.task==R::Task::Free)
    {
        float U=AnchorX+P.aim.x*PPM*3.f,V=AnchorY+P.aim.y*PPM*2.16f;
        if(!Pad && Operator->bCursorKnown) {U=Operator->PointerX/K;V=Operator->PointerY/K;}
        const float Gap=5+P.recovery*23+(P.focus?0:3);
        auto C1=P.confirmed>0?Vermilion:Milk;
        for(int I=0;I<4;++I)
        {
            float DX=FMath::Cos(PI*.5f*I),DY=FMath::Sin(PI*.5f*I);
            Stroke(U+Gap*DX,V+Gap*DY,U+(Gap+7)*DX,V+(Gap+7)*DY,4,Ink(0x112427,.72f));
            Stroke(U+Gap*DX,V+Gap*DY,U+(Gap+7)*DX,V+(Gap+7)*DY,1.9f,C1);
        }
        Fill(U-1,V-1,2.4f,2.4f,C1);
    }
}

void AReachHUD::Chart(const R::Menu& Sheet,int32 Selected,float X,float Y,float Width,float Height)
{
    const auto Bounds=R::extent(R::zone(Walker->at));
    const auto Span=Bounds.high-Bounds.low;
    const float Factor=FMath::Min(Width/Span.x,(Height-42)/Span.y);
    const float A=X+(Width-Span.x*Factor)*.5f,B=Y+7;
    const auto Relative=[&](R::Vec V){ return (V-Bounds.low)*Factor+R::Vec{A,B}; };
    const auto Layer=Terrain();
    Tile(Layer,0,A,B,Span.x*Factor,Span.y*Factor,Ink(0xE9E7DF));
    FloodChart(Bounds.low,A,B,Span.x*Factor,Span.y*Factor,Factor);
    if(!LastZone && Snapshot->camp.has(R::Winch))
        Tile(EReachInk::Span,0,A+72*Factor,B+81*Factor,16*Factor,6*Factor);
    const auto& Action=Sheet.rows[Selected].primary;
    const int32 Focus=Action.kind==R::Local::Pin?Action.arg:-1;
    for(int32 I=0;I<int32(Land->sites.size());++I)
    {
        const auto& Site=Land->sites[I];
        if(R::zone(Site.at)!=R::zone(Walker->at)) continue;
        auto V=Relative(Site.at);
        const bool Cache=Site.kind==R::Site::Cache;
        auto Color=Cache?Gold:Aqua;
        bool Used=(Cache || Site.kind==R::Site::Survey) && Snapshot->camp.visited.test(I);
        const float Size=I==Focus?6.f:3.f;
        Fill(V.x-Size-1,V.y-Size-1,Size*2+2,Size*2+2,Coal);
        Fill(V.x-Size,V.y-Size,Size*2,Size*2,Used?Ink(0x5C7270):Color);
        if(I==Focus) Ring(V.x,V.y,12,1,1,Gold,2,24);
    }
    for(const auto& Site:Land->signs)
    {
        if(R::zone(Site.at)!=R::zone(Walker->at)) continue;
        auto V=Relative(Site.at);
        auto Text=Words(Site.label);
        const float L=Measure(Text,12,1,.6f);
        float Cx=FMath::Clamp(V.x,A+L*.5f+6,A+Span.x*Factor-L*.5f-6);
        Fill(Cx-L*.5f-3,V.y-13,L+6,16,Ink(0x0C171B,.7f));
        Label(Text,Cx,V.y-11,12,Milk,1,.5f,0,.6f);
    }
    for(const auto& D:Snapshot->drops)
        if(D.active() && (D.sealed || D.owner>=0) && R::zone(R::location(*Snapshot,D))==R::zone(Walker->at))
        {
            auto V=Relative(R::location(*Snapshot,D));
            if(D.sealed) Ring(V.x,V.y,14,1,1,D.owner==MySeat?Gold:Aqua,2,16);
            Tile(EReachInk::Items,R::Pack,V.x-11,V.y-11,22,22);
        }
    if(Snapshot->camp.has(R::Radio) || (R::zone(Walker->at)==R::Zone::Headland && Walker->bag.count[R::TideBook]))
        for(const auto& F:Snapshot->threats)
            if(F.hp>0 && R::distance(F.at,Walker->at)<40 && R::zone(F.at)==R::zone(Walker->at))
            {
                auto V=Relative(F.at);
                Ring(V.x,V.y,4,1,1,Vermilion,2,9);
            }
    for(int I=0;I<R::CrewSize;++I)
    {
        const auto& P=Snapshot->crew[I];
        if(P.here && R::zone(P.at)==R::zone(Walker->at))
        {
            auto V=Relative(P.at);
            Ring(V.x,V.y,8,1,1,Coal,3);
            Ring(V.x,V.y,8,1,1,I==MySeat?Milk:Aqua,2);
            Glow(V.x,V.y,4,Milk,3);
        }
    }
    Label(TEXT("CARGO"),X,Y+Height-20,14,Gold,1,0,0,1.3f);
    Label(TEXT("SERVICES & LIFTS"),X+94,Y+Height-20,14,Aqua,1,0,0,1.3f);
    Label(TEXT("NORTH UP"),X+Width,Y+Height-20,14,Chalk,1,1,0,1.3f);
}
void AReachHUD::Details(const R::Row& Item,float X,float Y,float Width,float Height)
{
    const auto& C=Snapshot->camp;
    const auto& P=*Walker;
    const bool Manual=P.panel==R::Page::Guide;
    const float CenterX=X+Width*.5f;
    const float Diameter=Manual?102.f:128.f;
    float Top=Y+13;
    const bool Gear=(P.panel==R::Page::Store || P.panel==R::Page::Bag) && Operator->Pane==1;
    const bool Gun=Item.icon>=R::Carbine && Item.icon<=R::Longshot;
    const bool Fitting=Item.icon>=R::Silencer && Item.icon<=R::Stock;
    const bool Inspect=Gear && (Gun || Fitting);
    const int32 Type=Gun?Item.icon:P.gun;
    const int32 Mask=R::fittingMask(C,P,Type);
    if(!Inspect)
    {
        Glow(CenterX,Top+Diameter*.5f,Diameter*.82f,Ink(0x6B927D,.26f),1);
        Ring(CenterX,Top+Diameter*.5f,Diameter*.595f,1,1,Ink(0x8BABA0,.18f));
    }
    if(Inspect)
    {
        const float Span=FMath::Min(Width-48,Diameter*2.35f);
        Fill(X+18,Top,Width-36,Diameter,Ink(0x333C40));
        for(int32 N=0;N<9;++N) Fill(X+26+N*(Width-52)/8,Top+Diameter-9,1,5,Ink(0x6B837A,.7f));
        Tile(EReachInk::Plates,R::weaponModel(C,P,Type),CenterX-Span*.5f,Top+Diameter*.5f-Span*.25f,Span,Span*.5f);
    }
    else if(Item.primary.button==R::Button::Outfit)
    {
        const int32 Facing=FMath::FloorToInt(Now*1.35f)%8;
        const int32 Id=(Item.primary.arg*4+P.gun-R::Carbine)*40+Facing*5;
        Tile(EReachInk::Rangers,Id,CenterX-Diameter*.75f,Top-32,Diameter*1.5f,Diameter*1.5f);
    }
    else Tile(EReachInk::Items,Item.icon,CenterX-Diameter*.5f,Top,Diameter,Diameter);
    Top+=Diameter+29;
    Label(Words(Item.title),CenterX,Top,30,Milk,1,.5f,Width-44);
    Top+=43;
    Top=Wrap(Words(Item.detail),X+30,Top,21,Chalk,Width-60);
    Top+=19;
    auto PartLine=[&](int32 Id,FString Right,FLinearColor Color)
    {
        Tile(EReachInk::Items,Id,X+30,Top,32,32);
        Label(ItemName(Id),X+76,Top+6,19,Milk,1,0,Width-220);
        Label(Right,X+Width-31,Top+6,19,Color,1,1,130);
        Top+=38;
    };
    if(Inspect)
    {
        const auto& Data=R::weapon(Type);
        const float Reach=Data.range*((Mask&4)?1.18f:1.f);
        const int32 Impact=FMath::RoundToInt(Data.damage*(C.has(R::Tools)?1.12f:1.f));
        const auto Metric=[&](int32 Column,const FString& Name,const FString& Value)
        {
            const float X0=X+30+Column*(Width-56)/3;
            Label(Name,X0,Top,13,Chalk,1,0,124,1);
            Label(Value,X0,Top+22,21,Gold,1,0,126);
        };
        Metric(0,TEXT("IMPACT"),Data.pellets>1?Number(Impact)+TEXT(" x ")+Number(Data.pellets):Number(Impact));
        Metric(1,TEXT("RANGE"),Number(FMath::RoundToInt(Reach))+TEXT(" m"));
        Metric(2,TEXT("CAPACITY"),Number(R::capacity(C,P,Type)));
        Top+=62;
        for(int32 I=0;I<4;++I)
        {
            const int32 Id=R::Silencer+I;
            const float Left=X+29+(I%2)*(Width-50)/2;
            const float High=Top+(I/2)*45;
            const auto Shade=(Mask&(1<<I))?Aqua:C.has(Id)?Chalk:Ink(0x64807C);
            Fill(Left,High,(Width-65)/2,40,Id==Item.icon?Ink(0x35534D):Ink(0x142C30));
            Fill(Left,High,3,40,Shade);
            Tile(EReachInk::Items,Id,Left+7,High+3,34,34);
            Label(ItemName(Id),Left+46,High+12,16,Shade,1,0,(Width-65)/2-52);
        }
    }
    else if(Item.recipe>=0)
    {
        const auto* Plan=R::plan(Item.recipe);
        if(Plan)
        {
            Label(TEXT("FROM THE LOCKER    /    MAKES ")+Number(Plan->quantity),X+30,Top,14,Gold,1,0,Width-50,1.4f);
            Top+=24;
            for(const auto& Part:{Plan->one,Plan->two})
                PartLine(Part.kind,Number(C.stock[Part.kind])+TEXT("   /   ")+Number(Part.amount),
                    C.stock[Part.kind]>=Part.amount?Aqua:Vermilion);
            if(Plan->requiresKit>=0 && !C.has(Plan->requiresKit)) PartLine(Plan->requiresKit,TEXT("REQUIRED"),Vermilion);
        }
    }
    else if(Item.job>=0)
    {
        const auto& Job=R::jobs()[Item.job];
        auto Delivery=Job.delivery;
        const bool Paid=C.done(Item.job);
        Label(Paid?TEXT("DELIVERED"):TEXT("FROM THE LOCKER"),X+30,Top,14,Gold,1,0,Width-60,1.4f);
        Top+=24;
        PartLine(Delivery.kind,Paid?TEXT("x ")+Number(Delivery.amount):Number(C.stock[Delivery.kind])+TEXT("   /   ")+Number(Delivery.amount),
                 Paid || C.stock[Delivery.kind]>=Delivery.amount?Aqua:Vermilion);
        Label(FString(Paid?TEXT("PAID    /    "):TEXT("REWARD    /    "))+Number(Job.reward)+TEXT(" MARKS"),X+30,Top,14,Gold,1,0,Width-60,1.4f);
        Top+=24;
        PartLine(Job.bonus.kind,TEXT("+ ")+Number(Job.bonus.amount),Gold);
    }
    else if(Item.field>=0)
    {
        const auto& Job=R::fieldJobs()[Item.field];
        const int32 Count=FMath::Min(Job.amount,R::progress(Job,*Land,C));
        const bool bPaid=(C.paid&R::bit(Item.field))!=0;
        Label(TEXT("CREW PROGRESS"),X+30,Top,15,Chalk,1,0,Width-180,1.3f);
        Label(Number(Count)+TEXT("   /   ")+Number(Job.amount),X+Width-30,Top,18,Milk,1,1);
        Bar(X+30,Top+29,Width-60,6,float(Count)/Job.amount,Count>=Job.amount?Aqua:Gold);
        Label(bPaid?TEXT("PAID THIS SHIFT"):TEXT("ONE REWARD PER CREW EACH SHIFT"),X+30,Top+51,14,Gold,1,0,Width-60,1.1f);
    }
    else if(!Manual && P.panel!=R::Page::Travel && R::good(Item.icon).grams && !R::kit(Item.icon))
    {
        Label(TEXT("WEIGHT EACH"),X+30,Top,15,Chalk,1,0,0,1.4f);
        Label(Number(R::good(Item.icon).grams)+TEXT(" g"),X+Width-30,Top,17,Milk,1,1);
        Label(TEXT("IN LOCKER"),X+30,Top+33,15,Chalk,1,0,0,1.4f);
        Label(Number(C.stock[Item.icon]),X+Width-30,Top+33,17,Milk,1,1);
    }
    else if(Top<Y+Height-42 && P.panel!=R::Page::Guide)
        Label(Words(Item.status),CenterX,Y+Height-34,16,Gold,1,.5f,Width-44,2);
}
void AReachHUD::Window()
{
    auto& PC=*Operator.Get();
    const auto Sheet=PC.CurrentMenu();
    if(Sheet.rows.empty()) return;
    const bool Pad=PC.bPad;
    const int32 Count=int32(Sheet.rows.size());
    const int32 Selected=FMath::Clamp(PC.Choice,0,Count-1);
    const auto& Row=Sheet.rows[Selected];
    const bool Map=Walker->panel==R::Page::Chart;
    const float Width=Map?1252:1124,Height=726;
    const float X=(W-Width)*.5f,Y=(H-Height)*.5f;
    const float Column=Map?502:538;
    const float Left=X+27,Right=X+Column+41;
    const float Space=Width-Column-68;
    Fill(0,0,W,H,Ink(0x031013,.59f));
    PaneBox(X,Y,Width,Height,.982f);
    Fill(X,Y,Width,4,Gold);
    const int32 Face=Attendant(*Walker);
    if(Face>=0)
    {
        Fill(Left,Y+10,84,85,Ink(0x1C3737));
        Tile(EReachInk::Faces,Face,Left-1,Y+9,86,86);
    }
    const float Indent=Face<0?0.f:103.f;
    Label(TEXT("W E I R L I N E    /    ")+Words(R::district(Walker->at)).ToUpper(),Left+Indent,Y+21,13,Gold,1,0,435,1.7f);
    Label(Words(Sheet.title),Left+Indent,Y+44,36,Milk,1,0,480);
    const auto& C=Snapshot->camp;
    Tile(EReachInk::Items,R::Token,X+Width-443,Y+43,31,31);
    Label(Number(C.coins)+TEXT(" mk"),X+Width-402,Y+50,20,Gold,1);
    if(R::zone(Walker->at)==R::Zone::Glacier)
    {
        const bool bPump=Snapshot->heat.pressure>0;
        FString Status=TEXT("WARMTH   ")+Number(FMath::CeilToInt(Walker->warmth))+TEXT("%");
        if(bPump) Status+=TEXT("      PRESSURE   ")+Number((Snapshot->heat.pressure+29)/30)+TEXT(" s");
        Label(Status,X+Width-94,Y+18,15,Walker->warmth<25 || bPump?Vermilion:Aqua,1,1,370,1);
    }
    Tile(EReachInk::Items,R::Pack,X+Width-292,Y+38,40,40);
    Label(Kg(Walker->bag.weight())+TEXT("  /  ")+Kg(Walker->bag.capacity(C)),X+Width-242,Y+49,19,Chalk,1);
    Fill(X+Width-62,Y+35,36,36,Ink(0x2E4243));
    Label(TEXT("X"),X+Width-44,Y+44,19,Milk,2,.5f);
    Hits.Add({X+Width-63,Y+34,38,38,0,3});
    Fill(Left,Y+95,Width-54,1,PaleLine);
    float PaneY=Y+108;
    const int32 Tabs=int32(Sheet.tabs.size());
    if(Tabs)
    {
        float TabWidth=(Column-10)/Tabs;
        for(int32 I=0;I<Tabs;++I)
        {
            const bool Active=PC.Pane==I;
            float Start=Left+TabWidth*I;
            if(Active) Fill(Start,PaneY,TabWidth-3,36,Ink(0x2E4948));
            Label(Words(Sheet.tabs[I]).ToUpper(),Start+TabWidth*.5f,PaneY+10,15,Active?Aqua:Chalk,1,.5f,TabWidth-17,1);
            if(Active) Fill(Start,PaneY+34,TabWidth-3,2,Aqua);
            Hits.Add({Start,PaneY,TabWidth,36,I,1});
        }
        PaneY+=47;
    }
    constexpr int32 Visible=8;
    const int32 First=FMath::Clamp(Selected-Visible/2,0,FMath::Max(0,Count-Visible));
    const float Step=Tabs?55.f:60.f;
    for(int32 I=First;I<FMath::Min(Count,First+Visible);++I)
    {
        const auto& Entry=Sheet.rows[I];
        float Top=PaneY+Step*(I-First);
        const bool Focus=I==Selected;
        Fill(Left,Top,Column-10,Step-4,Focus?Ink(0x345551):Ink(I%2?0x16282B:0x192E31));
        if(Focus) Fill(Left,Top,4,Step-4,Aqua);
        if(Entry.primary.button==R::Button::Outfit)
            Tile(EReachInk::Rangers,(Entry.primary.arg*4+Walker->gun-R::Carbine)*40+20,Left+6,Top-2,Step,Step);
        else Tile(EReachInk::Items,Entry.icon,Left+13,Top+4,Step-12,Step-12);
        Label(Words(Entry.title),Left+72,Top+Step*.5f-12,21,Focus?Milk:Chalk,1,0,Column-221);
        const auto Tag=Words(Entry.status);
        Label(Tag,Left+Column-29,Top+Step*.5f-10,16,Tag==TEXT("READY")?Aqua:Focus?Gold:Chalk,1,1,115,.45f);
        Hits.Add({Left,Top,Column-10,Step-3,I,0});
    }
    if(Count>Visible)
    {
        float Rail=Step*Visible-5;
        Fill(Left+Column-5,PaneY,3,Rail,Ink(0x223739));
        Fill(Left+Column-5,PaneY+Rail*First/Count,3,Rail*Visible/Count,Gold);
    }
    const float Lower=Y+Height-107;
    Label(Number(Selected+1)+TEXT(" / ")+Number(Count),Left,Lower-11,14,Chalk,1,0);
    if(Tabs>1) Label(Pad?TEXT("LB   /   RB      TABS"):TEXT("Q   /   E      TABS"),Left+Column-13,Lower-11,14,Chalk,1,1,0,1.1f);
    if(Map) Chart(Sheet,Selected,Right,Y+109,Space,495);
    else Details(Row,Right,Y+109,Space,495);
    Fill(Left,Lower+16,Width-54,1,PaleLine);
    Label(Pad?TEXT("B   BACK"):TEXT("ESC   BACK"),Left,Lower+44,17,Chalk,1,0,100,.6f);
    if(Walker->noteTime>0 && !Walker->note.empty())
        Label(Words(Walker->note),Left+120,Lower+42,19,Gold,1,0,Column-150);
    else
        Label(Pad?TEXT("D-PAD   SELECT"):TEXT("W  /  S    SELECT"),Left+144,Lower+44,16,Chalk,1,0,Column-164,1);
    for(int32 Side:{0,1})
    {
        const auto& Op=Side?Row.secondary:Row.primary;
        if(Op.kind==R::Local::None) continue;
        const bool Confirm=PC.Confirm==2*Selected+Side && PC.ConfirmTime>0 && PC.ConfirmedOption==Op;
        const float ButtonWidth=(Space-12)/2;
        const float BtnX=Right+(Side?0:ButtonWidth+12);
        const float BtnY=Lower+33;
        auto Accent=Confirm?Vermilion:Side?Ink(0x2B4446):Gold;
        Fill(BtnX,BtnY,ButtonWidth,49,Accent);
        const auto Key=Side?(Pad?TEXT("X"):TEXT("R")):(Pad?TEXT("A"):TEXT("ENTER"));
        const auto Caption=Confirm?FString(TEXT("CONFIRM")):
            PC.RouteFocus.matches(Op)?FString(TEXT("CLEAR ROUTE")):Words(Op.label).ToUpper();
        Label(FString(Key)+TEXT("    ")+Caption,BtnX+ButtonWidth*.5f,BtnY+16,17,Side && !Confirm?Milk:Coal,1,.5f,ButtonWidth-21,.65f);
        Hits.Add({BtnX,BtnY,ButtonWidth,49,Side,2});
    }
}
