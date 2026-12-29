#include "ReachMode.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ReachHUD.h"
#include "SQLiteDatabase.h"
#include "SQLitePreparedStatement.h"

namespace R=Weirline::Reach;

class FReachBook final : public R::Register
{
public:
    ~FReachBook() override
    {
        if(Db.IsValid()) Db.Close();
    }
    bool Open(R::Camp& Record)
    {
        FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Reach"));
        if(!IFileManager::Get().MakeDirectory(*Folder,true)) return false;
        if(!Db.Open(*(Folder/TEXT("canal.sqlite"))) ||
           !Db.Execute(TEXT("PRAGMA locking_mode=EXCLUSIVE")) ||
           !Db.Execute(TEXT("PRAGMA synchronous=FULL")) ||
           !Db.Execute(TEXT("CREATE TABLE IF NOT EXISTS camp (revision INTEGER PRIMARY KEY CHECK(revision>0), record TEXT NOT NULL)")) ||
           !Db.Execute(TEXT("BEGIN EXCLUSIVE")) || !Db.Execute(TEXT("COMMIT"))) return false;
        FSQLitePreparedStatement Last(Db,TEXT("SELECT revision,record FROM camp ORDER BY revision DESC LIMIT 1"));
        if(!Last.IsValid()) return false;
        using Step=ESQLitePreparedStatementStepResult;
        const Step Status=Last.Step();
        if(Status==Step::Done) return true;
        int64 Sequence=0;
        FString Text;
        if(Status!=Step::Row || !Last.GetColumnValueByIndex(0,Sequence) ||
           !Last.GetColumnValueByIndex(1,Text) || Text.Len()>R::RecordLimit) return false;
        const auto Loaded=R::unpack(TCHAR_TO_UTF8(*Text));
        if(!Loaded || Sequence!=Loaded->revision || Text!=UTF8_TO_TCHAR(R::pack(*Loaded).c_str())) return false;
        Record=*Loaded;
        return true;
    }
    bool write(const R::Camp& Next) override
    {
        const auto Data=R::pack(Next);
        if(R::unpack(Data)!=Next) return false;
        const FString Record(UTF8_TO_TCHAR(Data.c_str()));
        FSQLitePreparedStatement Insert(Db,TEXT("INSERT INTO camp(revision,record) VALUES(?,?)"));
        if(!Insert.IsValid() || !Insert.SetBindingValueByIndex(1,int64(Next.revision)) ||
           !Insert.SetBindingValueByIndex(2,Record) || Insert.Step()!=ESQLitePreparedStatementStepResult::Done ||
           Db.GetLastInsertRowId()!=Next.revision)
        {
            UE_LOG(LogTemp,Error,TEXT("Reach save refused revision=%d"),Next.revision);
            return false;
        }
        UE_LOG(LogTemp,Display,TEXT("Reach saved revision=%d day=%d deposited=%d crossing=%d signal=%llu"),
            Next.revision,Next.day,Next.deliveries,Next.has(R::Winch),uint64(Next.signal));
        return true;
    }
private:
    FSQLiteDatabase Db;
};

AReachPawn::AReachPawn()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ViewRoot")));
    SetActorEnableCollision(false);
    bReplicates=true;
}

AReachMode::AReachMode()
{
    PrimaryActorTick.bCanEverTick=true;
    PlayerControllerClass=AReachController::StaticClass();
    DefaultPawnClass=AReachPawn::StaticClass();
    HUDClass=AReachHUD::StaticClass();
}

void AReachMode::InitGame(const FString& MapName,const FString& Options,FString& Error)
{
    Super::InitGame(MapName,Options,Error);
    if(!Error.IsEmpty()) return;
    Book=MakeShared<FReachBook>();
    R::Camp Record;
    if(!Book->Open(Record))
    {
        Error=TEXT("Cannot open this crew's saves. Close any other copy of Weirline and check the profile.");
        UE_LOG(LogTemp,Error,TEXT("Reach did not start. %s"),*Error);
        return;
    }
    WorldGame=MakeShared<R::Game>(*Book,Record);
    GetWorld()->SpawnActor<APlayerStart>(FVector(0,0,120),FRotator::ZeroRotator);
    UE_LOG(LogTemp,Display,TEXT("Reach start revision=%d day=%d sites=%d patrols=%d"),
        Record.revision,Record.day,int(WorldGame->land.sites.size()),int(WorldGame->land.spawns.size()));
}

