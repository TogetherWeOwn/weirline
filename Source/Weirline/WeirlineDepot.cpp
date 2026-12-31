#include "WeirlineMatch.h"

#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "WeirlineStudy.h"
#include "WeirlineRoutes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SQLiteDatabase.h"
#include "SQLitePreparedStatement.h"
#include "WeirlinePlayer.h"

class FDepotJournal final : public Weirline::Store::Journal
{
public:
    ~FDepotJournal() override
    {
        if (Db.IsValid() && !Db.Close()) UE_LOG(LogTemp,Error,TEXT("WL locker close failed"));
    }

    bool Open(bool bPersistent, bool bSalvage, Weirline::Store::Locker& Inventory)
    {
        if (!bPersistent)
        {
            bTransient = true;
            return true;
        }
        const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Depot"));
        if (!IFileManager::Get().MakeDirectory(*Directory,true)) return false;
        FString Name = bSalvage ? TEXT("salvage.sqlite") : TEXT("home.sqlite");
#if !UE_BUILD_SHIPPING
        FString Id, Probe;
        if (FParse::Value(FCommandLine::Get(),TEXT("WLProbe="),Probe))
        {
            FGuid Key;
            if (!FParse::Value(FCommandLine::Get(),TEXT("WLBook="),Id) ||
                !FGuid::ParseExact(Id,EGuidFormats::Digits,Key)) return false;
            Name = TEXT("test-") + Key.ToString(EGuidFormats::Digits) + TEXT(".sqlite");
        }
#endif
        if (!Db.Open(*(Directory / Name)) || !Db.Execute(TEXT("PRAGMA locking_mode=EXCLUSIVE")) ||
            !Db.Execute(TEXT("PRAGMA synchronous=FULL")) ||
            !Db.Execute(TEXT("CREATE TABLE IF NOT EXISTS transfers (seq INTEGER PRIMARY KEY CHECK(seq>0), "
                             "trip INTEGER NOT NULL, kind INTEGER NOT NULL, actor INTEGER NOT NULL, "
                             "item INTEGER NOT NULL, link INTEGER NOT NULL)")) ||
            !Db.Execute(TEXT("CREATE UNIQUE INDEX IF NOT EXISTS one_delivery ON transfers(trip) WHERE kind=1")) ||
            (bSalvage && !Db.Execute(TEXT("CREATE UNIQUE INDEX IF NOT EXISTS one_case ON transfers(trip) WHERE kind IN (1,8)"))))
            return false;
        FSQLitePreparedStatement Rows(Db,TEXT("SELECT seq, trip, kind, actor, item, link FROM transfers ORDER BY seq"));
        if (!Rows.IsValid()) return false;
        using Step = ESQLitePreparedStatementStepResult;
        for (;;)
        {
            const Step Result = Rows.Step();
            if (Result == Step::Done) return true;
            if (Result != Step::Row) return false;
            int64 Values[6]{};
            for (int32 Index = 0; Index < 6; ++Index)
            {
                ESQLiteColumnType Type{};
                if (!Rows.GetColumnTypeByIndex(Index,Type) || Type != ESQLiteColumnType::Integer ||
                    !Rows.GetColumnValueByIndex(Index,Values[Index])) return false;
            }
            const auto Last = bSalvage ? Weirline::Store::Kind::Service : Weirline::Store::Kind::Recall;
            if (Values[2] < 0 || Values[2] > int64(Last) ||
                Values[3] < -1 || Values[3] > MAX_int32) return false;
            if (!Inventory.Post({Values[0],Values[1],Weirline::Store::Kind(Values[2]),
                                 {int32(Values[3])},Values[4],Values[5]})) return false;
        }
    }

    bool Append(Weirline::Store::Receipt Entry) override
    {
        if (bFailed) return false;
        if (!bTransient)
        {
            FSQLitePreparedStatement Add(Db,TEXT("INSERT INTO transfers(seq,trip,kind,actor,item,link) VALUES(?,?,?,?,?,?)"));
            const int64 Values[] = {Entry.Serial, Entry.Trip, int64(Entry.What), Entry.Who.Id, Entry.Item, Entry.Link};
            if (!Add.IsValid()) return Fail();
            for (int32 Index=0; Index<6; ++Index)
                if (!Add.SetBindingValueByIndex(Index+1,Values[Index])) return Fail();
            if (Add.Step() != ESQLitePreparedStatementStepResult::Done || Db.GetLastInsertRowId() != Entry.Serial)
                return Fail();
        }
        UE_LOG(LogTemp,Display,TEXT("WL transfer seq=%lld trip=%lld kind=%d actor=%d item=%lld link=%lld"),
            int64(Entry.Serial),int64(Entry.Trip),int32(Entry.What),Entry.Who.Id,int64(Entry.Item),int64(Entry.Link));
        return true;
    }

    bool Failed() const { return bFailed; }

private:
    bool Fail()
    {
        bFailed = true;
        return false;
    }
    FSQLiteDatabase Db;
    bool bTransient = false;
    bool bFailed = false;
};

