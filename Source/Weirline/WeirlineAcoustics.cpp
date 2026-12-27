#include "WeirlineAcoustics.h"

#include "Containers/CircularQueue.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "WeirlineMatch.h"
#include <atomic>

struct FCanalFeed
{
    TCircularQueue<Weirline::Sound::Cue> Pending{64};
    TCircularQueue<Weirline::Crossing::Cue> Contacts{64};
    Weirline::Crossing::Waves Bank;
    struct FAid
    {
        int32 Index;
        float Level;
        float Pan;
    };
    TCircularQueue<EWardCue> RoomEvents{32};
    TArray<TArray<int16>> Ward;
    std::atomic<uint32> HeardRoom{0};
    TCircularQueue<FAid> Gestures{32};
    Weirline::Recovery::Recordings Station;
    std::atomic<float> Flow{0};
    std::atomic<uint32> Heard{0};
    std::atomic<int32> PoweredSamples{0};
    bool bTest = false;

#if !UE_BUILD_SHIPPING
    std::atomic<bool> NewTake{false};
    TArray<int16> Capture;
    std::atomic<int32> Written{0};
    std::atomic<int32> Rate{0};

    void Record(const float* Out, int32 Count, int32 SampleRate, bool bStarted)
    {
        const int32 At = Written.load();
        if (At < 0 || (At == 0 && !bStarted))
        {
            return;
        }
        if (At == 0)
        {
            Rate.store(SampleRate);
        }
        if (SampleRate != Rate.load() || Count > Capture.Num() - At || Count % 2 != 0)
        {
            Written.store(-1);
            return;
        }
        for (int32 I = 0; I < Count; ++I)
        {
            if (!FMath::IsFinite(Out[I]) || FMath::Abs(Out[I]) >= 1.f)
            {
                Written.store(-1);
                return;
            }
            Capture[At + I] = int16(FMath::RoundToInt(Out[I] * 32767.f));
        }
        Written.store(At + Count);
    }
#endif
};

namespace
{
using namespace Weirline::Sound;

class FCanalGenerator final : public ISoundGenerator
{
public:
    FCanalGenerator(TSharedRef<FCanalFeed, ESPMode::ThreadSafe> InFeed, int32 Rate)
        : Feed(MoveTemp(InFeed)), Mix(Rate), LockMix(Rate), PlaybackRate(Rate) {}

    virtual int32 GetNumChannels() const override { return 2; }

    virtual int32 OnGenerateAudio(float* Out, int32 Count) override
    {
        Cue Next;
        uint32 Batch = 0;
        while (Feed->Pending.Dequeue(Next))
        {
            Mix.Play(Next);
            Batch |= 1u << static_cast<uint32>(Next.What);
        }
        Weirline::Crossing::Cue Incoming{};
        while (Feed->Contacts.Dequeue(Incoming))
        {
            LockMix.Fire(Feed->Bank, Incoming);
            Batch |= 1u << (8 + static_cast<uint32>(Incoming.Kind));
        }
        FCanalFeed::FAid Gesture{};
        while (Feed->Gestures.Dequeue(Gesture))
        {
            LockMix.Play(Feed->Station[Gesture.Index], Gesture.Level, Gesture.Pan, 0);
            Batch |= 1u << (20 + Gesture.Index / 3);
        }
        EWardCue RoomEvent{};
        uint32 RoomSounds = 0;
        while (Feed->RoomEvents.Dequeue(RoomEvent))
        {
            const auto& Clip = Feed->Ward[int32(RoomEvent)];
            const float Gain = RoomEvent == EWardCue::Boot ? .28f : .89f;
            LockMix.Play({Clip.GetData(), std::size_t(Clip.Num())}, Gain, -.12f, 0);
            RoomSounds |= 1u << uint32(RoomEvent);
        }
        const float Current = Feed->Flow.load();
        Mix.SetFlow(Current);
        const std::span<float> Stereo(Out, static_cast<std::size_t>(Count));
        Mix.Render(Stereo);
        if (!Feed->Bank.front().empty() || !Feed->Station.front().empty()) LockMix.Mix(Stereo);
        if (Feed->bTest)
        {
#if !UE_BUILD_SHIPPING
            if (Feed->NewTake.exchange(false)) Feed->Written.store(0);
            Feed->Record(Out, Count, PlaybackRate, Batch != 0 || RoomSounds != 0);
#endif
            float Peak = 0;
            for (int32 I = 0; I < Count; ++I)
            {
                Peak = FMath::Max(Peak, FMath::Abs(Out[I]));
                Out[I] = 0;
            }
            if (Peak > 0 && Peak < 1.f)
            {
                Feed->Heard.fetch_or(Batch);
                Feed->HeardRoom.fetch_or(RoomSounds);
                if (Current > 0)
                {
                    Feed->PoweredSamples.fetch_add(Count);
                }
            }
        }
        return Count;
    }

private:
    TSharedRef<FCanalFeed, ESPMode::ThreadSafe> Feed;
    Soundscape Mix;
    Weirline::Crossing::Returns LockMix;
    const int32 PlaybackRate;
};

bool OnGrate(double X, double Y)
{
    if (FMath::Abs(Y) <= 200. && (FMath::Abs(X + 716.) < 33. || FMath::Abs(X - 681.) < 33.))
    {
        return true;
    }
    for (const FIntPoint Drain : {FIntPoint(-1276, -182), FIntPoint(-505, 195),
                                  FIntPoint(325, -193), FIntPoint(746, 184)})
    {
        if (FMath::Abs(X - Drain.X) <= 80. && FMath::Abs(Y - Drain.Y) <= 33.)
        {
            return true;
        }
    }
    return false;
}
}