void AReachMode::PostLogin(APlayerController* Incoming)
{
    Super::PostLogin(Incoming);
    auto* PC=Cast<AReachController>(Incoming);
    if(!PC || !WorldGame) return;
    int32 Seat=WorldGame->join();
    PC->StartSeat(Seat);
    if(Seat<0) return;
    Crew.Add(PC);
    PC->Publish(WorldGame->state);
    UE_LOG(LogTemp,Display,TEXT("Reach joined seat=%d crew=%d"),Seat,Crew.Num());
}
void AReachMode::Logout(AController* Exiting)
{
    if(auto* PC=Cast<AReachController>(Exiting))
    {
        if(WorldGame) WorldGame->leave(PC->Seat());
        Crew.Remove(PC);
        UE_LOG(LogTemp,Display,TEXT("Reach left seat=%d crew=%d"),PC->Seat(),Crew.Num());
#if !UE_BUILD_SHIPPING
        FString Profile;
        if(GetNetMode()==NM_DedicatedServer && Crew.IsEmpty() && PC->Seat()>=0 &&
           FParse::Param(FCommandLine::Get(),TEXT("ReachCrewCheck")) &&
           FParse::Value(FCommandLine::Get(),TEXT("UserDir="),Profile) && Profile.Contains(TEXT("ReachCheck-")))
            FPlatformMisc::RequestExit(false);
#endif
    }
    Super::Logout(Exiting);
}
void AReachMode::EndPlay(const EEndPlayReason::Type Reason)
{
    Crew.Reset();
    WorldGame.Reset();
    Book.Reset();
    Super::EndPlay(Reason);
}
void AReachMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!WorldGame || Crew.IsEmpty()) return;
    Accumulated+=FMath::Min(DeltaSeconds,.2f);
    bool bDue=false;
    while(Accumulated>=R::Tick)
    {
        WorldGame->tick();
        Accumulated-=R::Tick;
        bDue|=WorldGame->state.frame%2==0;
    }
    if(bDue)
        for(const auto& PC:Crew)
            if(PC.IsValid() && !PC->IsLocalController()) PC->Publish(WorldGame->state);
}

R::Game* AReachController::Authority() const
{
    auto* Mode=GetWorld()?GetWorld()->GetAuthGameMode<AReachMode>():nullptr;
    return Mode?Mode->WorldState():nullptr;
}
const R::State* AReachController::Snapshot() const
{
    if(CrewId<0 || CrewId>=R::CrewSize) return nullptr;
    if(auto* Host=Authority()) return &Host->state;
    return Latest.owner==CrewId?&Latest.state:nullptr;
}
const R::Runner* AReachController::Self() const
{
    const R::State* S=Snapshot();
    return S && S->crew[CrewId].here?&S->crew[CrewId]:nullptr;
}
void AReachController::StartSeat(int32 Id)
{
    CrewId=Id;
    if(Id<0) ClientFull();
}
void AReachController::ClientFull_Implementation()
{
    UE_LOG(LogTemp,Warning,TEXT("Reach crew full"));
    ClientReturnToMainMenuWithTextReason(FText::FromString(TEXT("Four players are already in this crew.")));
}
void AReachController::Publish(const R::State& Current)
{
    if(IsLocalController() || CrewId<0) return;
    const auto Packet=R::encode(Current,CrewId);
    const int32 Size=int32(Packet.size());
    for(int32 Offset=0;Offset<Size;Offset+=760)
    {
        TArray<uint8> Part;
        Part.Append(Packet.data()+Offset,FMath::Min(760,Size-Offset));
        ClientView(Current.frame,Offset,Size,Part);
    }
}
void AReachController::ClientView_Implementation(int32 Sequence,int32 Offset,int32 Total,const TArray<uint8>& Data)
{
    if(Sequence<0 || (Latest.owner>=0 && Sequence<=Latest.state.frame) || Sequence<PartialFrame ||
       Total<=0 || Total>65535 || Offset<0 || Offset>=Total || Data.Num()>Total-Offset || Data.Num()>760) return;
    if(!Offset)
    {
        PartialFrame=Sequence;
        PartialLength=Total;
        Partial.Reset(Total);
    }
    if(PartialFrame!=Sequence || Partial.Num()!=Offset || PartialLength!=Total) return;
    Partial.Append(Data);
    if(Partial.Num()!=Total) return;
    R::Frame Frame;
    if(!R::decode({Partial.GetData(),std::size_t(Total)},LocalLand,Frame) || Frame.state.frame!=Sequence) return;
    if(CrewId<0) UE_LOG(LogTemp,Display,TEXT("Reach connected seat=%d frame=%d"),Frame.owner,Sequence);
    CrewId=Frame.owner;
    Latest=MoveTemp(Frame);
}
void AReachController::ServerSteer_Implementation(int32 Step,int16 MoveX,int16 MoveY,int16 AimX,int16 AimY,uint8 Bits)
{
    if(Step<=LastInput || Bits>7) return;
    LastInput=Step;
    if(auto* Host=Authority())
    {
        Host->input(CrewId,{{MoveX/32000.f,MoveY/32000.f},{AimX/32000.f,AimY/32000.f},
            (Bits&1)!=0,(Bits&2)!=0,(Bits&4)!=0});
    }
}
void AReachController::ServerAction_Implementation(uint8 Which,int32 Value,int32 Revision)
{
    auto* Host=Authority();
    if(!Host || CrewId<0 || Which>uint8(R::Button::LoadKit)) return;
    const double Now=FPlatformTime::Seconds();
    ActionBudget=FMath::Min(12.f,ActionBudget+float((Now-LastAction)*15));
    LastAction=Now;
    if(ActionBudget<1) return;
    --ActionBudget;
    Host->act(CrewId,R::Button(Which),Value,Revision);
}
void AReachController::Send(R::Button Intent,int32 Value)
{
    const auto* S=Snapshot();
    if(!S) return;
    ServerAction(uint8(Intent),Value,S->camp.revision);
}
void AReachController::Transmit(R::Input Input)
{
    auto Quant=[](float v){return int16(FMath::RoundToInt(FMath::Clamp(v,-1.f,1.f)*32000.f));};
    ServerSteer(++Steps,Quant(Input.move.x),Quant(Input.move.y),Quant(Input.aim.x),Quant(Input.aim.y),
        uint8((Input.sprint?1:0)|(Input.fire?2:0)|(Input.focus?4:0)));
}
