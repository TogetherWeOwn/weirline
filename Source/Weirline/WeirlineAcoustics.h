#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "Rules/Soundscape.h"
#include "WeirlineAcoustics.generated.h"

struct FCanalFeed;
struct FMotorView;

UCLASS()
class UWeirlineAcoustics final : public USynthComponent
{
    GENERATED_BODY()

public:
    explicit UWeirlineAcoustics(const FObjectInitializer& Initializer);
    void Listen();
#if !UE_BUILD_SHIPPING
    bool SaveTake(const FString& Folder) const;
#endif
    void Follow(const FMotorView& View);
    void Footfall(const FVector& At, bool bLoaded, bool bLeft);

private:
    virtual bool Init(int32& SampleRate) override;
    virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& Params) override;

    TSharedPtr<FCanalFeed, ESPMode::ThreadSafe> Feed;
    Weirline::Sound::Listener Observer;
    FVector Ear = FVector::ZeroVector;
    FIntPoint LastSite = FIntPoint::ZeroValue;
    bool bReported = false;
};
