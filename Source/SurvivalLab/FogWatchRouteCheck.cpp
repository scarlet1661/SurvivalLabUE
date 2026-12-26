#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogWatch.h"
#include "FogWorkshop.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
// From the blank depot to the live recording and back on foot. No seeds of
// items, teleportation, inventory writes, invulnerability, clock or AI changes.
// The only test controls are injected keys, human-visible map hits and view yaw.
void ARidgeController::WatchRouteBench()
{
    auto* V=Voyage();auto* Ch=Runner();
    if(!bTesting||bChangingWorld||!V||!Ch||bStartDepot||Stage==9999)return;
    const auto* Cmd=FCommandLine::Get();
    const bool East=FParse::Param(Cmd,TEXT("RidgeCallEast"));
    const bool Render=!FParse::Param(Cmd,TEXT("RidgeNoFrames"));
    const bool Practice=FParse::Param(Cmd,TEXT("RidgeCallPractice"));
    const auto& L=V->Ledger;
    auto& S=V->Round;
    auto* Run=Fog();
    auto Log=[&](const TCHAR* Event)
    {
        const FVector Feet=Ch->FootPoint();
        const bool Live=Run&&Run->bReady&&!S.Runners.IsEmpty();
        UE_LOG(LogTemp,Display,TEXT("WATCH_ROUTE %s stage=%d at=%.2f xy=%.0f,%.0f page=%d objective=%d near=%d hint=%s condition=%.1f called=%d copied=%d ledger=%d"),
            Event,Stage,S.Elapsed,Feet.X,Feet.Y,int(Page),Live?Run->Objective():-1,Live?Run->Near(Run->Player()):-1,
            Live&&Run->Hint.Num()?*Run->Hint[0].ToCompactString():TEXT("-"),Live?Run->Player().Link:0.f,
            int(S.Watch.bCalled),int(S.Watch.bCopied),L.Revision);
    };
    auto Check=[&](bool Good,const TCHAR* Why)
    {
        Require(Good,Why);if(!Good){Log(TEXT("failed"));EndBench();}return Good;
    };
    auto Tap=[&](FKey K){BenchTaps.Add(K);};
    auto Frame=[&](const TCHAR* Name){if(Render)TakeFrame(Name);};
    auto Go=[&](int Next){Log(TEXT("ok"));Advance(Next);};
    if(!InFog())
    {
        if(Elapsed<.32f)return;
        if(V->Phase==0)
        {
            if(!Check(Page==EFogPage::Depot&&L.Revision==0&&V->Slot<0&&V->Selected.Empty()&&!V->bPractice&&
                V->SlotName(0).StartsWith(TEXT("Test_Fog_Call")),TEXT("ordinary watch route starts in a fresh empty outfit")))return;
            V->Phase=10;
            Tap(EKeys::N);Tap(EKeys::Down);Tap(EKeys::Z);Tap(EKeys::Escape);
            Tap(EKeys::J);Tap(East?EKeys::Two:EKeys::One);
            Go(10);return;
        }
        if(V->Phase==10)
        {
            if(!Check(Page==EFogPage::Itinerary&&PreviewField==int(East)&&V->MapId==0&&
                !L.Expeditions&&!S.bStarted&&L.Revision==1,TEXT("watch preview highlights the chosen station before committing")))return;
            Frame(TEXT("route-preview"));
            V->Phase=1;
            Tap(EKeys::Enter);
            if(Practice)Tap(EKeys::G);
            Go(1);return;
        }
        if(V->Phase==1)
        {
            if(!Check(Page==EFogPage::Depot&&L.Recipe==101&&V->MapId==int(East)&&V->bPractice==Practice&&L.Revision==1,
                TEXT("pin clasp and select district using the normal berth controls")))return;
            V->Phase=2;Frame(TEXT("route-plan"));Tap(EKeys::Enter);Go(2);return;
        }
        if(V->Phase==3)
        {
            if(!Check(Page==EFogPage::Depot&&L.Returns==int(!Practice)&&L.Journal==(Practice?0:FogWatch::Site(int(East)))&&
                L.Recipe==101,TEXT("only an actual departure can bring the record home")))return;
            if(East||Practice){EndBench();return;}
            if(!Check(L.Stock[0]>=1&&L.Stock[1]>=1,TEXT("both real ingredients returned in the backpack")))return;
            V->Expected=L.Credits;V->SampleCount=L.Quantity();
            V->Phase=4;Tap(EKeys::N);Tap(EKeys::X);Go(1);return;
        }
        if(V->Phase==4)
        {
            if(!Check(Page==EFogPage::Fabricate&&WorkPending==101,TEXT("earned materials open a real job review")))return;
            Frame(TEXT("earned-review"));V->Phase=5;Tap(EKeys::Enter);Tap(EKeys::Enter);Go(2);return;
        }
        if(!Check(L.Placed()&&L.Quantity()+2==V->SampleCount&&V->Expected==L.Credits+55&&
            L.Count(FogStore::Clasps)==1&&L.Recipe<0,TEXT("one paid clasp from field goods, replay ignored")))return;
        EndBench();return;
    }
    if(!Run||!Run->bReady||S.Runners.IsEmpty())return;
    const auto& W=Run->Player();
    const FVector Here=Ch->FootPoint();
    const auto& Desk=FogWatch::Desk(int(East));
    const int Goal=Run->Objective();
    if(Elapsed>60.f||(S.bEnded&&Stage!=16&&Stage!=17))
    {Check(false,TEXT("walking the marked route stays alive and makes progress"));return;}
    auto Mark=[&](int Id)
    {
        if(!Render){Run->Track(0,Id,true);return Run->Objective()==Id;}
        auto* H=Cast<ARidgeHUD>(GetHUD());
        if(!H)return false;
        for(const auto& Hit:H->Buttons)if(Hit.Key==EKeys::F8&&Hit.Index==Id)
        {
            const auto P=Hit.P+Hit.Size*.5;
            return H->DispatchClick(P.X*H->Scale+H->Left,P.Y*H->Scale+H->Top)&&Run->Objective()==Id;
        }
        return false;
    };
    if(Stage==0)
    {
        if(Elapsed<.44f)return;
        if(!Check(S.MapId==int(East)&&S.bPractice==Practice&&W.Worn.Empty()&&!W.Cargo.Num()&&S.Active()==5&&Goal==0,
            TEXT("arrived empty, four rivals active and the first cache is marked")))return;
        Frame(TEXT("route-landing"));Go(1);return;
    }
    if(Stage==1||Stage==6||Stage==12||Stage==15)
    {
        const bool ToDesk=Stage==12,ToGate=Stage==15;
        // The eastern route crosses open ground. Use the normal sprint toggle
        // until approaching the marked platform, with the same stamina limits.
        if(East&&Stage==6&&Goal==30&&bSprintLock&&FVector::Dist2D(Here,Run->Spot(Goal))<425.)
            Hotkey(EKeys::CapsLock);
        if(East&&Stage==6&&S.Watch.bCalled)
        {
            Inject(EKeys::W,false);Tap(EKeys::M);Go(10);return;
        }
        if(Run->Hint.IsEmpty()){if(Elapsed>1.2f)Check(false,TEXT("navigation has a continuous hint"));return;}
        const FVector Target=ToDesk?Desk.Approach():Run->Spot(Goal);
        const double Distance=FVector::Dist2D(Target,Here);
        if((ToDesk?Distance<39.&&FVector::Dist2D(Here,Desk.Dial())<86.:Distance<(ToGate?104.:146.)))
        {
            Inject(EKeys::W,false);
            if(ToGate)Tap(EKeys::F);
            Go(Stage==1?2:Stage==6?7:Stage==12?13:16);return;
        }
        FVector Aim=Target;
        for(const auto& P:Run->Hint)
        {
            if(FVector::Dist2D(Here,P)<49)continue;
            Aim=P;break;
        }
        auto View=GetControlRotation();
        const double Delta=FMath::FindDeltaAngleDegrees(View.Yaw,(Aim-Here).Rotation().Yaw);
        View.Yaw+=FMath::Clamp(Delta,-4.2,4.2);View.Pitch=-5;
        SetControlRotation(View);
        const bool Move=FMath::Abs(Delta)<48;
        if(Move!=bWDown)Inject(EKeys::W,Move);
        if(!bObserved&&Elapsed>2.f)
        {
            bObserved=true;
            if(Stage==6)Frame(TEXT("route-approach"));
            if(Stage==12)Frame(TEXT("route-station"));
            if(Stage==15)Frame(TEXT("route-home"));
        }
        if(Elapsed>5&&int(Elapsed*60)%240==0)Log(TEXT("walking"));
        return;
    }
    if(Elapsed<.33f)return;
    if(Stage==7&&East)
    {
        // The arrival platform is south of the pump radio's reception area.
        // Keep the original waypoint, then walk to the signed pump cases.
        if(!Check(Goal==30&&Run->Near(W)==30,TEXT("arrived at the marked southern platform, not the north spool case")))return;
        Tap(EKeys::M);Go(71);return;
    }
    if(Stage==71)
    {
        if(!Check(Page==EFogPage::District&&FVector::Dist2D(Run->Spot(27),Desk.Mount)<1000.&&Mark(27),
            TEXT("choose the pump store inside radio range via the normal map")))return;
        Tap(EKeys::Enter);Go(6);return;
    }
    if(Stage==2||Stage==7)
    {
        if(!Check(Run->Near(W)==(Stage==2?0:1),TEXT("walked into reach of the chosen case")))return;
        Tap(EKeys::F);Go(Stage+1);return;
    }
    if(Stage==3||Stage==8)
    {
        if(Elapsed<1.14f||W.Activity==EFogActivity::Search)return;
        const auto* C=S.Cache(Stage==3?0:1);
        if(!Check(C&&C->bSearched,TEXT("opened an ordinary shared cache")))return;
        if(Check(Page==EFogPage::Transfer,TEXT("search auto-opens shared loot")))Go(Stage+1);return;
    }
    if(Stage==4||Stage==9)
    {
        if(!Check(Page==EFogPage::Transfer,TEXT("F exposes shared loot and actual part demand")))return;
        Frame(Stage==4?TEXT("route-first-case"):TEXT("route-second-case"));
        if(Check(PackCaseForBench(),TEXT("pack each chosen route item")))Go(Stage==4?5:91);
        return;
    }
    if(Stage==5||Stage==91)
    {
        if(Elapsed<1.f)return;
        if(!Check(Page==EFogPage::Field&&W.bHasPack&&W.Count(1)>0&&(Stage==5||W.Count(0)>0),
            TEXT("outside the UI the player carries the real recovered goods")))return;
        Tap(EKeys::M);Go(Stage==5?51:10);return;
    }
    if(Stage==51&&!East)
    {
        Tap(EKeys::V);Go(52);return;
    }
    if(Stage==52)
    {
        if(!Check(FogWorks::Specialty(Goal)==0&&S.bManualTrack&&W.Count(0)==0,
            TEXT("V follows an ordinary listed spool case when still short")))return;
        Frame(TEXT("route-shortage"));V->Expected=Goal;
        Tap(EKeys::V);Go(53);return;
    }
    if(Stage==51||Stage==53)
    {
        if(!East&&!Check(Goal!=V->Expected&&FogWorks::Specialty(Goal)==0,
            TEXT("cycling leads explicitly switches cases")))return;
        if(!Check(Page==EFogPage::District&&(East||S.Watch.bCalled)&&Mark(East?30:1),
            TEXT("normal map selection after first search, existing tracking remains optional")))return;
        Frame(TEXT("route-manifest"));Tap(EKeys::Enter);
        if(East&&!bSprintLock)Tap(EKeys::CapsLock);
        Go(6);return;
    }
    if(Stage==10&&!East)
    {
        V->Expected=Goal;Tap(EKeys::V);Go(54);return;
    }
    if(Stage==10||Stage==54)
    {
        if(!East)
        {
            if(!Check(Goal==V->Expected&&FogWorks::NextLead(L,S,W,Here)==INDEX_NONE&&
                FogWorks::ShortGoal(L,&W,INDEX_NONE,Practice).Contains(Practice?TEXT("不带出"):TEXT("撤离后制作")),
                TEXT("materials full: do not displace the route or promise a practice reward")))return;
        }
        if(!Check(Page==EFogPage::District&&FogWatch::CanMark(S,L)&&Mark(Desk.Node)&&
            Run->Hint.Num()&&FVector::Dist2D(Run->Hint.Last(),Desk.Dial())<=88.,
            TEXT("optional map route ends in arm reach of the recorded desk")))return;
        Go(11);return;
    }
    if(Stage==11){Frame(TEXT("route-record"));Tap(EKeys::Enter);Go(12);return;}
    if(Stage==13)
    {
        auto View=GetControlRotation();
        const auto Direction=(Desk.Dial()-Here).Rotation();
        const double Delta=FMath::FindDeltaAngleDegrees(View.Yaw,Direction.Yaw);
        View.Yaw+=FMath::Clamp(Delta,-5.,5.);View.Pitch=-28;SetControlRotation(View);
        if(FMath::Abs(Delta)>6.)return;
        if(!Check(Run->CanReachWatch()&&FVector::Dist2D(Here,Desk.Dial())<=88.,
            TEXT("walked to the working side of the recorder without a teleport")))return;
        Tap(EKeys::F);Go(14);return;
    }
    if(Stage==14)
    {
        if(!bObserved&&Elapsed>.6f)
        {
            if(!Check(W.Activity==EFogActivity::Transcribe&&Ch->Pose.DeskReach>.4f,TEXT("natural approach activates hand contact")))return;
            const auto Aim=Run->WatchDial->GetComponentTransform();
            const FBox Controls=Run->WatchDial->CalcBounds(FTransform::Identity).GetBox();
            float Gap=1.e4f;
            for(const TCHAR* Bone:{TEXT("Middle_02_L"),TEXT("Middle_02_R"),TEXT("Index_03_L"),TEXT("Index_03_R"),
                TEXT("Thumb_03_L"),TEXT("Thumb_03_R")})
            {
                auto* Rig=Ch->GetMesh();
                if(Rig->GetBoneIndex(Bone)==INDEX_NONE)continue;
                const FVector Hand=Rig->GetSocketLocation(Bone);
                UE_LOG(LogTemp,Display,TEXT("WATCH_PAD %s delta=%s local_goal=%s actor=%s"),Bone,
                    *(Hand-Run->WatchDial->GetComponentLocation()).ToString(),*Ch->Pose.DeskPalm.ToString(),*Here.ToString());
                const auto Finger=Aim.InverseTransformPosition(Hand);
                const double Outside=East?0.:FMath::Max(0.,FMath::Sqrt(Finger.Y*Finger.Y+Finger.Z*Finger.Z)-4.94);
                Gap=FMath::Min(Gap,float(FMath::Max(Outside,FVector::Dist(Finger,Controls.GetClosestPointTo(Finger)))));
            }
            UE_LOG(LogTemp,Display,TEXT("WATCH_REACH east=%d nearest_cm=%.3f pivot=%s forearm=%s ink=%d travel=%.3f"),
                int(East),Gap,*Run->WatchDial->GetComponentLocation().ToString(),
                *Ch->GetMesh()->GetSocketLocation(TEXT("Hand_R")).ToString(),int(Run->WatchMark->IsVisible()),Run->WatchMotion);
            if(!Check(Gap<=3.5f,TEXT("actual finger joints reach the paper or the shuttle in the ordinary walk-in")))return;
            bObserved=true;Frame(TEXT("route-contact"));
        }
        if(Elapsed<1.65f)return;
        if(!Check(S.Watch.bCopied&&S.Focus==1&&Goal>=Fog::West&&Goal<=Fog::Air&&Run->Open(Goal,W)&&L.Journal==0,
            TEXT("recorded only in this sortie; marker returns to an open exit")))return;
        Frame(TEXT("route-written"));Go(15);return;
    }
    if(Stage==16)
    {
        if(!S.bEnded&&Elapsed<11.f)return;
        if(!Check(S.bEnded&&W.Outcome==EFogOutcome::Evacuated&&S.bSaved&&S.Trip>35&&
            (Practice?L.Journal==0&&!L.Quantity()&&L.Revision==1:L.HasNote(FogWatch::Site(int(East)))&&L.Quantity()==W.Cargo.Num()),
            TEXT("actual timed exit preserves the correct record and stock or discards practice data")))return;
        Frame(TEXT("route-earned"));Go(17);return;
    }
    if(Stage==17)
    {
        if(Run->Ride.Showing()&&Elapsed<25.f)return;
        if(!Check(!Run->Ride.Showing()&&Page==EFogPage::Resolve&&S.bSaved&&
            W.Outcome==EFogOutcome::Evacuated,TEXT("departure ends at the saved manifest before returning to berth")))return;
        Frame(TEXT("route-receipt"));V->Phase=3;Tap(EKeys::Enter);Go(18);
    }
}
#endif
