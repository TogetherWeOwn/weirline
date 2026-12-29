#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Rules/ReachNetwork.h"
#include "Rules/ReachMenu.h"
#include "ReachMode.generated.h"

class AReachController;
class AReachHUD;
class FReachBook;
struct FReachDrive;

UCLASS()
class AReachPawn : public APawn
{
    GENERATED_BODY()
public:
    AReachPawn();
};

UCLASS()
class AReachMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AReachMode();
    virtual void InitGame(const FString& MapName,const FString& Options,FString& Error) override;
    virtual void PostLogin(APlayerController* Incoming) override;
    virtual void Logout(AController* Exiting) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    Weirline::Reach::Game* WorldState() const { return WorldGame.Get(); }

private:
    TSharedPtr<FReachBook> Book;
    TSharedPtr<Weirline::Reach::Game> WorldGame;
    TArray<TWeakObjectPtr<AReachController>> Crew;
    float Accumulated=0;
};

UCLASS()
class AReachController : public APlayerController
{
    GENERATED_BODY()
public:
    AReachController();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void PlayerTick(float DeltaSeconds) override;
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;
    virtual void FlushPressedKeys() override;
    int32 Seat() const {return CrewId;}
    const Weirline::Reach::State* Snapshot() const;
    const Weirline::Reach::Runner* Self() const;
    const Weirline::Reach::Land& Geography() const {return LocalLand;}
    void StartSeat(int32 Id);
    void Publish(const Weirline::Reach::State& Current);

private:
    friend class AReachHUD;
    friend struct FReachDrive;
    Weirline::Reach::Game* Authority() const;
    Weirline::Reach::Land LocalLand;
    Weirline::Reach::Frame Latest;
    int32 CrewId=-1;
    int32 PartialFrame=-1;
    TArray<uint8> Partial;
    int32 PartialLength=0;
    int32 LastInput=-1;
    int32 Steps=0;
    float Pending=0;
    float ActionBudget=12;
    double LastAction=0;
    bool bPad=false;
    bool bMirror=false;
    bool bToggleSprint=false;
    bool bSprinting=false;
    bool bSilence=false;
    bool bAutoAim=true;
    bool bCursorKnown=false;
    bool bFireLock=false;
    float Scale=1;
    float PadDead=.19f;
    float PointerX=0,PointerY=0;
    float AxisX=0,AxisY=0,LookX=0,LookY=0,LT=0,RT=0;
    int32 Choice=0,Pane=0;
    Weirline::Reach::Focus RouteFocus{};
    int32 Confirm=-1;
    Weirline::Reach::Option ConfirmedOption{};
    int32 WardrobeChoice=-1;
    int32 PreferredKit=-1;
    int32 ObservedKit=-1;
    bool bClothed=false;
    float ConfirmTime=0;
    Weirline::Reach::Page LastPage=Weirline::Reach::Page::Field;
    TSet<FKey> Held;
    FDelegateHandle DeviceHandle;
    Weirline::Reach::Vec StickAim{1,0};
    Weirline::Reach::Preferences Settings() const;
    Weirline::Reach::Menu CurrentMenu() const;
    void SetPad(bool bUsePad);
    void ReloadSettings();
    void SaveSettings() const;
    bool Trigger(const FKey& Key);
    void Choose(int32 Side);
    void Select(int32 Amount);
    void SwitchPane(int32 Direction);
    void Send(Weirline::Reach::Button Intent,int32 Value=0);
    Weirline::Reach::Input Directions();
    void Transmit(Weirline::Reach::Input Input);

    UFUNCTION(Server,Unreliable)
    void ServerSteer(int32 Step,int16 MoveX,int16 MoveY,int16 AimX,int16 AimY,uint8 Bits);
    UFUNCTION(Server,Reliable)
    void ServerAction(uint8 Which,int32 Value,int32 Revision);
    UFUNCTION(Client,Unreliable)
    void ClientView(int32 Sequence,int32 Offset,int32 Total,const TArray<uint8>& Data);
    UFUNCTION(Client,Reliable)
    void ClientFull();

#if !UE_BUILD_SHIPPING
    TSharedPtr<FReachDrive> Drive;
    void BeginDrive();
    void AdvanceDrive(float Seconds);
#endif
};
