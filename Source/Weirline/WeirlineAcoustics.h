#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "Rules/Soundscape.h"
#include "Rules/LockKit.h"
#include "Rules/StationKit.h"
#include "WeirlineRound.h"
#include "WeirlineAcoustics.generated.h"

struct FCanalFeed;
struct FMotorView;
struct FCrossingEvent;

UCLASS()
class UWeirlineAcoustics final : public USynthComponent
{
    GENERATED_BODY()

public:
    explicit UWeirlineAcoustics(const FObjectInitializer& Initializer);
    void Prime(Weirline::Crossing::Waves&& Sounds);
    void PrimeStation(Weirline::Recovery::Recordings&& Sounds);
    void PlayHelp(Weirline::Recovery::Voice Kind, int64 Revision, const FVector& At);
    void PrimeRoom(TArray<TArray<int16>>&& Takes);
    void PlayRoom(EWardCue Cue);
    void Listen();
    void PlayContact(const FCrossingEvent& Event);
#if !UE_BUILD_SHIPPING
    bool SaveTake(const FString& Folder) const;
#endif
    void Follow(const FMotorView& View);
    void Footfall(const FVector& At, bool bLoaded, bool bLeft);

private:
    virtual bool Init(int32& SampleRate) override;
    virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& Params) override;

    TSharedPtr<FCanalFeed, ESPMode::ThreadSafe> Feed;
    Weirline::Crossing::Waves Trial;
    Weirline::Recovery::Recordings Help;
    TArray<TArray<int16>> WardClips;
    Weirline::Sound::Listener Observer;
    FVector Ear = FVector::ZeroVector;
    FIntPoint LastSite = FIntPoint::ZeroValue;
    bool bReported = false;
};