bool FDepotView::NetSerialize(FArchive& Ar, UPackageMap*, bool& bSuccess)
{
    uint8 Slot = uint8(Place);
    Ar << Revision << Sequence << Slot << Carrier << Site.X << Site.Y << Raw << Clean << Masks
       << Strike << Vent << bFault << Bent << Plates << Armored << bPlate << CoolingStage
       << Credits << bPlateOrder << bSpentPlate << bSpentFilter;
    Place = ECorePlace(Slot);
    bSuccess = Credits >= 0 && !Ar.IsError() && Slot <= uint8(ECorePlace::Cache) && Raw >= 0 && Clean >= 0 &&
        CoolingStage <= uint8(Weirline::Store::Cooling::Online) && Bent >= 0 && Plates >= 0 && Armored >= INDEX_NONE &&
        Vent <= uint8(Weirline::Store::Effect::Fault) && FMath::IsFinite(Strike);
    return bSuccess;
}

void AWeirlineGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
    Book.Reset();
    Super::EndPlay(Reason);
}

void AWeirlineGameMode::StartJourney()
{
    if (!Weirline::Local::Returning(*GetWorld()) || WL_PREVIEW ||
        FParse::Param(FCommandLine::Get(),TEXT("WLInvite"))) return;
    auto Candidate = MakeShared<FDepotJournal>();
    Weirline::Store::Locker Previous;
    if (!Candidate->Open(GetNetMode() == NM_Standalone,Weirline::Local::Salvage(*GetWorld()),Previous) ||
        !Home.Begin(MoveTemp(Previous),*Candidate))
    {
        GetGameState<AWeirlineState>()->DepotView.bFault = true;
        UE_LOG(LogTemp,Error,TEXT("WL locker unavailable. Check for an open game or a damaged record."));
        return;
    }
    Book = MoveTemp(Candidate);
    PublishDepot();
}

void AWeirlineGameMode::PublishDepot()
{
    using namespace Weirline::Store;
    auto* View = GetGameState<AWeirlineState>();
    FDepotView D;
    D.Revision = Home.Revision();
    D.Sequence = Home.Shelf().Revision();
    D.Raw = Home.Shelf().Count(State::Raw,Gear::Filter);
    D.Clean = Home.Shelf().Count(State::Clean,Gear::Filter);
    D.Bent = Home.Shelf().Count(State::Raw,Gear::Plate);
    D.Plates = Home.Shelf().Count(State::Clean,Gear::Plate);
    D.bPlate = Home.Contents()==Gear::Plate;
    D.bFault = Book->Failed();
    D.Strike = Home.Strike();
    D.CoolingStage = uint8(Home.Shelf().Project());
    D.Credits = Home.Shelf().Credits();
    D.bPlateOrder = Home.Shelf().Wanted() == Gear::Plate;
    D.bSpentPlate = Home.Shelf().First(State::Spent,Gear::Plate) != 0;
    D.bSpentFilter = Home.Shelf().First(State::Spent,Gear::Filter) != 0;
    D.Vent = uint8(Home.LastEffect());
    for (const auto& Member : View->PlayerArray)
    {
        if (!Member) continue;
        const Weirline::Player Who{Member->GetPlayerId()};
        if (Home.Shelf().First(State::Worn,Gear::Filter,Who)) D.Masks.Add(Who.Id);
        if (Home.Shelf().First(State::Worn,Gear::Plate,Who)) D.Armored = Who.Id;
    }
    if (Home.Choosing())
    {
        D.Place = ECorePlace::Cache;
        D.Site = FIntPoint(Weirline::Pump.X,Weirline::Pump.Y);
    }
    else if (const auto* Item = std::get_if<Weirline::AtRest>(&Home.Cargo()))
    {
        D.Place = ECorePlace::Ground;
        D.Site = FIntPoint(Item->Where.X,Item->Where.Y);
    }
    else if (const auto* Hands = std::get_if<Weirline::InTransit>(&Home.Cargo()))
    {
        D.Place = ECorePlace::Held;
        D.Carrier = Hands->Carrier.Id;
    }
    else if (std::holds_alternative<Delivered>(Home.Cargo())) D.Place = ECorePlace::Banked;
    View->DepotView = MoveTemp(D);
    View->ForceNetUpdate();
}

Weirline::Store::Response AWeirlineGameMode::DepotOrder(Weirline::Player Who, Weirline::Point Here,
                                                        uint8 Intent, int64 Seen)
{
    if (Book->Failed()) return Weirline::Store::Response::Failed;
    if (Intent > uint8(Weirline::Store::Intent::Remove) && !Weirline::Local::Salvage(*GetWorld()))
        return Weirline::Store::Response::Unavailable;
    const auto Result = Home.Act(Who,Here,{Weirline::Store::Intent(Intent),Seen},
                                 GetWorld()->GetTimeSeconds(),*Book);
    UE_LOG(LogTemp,Display,TEXT("WL core actor=%d intent=%d seen=%lld x=%d y=%d result=%d rev=%lld"),
        Who.Id,int32(Intent),Seen,Here.X,Here.Y,int32(Result),int64(Home.Revision()));
    if (Home.Revision() != GetGameState<AWeirlineState>()->DepotView.Revision || Book->Failed()) PublishDepot();
    return Result;
}

