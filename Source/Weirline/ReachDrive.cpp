#include "ReachMode.h"

#if !UE_BUILD_SHIPPING
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ReachHUD.h"
#include "Checks/ReachCrewTrip.h"
#include "Checks/ReachRescueTrip.h"
#include "Checks/ReachDockCrew.h"
#include "UnrealClient.h"

namespace R=Weirline::Reach;
struct FReachDrive
{
    FString Trial,Folder;
    int32 Phase=0;
    float Age=0;
    float Total=0;
    bool Images=false;
    bool Done=false;
    bool Pad=false;
    int32 Events=0;

    void Key(AReachController& PC,FKey Input,EInputEvent Action=IE_Pressed,float Value=1.f)
    {
        const auto Device=IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
        PC.InputKey(FInputKeyEventArgs(nullptr,Device,Input,Action,Value,false,FPlatformTime::Cycles64()));
        ++Events;
    }
    void Press(AReachController& PC,FKey Keyboard,FKey Gamepad)
    {
        FKey Value=Pad?Gamepad:Keyboard;
        Key(PC,Value);
        Key(PC,Value,IE_Released,0);
    }
    void Step()
    {
        Age=0;
        ++Phase;
    }
    void Walk(AReachController& PC,R::Vec Goal,float Radius)
    {
        const auto& P=*PC.Self();
        auto D=Goal-P.at;
        if(D.size()<=Radius)
        {
            PC.FlushPressedKeys();
            PC.Transmit({});
            Step();
            return;
        }
        auto Move=D.unit();
        if(Pad)
        {
            Key(PC,EKeys::Gamepad_LeftX,IE_Axis,Move.x);
            Key(PC,EKeys::Gamepad_LeftY,IE_Axis,-Move.y);
            Key(PC,EKeys::Gamepad_RightX,IE_Axis,Move.x);
            Key(PC,EKeys::Gamepad_RightY,IE_Axis,Move.y*.72f);
        }
        else
        {
            for(auto Pair:std::initializer_list<TPair<FKey,bool>>{
                {EKeys::D,D.x>.18f},{EKeys::A,D.x<-.18f},{EKeys::W,D.y<-.18f},{EKeys::S,D.y>.18f}})
                if(PC.Held.Contains(Pair.Key)!=Pair.Value)
                    Key(PC,Pair.Key,Pair.Value?IE_Pressed:IE_Released,Pair.Value?1.f:0.f);
        }
        PC.Transmit(PC.Directions());
    }
    void Capture(AReachController& PC,const TCHAR* Label)
    {
        const auto& P=*PC.Self();
        const auto& Camp=PC.Snapshot()->camp;
        UE_LOG(LogTemp,Display,TEXT("Reach proof %s x=%.2f y=%.2f seat=%d screen=%d task=%d weight=%d delivered=%d cable=%d scrap=%d winch=%d revision=%d hp=%.1f events=%d"),
            Label,P.at.x,P.at.y,PC.Seat(),int(P.panel),int(P.task),P.bag.weight(),Camp.deliveries,
            Camp.stock[R::Cable],Camp.stock[R::Scrap],int(Camp.has(R::Winch)),Camp.revision,P.hp,Events);
        UE_LOG(LogTemp,Display,TEXT("Reach state %s gun=%d hp=%.1f kills=%d built=%llu circuit=%llu completed=%llu coins=%d core=%d keys=%d frame=%d"),
            Label,P.gun,P.hp,P.kills,uint64(Camp.built),uint64(Camp.signal),uint64(Camp.finished),Camp.coins,
            P.bag.count[R::Core],Camp.stock[R::Key],PC.Snapshot()->frame);
        const auto& S=*PC.Snapshot();
        const auto Destination=R::guidance(PC.Geography(),S,PC.Seat(),PC.RouteFocus);
        if(Destination.site>=0)
            UE_LOG(LogTemp,Display,TEXT("Reach route %s day=%d target=%d name=%s"),Label,Camp.day,
                Destination.site,UTF8_TO_TCHAR(PC.Geography().sites[Destination.site].name));
        UE_LOG(LogTemp,Display,TEXT("Reach gear %s removed=%d fitted=%d capacity=%d clinic=%d rescuer=%d wounded=%d slung=%d sealed=%d downs=%d"),
            Label,int(P.removed),R::fittingMask(Camp,P,P.gun),R::capacity(Camp,P,P.gun),
            P.clinic,P.rescuer,R::wounded(S,PC.Seat()),R::carriedBy(S,PC.Seat()),R::openRescues(S),Camp.downs);
        if(R::zone(P.at)==R::Zone::Glacier)
            UE_LOG(LogTemp,Display,TEXT("Reach cold %s warmth=%.1f steam=%d fire=%d cell=%d layer=%d"),
                Label,P.warmth,PC.Snapshot()->heat.pressure,PC.Snapshot()->heat.fires[3],P.bag.count[R::Battery],P.bag.count[R::Coat]);
        if(R::zone(P.at)==R::Zone::Tollwater || Camp.stock[R::FreightSeal] || Camp.done(22))
            UE_LOG(LogTemp,Display,TEXT("Reach freight %s live=%d boss=%d seal=%d bonded=%d dispatch=%d"),
                Label,R::liveCount(PC.Geography(),Camp),int(R::weigherAlive(PC.Geography(),Camp)),
                P.bag.count[R::FreightSeal],Camp.stock[R::FreightSeal],int(R::unlocked(Camp,9)));
        if(R::zone(P.at)==R::Zone::Dock || Camp.signedUp(R::LiftJob) || Camp.done(R::LiftJob))
            UE_LOG(LogTemp,Display,TEXT("Reach dock %s dry=%d cam=%d spindle=%d riveter=%d part=%d bag=%d stored=%d paid=%d lift=%.1f"),
                Label,int(Camp.rig.drained),int(Camp.rig.fitted[0]),int(Camp.rig.fitted[1]),
                int(R::riveterAlive(PC.Geography(),Camp)),P.bag.count[R::Cam]+2*P.bag.count[R::Spindle],
                P.bag.count[R::Regulator],Camp.stock[R::Regulator],int(Camp.done(R::LiftJob)),Camp.liftSeconds());
        if(Images) FScreenshotRequest::RequestScreenshot(Folder/(FString(Label)+TEXT(".png")),false,false);
        Step();
    }
    void Exit(AReachController& PC,bool Pass)
    {
        if(const auto* View=Cast<AReachHUD>(PC.GetHUD())) View->ReportSound();
        if(Pass)
        {
            UE_LOG(LogTemp,Display,TEXT("Reach drive complete %s phase=%d input=%d"),*Trial,Phase,Events);
        }
        else
        {
            const auto& P=*PC.Self();
            UE_LOG(LogTemp,Error,TEXT("Reach drive failed %s phase=%d x=%.2f y=%.2f page=%d task=%d hp=%.1f input=%d"),
                *Trial,Phase,P.at.x,P.at.y,int(P.panel),int(P.task),P.hp,Events);
        }
        Done=true;
        UKismetSystemLibrary::QuitGame(&PC,&PC,EQuitPreference::Quit,false);
    }
    TUniquePtr<R::checks::Voyage> Course;
    TUniquePtr<R::checks::CrewTrip> Relay;
    TUniquePtr<R::checks::DockCrew> Duo;
    TUniquePtr<R::checks::RescueTrip> Rescue;
    int32 CrewCount=0;
    int32 SeenFrame=-1;
    double LastPress=-1;
    void SteerTrip(AReachController& PC)
    {
        if((Trial==TEXT("rescue") || Trial==TEXT("retrieve")) && !Rescue)
            Rescue=MakeUnique<R::checks::RescueTrip>();
        if(Trial==TEXT("dockcrew") && !Duo) Duo=MakeUnique<R::checks::DockCrew>();
        if(CrewCount && !Duo && !Rescue && !Relay) Relay=MakeUnique<R::checks::CrewTrip>();
        if(!CrewCount && !Course)
        {
            using Route=R::checks::Itinerary;
            Course=MakeUnique<R::checks::Voyage>(Trial==TEXT("field")?Route::Field:
                Trial==TEXT("dock")?Route::Dock:Trial==TEXT("splitdock")?Route::SplitDock:Trial==TEXT("complete")?Route::Complete:
                Trial==TEXT("tollwater")?Route::Tollwater:Trial==TEXT("market")?Route::Market:
                Trial==TEXT("coast")?Route::Coast:Trial==TEXT("winter")?Route::Winter:Route::Turbine);
        }
        const auto& S=*PC.Snapshot();
        if(SeenFrame==S.frame) return;
        SeenFrame=S.frame;
        if(FPlatformTime::Seconds()-LastPress<.082) {PC.Transmit({});return;}
        const auto Next=Duo?Duo->next(PC.Geography(),S,PC.Seat()):
            Rescue?Rescue->next(PC.Geography(),S,PC.Seat(),Trial==TEXT("retrieve")):
            Relay?Relay->next(PC.Geography(),S,PC.Seat(),CrewCount):Course->next(PC.Geography(),S,PC.Seat());
        const int32 Progress=Duo?Duo->step:CrewCount?Phase:Course->step;
        using Status=R::checks::Status;
        if(Next.status==Status::Done) {Exit(PC,true);return;}
        if(Next.status==Status::Failed)
        {
            UE_LOG(LogTemp,Error,TEXT("Reach cannot finish step=%d reason=%s note=%s"),
                Progress,UTF8_TO_TCHAR(Next.sample),UTF8_TO_TCHAR(PC.Self()->note.c_str()));
            Exit(PC,false);return;
        }
        PC.Transmit(Next.steer);
        if(Next.status==Status::Capture) {Capture(PC,UTF8_TO_TCHAR(Next.sample));return;}
        if(Next.status!=Status::Press) return;
        LastPress=FPlatformTime::Seconds();
        UE_LOG(LogTemp,Display,TEXT("Reach course step=%d action=%d id=%d revision=%d frame=%d"),
            Progress,int(Next.key),Next.value,S.camp.revision,S.frame);
        switch(Next.key)
        {
        case R::Button::TakeAll:
            if(Relay) PC.Send(R::Button::TakeAll);
            else Press(PC,EKeys::Enter,EKeys::Gamepad_FaceButton_Bottom);
            break;
        case R::Button::Lift:Press(PC,EKeys::R,EKeys::Gamepad_FaceButton_Left);break;
        case R::Button::Recall:Press(PC,EKeys::E,EKeys::Gamepad_FaceButton_Bottom);break;
        case R::Button::Use:Press(PC,EKeys::E,EKeys::Gamepad_FaceButton_Bottom);break;
        case R::Button::Close:Press(PC,EKeys::Escape,EKeys::Gamepad_FaceButton_Right);break;
        case R::Button::Melee:Press(PC,EKeys::V,EKeys::Gamepad_RightThumbstick);break;
        case R::Button::Treat:Press(PC,EKeys::C,EKeys::Gamepad_DPad_Left);break;
        default:
        {
            const auto Place=R::checks::findOption(PC.Geography(),S,PC.Seat(),Next.key,Next.value);
            if(!Place) {Exit(PC,false);return;}
            for(int32 I=0;I<9 && PC.Pane!=Place->tab;++I)
                Press(PC,EKeys::Right,EKeys::Gamepad_RightShoulder);
            for(int32 I=0;I<128 && PC.Choice!=Place->row;++I)
                Press(PC,EKeys::Down,EKeys::Gamepad_DPad_Down);
            if(PC.Pane!=Place->tab || PC.Choice!=Place->row) {Exit(PC,false);return;}
            for(int32 I=0;I<(Place->confirm?2:1);++I)
            {
                if(Place->alternate) Press(PC,EKeys::R,EKeys::Gamepad_FaceButton_Left);
                else Press(PC,EKeys::Enter,EKeys::Gamepad_FaceButton_Bottom);
            }
            break;
        }
        }
    }
    void Armory(AReachController& PC)
    {
        const auto& P=*PC.Self();
        const auto& C=PC.Snapshot()->camp;
        if(Phase==1) {Press(PC,EKeys::M,EKeys::Gamepad_Special_Left);Step();return;}
        if(Phase==2)
        {
            if(P.panel==R::Page::Chart) Capture(PC,TEXT("chart"));
            return;
        }
        if(Phase==3) {Press(PC,EKeys::Escape,EKeys::Gamepad_FaceButton_Right);Step();return;}
        const int32 Index=(Phase-4)/8;
        if(Index>=R::Wardrobe) {Exit(PC,P.panel==R::Page::Field);return;}
        const int32 Gun=R::Carbine+Index;
        auto Select=[&](int32 Row)
        {
            for(int32 I=0;I<5 && PC.Pane!=1;++I) Press(PC,EKeys::Right,EKeys::Gamepad_RightShoulder);
            for(int32 I=0;I<32 && PC.Choice!=Row;++I) Press(PC,EKeys::Down,EKeys::Gamepad_DPad_Down);
            return PC.Pane==1 && PC.Choice==Row;
        };
        auto Photo=[&](const TCHAR* Name)
        {
            Capture(PC,*FString::Printf(TEXT("%s-%d"),Name,Index));
        };
        switch((Phase-4)%8)
        {
        case 0:
            if(P.panel!=R::Page::Field) return;
            Press(PC,EKeys::Tab,EKeys::Gamepad_FaceButton_Top);Step();break;
        case 1:
            if(P.panel!=R::Page::Bag) return;
            if(!C.has(Gun) || !Select(Index)) {Exit(PC,false);return;}
            if(P.gun!=Gun) Press(PC,EKeys::Enter,EKeys::Gamepad_FaceButton_Bottom);
            Step();break;
        case 2:
            if(P.gun==Gun && R::fittingMask(C,P,Gun)==15) Photo(TEXT("plate"));
            break;
        case 3:
            if(!Select(4+Index)) {Exit(PC,false);return;}
            if(P.outfit!=Index) Press(PC,EKeys::Enter,EKeys::Gamepad_FaceButton_Bottom);
            Step();break;
        case 4:
            if(P.outfit==Index) Photo(TEXT("coat"));
            break;
        case 5:
            if(!Select(8+Index)) {Exit(PC,false);return;}
            Press(PC,EKeys::Enter,EKeys::Gamepad_FaceButton_Bottom);Step();break;
        case 6:
            if(R::fittingMask(C,P,Gun)!=(15^(1<<Index))) return;
            Press(PC,EKeys::Escape,EKeys::Gamepad_FaceButton_Right);Step();break;
        case 7:
            if(P.panel==R::Page::Field && P.outfit==Index && P.gun==Gun) Photo(TEXT("field"));
            break;
        }
    }
    void Advance(AReachController& PC,float Seconds)
    {
        if(Done) return;
        Age+=Seconds;
        Total+=Seconds;
        if((Trial==TEXT("voyage") || Trial==TEXT("coast") || Trial==TEXT("field") || Trial==TEXT("winter") ||
           Trial==TEXT("tollwater") || Trial==TEXT("market") || Trial==TEXT("complete") ||
           Trial==TEXT("dock") || Trial==TEXT("splitdock") || CrewCount) && Phase>0)
        {
            if(Total>(Trial==TEXT("dockcrew")?650.f:CrewCount?110.f:Trial==TEXT("complete")?1500.f:1100.f)) {Exit(PC,false);return;}
            if(!FScreenshotRequest::IsScreenshotRequested()) SteerTrip(PC);
            return;
        }
        if(Total>68 || Age>15) {Exit(PC,false);return;}
        if(Age<.15f || FScreenshotRequest::IsScreenshotRequested()) return;
        auto& P=*PC.Self();
        auto& C=PC.Snapshot()->camp;
        auto Use=[&](){Press(PC,EKeys::E,EKeys::Gamepad_FaceButton_Bottom);Step();};
        auto Accept=[&](){Press(PC,EKeys::Enter,EKeys::Gamepad_FaceButton_Bottom);Step();};
        auto Back=[&](){Press(PC,EKeys::Escape,EKeys::Gamepad_FaceButton_Right);Step();};
        const auto Page=P.panel;
        if(!Phase)
        {
            auto* HUD=Cast<AReachHUD>(PC.GetHUD());
            if(Age<1.35f || (Images && (!HUD || !HUD->Ready()))) return;
            PC.SetPad(Pad);
            Capture(PC,TEXT("home"));
            return;
        }
        if(Trial==TEXT("cargo"))
        {
            switch(Phase)
            {
            case 1:Walk(PC,{48,91},.45f);break;
            case 2:Capture(PC,TEXT("closed"));break;
            case 3:Walk(PC,{52.8f,91},.36f);break;
            case 4:Use();break;
            case 5:if(Page==R::Page::Loot && P.contents[R::Cable]==2) Capture(PC,TEXT("inside"));break;
            case 6:Press(PC,EKeys::R,EKeys::Gamepad_FaceButton_Left);Step();break;
            case 7:if(P.bag.count[R::Cable]==1 && P.contents[R::Cable]==1) Back();break;
            case 8:Walk(PC,{48,91},.45f);break;
            case 9:if(Page==R::Page::Field && C.partial.size()==1) Capture(PC,TEXT("partial"));break;
            case 10:Walk(PC,{52.8f,91},.36f);break;
            case 11:Use();break;
            case 12:if(Page==R::Page::Loot && P.contents[R::Cable]==1) Capture(PC,TEXT("reopened"));break;
            case 13:Accept();break;
            case 14:if(Page==R::Page::Field && C.partial.empty()) Walk(PC,{48,91},.45f);break;
            case 15:Capture(PC,TEXT("clear"));break;
            case 16:Exit(PC,P.bag.count[R::Cable]==2 && P.bag.count[R::Scrap]==3 && C.partial.empty());break;
            default:Exit(PC,false);break;
            }
            return;
        }
        if(Trial==TEXT("newshift"))
        {
            const auto& Land=PC.Geography();
            const auto Goal=R::guidance(Land,*PC.Snapshot(),PC.Seat());
            if(Goal.site<0) {Exit(PC,false);return;}
            const auto& Target=Land.sites[Goal.site];
            switch(Phase)
            {
            case 1:
                if(Goal.hint!=R::RouteHint::NextShift || Target.kind!=R::Site::Store) {Exit(PC,false);return;}
                Walk(PC,Target.at,.48f);break;
            case 2:Use();break;
            case 3:
                if(Page!=R::Page::Store) return;
                Press(PC,EKeys::Left,EKeys::Gamepad_LeftShoulder);Step();break;
            case 4:
                if(PC.Pane!=2 || PC.Choice!=0) {Exit(PC,false);return;}
                Accept();break;
            case 5:
                if(Page!=R::Page::Store || PC.Confirm<0) {Exit(PC,false);return;}
                Capture(PC,TEXT("confirm"));break;
            case 6:Accept();break;
            case 7:
                if(Page==R::Page::Field && Target.kind==R::Site::Ferry && Goal.hint==R::RouteHint::None)
                    Capture(PC,TEXT("refreshed"));
                break;
            case 8:Exit(PC,R::liveCount(Land,C)==3 && R::weigherAlive(Land,C));break;
            default:Exit(PC,false);break;
            }
            return;
        }
        if(Trial==TEXT("armory")) {Armory(PC);return;}
        if(Trial==TEXT("boot")) {Exit(PC,true);return;}
        if(Trial==TEXT("resume"))
        {
            if(Phase==1) Capture(PC,TEXT("reload"));
            else Exit(PC,C.has(R::Winch) && C.deliveries>=1 && P.bag.empty());
            return;
        }
        switch(Phase)
        {
        case 1:Press(PC,EKeys::M,EKeys::Gamepad_Special_Left);Step();break;
        case 2:if(Page==R::Page::Chart) Capture(PC,TEXT("chart"));break;
        case 3:Back();break;
        case 4:Walk(PC,{48,91},.45f);break;
        case 5:Capture(PC,TEXT("field"));break;
        case 6:Walk(PC,{52.8f,91},.36f);break;
        case 7:Use();break;
        case 8:if(Page==R::Page::Loot) Capture(PC,TEXT("loot"));break;
        case 9:Accept();break;
        case 10:if(P.bag.count[R::Cable]>=1 && P.bag.count[R::Scrap]>=2)
            {Press(PC,EKeys::Tab,EKeys::Gamepad_FaceButton_Top);Step();}break;
        case 11:if(Page==R::Page::Bag) Capture(PC,TEXT("pack"));break;
        case 12:Back();break;
        case 13:Walk(PC,R::WestLock,.56f);break;
        case 14:Use();break;
        case 15:if(P.task==R::Task::Extract && P.remaining<1.8f) Capture(PC,TEXT("extract"));break;
        case 16:if(P.bag.empty() && C.deliveries>0 && C.stock[R::Cable]>0 && R::distance(R::Home,P.at)<1)
            Capture(PC,TEXT("deposit"));break;
        case 17:Walk(PC,{23,91},.49f);break;
        case 18:Use();break;
        case 19:if(Page==R::Page::Bench) Capture(PC,TEXT("craft"));break;
        case 20:Accept();break;
        case 21:if(C.has(R::Winch)) Capture(PC,TEXT("upgrade"));break;
        case 22:Back();break;
        case 23:if(Page==R::Page::Field) Exit(PC,true);break;
        default:Exit(PC,false);break;
        }
    }
};
void AReachController::BeginDrive()
{
    FString Trial,Profile;
    if(!FParse::Value(FCommandLine::Get(),TEXT("ReachProof="),Trial) ||
       !FParse::Value(FCommandLine::Get(),TEXT("UserDir="),Profile) || !Profile.Contains(TEXT("ReachCheck-"))) return;
    const int32 Count=Trial==TEXT("quartet")?4:
        (Trial==TEXT("pair") || Trial==TEXT("dockcrew") || Trial==TEXT("rescue") || Trial==TEXT("retrieve"))?2:0;
    if(!Count && Trial!=TEXT("voyage") && Trial!=TEXT("coast") && Trial!=TEXT("field") && Trial!=TEXT("winter") &&
       Trial!=TEXT("complete") && Trial!=TEXT("dock") && Trial!=TEXT("splitdock") &&
       Trial!=TEXT("tollwater") && Trial!=TEXT("market") && Trial!=TEXT("trip") && Trial!=TEXT("boot") &&
       Trial!=TEXT("armory") && Trial!=TEXT("cargo") && Trial!=TEXT("newshift") && Trial!=TEXT("resume")) return;
    Drive=MakeShared<FReachDrive>();
    Drive->Trial=Trial;
    Drive->CrewCount=Count;
    Drive->Pad=FParse::Param(FCommandLine::Get(),TEXT("ReachPad"));
    Drive->Images=FParse::Param(FCommandLine::Get(),TEXT("ReachImages"));
    Drive->Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ReachProof")/Trial);
    IFileManager::Get().MakeDirectory(*Drive->Folder,true);
    UE_LOG(LogTemp,Display,TEXT("Reach drive started %s pad=%d"),*Trial,int32(Drive->Pad));
}
void AReachController::AdvanceDrive(float Seconds)
{
    Drive->Advance(*this,Seconds);
}
#endif
