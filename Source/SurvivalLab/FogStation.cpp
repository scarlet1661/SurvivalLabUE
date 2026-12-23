#include "FogWatch.h"
#include "FogBasin.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Components/AudioComponent.h"

void AFogRun::BuildWatch(int Map)
{
    const auto& Desk=FogWatch::Desk(Map);
    // The shelf extends 44 cm from an existing blind wall. Both route planning
    // and physical contact see the same object, including after F6 travel.
    const FTransform Place(Desk.Mount+Desk.Front()*18.+FVector(0,0,83));
    auto* Block=GetWorld()->SpawnActorDeferred<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Place,
        nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(!Block){bMapFault=true;return;}
    Block->HalfSize=FVector(84,25,83);
    Block->FinishSpawning(Place);

    auto Model=[&](const FString& Id,FVector At,int Yaw)
    {
        auto* Shape=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_Watch%s.SM_Watch%s"),*Id,*Id));
        if(!Shape){bMapFault=true;return static_cast<UStaticMeshComponent*>(nullptr);}
        auto* Mesh=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Mesh->SetStaticMesh(Shape);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetWorldLocationAndRotation(At,FRotator(0,Yaw,0));
        Mesh->RegisterComponent();
        return Mesh;
    };
    if(Map)WatchFloat=Model(TEXT("Float"),Desk.Mount+FRotator(0,Desk.Yaw,0).RotateVector(FVector(-27,-52,119)),Desk.Yaw);
    WatchFixture=Model(Map?TEXT("Counter"):TEXT("Recorder"),Desk.Mount,Desk.Yaw);
    WatchDial=Model(Map?TEXT("Slip"):TEXT("Tuner"),Desk.Dial(),Desk.Yaw);
    // On the counter, a rubbing develops on the travelling sheet. At dispatch
    // the double-sided header flips in its own bearings, not around the dial.
    const FVector Axis=Desk.Mount+FRotator(0,Desk.Yaw,0).RotateVector(FVector(-29.84,43,150.9));
    WatchMark=Model(Map?TEXT("Seal"):TEXT("Turn"),Map?Desk.Dial():Axis,Desk.Yaw);
    if(Map&&WatchMark)WatchMark->SetVisibility(false);
    for(int I=0;I<3;++I)
    {
        const auto& Stop=FogWatch::Stop(Map,I);
        StopPlates[I]=Model(Stop.Id,Stop.Board,Stop.Yaw);
    }
    auto Load=[&](const FString& Id)
    {
        auto* W=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Watch/S_%s.S_%s"),*Id,*Id));
        if(W)WatchAudio.Add(*Id,W);else bMapFault=true;
    };
    Load(Map?TEXT("answer"):TEXT("call"));
    Load(Map?TEXT("rub"):TEXT("tune"));
    if(Map)Load(TEXT("sluice"));
    for(int I=0;I<3;++I)Load(FogWatch::Stop(Map,I).Id);
}
bool AFogRun::CanReachWatch()const
{
    const auto& S=R();
    if(!bReady||S.bEnded||S.Runners.IsEmpty()||!Player().Body.IsValid()||!Player().IsActive())return false;
    return NearWatch(*Player().Body);
}
bool AFogRun::NearWatch(const ARidgeCharacter& Body)const
{
    const auto& D=FogWatch::Desk(R().MapId);
    const auto* Ch=&Body;
    const FVector Feet=Ch->FootPoint(),Offset=Feet-D.Mount;
    if(Offset.Dot(D.Front())<43||FMath::Abs(Offset.Z)>55.||FVector::DistSquared2D(Feet,D.Point())>135.*135.)return false;
    FCollisionQueryParams Test(SCENE_QUERY_STAT(WatchSight),false,Ch);
    return !GetWorld()->LineTraceTestByChannel(Feet+FVector(0,0,110),D.Dial()+D.Front()*11.,ECC_Visibility,Test);
}
FString AFogRun::WatchPrompt()const
{
    if(!CanReachWatch())return {};
    const auto& S=R();
    const auto& D=FogWatch::Desk(S.MapId);
    if(Voyage->Ledger.HasNote(FogWatch::Site(S.MapId)))return FString(D.Name)+TEXT("    /    已归档");
    if(S.Watch.bCopied)return S.bPractice?TEXT("演练笔记    /    不带回"):TEXT("笔记已收好    /    撤离后归档");
    if(FVector::Dist2D(Player().Body->FootPoint(),D.Dial())>88.)return TEXT("走近窗台    /    对准设备");
    return FString::Printf(TEXT("F    %s     /     %s"),D.Action,D.Name);
}
void AFogRun::PlayStation(FName Id,float Gain,bool Voice)
{
    if(auto* Sound=WatchAudio.FindRef(Id).Get())
    {
        if(!Voice)
        {
            if(IsValid(PumpSound))PumpSound->Stop();
            PumpSound=UGameplayStatics::SpawnSound2D(this,Sound,Gain);
            return;
        }
        if(IsValid(PumpSound))PumpSound->AdjustVolume(.08f,.26f);
        if(IsValid(WatchVoice))WatchVoice->Stop();
        WatchVoice=UGameplayStatics::SpawnSound2D(this,Sound,Gain);
        if(WatchVoice)WatchVoice->bIsUISound=false;
    }
}
void AFogRun::HearStation()
{
    auto& S=R();auto& W=S.Watch;
    if(S.bEnded||W.bCalled||W.bCopied||Voyage->Ledger.HasNote(FogWatch::Site(S.MapId)))return;
    W.bCalled=true;W.CalledAt=S.Elapsed;
    const auto& D=FogWatch::Desk(S.MapId);
    S.News(FString(D.Label)+TEXT("   /   ")+D.Recording);
    PlayStation(S.MapId?TEXT("answer"):TEXT("call"),.73f);
}
void AFogRun::NoteSearch()
{
    auto& S=R();
    if(S.MapId==Fog::Campus&&Local&&Local->Page==EFogPage::Transfer&&
        (Local->SearchId==Fog::LostAndFound||Local->SearchId==Fog::Maize))
    {
        const int Id=Local->SearchId;
        const auto* Box=S.Cache(Id);
        if(Box&&Box->bSearched&&!Player().Visited.Contains(Id))
        {
            Player().Visited.Add(Id);
            S.News(Id==Fog::LostAndFound?TEXT("领取袋里只剩半张复写回执。另一联在哪？"):
                TEXT("货签写着远岬站。玉米入库单背面夹着一份退出申请。"));
        }
    }
    if(S.MapId==0&&!S.Watch.bCalled&&!S.Watch.bCopied&&!Voyage->Ledger.HasNote(FogWatch::North))
        S.Watch.SearchDue=FMath::Min(S.Watch.SearchDue,S.Elapsed+.55f);
}
bool AFogRun::Transcribe()
{
    if(!CanReachWatch())return false;
    auto& S=R();auto& Me=Player();auto* Body=Me.Body.Get();
    if(S.Watch.bCopied||Voyage->Ledger.HasNote(FogWatch::Site(S.MapId))){Notify(0,WatchPrompt());return true;}
    if(!Body->GetCharacterMovement()->IsMovingOnGround()||Body->Stance==ERidgeStance::Prone)
    {Notify(0,TEXT("请站稳或蹲下再操作。"));return true;}
    const auto& D=FogWatch::Desk(S.MapId);
    if(Body->GetControlRotation().Vector().GetSafeNormal2D().Dot((D.Dial()-Body->FootPoint()).GetSafeNormal2D())<.32)
    {Notify(0,TEXT("面向窗台再按 F。"));return true;}
    if(FVector::Dist2D(Body->FootPoint(),D.Dial())>88.){Notify(0,WatchPrompt());return true;}
    if(Local)Local->MessageEnd=0;
    HearStation();
    S.Watch.StartedAt=Body->FootPoint();
    Me.Activity=EFogActivity::Transcribe;Me.ActivityNode=D.Node;
    Me.ActivityLeft=Me.ActivityTime=WatchDuration();
    Body->MulticastCollect();
    return true;
}
void AFogRun::CancelWatch()
{
    if(IsValid(WatchWork))WatchWork->Stop();
    WatchWork=nullptr;
    MoveWatch(0);
}
void AFogRun::MoveWatch(float Amount)
{
    if(!WatchDial||!WatchMark||WatchMotion==Amount)return;
    WatchMotion=Amount;
    const auto& D=FogWatch::Desk(R().MapId);
    if(R().MapId)
    {
        const FVector At=D.Dial()+FVector(3*Amount,0,-7*Amount);
        WatchDial->SetWorldLocation(At);
        // Tilt the ink slightly through the paper surface from top to bottom.
        // At rest the stamp lies flat, just above the paper, and follows it.
        const float Reveal=FMath::SmoothStep(.12f,.92f,Amount);
        WatchMark->SetVisibility(Reveal>0);
        const double Tilt=1.7*(1.-FMath::SmoothStep(.9f,1.f,Reveal));
        const FVector Ink(-.325+.19-.38*Reveal,6,0);
        WatchMark->SetWorldLocationAndRotation(At+FRotator(0,D.Yaw,0).RotateVector(Ink),FRotator(Tilt,D.Yaw,0));
    }
    else
    {
        WatchDial->SetWorldRotation(FRotator(0,D.Yaw,-113.*Amount));
        const float Flip=FMath::SmoothStep(.39f,.97f,Amount);
        WatchMark->SetWorldRotation(FRotator(-180.*Flip+4.*FMath::Sin(Flip*2*PI),D.Yaw,0));
    }
}
void AFogRun::GuideHand(ARidgeCharacter& User,float T)
{
    const auto& S=R();
    const auto& D=FogWatch::Desk(S.MapId);
    const float Motion=FMath::SmoothStep(.21f,.83f,T);
    if(User.IsLocallyControlled())MoveWatch(Motion);
    const float Stroke=S.MapId?FMath::Sin((T-.21f)*PI*10.f)*FMath::Sin(PI*Motion):0.f;
    auto& Pose=User.Pose;
    Pose.bWatchReach=true;
    Pose.DeskReach=FMath::SmoothStep(.01f,.28f,T)*(1-FMath::SmoothStep(.81f,.99f,T));
    Pose.DeskTurn=S.MapId?Stroke*7:48.f*Motion;
    // Two players can work side by side. Rub the near half of the sheet
    // from each stance instead of stretching across the other player's part.
    const double Edge=FMath::Clamp((User.FootPoint().X-D.Dial().X)*.28,-6.,6.);
    const auto Target=D.Dial()+D.Front()*(S.MapId?7.85:17.35)+
        (S.MapId?FVector(3.*Motion+Edge+Stroke*3.5,0,-1.-8.*Motion):FVector(0,0,-1.));
    Pose.DeskPalm=User.GetActorQuat().UnrotateVector(Target-User.FootPoint());
}
void AFogRun::WriteNote(bool Grounded)
{
    auto& S=R();auto& Me=Player();auto* Body=Me.Body.Get();
    const auto& D=FogWatch::Desk(S.MapId);
    if(!Grounded||!CanReachWatch()||Body->Stance==ERidgeStance::Prone||
       FVector::DistSquared2D(Body->FootPoint(),S.Watch.StartedAt)>52.*52.||
       Body->GetControlRotation().Vector().GetSafeNormal2D().Dot((D.Dial()-Body->FootPoint()).GetSafeNormal2D())<.08)
    {
        Abort(Me);Notify(0,TEXT("记录中断    /    返回窗台可重试"));return;
    }
    const float T=1.f-FMath::Max(0.f,Me.ActivityLeft/Me.ActivityTime);
    const float Motion=FMath::SmoothStep(.21f,.83f,T);
    if(WatchMotion<=0.f&&Motion>0.f)
    {
        // Begin only at contact. Relieve the voice channel if the player
        // reaches the window with the first radio message still playing.
        if(auto* Sound=WatchAudio.FindRef(S.MapId?TEXT("rub"):TEXT("tune")).Get())
        {
            const bool Speaking=S.Elapsed-S.Watch.CalledAt<FogWatch::CallSeconds;
            WatchWork=UGameplayStatics::SpawnSound2D(this,Sound,Speaking?.14f:.34f,1.24f);
        }
    }
    GuideHand(*Body,T);
    auto& Pose=Body->Pose;
    if(Me.ActivityLeft>0)return;
    Me.ClearAction();S.Watch.bCopied=true;S.Watch.CopiedAt=S.Elapsed;
    Pose.DeskReach=0;Pose.bWatchReach=false;
    MoveWatch(1.f);
    if(IsValid(WatchWork))WatchWork->FadeOut(.045f,0.f);
    WatchWork=nullptr;
    Body->Cue(TEXT("seal"),.21f);
    S.News(FString(FogWatch::Note(S.MapId))+(S.bPractice?TEXT("    演练笔记"):TEXT("    撤离后归档")));
    if(S.MarkNode==D.Node)Track(1);
    Notify(0,S.bPractice?TEXT("已记录    /    演练不归档"):TEXT("已记入本局笔记    /    撤离带回泊灯号"));
}
void AFogRun::TickWatch()
{
    auto& S=R();auto& W=S.Watch;
    const auto& D=FogWatch::Desk(S.MapId);
    if(!W.bPreviewed&&Voyage->Ledger.HasNote(FogWatch::Radio)&&S.Elapsed>.35f&&S.SupplyWave==0&&!S.bAnnounced)
    {
        W.bPreviewed=true;W.PreviewAt=S.Elapsed;
        S.News(FogWatch::Forecast(S));
        PlayStation(FogWatch::Stop(S.MapId,S.SupplySite).Id,.66f);
    }
    const FVector Feet=Player().Body->FootPoint();
    if(S.MapId&&WatchFloat)
    {
        const float Gauge=Fog::Basin::Flow(1,S.Elapsed);
        const double Z=D.Mount.Z+119.+46.*Gauge;
        auto At=WatchFloat->GetComponentLocation();
        if(!FMath::IsNearlyEqual(At.Z,Z,.02)){At.Z=Z;WatchFloat->SetWorldLocation(At);}
        const int Cycle=FMath::FloorToInt((S.Elapsed+14.f)/42.f);
        if(Cycle!=W.LastPump)
        {
            const float Blend=FMath::Clamp(1.f-float(FVector::Dist2D(D.Mount,Feet))/1150.f,0.f,1.f);
            if(W.LastPump>=0&&Blend>0.f)
            {
                const bool Speaking=S.Elapsed-W.CalledAt<FogWatch::CallSeconds||S.Elapsed-W.PreviewAt<FogWatch::PreviewSeconds;
                PlayStation(TEXT("sluice"),Blend*(Speaking?.065f:.24f),false);
            }
            W.LastPump=Cycle;
        }
    }
    if(!W.bCalled&&!Voyage->Ledger.HasNote(FogWatch::Site(S.MapId)))
    {
        const bool Inside=S.MapId?Feet.X>3120&&FVector::Dist2D(Feet,D.Mount)<1000.:
            (S.Elapsed>=W.SearchDue||FVector::Dist2D(Feet,D.Mount)<413.);
        // Browsing a crate no longer pauses the raid. Keep a one-shot radio call
        // queued until its listener is back in the field, even on a long search.
        if(Inside&&(!Local||Local->Page==EFogPage::Field)&&S.Elapsed-W.PreviewAt>FogWatch::PreviewSeconds)HearStation();
    }
    if(Player().Activity!=EFogActivity::Transcribe)
        MoveWatch(W.bCopied||Voyage->Ledger.HasNote(FogWatch::Site(S.MapId))?1.f:0.f);
}
