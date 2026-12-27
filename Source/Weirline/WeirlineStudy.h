#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Containers/Ticker.h"
#include "Interfaces/IHttpRequest.h"
#include <initializer_list>

class AWeirlineController;
class SMultiLineEditableTextBox;
class SWidget;
class SWeirlineNote;

class FWeirlineStudy : public TSharedFromThis<FWeirlineStudy>
{
public:
    FWeirlineStudy(AWeirlineController& Owner, bool Remote, bool Automated);
    void Begin();
    void End();
    void FinishDrive() { if (bScripted) Leave(); }
    bool Playing() const { return Phase == EPhase::Live; }
    void Record(int32 Kind, std::initializer_list<int32> Values);
    void Frame(float Delta, bool Marked);
    void ControllerLost();
    FString Prompt() const;

private:
    friend class SWeirlineNote;
    void PadKey(const FKey& Key);
    bool bTyping = false;
    bool bUpper = false;
    bool bConfirmExit = false;
    int32 Letter = 0;
    FString PadText;
    TCHAR Character(int32 Index) const;
    enum class EPhase { Notice, Connecting, Live, Form, Interrupted, Closing, Closed, Fault };
    EPhase Phase = EPhase::Notice;
    TWeakObjectPtr<AWeirlineController> Player;
    bool bRemote;
    bool bScripted;
    bool bEnding = false;
    bool bRecover = false;
    bool bReopen = false;
    bool bAdmitted = false;
    FString Run, Root, Site, Ticket;
    int32 Sequence = 0;
    int32 Delivered = 0;
    TArray<FString> Rows, Notes;
    FString Admission;
    FHttpRequestPtr Sending;
    FTSTicker::FDelegateHandle Timer;
    double SentAt = 0;
    int32 Attempt = 0;
    int32 LastPacket = 0;
    int32 PrevFrame = 0;
    int32 Frames = 0;
    int32 Slow = 0;
    int32 Peak = 0;
    int32 LastShot = -100000;
    int32 LastContact = -100000;
    int32 Mark = 0;
    int32 Question = 6;
    int32 Choice = 0;
    int32 Asked = 0;
    bool bCarriedSprint = false;
    bool bDelivered = false;
    int32 LastReply = -100000;
    int32 Ms() const;
    bool Tick(float DeltaSeconds);
    void Accept();
    void Retry();
    void Leave();
    void Flush(bool Final);
    void SendNext();
    void Received(FHttpRequestPtr Request, FHttpResponsePtr Response, bool Completed);
    void Resume();
    void PauseAt(EPhase Next);
    void OpenForm();
    void Submit();
    void Choose(int32 Answer);
    void Draw();
    void Hide();
    TSharedPtr<SWidget> Panel;
    TSharedPtr<SMultiLineEditableTextBox> Text;
    FString Draft;
    FString Error;
#if !UE_BUILD_SHIPPING && !WL_PREVIEW
    int32 Exercise = 0;
    int32 ProofStep = 0;
    int32 MenuStep = 0;
    bool bRetried = false;
    bool bCapturedRetry = false;
    double ProofAt = 0;
    void Drive(double Now);
#endif
};
