#include "WeirlineStudy.h"

#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rules/WeirlineSite.h"
#include "Serialization/JsonSerializer.h"
#include "WeirlineMatch.h"
#include "WeirlinePlayer.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"

namespace
{
bool IsStudyCode(const FString& Value, int32 N)
{
    if (Value.Len() != N) return false;
    for (TCHAR C : Value)
        if (!((C >= '0' && C <= '9') || (C >= 'a' && C <= 'f'))) return false;
    return true;
}

bool WriteStudyFile(const FString& Name, const FString& Body)
{
    const FString Pending = Name + TEXT(".tmp");
    return FFileHelper::SaveStringToFile(Body, *Pending, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) &&
        IFileManager::Get().Move(*Name, *Pending, false, false, false, true);
}

FString BatchName(const FString& Folder, int32 Number)
{
    return Folder / FString::Printf(TEXT("%04d.json"), Number);
}

FString StudyValue(const FString& File)
{
    FString Value;
    FFileHelper::LoadFileToString(Value, *File);
    return Value.TrimStartAndEnd();
}
}

FWeirlineStudy::FWeirlineStudy(AWeirlineController& Owner, bool Remote, bool Automated)
    : Player(&Owner), bRemote(Remote), bScripted(Automated)
{
}

int32 FWeirlineStudy::Ms() const
{
    return FMath::RoundToInt32(Player->GetWorld()->GetTimeSeconds() * 1000.);
}

void FWeirlineStudy::Begin()
{
    if (Player->GetNetMode() != NM_Standalone)
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
#if !UE_BUILD_SHIPPING && !WL_PREVIEW
    if (bScripted) FParse::Value(FCommandLine::Get(), TEXT("WLProofCase="), Exercise);
#endif
    Timer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(
        AsShared(), &FWeirlineStudy::Tick), .05f);
    if (bRemote) PauseAt(EPhase::Notice);
    else Accept();
}

void FWeirlineStudy::Accept()
{
    const auto* State = Player->GetWorld()->GetGameState<AWeirlineState>();
    if (!State || State->Read().Revision < 0)
    {
        PauseAt(EPhase::Fault);
        return;
    }
    FString Build;
    const FString Base = FPaths::ProjectSavedDir() / TEXT("Playtests");
    Run = FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
#if WL_PREVIEW
    Site = TEXT(WL_SERVICE);
    Build = TEXT(WL_BUILD);
#elif !WITH_EDITOR
    Build = StudyValue(FPaths::ProjectDir() / TEXT("Local/Build.txt"));
#else
    TSharedPtr<FJsonObject> Info;
    const FString File = StudyValue(FPaths::ProjectSavedDir() / TEXT("Proof/build.json"));
    if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(File), Info) && Info.IsValid())
        Info->TryGetStringField(TEXT("inputs"), Build);
    if (bRemote)
    {
        Site = StudyValue(FPaths::ProjectDir() / TEXT("Local/Study/Service.txt"));
        if (!Site.StartsWith(TEXT("https://")) && !(bScripted && Site.StartsWith(TEXT("http://127.0.0.1:"))))
            Site.Reset();
    }
