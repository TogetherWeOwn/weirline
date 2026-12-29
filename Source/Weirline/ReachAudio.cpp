#include "ReachAudio.h"

#include "Containers/CircularQueue.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include <atomic>

namespace R=Weirline::Reach;

struct FReachFeed
{
    struct Event
    {
        int32 Clip;
        float Level,Pan,Speed;
    };
    TCircularQueue<Event> Play{128};
    TArray<TArray<int16>> Bank;
    std::atomic<int32> Bed{0};
    std::atomic<int64> Samples{0};
    std::atomic<int64> Audible{0};
    std::atomic<int64> Panned{0};
    std::atomic<bool> Mute{false};
};

namespace
{
class FLockMixer final : public ISoundGenerator
{
    struct Tone
    {
        int32 Clip=-1;
        double At=0,Step=0;
        float L=0,R=0;
    };
    Tone Voices[24];
    static constexpr int32 Beds[]={0,1,2,3,24,25,26,32,36};
    double Phase[UE_ARRAY_COUNT(Beds)]={};
    float Gains[UE_ARRAY_COUNT(Beds)]={};
    float Master=0;
    int32 Next=0;
    TSharedRef<FReachFeed,ESPMode::ThreadSafe> Sound;
    double Stride;
    static float Sample(const TArray<int16>& Wave,double At,bool bLoop)
    {
        const int32 Slot=int32(At);
        const int32 End=Slot+1<Wave.Num()?Slot+1:(bLoop?0:Slot);
        return (Wave[Slot]+float(At-Slot)*(Wave[End]-Wave[Slot]))/32768.f;
    }
public:
    FLockMixer(TSharedRef<FReachFeed,ESPMode::ThreadSafe> Source,double Rate)
        :Sound(Source),Stride(24000.0/Rate) {}
    virtual int32 GetNumChannels() const override {return 2;}
    virtual int32 OnGenerateAudio(float* Out,int32 Count) override
    {
        FReachFeed::Event E{};
        while(Sound->Play.Dequeue(E))
        {
            Tone& V=Voices[Next++%24];
            V.Clip=E.Clip;V.At=0;V.Step=Stride*E.Speed;
            V.L=E.Level*FMath::Sqrt(1.f-E.Pan);V.R=E.Level*FMath::Sqrt(1.f+E.Pan);
        }
        const int32 Bed=Sound->Bed.load();
        const float Goal=Sound->Mute.load()?0.f:.67f;
        int32 Heard=0,Separate=0;
        for(int32 I=0;I+1<Count;I+=2)
        {
            float Air=0;
            for(int32 J=0;J<int32(UE_ARRAY_COUNT(Beds));++J)
            {
                Gains[J]+=((Bed==J?1.f:0.f)-Gains[J])*.00012f;
                const auto& Wave=Sound->Bank[Beds[J]];
                if(Gains[J]>.0001f) Air+=Sample(Wave,Phase[J],true)*Gains[J];
                Phase[J]+=Stride;
                if(Phase[J]>=Wave.Num()) Phase[J]-=Wave.Num();
            }
            float Left=Air,Right=Air;
            for(auto& Voice:Voices)
            {
                if(Voice.Clip<0) continue;
                const auto& Wave=Sound->Bank[Voice.Clip];
                float A=Sample(Wave,Voice.At,false);
                Left+=Voice.L*A;Right+=Voice.R*A;
                Voice.At+=Voice.Step;
                if(Voice.At>=Wave.Num()) Voice.Clip=-1;
            }
            Master+=(Goal-Master)*.002f;
            Out[I]=FMath::Clamp(Left*Master,-.985f,.985f);
            Out[I+1]=FMath::Clamp(Right*Master,-.985f,.985f);
            if(FMath::Abs(Out[I])+FMath::Abs(Out[I+1])>.001f) ++Heard;
            if(FMath::Abs(Out[I]-Out[I+1])>.0001f) ++Separate;
        }
        if(Count%2) Out[Count-1]=0;
        Sound->Samples.fetch_add(Count/2);
        Sound->Audible.fetch_add(Heard);
        Sound->Panned.fetch_add(Separate);
        return Count;
    }
};
}
UReachAudio::UReachAudio(const FObjectInitializer& Initializer):Super(Initializer)
{
    bAllowSpatialization=false;
    bAutoActivate=false;
}
bool UReachAudio::Init(int32& SampleRate)
{
    NumChannels=2;
    return SampleRate>=16000 && SampleRate<=192000;
}
ISoundGeneratorPtr UReachAudio::CreateSoundGenerator(const FSoundGeneratorInitParams& Params)
{
    if(!Feed || Params.NumChannels!=2) return nullptr;
    return MakeShared<FLockMixer,ESPMode::ThreadSafe>(Feed.ToSharedRef(),Params.SampleRate);
}
bool UReachAudio::Open(const FString& Path)
{
    static const TCHAR* Names[]={
        TEXT("river"),TEXT("rain"),TEXT("hall"),TEXT("vault"),
        TEXT("shot"),TEXT("burst"),TEXT("blast"),TEXT("enemy"),TEXT("hit"),TEXT("fall"),
        TEXT("alert"),TEXT("lift"),TEXT("trade"),TEXT("collect"),TEXT("reload"),TEXT("aid"),
        TEXT("step"),TEXT("swing"),TEXT("core"),TEXT("alarm"),TEXT("chirp"),TEXT("knock"),
        TEXT("page"),TEXT("wind"),TEXT("drift"),TEXT("flurry"),TEXT("firelight"),TEXT("icefoot"),
        TEXT("fissure"),TEXT("pressure"),TEXT("coldtick"),TEXT("spark"),
        TEXT("quayside"),TEXT("clacker"),TEXT("contact"),TEXT("counterweight"),
        TEXT("bilge"),TEXT("splash"),TEXT("sluice"),TEXT("ratchet"),TEXT("rivet")};
    static_assert(UE_ARRAY_COUNT(Names)==41);
    auto Ready=MakeShared<FReachFeed,ESPMode::ThreadSafe>();
    for(auto* Name:Names)
    {
        TArray<uint8> Raw;
        if(!FFileHelper::LoadFileToArray(Raw,*(Path/(FString(Name)+TEXT(".wav")))) ||
           Raw.Num()<48 || Raw.Num()%2 || FMemory::Memcmp(Raw.GetData(),"RIFF",4) ||
           FMemory::Memcmp(Raw.GetData()+8,"WAVEfmt ",8) || FMemory::Memcmp(Raw.GetData()+36,"data",4) ||
           Raw[20]!=1 || Raw[22]!=1 || Raw[24]!=0xc0 || Raw[25]!=0x5d || Raw[34]!=16) return false;
        auto& Samples=Ready->Bank.AddDefaulted_GetRef();
        Samples.SetNumUninitialized((Raw.Num()-44)/2);
        FMemory::Memcpy(Samples.GetData(),Raw.GetData()+44,Raw.Num()-44);
    }
    Feed=Ready;
    if(GetWorld()->AllowAudioPlayback()) Start();
    return true;
}
int32 UReachAudio::ClipCount() const
{
    return Feed?Feed->Bank.Num():0;
}
void UReachAudio::Report() const
{
    if(Feed) UE_LOG(LogTemp,Display,TEXT("Reach stereo frames=%lld active=%lld panned=%lld"),
        Feed->Samples.load(),Feed->Audible.load(),Feed->Panned.load());
}
void UReachAudio::Listen(const R::State& Current,const R::Land& Geography,int32 Seat,bool bMuted)
{
    if(!Feed) return;
    const auto& P=Current.crew[Seat];
    Feed->Mute.store(bMuted);
    const auto Area=R::zone(P.at);
    const bool bCoast=Area==R::Zone::Headland;
    const bool bSquall=bCoast && R::squall(Current.time).pulse>=0;
    if(Current.frame==Last) return;
    const bool bCold=Area==R::Zone::Glacier;
    const bool bDock=Area==R::Zone::Dock;
    if(bDock) Feed->Bed.store(8);
    else if(Area==R::Zone::Tollwater) Feed->Bed.store(7);
    else if(bCold)
        Feed->Bed.store(Current.heat.warm(Geography,P.at)?6:R::whiteout(Current.time)?5:4);
    else Feed->Bed.store((Area==R::Zone::Lowlands || bCoast)?(Current.camp.day%5==2 || bSquall?1:0):Area==R::Zone::Condenser?2:3);
    auto Push=[&](int32 Clip,float Level,float Pan=0,float Pitch=1)
    { Feed->Play.Enqueue({Clip,Level,Pan,Pitch}); };
    const int32 Seconds=bCold?(Current.heat.pressure+29)/30:0;
    if(Seconds>0 && Seconds<=5 && Seconds<LastPressure) Push(30,.86f,0,1.f+(5-Seconds)*.067f);
    LastPressure=Seconds;
    if(bCoast && Current.frame/223>Last/223) Push(23,bSquall?.76f:.54f,-.21f,bSquall?1.13f:.82f);
    if(P.task!=LastTask && P.task==R::Task::Rescue) Push(22,.74f,0,.62f);
    if(P.panel!=LastPage) Push(P.panel==R::Page::Chart?22:21,.55f);
    if(P.task!=LastTask && P.task==R::Task::Restart) Push(18,.82f);
    LastTask=P.task;
    LastPage=P.panel;
    if(Area==R::Zone::Lowlands && Current.frame/405>Last/405)
        Push(Current.frame%810<405?20:23,.48f,.32f);
    int32 LastBlast=-1,LastSource=-2,LastHit=-1,LastFracture=-1,LastWeight=-1;
    for(const auto& E:Current.effects)
    {
        if(E.born<=Last || R::zone(E.from)!=Area) continue;
        if(E.kind==R::Cue::Blast)
        {
            if(E.born==LastBlast && LastSource==E.source) continue;
            LastBlast=E.born;LastSource=E.source;
        }
        if(E.kind==R::Cue::Hit && E.born==LastHit) continue;
        if(E.kind==R::Cue::Hit) LastHit=E.born;
        const auto Point=E.kind==R::Cue::Clatter?E.to:E.from;
        const float Gap=R::distance(Point,P.at);
        if(Gap>34) continue;
        float Level=E.kind==R::Cue::Step?.54f:E.kind==R::Cue::Hit?.66f:1.f;
        const float Var=E.kind==R::Cue::Step?.06f:.03f;
        const float Pitch=1+Var*((E.born*31%97)/48.f-1.f);
        int32 Clip=4+int32(E.kind);
        if(E.kind==R::Cue::Step && bCold) Clip=27;
        if(E.kind==R::Cue::Step && Current.camp.rig.wet(E.from)) Clip=37;
        if(E.kind==R::Cue::Fracture)
        {
            if(E.born==LastFracture) continue;
            LastFracture=E.born;
            Clip=28;
            Level=.91f;
        }
        if(E.kind==R::Cue::Steam) {Clip=bDock?38:29;Level=.86f;}
        if(E.kind==R::Cue::Ignite) {Clip=31;Level=.88f;}
        if(E.kind==R::Cue::Clatter) Clip=33;
        if(E.kind==R::Cue::Arc) Clip=34;
        if(E.kind==R::Cue::Weight)
        {
            if(E.born==LastWeight) continue;
            LastWeight=E.born;
            Clip=bDock?(E.source>=0?39:40):35;
        }
        Push(Clip,Level/(1.f+Gap*.17f),FMath::Clamp((Point.x-P.at.x)*.08f,-.87f,.87f),Pitch);
    }
    for(int32 I=0;I<int32(Current.threats.size());++I)
    {
        const auto& F=Current.threats[I];
        if(F.stance==R::Stance::Windup && F.wait>1.17f && R::distance(F.at,P.at)<22 &&
           (Last<0 || F.wait+(Current.frame-Last)*R::Tick>1.24f))
            Push(19,.58f);
    }
    Last=Current.frame;
}