UWeirlineAcoustics::UWeirlineAcoustics(const FObjectInitializer& Initializer) : Super(Initializer)
{
    bAllowSpatialization = false;
    bAutoActivate = false;
}

bool UWeirlineAcoustics::Init(int32& SampleRate)
{
    NumChannels = 2;
    return SampleRate >= 16000 && SampleRate <= 192000;
}

ISoundGeneratorPtr UWeirlineAcoustics::CreateSoundGenerator(const FSoundGeneratorInitParams& Params)
{
    if (!Feed.IsValid() || Params.NumChannels != 2)
    {
        return nullptr;
    }
    return MakeShared<FCanalGenerator, ESPMode::ThreadSafe>(Feed.ToSharedRef(), FMath::RoundToInt(Params.SampleRate));
}

void UWeirlineAcoustics::PrimeRoom(TArray<TArray<int16>>&& Takes)
{
    WardClips = MoveTemp(Takes);
}

void UWeirlineAcoustics::PlayRoom(EWardCue Cue)
{
    if (Feed && Feed->Ward.IsValidIndex(int32(Cue))) Feed->RoomEvents.Enqueue(Cue);
}

void UWeirlineAcoustics::Listen()
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("nosound")) && GetWorld()->AllowAudioPlayback())
    {
        Feed = MakeShared<FCanalFeed, ESPMode::ThreadSafe>();
        Feed->Bank = MoveTemp(Trial);
        Feed->Station = MoveTemp(Help);
        Feed->Ward = MoveTemp(WardClips);
#if !UE_BUILD_SHIPPING
        Feed->bTest = FParse::Param(FCommandLine::Get(), TEXT("WLCheckMix"));
        if (Feed->bTest)
        {
            Feed->Capture.SetNumUninitialized(30 * 192000 * 2);
        }
#endif
        Start();
    }
}

#if !UE_BUILD_SHIPPING
bool UWeirlineAcoustics::SaveTake(const FString& Folder) const
{
    if (!Feed || !Feed->bTest || Folder.IsEmpty())
    {
        return false;
    }
    const int32 Count = Feed->Written.load();
    if (Count <= 0)
    {
        return false;
    }
    const uint8* Data = reinterpret_cast<const uint8*>(Feed->Capture.GetData());
    const TArrayView64<const uint8> Bytes(Data, int64(Count) * sizeof(int16));
    if (!FFileHelper::SaveArrayToFile(Bytes, *(Folder / TEXT("yard.pcm"))))
    {
        return false;
    }
    const uint32 Cues = Feed->HeardRoom.exchange(0);
    Feed->NewTake.store(true);
    UE_LOG(LogTemp, Display, TEXT("WL take frames=%d rate=%d"), Count / 2, Feed->Rate.load());
    if (Cues) UE_LOG(LogTemp, Display, TEXT("WL room mix=%u muted=1"), Cues);
    if (!Feed->Station.front().empty())
        UE_LOG(LogTemp, Display, TEXT("WL gestures mask=%u muted=1"), (Feed->Heard.load() >> 20) & 63u);
    return true;
}
#endif