#endif
    if (bRemote)
    {
        const FString Invite = StudyValue(Base / TEXT("Invite.txt"));
        if (!Invite.Split(TEXT("."), &Run, &Ticket) || !IsStudyCode(Run,32) ||
            !IsStudyCode(Ticket,64) || Site.IsEmpty())
        {
            Error = TEXT("This test needs a valid invitation and connection.");
            PauseAt(EPhase::Fault);
            return;
        }
    }
    if (!IsStudyCode(Build,64))
    {
        PauseAt(EPhase::Fault);
        return;
    }
    Root = Base / (bRemote ? TEXT("delivery") : bScripted ? TEXT("script") : TEXT("owner")) / Run;
    const FString StartFile = Root / TEXT("start.json");
    Admission = FString::Printf(
        TEXT("{\"v\":1,\"run\":\"%s\",\"build\":\"%s\",\"layout\":\"%08x\",\"pace\":%d,\"watch\":%d}"),
        *Run,*Build,Weirline::SiteLayout,int32(State->Read().PaceId),int32(State->Watch().Enabled()));
    if (bRemote && FPaths::FileExists(StartFile))
    {
        if (StudyValue(StartFile) != Admission || FPaths::FileExists(Root / TEXT("complete")))
        {
            Error = TEXT("This invitation has already been used. Each test has its own invitation.");
            PauseAt(EPhase::Fault);
            return;
        }
        bAdmitted = FPaths::FileExists(Root / TEXT("admitted"));
        if (bAdmitted)
        {
            bRecover = true;
            bEnding = true;
            while (Sequence < 900 && FPaths::FileExists(BatchName(Root, Sequence))) ++Sequence;
            while (Delivered < Sequence && FPaths::FileExists(BatchName(Root, Delivered) + TEXT(".ok"))) ++Delivered;
            if (!Sequence || !StudyValue(BatchName(Root,Sequence-1)).Contains(TEXT("\"done\":1}")))
            {
                Flush(true);
                if (Phase == EPhase::Fault) return;
            }
        }
    }
    else if (!IFileManager::Get().MakeDirectory(*Root,true) || !WriteStudyFile(StartFile, Admission))
    {
        Error = TEXT("The recording folder could not be opened.");
        PauseAt(EPhase::Fault);
        return;
    }
    if (bRemote)
    {
        PauseAt(bRecover ? EPhase::Closing : EPhase::Connecting);
        SendNext();
    }
    else
    {
        bAdmitted = true;
        Phase = EPhase::Live;
        UE_LOG(LogTemp, Display, TEXT("WL local record %s"),*Run);
    }
}

void FWeirlineStudy::Record(int32 Kind, std::initializer_list<int32> Values)
{
    if (!Playing()) return;
    const int32 When = Ms();
    FString Row = FString::Printf(TEXT("[%d,%d"), Kind, When);
    for (int32 Value : Values) Row += FString::Printf(TEXT(",%d"), Value);
    Rows.Add(Row + TEXT("]"));
    if (Kind == 0 && Values.size() == 16)
    {
        const auto* V = Values.begin();
        if (V[12] > 0) LastContact = When;
        if (V[7] && V[10] == 1) bCarriedSprint = true;
        bDelivered |= V[10] == 2;
    }
    if (Kind == 2 && Values.size() && *Values.begin() == 5) LastShot = When;
    if (Rows.Num() >= 120) Flush(false);
}

void FWeirlineStudy::Frame(float Delta, bool Marked)
{
    if (!Playing()) return;
    const int32 Now = Ms();
    ++Frames;
    const int32 FrameMs = FMath::Clamp(FMath::RoundToInt(Delta * 1000.f),0,60000);
    Peak = FMath::Max(Peak, FrameMs);
    Slow += FrameMs > 50;
    if (Now - PrevFrame >= 1000)
    {
        Record(4, {Frames, Peak, Slow});
        Frames = Slow = Peak = 0;
        PrevFrame = Now;
    }
    if (Now - LastPacket >= 4000) Flush(false);
    if (Sequence >= 898 || Now >= 3600000)
    {
        Leave();
        return;
    }
    if (Marked && Playing()) OpenForm();
}

void FWeirlineStudy::Flush(bool Final)
{
    if (!bAdmitted || (!Final && !Rows.Num() && !Notes.Num())) return;
    const FString Body = FString::Printf(
        TEXT("{\"v\":1,\"run\":\"%s\",\"seq\":%d,\"rows\":[%s],\"notes\":[%s],\"done\":%d}"),
        *Run, Sequence, *FString::Join(Rows,TEXT(",")), *FString::Join(Notes,TEXT(",")), int32(Final));
    if (Sequence >= 900 || !WriteStudyFile(BatchName(Root,Sequence),Body))
    {
        Error = TEXT("Could not save this moment. Check free disk space.");
        PauseAt(EPhase::Fault);
        return;
    }
    ++Sequence;
    Rows.Reset();
    Notes.Reset();
    LastPacket = Ms();
}

bool FWeirlineStudy::Tick(float)
{
    if (!Player.IsValid()) return false;
    const auto Now = FPlatformTime::Seconds();
    if (bRemote && !Sending && Phase != EPhase::Interrupted && Phase != EPhase::Notice &&
        Phase != EPhase::Closed && Phase != EPhase::Fault && Now >= SentAt)
        SendNext();
#if !UE_BUILD_SHIPPING && !WL_PREVIEW
    if (Exercise) Drive(Now);
#endif
    return true;
}

