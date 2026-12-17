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
    const auto& D=FogWatch::Desk(S.MapId);
    auto* Ch=Player().Body.Get();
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
        if(!Voice){UGameplayStatics::PlaySound2D(this,Sound,Gain);return;}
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
    Me.ActivityLeft=Me.ActivityTime=S.MapId?1.32f:1.16f;
    Body->MulticastCollect();
    PlayStation(S.MapId?TEXT("rub"):TEXT("tune"),.34f,false);
    return true;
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
    const float Motion=FMath::SmoothStep(.24f,.83f,T);
    const float Stroke=S.MapId?FMath::Sin(T*PI*12.f):0.f;
    auto& Pose=Body->Pose;
    Pose.DeskReach=FMath::SmoothStep(.01f,.28f,T)*(1-FMath::SmoothStep(.81f,.99f,T));
    Pose.DeskTurn=S.MapId?Stroke*7:48.f*Motion;
    const auto Target=D.Dial()+D.Front()*(S.MapId?10.:14.)+
        FVector(Stroke*5.,0,S.MapId?-6.*Motion:-2.);
    Pose.DeskPalm=Body->GetActorQuat().UnrotateVector(Target-Body->FootPoint());
    if(Me.ActivityLeft>0)return;
    Me.ClearAction();S.Watch.bCopied=true;S.Watch.CopiedAt=S.Elapsed;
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
            if(W.LastPump>=0&&Blend>0.f)PlayStation(TEXT("sluice"),Blend*(S.Elapsed-W.CalledAt<5.5f?.065f:.24f),false);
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
    const bool Active=Player().Activity==EFogActivity::Transcribe;
    const float Progress=Active?1.f-Player().ActivityLeft/Player().ActivityTime:0.f;
    const float Amount=W.bCopied||Voyage->Ledger.HasNote(FogWatch::Site(S.MapId))?1.f:FMath::SmoothStep(.15f,.89f,Progress);
    if(WatchDial&&WatchMotion!=Amount)
    {
        if(S.MapId)WatchDial->SetWorldLocation(D.Dial()+FVector(3*Amount,0,-7*Amount));
        else WatchDial->SetWorldRotation(FRotator(0,D.Yaw,-113.*Amount));
        WatchMotion=Amount;
    }
}