void UWeirlineAcoustics::Follow(const FMotorView& View)
{
    if (!Feed || View.Revision < 0)
    {
        return;
    }
    const auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;
    const APawn* Actor = PC->GetPawn();
    if (!Actor) return;
    Ear = Actor->GetActorLocation();
    const bool bFitted = View.Phase == EMotorPhase::Fitted;
    const bool bHeld = View.Phase == EMotorPhase::Held;
    const auto What = Observer.Change(View.Revision, bFitted ? Load::Connected : bHeld ? Load::Carried : Load::Free);
    if (!bHeld) LastSite = View.Site;
    const auto Sound = Locate(What, LastSite.X - Ear.X, LastSite.Y - Ear.Y);
    if (Sound.What != Effect::Quiet) Feed->Pending.Enqueue(Sound);
    Feed->Flow.store(bFitted ? Sound.Level : 0.f);

    const uint32 Latch = 1u << static_cast<uint32>(Effect::Engage);
    if (Feed->bTest && !bReported && Feed->PoweredSamples.load() > 4096 && (Feed->Heard.load() & Latch))
    {
        bReported = true;
        UE_LOG(LogTemp, Display, TEXT("WL mix events=%u powered=%d muted=1"),
               Feed->Heard.load(), Feed->PoweredSamples.load());
    }
}

void UWeirlineAcoustics::Footfall(const FVector& At, bool bLoaded, bool bLeft)
{
    if (!Feed) return;
    auto Sound = Locate(bLoaded ? Effect::Burdened : Effect::Step, At.X - Ear.X, At.Y - Ear.Y);
    if (Sound.What == Effect::Quiet) return;
    Sound.OnGrate = OnGrate(At.X, At.Y);
    Sound.Pan += bLeft ? -.064f : .064f;
    Feed->Pending.Enqueue(Sound);
}

void UWeirlineAcoustics::Prime(Weirline::Crossing::Waves&& Sounds)
{
    check(!Feed);
    Trial = MoveTemp(Sounds);
}

void UWeirlineAcoustics::PrimeStation(Weirline::Recovery::Recordings&& Sounds)
{
    check(!Feed);
    Help = MoveTemp(Sounds);
}

void UWeirlineAcoustics::PlayHelp(Weirline::Recovery::Voice Kind, int64 Revision, const FVector& At)
{
    if (!Feed || Feed->Station.front().empty() || Kind >= Weirline::Recovery::Voice::Count || Revision < 0) return;
    const auto Direction = Locate(Effect::Step, At.X - Ear.X, At.Y - Ear.Y);
    if (Direction.What == Effect::Quiet) return;
    const int32 Slot = int32(Kind)*3 + int32(Revision % 3);
    Feed->Gestures.Enqueue(FCanalFeed::FAid{Slot, FMath::Sqrt(Direction.Level)*.94f, Direction.Pan});
}

void UWeirlineAcoustics::PlayContact(const FCrossingEvent& Event)
{
    using Weirline::Crossing::Answer;
    using Weirline::Crossing::Sample;
    using Weirline::Crossing::Contact;
    if (!Feed || Feed->Bank.front().empty()) return;
    const auto PlayAt = [this,&Event](Sample Kind, FIntPoint P, float Gain, float Delay)
    {
        const auto Direction = Locate(Effect::Step, P.X - Ear.X, P.Y - Ear.Y);
        const float Strength = FMath::Sqrt(Direction.Level) * Gain;
        Feed->Contacts.Enqueue(Weirline::Crossing::Cue{Kind, uint32(Event.Serial), Strength, Direction.Pan, Delay});
    };
    if (Event.Kind == uint8(Answer::Empty)) PlayAt(Sample::Empty, Event.From, 1.f, 0);
    if (Event.Kind == uint8(Answer::Ready)) PlayAt(Sample::Ready, Event.From, 1.f, 0);
    if (Event.Kind == uint8(Answer::Reload)) PlayAt(Sample::Reload, Event.From, .79f, 0);
    if (Event.Kind != uint8(Answer::Shot)) return;

    const Weirline::Point Listener{FMath::RoundToInt32(Ear.X), FMath::RoundToInt32(Ear.Y)};
    const Weirline::Point Start{Event.From.X, Event.From.Y};
    const auto Line = Weirline::Crossing::Sight(Start,Listener,Listener);
    const double Range = FVector2D(Ear.X - Start.X, Ear.Y - Start.Y).Size();
    const Sample Report = Line && Line->Blocked ? Sample::Obstructed :
        Range > 1040. ? Sample::Distant : Sample::Close;
    PlayAt(Report, Event.From, .91f, 0);
    const float Distance = float(FVector2D(Event.To.X-Event.From.X, Event.To.Y-Event.From.Y).Size());
    const float Arrival = FMath::Clamp(.033f + Distance * .000032f, .036f, .09f);
    Sample Hit;
    switch (Contact(Event.Surface))
    {
    case Contact::Steel: Hit = Sample::Steel; break;
    case Contact::Silt: Hit = Sample::Silt; break;
    case Contact::Coat: Hit = Sample::Coat; break;
    case Contact::Water: Hit = Sample::Water; break;
    case Contact::Wood: Hit = Sample::Wood; break;
    default: return;
    }
    PlayAt(Hit, Event.To, Hit == Sample::Coat ? .65f : .52f, Arrival);
}
