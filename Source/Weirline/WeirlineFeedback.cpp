#include "WeirlineStudy.h"

#include "Engine/GameViewportClient.h"
#include "Engine/UserInterfaceSettings.h"
#include "UnrealClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerInput.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Styling/CoreStyle.h"
#include "WeirlinePlayer.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SCompoundWidget.h"

class SWeirlineNote : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SWeirlineNote) {}
        SLATE_ARGUMENT(TWeakPtr<FWeirlineStudy>, Study)
        SLATE_DEFAULT_SLOT(FArguments, Content)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Owner=Args._Study;
        ChildSlot[Args._Content.Widget];
    }

    void ReplaceBody(const TSharedRef<SWidget>& Body)
    {
        ChildSlot[Body];
    }

    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnPreviewKeyDown(const FGeometry&, const FKeyEvent& Event) override
    {
        if (!Event.GetKey().IsGamepadKey() && Event.GetKey()!=EKeys::Escape) return FReply::Unhandled();
        if (auto View=Owner.Pin())
            if (!Event.IsRepeat()) View->PadKey(Event.GetKey());
        return FReply::Handled();
    }

    FReply OnAnalogValueChanged(const FGeometry&,const FAnalogInputEvent&) override
    {
        return FReply::Handled();
    }
private:
    TWeakPtr<FWeirlineStudy> Owner;
};

namespace
{
struct FQuestion
{
    const TCHAR* Ask;
    const TCHAR* Answers[4];
};

const FQuestion Questions[] = {
    {TEXT("Leave a note"), {nullptr,nullptr,nullptr,nullptr}},
    {TEXT("What did you expect at that spot?"),
        {TEXT("Walk through"),TEXT("Walk around"),TEXT("Interact"),TEXT("Unsure")}},
    {TEXT("What did you think the last shot did?"),
        {TEXT("Hit someone"),TEXT("Hit cover"),TEXT("Missed"),TEXT("Unsure")}},
    {TEXT("How did the movement look?"),
        {TEXT("Natural"),TEXT("Stiff"),TEXT("Sliding"),TEXT("Unsure")}},
    {TEXT("What changed when you carried the motor?"),
        {TEXT("My route"),TEXT("My timing"),TEXT("No change"),TEXT("Unsure")}},
    {TEXT("How much pressure did you feel on the trip?"),
        {TEXT("None"),TEXT("A little"),TEXT("A lot"),TEXT("Too much")}},
    {TEXT("How did you know what to do?"),
        {TEXT("The scene"),TEXT("The prompts"),TEXT("I knew before"),TEXT("I didn't")}}
};

const FLinearColor Night(.009f,.019f,.019f,.98f);
const FLinearColor Moss(.043f,.095f,.09f,1);
const FLinearColor Amber(.99f,.55f,.13f,1);
const FLinearColor Haze(.67f,.81f,.78f,1);

const FButtonStyle& FieldButton()
{
    static const FButtonStyle Style = []
    {
        FButtonStyle Button = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
        FSlateBrush Base = *FCoreStyle::Get().GetBrush("WhiteBrush");
        FSlateBrush Hover = Base;
        FSlateBrush Down = Base;
        Hover.TintColor = FSlateColor(FLinearColor(1.32f,1.32f,1.32f,1));
        Down.TintColor = FSlateColor(FLinearColor(.78f,.78f,.78f,1));
        Button.SetNormal(Base).SetHovered(Hover).SetPressed(Down);
        return Button;
    }();
    return Style;
}
}

FString FWeirlineStudy::Prompt() const
{
    if (Ms() - LastReply < 2200)
        return bRemote && Delivered < Sequence ? TEXT("SENDING NOTE") : TEXT("NOTE SAVED");
    return Player->Bind(Weirline::Input::Command::Feedback,TEXT("F8"))+TEXT("  FEEDBACK");
}