void AWeirlineGameMode::AdvanceDepot(Weirline::Player Who, Weirline::Point Here, double Now)
{
    if (Book->Failed()) return;
    const auto Event = Home.Advance(Who,Here,Now,*Book);
    if (Event == Weirline::Store::Effect::None) return;
    UE_LOG(LogTemp,Display,TEXT("WL surge actor=%d effect=%d x=%d y=%d rev=%lld"),
        Who.Id,int32(Event),Here.X,Here.Y,int64(Home.Revision()));
    PublishDepot();
}

bool AWeirlineGameMode::AbsorbHit(Weirline::Player Who)
{
    if (!Book || !Weirline::Local::Salvage(*GetWorld())) return false;
    const auto Result = Home.BlockHit(Who,*Book);
    if (Result==Weirline::Store::Response::Unavailable) return false;
    PublishDepot();
    return Result==Weirline::Store::Response::Applied;
}

void AWeirlineGameMode::Recall(Weirline::Player Who, Weirline::Point Here)
{
    if (Home.Leave(Who,Here,*Book) || Book->Failed()) PublishDepot();
}

void AWeirlineController::NextTrip()
{
    if (GetNetMode() != NM_Standalone || !GetPawn() || Room.bInside || (Playtest && !Playtest->Playing())) return;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || State->Locker().bFault || State->Locker().Place != ECorePlace::Banked) return;
    const auto Here = GetPawn()->GetActorLocation();
    if (!Weirline::InReach({FMath::RoundToInt32(Here.X),FMath::RoundToInt32(Here.Y)},Weirline::Depot)) return;
    UE_LOG(LogTemp,Display,TEXT("WL next trip serial=%lld"),State->Locker().Sequence);
    OpenRoute(Weirline::Local::Salvage(*GetWorld()) ? TEXT("Sluice=1?WLRun=salvage?WLNext") :
              TEXT("Sluice=1?WLRun=home?WLNext"));
}

void AWeirlineController::Refit()
{
    if (Room.bInside) return;
    if (!Weirline::Local::Salvage(*GetWorld()))
        return RequestCore(uint8(Weirline::Store::Intent::Rebuild));
    if (!Care.Injured() || !GetPawn() || !PlayerState || Inspecting()) return;
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (!State || !Rifle.CanLift(GetWorld()->GetTimeSeconds())) return;
    const auto Id = PlayerState->GetPlayerId();
    const auto Here = GetPawn()->GetActorLocation();
    const bool bLoaded = State->Read().HeldBy(Id) || State->Locker().Holding(Id);
    using Treatment = Weirline::Crossing::Treatment;
    switch (Care.Treat({FMath::RoundToInt32(Here.X),FMath::RoundToInt32(Here.Y)},bLoaded))
    {
    case Treatment::Healthy: return;
    case Treatment::Hands: Message = TEXT("SET DOWN YOUR LOAD"); break;
    case Treatment::Return: Message = TEXT("NO WRAP   /   RETURN TO DEPOT"); break;
    case Treatment::Dressed: Message = TEXT("WRAPPED   /   SPRINT RESTORED"); break;
    case Treatment::Supplied: Message = TEXT("TREATED   /   WRAP REFILLED"); break;
    }
    MessageUntil = GetWorld()->GetTimeSeconds() + 1.65;
}

void AWeirlineController::RequestCore(uint8 Intent)
{
    const auto* State = GetWorld()->GetGameState<AWeirlineState>();
    if (State && State->Locker().Enabled()) ServerCore(Intent,State->Locker().Revision);
}

void AWeirlineController::ServerCore_Implementation(uint8 Intent, int64 Seen)
{
    auto* Mode = GetWorld()->GetAuthGameMode<AWeirlineGameMode>();
    if (Mode) ClientCore(uint8(Mode->HandleCore(*this,Intent,Seen)));
}

void AWeirlineController::ClientCore_Implementation(uint8 ResponseCode)
{
    using Answer = Weirline::Store::Response;
#if !UE_BUILD_SHIPPING
    if (bProbe) bHotRefused = Answer(ResponseCode) == Answer::Hot;
#endif
    switch (Answer(ResponseCode))
    {
    case Answer::Applied:
    case Answer::Hot: Message.Reset(); break;
    case Answer::TooFar: Message = TEXT("GET CLOSER"); break;
    case Answer::Stale: Message = TEXT("GEAR MOVED"); break;
    case Answer::Occupied: Message = TEXT("HANDS FULL"); break;
    case Answer::Unavailable: Message = TEXT("NOTHING READY"); break;
    case Answer::Failed: Message = TEXT("SAVE FAILED"); break;
    }
    MessageUntil = GetWorld()->GetTimeSeconds() + 1.15;
}
