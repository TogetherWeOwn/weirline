#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "Rules/ReachGame.h"
#include "ReachAudio.generated.h"

struct FReachFeed;

UCLASS()
class UReachAudio final : public USynthComponent
{
    GENERATED_BODY()
public:
    explicit UReachAudio(const FObjectInitializer& Initializer);
    bool Open(const FString& Path);
    void Listen(const Weirline::Reach::State& Current,int32 Seat,bool bMuted);
    int32 SamplesMixed() const;

private:
    virtual bool Init(int32& SampleRate) override;
    virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& Params) override;
    TSharedPtr<FReachFeed,ESPMode::ThreadSafe> Feed;
    int32 Last=-1;
    Weirline::Reach::Page LastPage=Weirline::Reach::Page::Field;
    Weirline::Reach::Task LastTask=Weirline::Reach::Task::Free;
};