void FWeirlineStudy::PauseAt(EPhase Next)
{
    if (!Player.IsValid()) return;
    if (Phase == EPhase::Form && Next == EPhase::Interrupted)
    {
        bReopen = true;
        if (Text) Draft = Text->GetText().ToString();
        if (bTyping) Draft = PadText;
        bTyping = bConfirmExit = false;
    }
    Phase = Next;
    if (!UGameplayStatics::IsGamePaused(Player.Get()) && !Player->SetPause(true))
    {
        UE_LOG(LogTemp, Warning, TEXT("WL study cannot pause"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    Player->FlushPressedKeys();
    UE_LOG(LogTemp, Display, TEXT("WL study phase=%d"),int32(Phase));
    Draw();
}

void FWeirlineStudy::Hide()
{
    if (Panel && Player.IsValid())
    {
        if (auto* View = Player->GetWorld()->GetGameViewport()) View->RemoveViewportWidgetContent(Panel.ToSharedRef());
    }
    Text.Reset();
    Panel.Reset();
}

void FWeirlineStudy::Resume()
{
    if (!bAdmitted || bEnding) return;
    Draft.Reset();
    PadText.Reset();
    bTyping=bConfirmExit=false;
    Choice = 0;
    Hide();
    Player->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    Player->FlushPressedKeys();
    Player->SetPause(false);
    Phase = EPhase::Live;
    UE_LOG(LogTemp, Display, TEXT("WL study live scripted=%d"),int32(bScripted));
}

void FWeirlineStudy::OpenForm()
{
    bTyping=bConfirmExit=bUpper=false;
    Letter=0;
    Mark = Ms();
    const auto Fresh = [&](int32 Id) { return !(Asked & (1 << Id)); };
    if (Mark-LastContact < 3000 && Fresh(1)) Question = 1;
    else if (Mark-LastShot < 6000 && Fresh(2)) Question = 2;
    else if (bCarriedSprint && Fresh(4)) Question = 4;
    else if (bDelivered && Fresh(5)) Question = 5;
    else if (Mark < 18000 && Fresh(6)) Question = 6;
    else if (Fresh(3)) Question = 3;
    else Question = 0;
    Choice = 0;
    Error.Reset();
    Flush(false);
    if (Playing()) PauseAt(EPhase::Form);
}

void FWeirlineStudy::Choose(int32 Answer)
{
    Choice = Choice == Answer ? 0 : Answer;
}

void FWeirlineStudy::Submit()
{
    if (Phase != EPhase::Form) return;
    if (Text) Draft = Text->GetText().ToString();
    Draft = Draft.TrimStartAndEnd().Replace(TEXT("\r"),TEXT(""));
    if (!Choice && Draft.IsEmpty()) return;
    if (Draft.Len() > 800) return;
    for (TCHAR& C : Draft)
        if ((C < ' ' && C != '\n' && C != '\t') || C == 127) C = ' ';
    FString Note;
    auto Json = TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Note);
    Json->WriteArrayStart();
    Json->WriteValue(Mark);
    Json->WriteValue(Choice ? Question : 0);
    Json->WriteValue(Choice);
    Json->WriteValue(Draft);
    Json->WriteArrayEnd();
    Json->Close();
    Notes.Add(Note);
    Flush(false);
    if (Phase == EPhase::Fault) return;
    UE_LOG(LogTemp, Display, TEXT("WL study note question=%d"),Choice ? Question : 0);
    if (Choice) Asked |= 1 << Question;
    LastReply = Mark;
    Draft.Reset();
    Choice = 0;
    Resume();
}

TCHAR FWeirlineStudy::Character(int32 Index) const
{
    constexpr TCHAR Lower[] = TEXT("1234567890qwertyuiopasdfghjkl.zxcvbnm,?!");
    constexpr TCHAR Upper[] = TEXT("@#$%&-+=()QWERTYUIOPASDFGHJKL:ZXCVBNM_/'");
    static_assert(UE_ARRAY_COUNT(Lower)==41 && UE_ARRAY_COUNT(Upper)==41);
    return bUpper ? Upper[Index] : Lower[Index];
}

void FWeirlineStudy::PadKey(const FKey& Key)
{
    using Button = Weirline::Input::Button;
    const auto Identified = FWeirlinePad::Identify(Key);
    if (!Identified && Key!=EKeys::Escape) return;
    const Button Which=Identified ? *Identified : Button::East;
    const bool bNew = !Player->Controls().bActive && Identified.IsSet();
    if (bNew) Player->SelectDevice(true);
    if (Phase==EPhase::Notice || Phase==EPhase::Interrupted)
    {
        if (Which==Button::East) Leave();
        else if (bNew) Draw();
        else if (Which==Button::South)
        {
            if (Phase==EPhase::Notice) Accept();
            else Retry();
        }
        return;
    }
    if (Phase==EPhase::Fault || Phase==EPhase::Closed)
    {
        if (Which==Button::South || Which==Button::East) Leave();
        return;
    }
    if (Phase!=EPhase::Form) return;
    if (Text) Draft=Text->GetText().ToString();
    if (bNew) return Draw();
    if (bConfirmExit)
    {
        bConfirmExit=false;
        if (Which==Button::South) Leave();
        else Draw();
        return;
    }
    if (bTyping)
    {
        switch (Which)
        {
        case Button::Up: Letter=(Letter+30)%40; break;
        case Button::Down: Letter=(Letter+10)%40; break;
        case Button::Left: Letter=Letter/10*10+(Letter+9)%10; break;
        case Button::Right: Letter=Letter/10*10+(Letter+1)%10; break;
        case Button::RightShoulder: bUpper=!bUpper; break;
        case Button::South:
        case Button::North:
            if (PadText.Len()<800) PadText.AppendChar(Which==Button::North ? ' ' : Character(Letter));
            break;
        case Button::West:
            if (PadText.Len())
            {
                const auto Last=uint32(PadText[PadText.Len()-1]);
                PadText.LeftChopInline(Last>=0xdc00 && Last<=0xdfff && PadText.Len()>1 ? 2 : 1);
            }
            break;
        case Button::Menu: Draft=PadText; bTyping=false; break;
        case Button::East: bTyping=false; break;
        default: return;
        }
        return Draw();
    }
    if (Which==Button::East) return Resume();
    if (Which==Button::South) return Submit();
    if (Which==Button::Menu) bConfirmExit=true;
    else if (Which==Button::North)
    {
        bTyping=true;
        PadText=Draft;
    }
    else if (Question && (Which==Button::West || Which==Button::Right)) Choice=(Choice+1)%5;
    else if (Question && Which==Button::Left) Choice=(Choice+4)%5;
    else return;
    Draw();
}

void FWeirlineStudy::ControllerLost()
{
    if (!Panel || !Player.IsValid()) return;
    if (Phase==EPhase::Form)
    {
        if (bTyping) Draft=PadText;
        else if (Text) Draft=Text->GetText().ToString();
        bTyping=bConfirmExit=false;
    }
    Draw();
}

void FWeirlineStudy::Draw()
{
    Text.Reset();
    auto* View = Player->GetWorld()->GetGameViewport();
    if (!View || !FSlateApplication::IsInitialized())
    {
#if !UE_BUILD_SHIPPING && !WL_PREVIEW
        if (Exercise) return;
#endif
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto Content = SNew(SVerticalBox);
    auto Buttons = SNew(SHorizontalBox);
    TSharedPtr<SButton> LastButton;
    const auto Weak = AsWeak();
    const auto Label = [&](const FString& Value, int32 Points, FLinearColor Colour)
    {
        Content->AddSlot().AutoHeight().Padding(0,0,0,11)
        [SNew(STextBlock).WrapTextAt(504.f).ColorAndOpacity(Colour)
            .Font(FCoreStyle::GetDefaultFontStyle(Points >= 16 ? "Bold" : "Regular", Points))
            .Text(FText::FromString(Value))];
    };
    const auto Action = [&](const TCHAR* Title, void(FWeirlineStudy::*Fn)(), bool Primary)
    {
        Buttons->AddSlot().AutoWidth().Padding(0,2,8,2)
        [SAssignNew(LastButton,SButton).ButtonStyle(&FieldButton())
            .ContentPadding(FMargin(15,9)).ButtonColorAndOpacity(Primary ? Amber : Moss)
            .OnClicked_Lambda([Weak,Fn]()
            {
                if (auto Self = Weak.Pin()) ((*Self).*Fn)();
                return FReply::Handled();
            })
            .IsEnabled_Lambda([Weak,Fn]()
            {
                if (Fn != &FWeirlineStudy::Submit) return true;
                const auto Self = Weak.Pin();
                if (!Self || !Self->Text) return false;
                FString Line = Self->Text->GetText().ToString().TrimStartAndEnd();
                return (Self->Choice || !Line.IsEmpty()) && Line.Len() <= 800;
            })
            [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",11))
                .ColorAndOpacity(Primary ? Night : FLinearColor::White).Text(FText::FromString(Title))]];
    };

    const auto& Pad=Player->Controls();
    using Button=Weirline::Input::Button;
    const auto Name=[&](Button Key) { return Pad.Name(Key); };
    const FString AcceptKey=Name(Button::South);
    const FString BackKey=Name(Button::East);
    Label(bRemote ? TEXT("WEIRLINE    /    EARLY ACCESS") : TEXT("WEIRLINE    /    LOCAL PLAYTEST"),11,Amber);
    switch (Phase)
    {
    case EPhase::Notice:
        Label(TEXT("Gameplay recording is required"),20,FLinearColor::White);
        Label(TEXT("This test sends your in-game route, movement and aim, obstacle contacts, actions, shot results, frame timing, build and an invitation code to our private playtest service."),12,Haze);
        Label(Player->Bind(Weirline::Input::Command::Feedback,TEXT("F8"))+TEXT(" marks a moment. Only comments and answers you submit are included. Keep personal details out. We do not record your screen, microphone, desktop or full engine log."),12,Haze);
        Label(TEXT("If delivery fails, the game pauses and keeps pending reports here to retry. Declining exits before sending anything."),11,Haze);
        if (Pad.bActive) Label(AcceptKey+TEXT("   Agree and play      ")+BackKey+TEXT("   Decline and exit"),12,Amber);
        Action(TEXT("Agree and play"),&FWeirlineStudy::Accept,true);
        Action(TEXT("Decline and exit"),&FWeirlineStudy::Leave,false);
        break;
    case EPhase::Form:
    {
        if (bConfirmExit)
        {
            Label(TEXT("End this test?"),20,FLinearColor::White);
            Label(TEXT("The current draft and any unsubmitted answer will be discarded."),12,Haze);
            Label(AcceptKey+TEXT("   End test        ")+BackKey+TEXT("   Keep editing"),13,Amber);
            break;
        }
        if (bTyping)
        {
            Label(FString::Printf(TEXT("Write a note    %d / 800"),PadText.Len()),16,FLinearColor::White);
            Content->AddSlot().AutoHeight().Padding(0,0,0,10)
                [SNew(SBox).HeightOverride(62)
                    [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Haze)
                        .Text(FText::FromString(PadText.Right(56).Replace(TEXT("\n"),TEXT(" "))+TEXT("_")))]];
            for (int32 I=0; I<4; ++I)
            {
                auto Keys=SNew(SHorizontalBox);
                Content->AddSlot().AutoHeight().Padding(0,0,0,4)[Keys];
                for (int32 J=0; J<10; ++J)
                {
                    const int32 Index=I*10+J;
                    Keys->AddSlot().FillWidth(1).Padding(1)
                        [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                        .BorderBackgroundColor(Index==Letter ? Amber : Moss).Padding(5).HAlign(HAlign_Center)
                        [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",14))
                        .ColorAndOpacity(Index==Letter ? Night : FLinearColor::White)
                        .Text(FText::FromString(FString::Chr(Character(Index))))]];
                }
            }
            Label(AcceptKey+TEXT("  Type    ")+Name(Button::West)+TEXT("  Erase    ")+Name(Button::North)+
                  TEXT("  Space    ")+Name(Button::RightShoulder)+TEXT("  Shift"),11,Haze);
            Label(Name(Button::Menu)+TEXT("  Keep draft      ")+BackKey+TEXT("  Cancel edits"),12,Amber);
            break;
        }
        Label(FString::Printf(TEXT("What happened at %d:%02d?"), Mark/60000,Mark/1000%60),20,FLinearColor::White);
        Label(TEXT("Paused. Tell us what you think. Leave out personal details."),11,Haze);
        Content->AddSlot().AutoHeight()
        [SNew(SBox).HeightOverride(82)
            [SAssignNew(Text,SMultiLineEditableTextBox).Text(FText::FromString(Draft))
                .HintText(FText::FromString(TEXT("I expected…"))).AutoWrapText(true)]];
        Content->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0,2,0,6)
        [SNew(STextBlock).ColorAndOpacity(Haze).Text_Lambda([Weak]
        {
            const auto Self = Weak.Pin();
            const int32 Size = Self && Self->Text ? Self->Text->GetText().ToString().Len() : 0;
            return FText::FromString(FString::Printf(TEXT("%d / 800"),Size));
        })];
        if (Question)
        {
            Label(TEXT("ONE OPTIONAL QUESTION"),10,Amber);
            Label(Questions[Question].Ask,13,FLinearColor::White);
            auto Options = SNew(SHorizontalBox);
            Content->AddSlot().AutoHeight().Padding(0,0,0,16)[Options];
            for (int32 I=1; I<=4; ++I)
            {
                Options->AddSlot().FillWidth(1).Padding(0,0,4,0)
                [SNew(SButton).ButtonStyle(&FieldButton()).ContentPadding(FMargin(6,8)).HAlign(HAlign_Center)
                    .ButtonColorAndOpacity_Lambda([Weak,I]()
                    {
                        const auto Self = Weak.Pin();
                        return FSlateColor(Self && Self->Choice == I ? Amber : Moss);
                    })
                    .OnClicked_Lambda([Weak,I]()
                    {
                        if (auto Self = Weak.Pin()) Self->Choose(I);
                        return FReply::Handled();
                    })
                    [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",10))
                        .ColorAndOpacity_Lambda([Weak,I]()
                        {
                            const auto Self = Weak.Pin();
                            return FSlateColor(Self && Self->Choice == I ? Night : FLinearColor::White);
                        })
                        .Text(FText::FromString(Questions[Question].Answers[I-1]))]];
            }
        }
        if (Pad.bActive)
        {
            const auto AnswerKey = Question ? Name(Button::West)+TEXT("  Cycle answer     ") : FString();
            Label(AnswerKey+Name(Button::North)+TEXT("  Write     ")+Name(Button::Menu)+TEXT("  End test"),11,Amber);
            Label(AcceptKey+(bRemote ? TEXT("  Send feedback     ") : TEXT("  Save feedback     "))+BackKey+TEXT("  Just mark it"),11,Haze);
        }
        Action(bRemote ? TEXT("Send feedback") : TEXT("Save feedback"),&FWeirlineStudy::Submit,true);
        Action(TEXT("Just mark it"),&FWeirlineStudy::Resume,false);
        Action(TEXT("End test"),&FWeirlineStudy::Leave,false);
        break;
    }
    case EPhase::Interrupted:
        Label(TEXT("Waiting for a receipt"),20,FLinearColor::White);
        if (Pad.bActive) Label(AcceptKey+TEXT("   Retry      ")+BackKey+TEXT("   Exit"),12,Amber);
        Label(TEXT("Play is paused. Check your connection and invitation. Saved reports stay here for another attempt."),12,Haze);
        Action(TEXT("Retry"), &FWeirlineStudy::Retry,true);
        Action(TEXT("Exit"),&FWeirlineStudy::Leave,false);
        break;
    case EPhase::Closed:
        Label(TEXT("Reports received"),20,FLinearColor::White);
        if (Pad.bActive) Label(AcceptKey+TEXT("   Exit"),12,Amber);
        Label(TEXT("Thank you. Your feedback helps us decide what to test next."),12,Haze);
        Action(TEXT("Exit"),&FWeirlineStudy::Leave,true);
        break;
    case EPhase::Fault:
        Label(TEXT("Test unavailable"),20,FLinearColor::White);
        if (Pad.bActive) Label(AcceptKey+TEXT("   Exit"),12,Amber);
        Label(Error.IsEmpty() ? TEXT("The build or its recording could not be verified.") : Error,12,Haze);
        Action(TEXT("Exit"),&FWeirlineStudy::Leave,true);
        break;
    default:
        Label(bEnding ? TEXT("Delivering saved moments…") : TEXT("Checking access…"),18,FLinearColor::White);
        break;
    }
    Content->AddSlot().AutoHeight()[Buttons];
    const FIntPoint Pixels = View->Viewport ? View->Viewport->GetSizeXY() : FIntPoint(1280,800);
    const float Scale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(Pixels);
    const float Fit = FMath::Min3(1.f,Pixels.X / 620.f,Pixels.Y / 530.f);
    const float ReadingScale = FMath::Max(1.f, Fit / FMath::Max(.5f, Scale));
    const auto Body = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(0,0,0,.62f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
        [SNew(SDPIScaler).DPIScale(ReadingScale)
        [SNew(SBox).WidthOverride(566).MaxDesiredHeight(484)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Night)
                .Padding(24)[SNew(SScrollBox)+SScrollBox::Slot()[Content]]]]];
    if (Panel) Panel->ReplaceBody(Body);
    else
    {
        Panel = SNew(SWeirlineNote).Study(Weak)[Body];
        View->AddViewportWidgetContent(Panel.ToSharedRef(),100);
    }
    FInputModeUIOnly Mode;
    if (Player->Controls().bActive || bTyping || bConfirmExit) Mode.SetWidgetToFocus(Panel);
    else if (Text) Mode.SetWidgetToFocus(Text);
    else if (LastButton) Mode.SetWidgetToFocus(LastButton);
    Player->SetInputMode(Mode);
}

