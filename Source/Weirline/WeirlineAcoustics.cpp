#include "WeirlineAcoustics.h"

#include "Containers/CircularQueue.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "WeirlineMatch.h"
#include <atomic>

struct FCanalFeed
{
    TCircularQueue<Weirline::Sound::Cue> Pending{64};
    std::atomic<float> Flow{0};
    std::atomic<uint32> Heard{0};
    std::atomic<int32> PoweredSamples{0};
    bool bTest = false;
};

namespace
{
using namespace Weirline::Sound;

class FCanalGenerator final : public ISoundGenerator
{
public:
    FCanalGenerator(TSharedRef<FCanalFeed, ESPMode::ThreadSafe> InFeed, int32 Rate)
        : Feed(MoveTemp(InFeed)), Mix(Rate) {}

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
        const float Current = Feed->Flow.load();
        Mix.SetFlow(Current);
        Mix.Render(std::span<float>(Out, static_cast<std::size_t>(Count)));
        if (Feed->bTest)
        {
            float Peak = 0;
            for (int32 I = 0; I < Count; ++I)
            {
                Peak = FMath::Max(Peak, FMath::Abs(Out[I]));
                Out[I] = 0;
            }
            if (Peak > 0 && Peak < 1.f)
            {
                Feed->Heard.fetch_or(Batch);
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

void UWeirlineAcoustics::Listen()
{
    if (!FParse::Param(FCommandLine::Get(), TEXT("nosound")) && GetWorld()->AllowAudioPlayback())
    {
        Feed = MakeShared<FCanalFeed, ESPMode::ThreadSafe>();
        Feed->bTest = FParse::Param(FCommandLine::Get(), TEXT("WLCheckMix"));
        Start();
    }
}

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