void FWeirlineStudy::SendNext()
{
    if (Sending) return;
    if (bAdmitted && Delivered >= Sequence)
    {
        if (bEnding)
        {
            if (!WriteStudyFile(Root / TEXT("complete"), TEXT("1")))
            {
                PauseAt(EPhase::Fault);
                return;
            }
            PauseAt(EPhase::Closed);
        }
        else if (Phase == EPhase::Connecting)
        {
            if (bReopen)
            {
                bReopen = false;
                PauseAt(EPhase::Form);
            }
            else Resume();
        }
        return;
    }
    const FString Body = bAdmitted ? StudyValue(BatchName(Root,Delivered)) : Admission;
    if (Body.IsEmpty())
    {
        PauseAt(EPhase::Fault);
        return;
    }
    ++Attempt;
    Sending = FHttpModule::Get().CreateRequest();
    Sending->SetTimeout(6.f);
    Sending->SetVerb(TEXT("POST"));
    Sending->SetURL(Site + (bAdmitted ? TEXT("/v1/batch") : TEXT("/v1/start")));
    Sending->SetHeader(TEXT("Content-Type"),TEXT("application/json"));
    Sending->SetHeader(TEXT("User-Agent"),TEXT("WeirlinePlaytest/1"));
    Sending->SetHeader(TEXT("Authorization"),TEXT("Bearer ") + Ticket);
    Sending->SetContentAsString(Body);
    Sending->OnProcessRequestComplete().BindSP(AsShared(),&FWeirlineStudy::Received);
    const auto Current = Sending;
    if (!Current->ProcessRequest() && Sending == Current) Received(Current,nullptr,false);
}

void FWeirlineStudy::Received(FHttpRequestPtr Request, FHttpResponsePtr Response, bool Completed)
{
    if (!Player.IsValid() || Request != Sending) return;
    Sending.Reset();
    const FString Ack = Run + TEXT("/") + (bAdmitted ? FString::FromInt(Delivered) : FString(TEXT("start")));
    if (!Completed || !Response || Response->GetResponseCode() != 200 || Response->GetContentAsString() != Ack)
    {
        SentAt = FPlatformTime::Seconds() + Attempt;
        if (Attempt >= 2 || (Response && Response->GetResponseCode() >= 400 && Response->GetResponseCode() < 500))
        {
            if (Playing()) Flush(false);
            if (Phase != EPhase::Fault) PauseAt(EPhase::Interrupted);
        }
        return;
    }
    const FString Proof = bAdmitted ? BatchName(Root,Delivered) + TEXT(".ok") : Root / TEXT("admitted");
    if (!WriteStudyFile(Proof,Ack))
    {
        PauseAt(EPhase::Fault);
        return;
    }
    if (bAdmitted) ++Delivered;
    else bAdmitted = true;
    Attempt = 0;
    SentAt = 0;
    UE_LOG(LogTemp, Display, TEXT("WL study receipt packets=%d"), Delivered);
}

void FWeirlineStudy::Retry()
{
    Attempt = 0;
    SentAt = 0;
    PauseAt(bEnding ? EPhase::Closing : EPhase::Connecting);
    SendNext();
}

void FWeirlineStudy::Leave()
{
    if (Phase == EPhase::Fault || Phase == EPhase::Closed || !bAdmitted)
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (!bEnding)
    {
        bEnding = true;
        Flush(true);
        if (Phase == EPhase::Fault) return;
    }
    if (!bRemote || Phase == EPhase::Interrupted)
    {
        FPlatformMisc::RequestExit(false);
        return;
    }
    PauseAt(EPhase::Closing);
}

void FWeirlineStudy::End()
{
    FTSTicker::GetCoreTicker().RemoveTicker(Timer);
    if (Sending)
    {
        Sending->OnProcessRequestComplete().Unbind();
        Sending->CancelRequest();
        Sending.Reset();
    }
    if (bAdmitted && !bEnding && Phase != EPhase::Fault)
    {
        bEnding = true;
        Flush(true);
    }
    Ticket.Reset();
    Hide();
}