#if !UE_BUILD_SHIPPING && !WL_PREVIEW
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

void FWeirlineStudy::Drive(double Now)
{
    if (Phase == EPhase::Connecting || Phase == EPhase::Closing) return;
    if (Now < ProofAt) return;
    const bool bMixed=FParse::Param(FCommandLine::Get(),TEXT("WLKeysInSetup"));
    const auto Check = [&](const TCHAR* Name)
    {
        if (Player->GetWorld()->GetGameViewport() && FApp::CanEverRender())
        {
            const FString Folder = Player->bPadTest && !Player->ProofFolder.IsEmpty() ?
                Player->ProofFolder : FPaths::ProjectSavedDir() / TEXT("StudyProof");
            IFileManager::Get().MakeDirectory(*Folder,true);
            FScreenshotRequest::RequestScreenshot(Folder / (FString(Name)+TEXT(".png")),true,false);
        }
        ProofAt = Now + .55;
    };
    if (bRemote && Player->bPadTest && (Exercise==2 || Exercise==5) &&
        (Phase==EPhase::Notice || Phase==EPhase::Interrupted || Phase==EPhase::Closed || Phase==EPhase::Fault))
    {
        using Button=Weirline::Input::Button;
        if (Phase==EPhase::Notice && ProofStep<2)
        {
            if (ProofStep++==0) ProofAt=Now+.65;
            else Check(TEXT("notice"));
            return;
        }
        if (Phase==EPhase::Interrupted && !bCapturedRetry)
        {
            bCapturedRetry=true;
            Check(TEXT("retry"));
            return;
        }
        if (Phase==EPhase::Interrupted && bRetried)
        {
            UE_LOG(LogTemp,Error,TEXT("WL controller access failed after retry"));
            return Leave();
        }
        const auto Before=Phase;
        if (Before==EPhase::Interrupted) bRetried=true;
        const auto Key=FWeirlinePad::Key(Exercise==2 ? Button::East : Button::South);
        const bool bHandled=Player->SendPadEvent(Key,IE_Pressed,1.f);
        Player->SendPadEvent(Key,IE_Released,0.f);
        UE_LOG(LogTemp,Display,TEXT("WL controller access phase=%d button=%s handled=%d"),
            int32(Before),*Key.ToString(),int32(bHandled));
        if (Before==EPhase::Notice) ProofStep=0;
        ProofAt=Now+.4;
        return;
    }
    if (Phase==EPhase::Live)
    {
        if (Exercise!=5 || MenuStep<0 || !Player->GetPawn() || !Player->bPadTest) return;
        using Button=Weirline::Input::Button;
        using Cmd=Weirline::Input::Command;
        const Button Path[] = {
            Button::Menu, Button::South, Button::RightShoulder, Button::South, Button::South,
            Button::Left, Button::South, Button::West, Button::Down, Button::Down,
            Button::South, Button::South, Button::East
        };
        const auto& P=Player->Controls();
        if (bMixed && MenuStep==3)
        {
            const auto LeaveKey=FWeirlinePad::Key(Button::North);
            const bool bAsked=Player->SendPadEvent(LeaveKey,IE_Pressed,1.f) &&
                Player->SendPadEvent(LeaveKey,IE_Released,0.f) && P.bLeave;
            Player->LostPad();
            if (!bAsked || P.bLeave || !P.bOpen || P.bActive || P.Held)
            {
                UE_LOG(LogTemp,Error,TEXT("WL controller loss left the exit armed"));
            }
            else
            {
                UE_LOG(LogTemp,Display,TEXT("WL controller loss cleared trip exit"));
            }
        }
        const auto Key=bMixed && MenuStep==7 ? EKeys::BackSpace : FWeirlinePad::Key(Path[MenuStep]);
        ++MenuStep;
        if (!Player->SendPadEvent(Key,IE_Pressed,1.f) || !Player->SendPadEvent(Key,IE_Released,0.f))
        {
            UE_LOG(LogTemp,Error,TEXT("WL controls menu missed %s"),*Key.ToString());
        }
        ProofAt=Now+.15;
        if (MenuStep==3)
        {
            if (P.Map.Read(Weirline::Input::Layer::Field,Button::RightShoulder)!=Cmd::Use || !P.bOpen)
                UE_LOG(LogTemp,Error,TEXT("WL remap was not applied"));
            Check(TEXT("controls"));
        }
        if (MenuStep==7)
        {
            const bool bMove=Player->SendPadEvent(EKeys::Gamepad_LeftX,IE_Axis,.14f);
            const bool bAim=Player->SendPadEvent(EKeys::Gamepad_RightY,IE_Axis,.61f);
            if (!bMove || !bAim || !P.bOpen || P.Map.WalkDead!=21 || P.Walk().Active() ||
                !FMath::IsNearlyEqual(P.Left.X,.14,.001) || !FMath::IsNearlyEqual(P.Target().Y,.5,.001))
            {
                UE_LOG(LogTemp,Error,TEXT("WL dead zone or live reading failed"));
            }
            Check(TEXT("threshold"));
        }
        if (MenuStep==8 && (!P.bOpen || P.bActive==bMixed || P.Map.WalkDead!=20))
        {
            UE_LOG(LogTemp,Error,TEXT("WL threshold adjustment used the wrong input device"));
        }
        if (MenuStep==11)
        {
            if (!P.bOpen || !P.bActive || !P.Map.SwapSticks || P.Target().Active() ||
                !FMath::IsNearlyEqual(P.Walk().Y,.5125,.001))
            {
                UE_LOG(LogTemp,Error,TEXT("WL switched stick readings did not follow input"));
            }
            Check(TEXT("swapped"));
        }
        if (MenuStep==int32(UE_ARRAY_COUNT(Path)))
        {
            MenuStep=-1;
            const bool bHeld=P.bAwaitCenter;
            const bool bLeft=Player->SendPadEvent(EKeys::Gamepad_LeftX,IE_Axis,0.f);
            const bool bRight=Player->SendPadEvent(EKeys::Gamepad_RightY,IE_Axis,0.f);
            if (!bHeld || !bLeft || !bRight || P.bAwaitCenter || P.Walk().Active() || P.Target().Active())
            {
                UE_LOG(LogTemp,Error,TEXT("WL stick resume must wait for neutral"));
            }
            else
            {
                UE_LOG(LogTemp,Display,TEXT("WL live stick readings and neutral verified mixed=%d"),int32(bMixed));
            }
            FWeirlinePad Reloaded;
            Reloaded.Load(P.SettingsFile);
            if (P.bOpen || P.Map!=Weirline::Input::Bindings{} || Reloaded.Map!=P.Map ||
                !Reloaded.Status.IsEmpty() || !FPaths::FileExists(P.SettingsFile))
            {
                UE_LOG(LogTemp,Error,TEXT("WL layout failed reload"));
            }
            else
            {
                UE_LOG(LogTemp,Display,TEXT("WL layout reloaded after swap and restore"));
            }
        }
        return;
    }
    if (Exercise==5 && Phase==EPhase::Form)
    {
        using Button=Weirline::Input::Button;
        const auto Tap=[](Button Which)
        {
            const FKey Key=FWeirlinePad::Key(Which);
            FKeyEvent Event(Key,FModifierKeysState(),uint32(0),false,0,0);
            const bool Handled=FSlateApplication::Get().ProcessKeyDownEvent(Event);
            FSlateApplication::Get().ProcessKeyUpEvent(Event);
            UE_LOG(LogTemp,Display,TEXT("WL slate button=%s handled=%d"),*Key.ToString(),int32(Handled));
        };
        const Button Taps[]={
            Button::Menu, Button::East, Button::West, Button::North,
            Button::Down, Button::Down, Button::Right, Button::Right, Button::Right, Button::Right,
            Button::South, Button::Up, Button::Right, Button::Right, Button::Right, Button::Right,
            Button::South, Button::Menu, Button::South,
            Button::North, Button::South, Button::Menu, Button::South
        };
        if (ProofStep>=int32(UE_ARRAY_COUNT(Taps)))
        {
            UE_LOG(LogTemp,Error,TEXT("WL controller did not close the form"));
            return Leave();
        }
        const bool bLoseExit=bMixed && ProofStep==1;
        const bool bLoseDraft=bMixed && ProofStep==17;
        if (bLoseExit || bLoseDraft)
        {
            const bool bReady=bLoseExit ? bConfirmExit : bTyping && PadText==TEXT("go") && Choice==1;
            Player->LostPad();
            if (!bReady || bConfirmExit || bTyping || Player->Controls().bActive || !Text ||
                (bLoseDraft && (Text->GetText().ToString()!=TEXT("go") || Choice!=1)))
            {
                UE_LOG(LogTemp,Error,TEXT("WL feedback controller loss did not restore the form"));
            }
            else if (bLoseExit)
            {
                UE_LOG(LogTemp,Display,TEXT("WL controller loss cleared feedback exit"));
            }
            else
            {
                UE_LOG(LogTemp,Display,TEXT("WL controller loss preserved draft and answer"));
            }
        }
        Tap(bLoseExit ? Button::South : Taps[ProofStep]);
        ++ProofStep;
        if ((bLoseExit || bLoseDraft) && (Phase!=EPhase::Form || bConfirmExit || !Player->Controls().bActive))
            UE_LOG(LogTemp,Error,TEXT("WL controller return submitted an action"));
        ProofAt=Now+.09;
        if (ProofStep==17) Check(TEXT("letters"));
        if (ProofStep==18) Check(TEXT("answer"));
        if (ProofStep==19 && Playing()) OpenForm();
        return;
    }
    if (Phase == EPhase::Notice)
    {
        if (ProofStep == 0) { ++ProofStep; ProofAt = Now + .65; return; }
        if (ProofStep == 1) { ++ProofStep; Check(TEXT("notice")); return; }
        if (Exercise == 2) Leave();
        else Accept();
        return;
    }
    if (Phase == EPhase::Form)
    {
        if (ProofStep < 3)
        {
            ProofStep = 3;
            Choose(1);
            Draft = TEXT("Sample response at the pump.");
            if (Text) Text->SetText(FText::FromString(Draft));
            ProofAt = Now + .35;
        }
        else if (ProofStep == 3) { ++ProofStep; Check(TEXT("form")); }
        else if (ProofStep == 4)
        {
            ++ProofStep;
            Submit();
            if (Playing()) OpenForm();
            Draft = TEXT("Second note. Free text only.");
            if (Text) Text->SetText(FText::FromString(Draft));
            ProofAt = Now + .4;
        }
        else Submit();
        return;
    }
    if (Phase == EPhase::Interrupted && Exercise == 4 && !bRetried)
    {
        bRetried = true;
        Retry();
        return;
    }
    if (Phase == EPhase::Interrupted || Phase == EPhase::Closed || Phase == EPhase::Fault)
    {
        UE_LOG(LogTemp, Display, TEXT("WL study exit phase=%d"),int32(Phase));
        Leave();
    }
}
#endif
