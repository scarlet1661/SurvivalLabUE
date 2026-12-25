#include "RidgeCharacter.h"
#include "FogBuddy.h"
#include "FogVisit.h"
#include "ClinicBody.h"
#include "RidgeController.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "FogRun.h"
#include "FogInjuryView.h"
#include "RidgeSession.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Engine/SkeletalMesh.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/CameraTypes.h"

ARidgeCharacter::ARidgeCharacter(const FObjectInitializer& O):
    Super(O.SetDefaultSubobjectClass<URidgeMotion>(ACharacter::CharacterMovementComponentName))
{
    PrimaryActorTick.bCanEverTick=true;
    bUseControllerRotationYaw=true;
    GetCapsuleComponent()->InitCapsuleSize(34,90);
    Buddy=CreateDefaultSubobject<UFogBuddy>(TEXT("CrewRescue"));
    Clinical=CreateDefaultSubobject<UClinicBody>(TEXT("TrainingMedical"));
    Vitals=CreateDefaultSubobject<URidgeVitals>(TEXT("Condition"));
    GetMesh()->SetRelativeLocation(FVector(0,0,-92));
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetGenerateOverlapEvents(false);
    GetMesh()->SetCastShadow(true);
    GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    bReplicates=true;
    SetNetUpdateFrequency(48);
    SetMinNetUpdateFrequency(18);
    GetCharacterMovement()->bOrientRotationToMovement=false;
}
void ARidgeCharacter::BindAppearance()
{
    auto* BodyMesh=GetMesh();
    // Training and expeditions use the same rig, finger shapes and bare head.
    // The rescue mannequin and the optional skin have their own mesh.
    if(!bMannequin&&!IsSilver())
    {
        if(!PatrolMesh)
            PatrolMesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Ridge/Trail/SK_PatrolBase.SK_PatrolBase"));
        if(ensure(PatrolMesh&&BodyAsset&&PatrolMesh->GetSkeleton()==BodyAsset->GetSkeleton()))
            BodyAsset=PatrolMesh;
    }
    IrisSurface=nullptr;WornMask=-2;
    BodyMesh->ClearMorphTargets();
    BodyMesh->EmptyOverrideMaterials();
    BodyMesh->SetSkeletalMesh(BodyAsset);
    BodyMesh->SetAnimInstanceClass(USilverMotion::StaticClass());
    if(IsSilver()&&!bMannequin&&GetNetMode()!=NM_DedicatedServer)
    {
        const int32 Slot=BodyMesh->GetMaterialIndex(TEXT("Iris"));
        if(Slot!=INDEX_NONE)IrisSurface=BodyMesh->CreateDynamicMaterialInstance(Slot);
    }
    UE_LOG(LogTemp,Display,TEXT("Ridge appearance %s"),*GetNameSafe(BodyAsset.Get()));
}
bool ARidgeCharacter::SetSilverLook(bool bEnable)
{
    if(bMannequin||GetNetMode()!=NM_Standalone||!BodyAsset)return false;
    if(IsSilver()==bEnable)return true;
    USkeletalMesh* Base=GetClass()->GetDefaultObject<ARidgeCharacter>()->BodyAsset;
    USkeletalMesh* Next=bEnable?SilverLook.LoadSynchronous():(PatrolMesh?PatrolMesh.Get():Base);
    if(!Base||!Next||Base->GetSkeleton()!=Next->GetSkeleton()||
       (bEnable&&(!Next->FindMorphTarget(TEXT("Blink"))||Next==Base)))
    {
        UE_LOG(LogTemp,Error,TEXT("Incompatible appearance %s for %s"),*GetNameSafe(Next),*GetName());
        return false;
    }
    BodyAsset=Next;
    if(HasActorBegunPlay())
    {
        BindAppearance();
        // The depot is paused. Evaluate the existing pose now so a reference
        // pose cannot remain on screen until a new level is opened.
        GetMesh()->TickAnimation(0.f,false);
        GetMesh()->RefreshBoneTransforms();
    }
    return true;
}
void ARidgeCharacter::BeginPlay()
{
    Super::BeginPlay();
    auto* M=GetCharacterMovement();
    M->JumpZVelocity=Spec.JumpVelocity;M->AirControl=Spec.AirControl;M->MaxStepHeight=Spec.StepHeight;
    M->SetWalkableFloorAngle(Spec.MaxSlope);M->MaxAcceleration=Spec.Acceleration;
    M->BrakingDecelerationWalking=Spec.Braking;M->GroundFriction=Spec.Friction;
    M->MaxWalkSpeed=Spec.Run;M->Mass=Spec.Mass;
    M->bUseSeparateBrakingFriction=true;M->BrakingFriction=1.6f;M->BrakingFrictionFactor=1;
    M->bRunPhysicsWithNoController=bMannequin;
    GetCapsuleComponent()->SetCapsuleSize(Spec.Radius,Spec.StandingHeight*.5f);
    if(BodyAsset)
    {
        // The wrist solver reads Pose in PreUpdate. It must see the same
        // movement frame as the eye, even when the actor pool reorders ticks.
        GetMesh()->AddTickPrerequisiteActor(this);
        BindAppearance();
        GetMesh()->SetRelativeLocation(FVector(0,0,-Spec.StandingHeight*.5f-2));
        GetMesh()->SetBoundsScale(2.1f);
        const auto& Ref=BodyAsset->GetRefSkeleton();
        const auto& P=Ref.GetRefBonePose();
        for(int32 I=0;I<P.Num();I++)
        {
            if(Ref.GetBoneName(I)==FName(TEXT("Head"))||I<2)
                UE_LOG(LogTemp,Display,TEXT("Ridge rig %s pos %s scl %s"),*Ref.GetBoneName(I).ToString(),*P[I].GetLocation().ToString(),*P[I].GetScale3D().ToString());
        }
        UE_LOG(LogTemp,Display,TEXT("Ridge mesh bones=%d morphs=%d materials=%d"),Ref.GetNum(),BodyAsset->GetMorphTargets().Num(),BodyAsset->GetMaterials().Num());
    }
    else UE_LOG(LogTemp,Error,TEXT("BodyAsset missing on %s"),*GetName());
    UpdateCapsule();
    if(bMannequin)
    {
        for(auto Name:{FName(TEXT("Zone_2")),FName(TEXT("Zone_5"))})
        {
            const int32 Slot=GetMesh()->GetMaterialIndex(Name);
            if(Slot<0)continue;
            auto* Light=GetMesh()->CreateDynamicMaterialInstance(Slot);
            if(Name==TEXT("Zone_2"))ArmIndicator=Light;else LegIndicator=Light;
        }
        RefreshIndicators();
    }
    IdleOffset=(bMannequin?2.4f:.4f);
    ResetCamera();
}
void ARidgeCharacter::RefreshIndicators()
{
    const auto& State=Vitals->Status;
    if(!bMannequin||State.Zones.Num()!=7)return;
    const int32 Mask=(State.Zones[2]<80?1:0)|(State.Zones[5]<80?2:0);
    if(Mask==LastDrillMask)return;
    const FLinearColor Open(.81f,.81f,.81f),Clear(.126f,.126f,.126f);
    if(ArmIndicator)ArmIndicator->SetVectorParameterValue(TEXT("Condition"),(Mask&1)?Open:Clear);
    if(LegIndicator)LegIndicator->SetVectorParameterValue(TEXT("Condition"),(Mask&2)?Open:Clear);
    LastDrillMask=Mask;
}
void ARidgeCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
    if(IsValid(AmbientLoop))AmbientLoop->Stop();
    Super::EndPlay(Reason);
}
void ARidgeCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARidgeCharacter,Stance);
    DOREPLIFETIME(ARidgeCharacter,Transit);
    DOREPLIFETIME(ARidgeCharacter,bMannequin);
    DOREPLIFETIME(ARidgeCharacter,Mirrored);
    DOREPLIFETIME(ARidgeCharacter,bQuickDrop);
    DOREPLIFETIME_CONDITION(ARidgeCharacter,bSprint,COND_SkipOwner);
    DOREPLIFETIME_CONDITION(ARidgeCharacter,bWalk,COND_SkipOwner);
    DOREPLIFETIME_CONDITION(ARidgeCharacter,Lean,COND_SkipOwner);
    DOREPLIFETIME_CONDITION(ARidgeCharacter,Reach,COND_SkipOwner);
    DOREPLIFETIME_CONDITION(ARidgeCharacter,bSlow,COND_SkipOwner);
}
ARidgePlayerState* ARidgeCharacter::Record()const{return GetPlayerState<ARidgePlayerState>();}
URidgePack* ARidgeCharacter::Pack()const
{
    if(TrialKit)return TrialKit.Get();
    return Record()?Record()->Pack.Get():nullptr;
}
ARidgeCharacter* ARidgeCharacter::Partner()const
{
    for(TActorIterator<ARidgeCharacter> It(GetWorld());It;++It)
        if(It->bMannequin)return *It;
    return nullptr;
}
ARidgeStation* ARidgeCharacter::Nearest(float Extra)const
{
    ARidgeStation* Pick=nullptr;
    float Best=1.e7f;
    const FVector P=FootPoint();
    for(TActorIterator<ARidgeStation> It(GetWorld());It;++It)
    {
        const FVector Q=It->GetActorLocation();
        const float Gap=FVector::Dist2D(Q,P);
        if(Gap<Best&&Gap<=It->Range+Extra&&FMath::Abs(Q.Z-P.Z)<76)
        {
            FHitResult Hit;
            if(GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,115),Q+FVector(0,0,115),ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(RidgeInteract),false,this))&&Hit.Distance<Gap-58)continue;
            Best=Gap;Pick=*It;
        }
    }
    return Pick;
}
void ARidgeCharacter::Say(const FString& Text)
{
    if(IsLocallyControlled())
    {
        if(auto* PC=Cast<ARidgeController>(GetController()))PC->Notice(Text);
    }else if(HasAuthority()&&GetController()) ClientNotice(Text);
}
void ARidgeCharacter::ClientNotice_Implementation(const FString& Text){Say(Text);}
void ARidgeCharacter::Cue(FName Name,float Gain,float Rate)const
{
    if(GetNetMode()==NM_DedicatedServer||bMannequin)return;
    USoundWave* Wave=Sounds.FindRef(Name);
    if(!Wave)return;
    const auto* PC=Cast<ARidgeController>(GetWorld()->GetFirstPlayerController());
    if(IsLocallyControlled()&&IsPlayerControlled())UGameplayStatics::PlaySound2D(this,Wave,Gain,Rate);
    else if(PC&&PC->Runner())
    {
        const float D=FVector::Distance(GetActorLocation(),PC->Runner()->GetActorLocation());
        if(D>=1600)return;
        const float Level=Gain*.6f*FMath::Square(1-D/1600);
        if(const auto* Run=PC->Fog();Run&&bFieldRunner)
            Run->RemoteCue(*this,*PC->Runner(),Wave,Level,Rate);
        else UGameplayStatics::PlaySoundAtLocation(this,Wave,GetActorLocation(),Level,Rate);
    }
}
void ARidgeCharacter::MulticastCollect_Implementation(ARidgeStation* UsedStation)
{
    LastInteract=Clock();Cue(TEXT("snap"),.24f);
    LastReader=IsValid(UsedStation)&&UsedStation->HasReader()?UsedStation:nullptr;
    if(IsValid(UsedStation))UsedStation->CollectVisual();
}
void ARidgeCharacter::UseLocal(){if(!Transit.IsBusy())ServerUse();}
void ARidgeCharacter::ServerUse_Implementation()
{
    if(UFogBuddy::Field(this))return;
    if(auto* Visit=UFogVisit::Get(GetWorld());Visit&&Visit->Together(GetWorld()))return;
    if(Clock()-LastUse<.24f||bMannequin||Transit.IsBusy())return;
    LastUse=Clock();
    if(auto* S=Nearest())
    {
        if(S->Activate(this))MulticastCollect(S);
    }else Say(TEXT("靠近设施后再互动"));
}
void ARidgeCharacter::ServerItem_Implementation(ERidgeItem I,bool Drop)
{
    if(UFogBuddy::Field(this))return;
    if(auto* Visit=UFogVisit::Get(GetWorld());Visit&&Visit->Together(GetWorld()))return;
    URidgePack* B=Pack();
    if(!B||!B->Pieces(I)||Transit.IsBusy()||bMannequin)return;
    if(Drop)
    {
        if(I==ERidgeItem::Relay){Say(TEXT("在起点归还记录"));return;}
        if(B->Change(I,-1))Say(TEXT("已放下   ")+URidgePack::Label(I));
    }
    else if(I==ERidgeItem::Canteen)
    {
        if(Vitals->Status.Hydration>99.5&&Vitals->Status.Stamina>99){Say(TEXT("当前无需补充水分"));return;}
        if(!B->Change(I,-1))return;
        Vitals->Status.Hydration=FMath::Min(100.f,Vitals->Status.Hydration+32);
        Vitals->Status.Stamina=FMath::Min(100.f,Vitals->Status.Stamina+40);Say(TEXT("已补充水分与体力"));
    }
    else if(I==ERidgeItem::Patch||I==ERidgeItem::Wrap)
    {
        auto* D=Partner();
        const ARidgeStation* S=Nearest();
        if(!D||!S||S->Kind!=ERidgeStation::Mannequin){Say(TEXT("请到训练人偶旁使用"));return;}
        if(!D->Vitals->Assist(I)){Say(TEXT("人偶状态良好，按 F 重新训练"));return;}
        verify(B->Change(I,-1));
        Record()->bServiced=D->Vitals->Status.bAssisted;
        Say(Record()->bServiced?TEXT("人偶训练完成"):TEXT("该部位已处理，可查看状态图"));
    }
    else if(I==ERidgeItem::Scanner){ServerCameraRig_Implementation(!B->bScanner);return;}
    else {Say(I==ERidgeItem::Weight?TEXT("负重训练中，到储物柜归还"):TEXT("请返回起点"));return;}
    MulticastCollect();Record()->ForceNetUpdate();
}
void ARidgeCharacter::ServerCameraRig_Implementation(bool Equip)
{
    if(UFogBuddy::Field(this))return;
    if(auto* Visit=UFogVisit::Get(GetWorld());Visit&&Visit->Together(GetWorld()))return;
    if(!Pack()||Transit.IsBusy())return;
    if(Equip&&!Pack()->Pieces(ERidgeItem::Scanner)){Say(TEXT("先领取训练包"));return;}
    if(Clinical->Operational()&&Clinical->Drive.Slot>=0)
    {
        Clinical->ReleaseTasks();
        Clinical->Drive.Slot=-1;
        Clinical->Drive.bAction=false;
        Clinical->Drive.Phase=-1.f;
        Clinical->Sim.S.bHolding=Clinical->Sim.S.bActing=false;
        Record()->Shelf->Kit.Slot=-1;Record()->Shelf->Changed();
    }
    Pack()->bScanner=Equip;
    Record()->ForceNetUpdate();MulticastCollect();
}
void ARidgeCharacter::ServerHand_Implementation()
{
    if(UFogBuddy::Field(this))return;
    if(auto* Visit=UFogVisit::Get(GetWorld());Visit&&Visit->Together(GetWorld()))return;
    if(!Pack()||Transit.IsClimb())return;
    Pack()->bLeftHand=!Pack()->bLeftHand;
    if(bFieldRunner)Cue(TEXT("fold1"),.18f);
    Say(Pack()->bLeftHand?TEXT("左手"):TEXT("右手"));
    Record()->ForceNetUpdate();
}
void ARidgeCharacter::ServerMirror_Implementation()
{
    if(UFogBuddy::Field(this))return;
    if(auto* Visit=UFogVisit::Get(GetWorld());Visit&&Visit->Together(GetWorld()))return;
    if(auto* D=Partner())
    {
        D->Mirrored=D->Mirrored==this?nullptr:this;D->ForceNetUpdate();
        Say(D->Mirrored?TEXT("人偶    镜像动作"):TEXT("人偶    独立训练"));
    }
}
void ARidgeCharacter::ServerResetLane_Implementation(int32 Lane)
{
    if(UFogBuddy::Field(this))return;
    if(auto* Visit=UFogVisit::Get(GetWorld());Visit&&Visit->Together(GetWorld()))return;
    if(Lane< -1||Lane>3||bMannequin||Transit.IsBusy()||Clock()-LastLaneReset<.23)return;
    FVector Dest(-845,0,93);FRotator Angle(0,0,0);
    if(Lane>=0)
    {
        ARidgeBarrier* Block=nullptr;
        for(TActorIterator<ARidgeBarrier> It(GetWorld());It;++It)if(It->Lane==Lane){Block=*It;break;}
        if(!Block)return;
        Dest=Block->GetActorLocation()-Block->GetActorForwardVector()*(Block->HalfSize.X+247.f);
        Dest.Z=93; Angle=Block->GetActorRotation();
    }
    if(GetWorld()->OverlapBlockingTestByChannel(Dest,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(Spec.Radius,Spec.StandingHeight*.5f),FCollisionQueryParams(SCENE_QUERY_STAT(ResetLane),false,this)))
    {Say(TEXT("入口被占用"));return;}
    LastLaneReset=Clock();
    GetCharacterMovement()->StopMovementImmediately();
    Transit=FRidgeTransit();Stance=ERidgeStance::Standing;OnRep_Stance();
    Lean=Reach=0;bSprint=false;
    SetActorLocationAndRotation(Dest,Angle,false,nullptr,ETeleportType::TeleportPhysics);
    if(GetController()){GetController()->SetControlRotation(Angle);GetController()->ClientSetRotation(Angle,true);}
    ResetCamera();
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    if(auto* R=Record())
    {
        // A lane shortcut is a practice reset, never a shortcut to a timed return.
        if(R->Pack->Pieces(ERidgeItem::Relay))R->Pack->Change(ERidgeItem::Relay,-1);
        R->LaneBits=0;R->StartTimeSeconds=0;R->ForceNetUpdate();
    }
    ForceNetUpdate();
    Say(Lane<0?TEXT("返回起点    已重置计时"):FString::Printf(TEXT("第 0%d 道    按住 W 和空格"),Lane+1));
}
void ARidgeCharacter::ResetCamera()
{
    PrevFeet=FootPoint();PrevGroundVelocity=FVector::ZeroVector;PrevYaw=GetActorRotation().Yaw;TurnOffset=FreeYaw=FreePitch=0;Recoil={};
    EyeHeightOffset=0;CameraZ=158;LastCam=FVector::ZeroVector;Pose=FRidgePose();
    bInitialPose=true;LastSpeed=0;
}
void ARidgeCharacter::RefreshShadowPose()
{
    using namespace FogStore;
    // The camera rig folds its head out of view. The local player's shadow
    // samples the same pose without that camera-only scale, including when
    // the camera moves over the shoulder. Other actors already have full heads.
    auto* Body=GetMesh();
    const bool Active=Body&&BodyAsset&&View==ERidgeCamera::Eye&&!bMannequin&&!IsHidden()&&
        IsLocallyControlled()&&IsPlayerControlled()&&!bFitting;
    if(!Active&&!ShadowBody)return;
    if(!Active)
    {
        for(auto& Part:ShadowHeadgear)if(Part)Part->DestroyComponent();
        ShadowHeadgear.Reset();
        ShadowBody->DestroyComponent();ShadowBody=nullptr;
        if(Body)Body->SetCastShadow(true);
        for(int Slot=Helmet;Slot<=Mask;++Slot)
            if(Wearables.IsValidIndex(Slot)&&Wearables[Slot])Wearables[Slot]->SetCastShadow(true);
        return;
    }
    auto Occluder=[this](USceneComponent* Parent,USkeletalMesh* Geometry)
    {
        auto* Part=NewObject<USkeletalMeshComponent>(this);
        Part->SetupAttachment(Parent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetSkeletalMesh(Geometry);
        Part->SetCastShadow(true);
        Part->SetCastHiddenShadow(true);
        Part->SetHiddenInGame(true);
        Part->SetVisibleInRayTracing(false);
        return Part;
    };
    if(!ShadowBody)
    {
        ShadowBody=Occluder(Body,BodyAsset);
        ShadowBody->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        ShadowBody->SetAnimInstanceClass(USilverMotion::StaticClass());
        ShadowBody->AddTickPrerequisiteActor(this);
        ShadowBody->RegisterComponent();
        ShadowHeadgear.SetNum(Mask-Helmet+1);
    }
    else if(ShadowBody->GetSkeletalMeshAsset()!=BodyAsset)ShadowBody->SetSkeletalMesh(BodyAsset);
    if(Body->CastShadow)Body->SetCastShadow(false);
    for(int Slot=Helmet;Slot<=Mask;++Slot)
    {
        auto& Part=ShadowHeadgear[Slot-Helmet];
        auto* Hat=Wearables.IsValidIndex(Slot)?Wearables[Slot].Get():nullptr;
        auto* Shape=Hat?Hat->GetSkeletalMeshAsset():nullptr;
        if(!Shape)
        {
            if(Part){Part->DestroyComponent();Part=nullptr;}
            continue;
        }
        if(!Part)
        {
            Part=Occluder(ShadowBody,Shape);
            Part->SetLeaderPoseComponent(ShadowBody);
            Part->RegisterComponent();
        }
        else if(Part->GetSkeletalMeshAsset()!=Shape)
        {
            Part->SetSkeletalMesh(Shape);
            Part->SetLeaderPoseComponent(ShadowBody,true);
        }
        if(Hat->CastShadow)Hat->SetCastShadow(false);
    }
}

void ARidgeCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    if(ShotFrame!=GFrameCounter)Recoil.Tick(Dt);
    UpdateFlame();
    AdvanceAction(Dt);
    Clinical->Update(*this,Dt);
    if(HasAuthority()&&!bMannequin)
    {
        const float Effort=Transit.IsClimb()?1.15f:GetVelocity().Size2D()>304?1.f:0.f;
        Vitals->Exercise(Effort*ExertionScale,Dt);
        if(ARidgePlayerState* R=Record();R&&R->StartTimeSeconds<=0&&GetVelocity().Size2D()>12)R->StartTimeSeconds=Clock();
    }
    if(IsLocallyControlled()&&bHoldingSpace&&(!bConsumedSpace||bFollowJumpGrip)&&!Transit.IsBusy())
    {
        HeldFor+=Dt;
        // A short press between two low steps can start just outside the
        // next safe takeoff. Recheck while held, without waiting out the
        // climb gesture or buffering a flat jump through landing recovery.
        if(bFollowJumpGrip&&!bConsumedSpace&&HeldFor<=.14f)
        {
            FRidgeTransit Step;
            if(ProbeLedge(Step)==ERidgeApproach::Jump)
            {
                StartOrdinaryJump();
                bFollowJumpGrip=false;bConsumedSpace=true;
            }
        }
        else if(HeldFor>(bGrabInFlight?.044f:.14f)&&Clock()-LastRequest>.054f)
        {
            FRidgeTransit Test;
            LastRequest=Clock();
            // W + hold may start before the hand reaches a wall. Only the
            // grip can follow a flat takeoff, never another jump on landing.
            if(bFollowJumpGrip&&HeldFor>(bConsumedSpace?1.75f:.24f))
            {
                bFollowJumpGrip=false;bConsumedSpace=true;
            }
            else if(!bFollowJumpGrip&&bGrabInFlight!=GetCharacterMovement()->IsFalling())bConsumedSpace=true;
            else
            {
                const auto Action=ProbeLedge(Test);
                if(Action==ERidgeApproach::Jump&&!bConsumedSpace)
                {
                    StartOrdinaryJump();
                    bFollowJumpGrip=false;
                }
                else if(Action==ERidgeApproach::Grip&&(!bFollowJumpGrip||!LaunchFloor.IsSet()||
                    Test.Lip.Z-LaunchFloor.GetValue()<=Spec.MaxClimb))
                {
                    if(HasAuthority()){Transit=Test;OnRep_Transit();ForceNetUpdate();}
                    else ServerTraverse();
                }
            }
        }
    }
    if(GetNetMode()!=NM_DedicatedServer||(Clinical->Operational()&&(bMannequin||Clinical->Drive.Slot>=0)))UpdatePose(Dt);
    if(GetNetMode()!=NM_DedicatedServer)
    {
        RefreshShadowPose();
        if(bMannequin)RefreshIndicators();
        const auto* Listener=Cast<ARidgeController>(Controller);
        const bool OwnAmbience=bFieldRunner||(Listener&&Listener->Quarters&&Listener->Quarters->Inside());
        if(OwnAmbience&&bCueBed)
        {
            if(IsValid(AmbientLoop))AmbientLoop->Stop();
            AmbientLoop=nullptr;bCueBed=false;
        }
        if(!OwnAmbience&&IsLocallyControlled()&&IsPlayerControlled()&&!bCueBed&&!bMannequin)
        {
            bCueBed=true;
            if(auto* Bed=Sounds.FindRef(TEXT("canopy")).Get())AmbientLoop=UGameplayStatics::SpawnSound2D(this,Bed,.038f,.96f,0,nullptr,false,true);
        }
    }
}
void ARidgeCharacter::Landed(const FHitResult& Hit)
{
    if(GetVelocity().Z< -135)
    {
        LastLand=Clock();
        Cue(TEXT("thud"),.17f,.88f);
        Cue(StepSound(Hit.ImpactPoint,++Sole,Hit.GetActor()),.20f,.92f);
    }
    if(HasAuthority()&&GetVelocity().Z< -440.)
        if(auto* Match=UFogBuddy::Field(this);Match&&Match->R().Runners.IsValidIndex(Buddy->Mark.Id))
        {
            auto& W=Match->R().Runners[Buddy->Mark.Id];
            if(W.Body.Get()==this&&W.IsActive()&&!W.Condition.Sim.S.bCarried)
            {
                const double Drop=FMath::Square(GetVelocity().Z)/(200.*FMath::Max(1.,-double(GetWorld()->GetGravityZ())));
                W.Condition.Sim.Land(Drop);
                if(Drop>3.5&&W.Condition.Sim.S.Alive())
                    W.Condition.Hit(FFogBodyState::ShinL,FMath::Clamp(FMath::RoundToInt((Drop-3.)*9.),5,36),true);
                W.Link=float(W.Condition.Sim.S.HP);
                W.Condition.Project();
            }
        }
    Super::Landed(Hit);
    if(!bFieldRunner)Clinical->TouchDown(FootPoint().Z);
}
float ARidgeCharacter::BodyTurnSpeed()const
{
    if(Stance==ERidgeStance::Prone)return 112.f;
    if(Stance==ERidgeStance::Low)return 205.f;
    return GetVelocity().Size2D()>145.f?330.f:273.f;
}
void ARidgeCharacter::TurnHead(float YawDelta,float PitchDelta)
{
    // The stop belongs to the neck. Never pass overflow to body rotation.
    FreeYaw=FMath::Clamp(FreeYaw+YawDelta,-HeadTurn,HeadTurn);
    const float Pitch=float(GetControlRotation().GetNormalized().Pitch);
    FreePitch=FMath::Clamp(FMath::Clamp(FreePitch+PitchDelta,-GlanceDown,GlanceUp),-76.f-Pitch,79.f-Pitch);
}
FVector ARidgeCharacter::SightDrift()const
{
    // The actor, optic and focus ray breathe together. Sample the existing
    // pose clock without accumulating rotations on the player's input.
    if(!bFieldRunner||bRangeSafe||bFitting||bFreeLook||Pose.Focus<=.22f)return FVector::ZeroVector;
    const float Hold=FMath::SmoothStep(.22f,.96f,Pose.Focus)*(1.f-Pose.Crowded)*(1.f-Pose.ReloadWeight());
    const float Brace=1.f-.21f*Pose.Crouch-.40f*Pose.Prone;
    const float EffortScale=1.f+.58f*Pose.Stride+1.42f*FieldFatigue+1.65f*Pose.Single;
    const float Arc=(.054f+.163f*(1.f-FieldSteadiness))*Hold*Brace*EffortScale;
    const float T=Pose.IdleTime;
    return FVector(.79f*FMath::Sin(T*1.72f)+.21f*FMath::Sin(T*4.12f+.4f),
        .57f*FMath::Cos(T*1.34f)+.19f*FMath::Sin(T*3.23f),.22f*FMath::Sin(T*1.15f))*Arc;
}

void ARidgeCharacter::SeatShot()
{
    // Fire from the sight the player saw. Settle the previous springs once
    // before adding the new impulse, but show their sampled offsets through
    // the flash. Mouse motion and the stock animation are never frozen.
    if(ShotFrame==GFrameCounter)return;
    ShotFrame=GFrameCounter;
    ShotKick=Recoil.Sights();
    ShotView=Recoil.View(Pose.Focus*(1.f-Pose.Single));
    Recoil.Tick(GetWorld()->GetDeltaSeconds());
}

FRotator ARidgeCharacter::WeaponHeading()const
{
    FRotator H=GetControlRotation().GetNormalized();
    const FVector Kick=(ShotFrame==GFrameCounter?ShotKick:Recoil.Sights())+SightDrift();
    const float Tracking=bFieldRunner?FMath::SmoothStep(.02f,.98f,Pose.Single):0.f;
    H.Yaw+=FreeYaw*Tracking+Kick.Y;
    H.Pitch=FMath::Clamp(H.Pitch+FreePitch*Tracking+Kick.X,-76.,79.);
    H.Roll=Kick.Z;
    return H;
}
FRotator ARidgeCharacter::AimHeading()const
{
    FRotator H=GetControlRotation().GetNormalized();
    const float Follow=bFreeLook?0.f:1.f;
    const auto ViewKick=ShotFrame==GFrameCounter?ShotView:Recoil.View(Pose.Focus*(1.f-Pose.Single));
    const FVector Kick=(ViewKick+SightDrift())*Follow;
    H.Yaw+=FreeYaw+Kick.Y;
    H.Pitch=FMath::Clamp(H.Pitch+FreePitch+Kick.X,-76.,79.);
    H.Roll=Kick.Z;
    return H;
}
namespace
{
    // Fixed marks in the open aisle, clear of the bunk and both locker banks.
    const FVector DepotFloor(-108,-12,0);
    const FVector DepotCamera(232,79,119);
}

void ARidgeCharacter::PositionDepotFigure()
{
    const auto* PC=Cast<ARidgeController>(Controller);
    auto* Body=GetMesh();
    if(!Body)return;
    if(!PC||PC->Page!=EFogPage::Depot||bFieldRunner||bMannequin)
    {
        if(DepotMeshHome)
        {
            Body->SetRelativeTransform(*DepotMeshHome,false,nullptr,ETeleportType::TeleportPhysics);
            DepotMeshHome.Reset();
        }
        return;
    }
    // Only the displayed mesh moves. Never teleport the collision capsule, the
    // movement base, or the controller when entering the menu at a cupboard.
    const bool Entering=!DepotMeshHome;
    if(Entering)DepotMeshHome=Body->GetRelativeTransform();
    const bool Aboard=PC->Quarters&&PC->Quarters->Inside();
    const auto Mark=Aboard?PC->Quarters->GetActorLocation()+DepotFloor:FootPoint();
    const auto Heading=Aboard?0.:GetActorRotation().Yaw;
    // Keep the pointer's destination, including through the rear seam. Bound
    // just the display, independent of a frozen world's zero game delta.
    const double Target=FRotator::NormalizeAxis(Heading-PC->FitYaw);
    const double Current=(Body->GetComponentQuat()*DepotMeshHome->GetRotation().Inverse()).Rotator().Yaw;
    const double Travel=450.*FMath::Clamp(FApp::GetDeltaTime(),0.,.05);
    const double Yaw=Entering?Target:Current+FMath::Clamp(FMath::FindDeltaAngleDegrees(Current,Target),-Travel,Travel);
    const FQuat Turn=FRotator(0,Yaw,0).Quaternion();
    Body->SetWorldLocationAndRotation(Mark,Turn*DepotMeshHome->GetRotation(),false,nullptr,ETeleportType::TeleportPhysics);
    if(Entering)
    {
        StandYaw=Body->GetComponentRotation().Yaw;
        StandTwist=0;
        for(int I=0;I<2;++I)
        {
            FitFeet[I]=FFootContact{};
            FitFeet[I].World=Body->GetComponentQuat().RotateVector(FVector(0,I?12.4:-12.4,6.62));
            FitFeet[I].Heading=StandYaw;
        }
    }
}

namespace
{
    // The thin sign and lamp above a reader sit above the physical cabinet.
    // Reframe gradually across their silhouette, leaving collision and aim alone.
    void ClearStationCanopy(UWorld* World,FVector& Target,FVector& Eye,FRotator& Boom)
    {
        const FVector Ray=Eye-Target;
        const double Span=Ray.Size2D();
        if(Span<80.)return;
        const FVector Outward=Ray.GetSafeNormal2D();
        const FVector Across=FVector::CrossProduct(FVector::UpVector,Outward);
        double Raise=0.;
        for(TActorIterator<ARidgeStation> It(World);It;++It)
        {
            if(!It->HasReader())continue;
            const FVector Cap=It->GetActorTransform().TransformPosition(FVector(15.,0.,160.53))-Target;
            const double Along=FVector::DotProduct(Cap,Outward);
            if(Along<=0.||Along>=Span+68.)continue;
            const double Side=FMath::Abs(FVector::DotProduct(Cap,Across));
            if(Side>127.)continue;
            const double Mask=(1.-FMath::SmoothStep(58.,127.,Side))*FMath::SmoothStep(0.,46.,Along)*
                (1.-FMath::SmoothStep(Span,Span+68.,Along));
            const double Lift=Cap.Z+19.-Ray.Z*FMath::Clamp((Along-12.)/Span,0.,1.);
            Raise=FMath::Max(Raise,FMath::Min(Lift,80.)*Mask);
        }
        if(Raise>0.)
        {
            Target.Z+=Raise*.57;
            Eye.Z+=Raise*2.4;
            Boom.Pitch=-FMath::RadiansToDegrees(FMath::Atan2(Eye.Z-Target.Z,Span));
        }
    }
}

void ARidgeCharacter::CalcCamera(float Dt,FMinimalViewInfo& Out)
{
    // The camera manager normally gives us a fresh view. Reused views (e.g.
    // switching to a menu, a different body or the loss camera) must release
    // the clinical pass too. Leave the level's own lens settings in control.
    auto& Prior=Out.PostProcessSettings;
    if(Prior.bOverride_DepthOfFieldFocalDistance||Prior.bOverride_DepthOfFieldFstop||
        Prior.bOverride_DepthOfFieldDepthBlurAmount||Prior.bOverride_DepthOfFieldDepthBlurRadius||Prior.bOverride_ColorGain)
    {
        static const FPostProcessSettings DefaultLens;
        Prior.bOverride_DepthOfFieldFocalDistance=false;Prior.DepthOfFieldFocalDistance=DefaultLens.DepthOfFieldFocalDistance;
        Prior.bOverride_DepthOfFieldFstop=false;Prior.DepthOfFieldFstop=DefaultLens.DepthOfFieldFstop;
        Prior.bOverride_DepthOfFieldDepthBlurRadius=false;Prior.DepthOfFieldDepthBlurRadius=DefaultLens.DepthOfFieldDepthBlurRadius;
        Prior.bOverride_DepthOfFieldDepthBlurAmount=false;Prior.DepthOfFieldDepthBlurAmount=DefaultLens.DepthOfFieldDepthBlurAmount;
        Prior.bOverride_ColorGain=false;Prior.ColorGain=DefaultLens.ColorGain;
    }
    const auto Right=GetActorRightVector();
    const auto Front=GetActorForwardVector();
    const auto Heading=AimHeading();
    const FVector Feet=FootPoint();
    const float H=CameraZ;
    const FVector Anchor=Feet+FVector::UpVector*(H*.70f+1)+Right*(Pose.Reach*47+Pose.Lean*9);
    const float Zoom=bClose?1.f:0.f;
    const auto* OwnerPC=Cast<ARidgeController>(Controller);
    if(OwnerPC&&(OwnerPC->Page==EFogPage::Resolve||GetNetMode()!=NM_Standalone))
        if(const auto* Run=GetNetMode()==NM_Standalone?OwnerPC->Fog():UFogBuddy::Field(this);Run&&Run->RideCamera(Out))
        {
            LastCam=Out.Location;LastHeading=Out.Rotation;return;
        }
    if(OwnerPC&&OwnerPC->Page==EFogPage::Resolve)
        if(const auto* Run=OwnerPC->Fog();Run&&Run->LossAge>=0.f)
        {
            Run->LossCamera(Out);LastCam=Out.Location;LastHeading=Out.Rotation;return;
        }
    const float Framing=View==ERidgeCamera::Eye?(bClose?62.f:80.f):View==ERidgeCamera::Front?(bClose?34.f:54.f):(bClose?59.f:80.f);
    Out.FOV=OwnerPC&&OwnerPC->Page==EFogPage::Field?OwnerPC->LensDegrees(Framing):Framing;
    Out.bConstrainAspectRatio=false;
    FVector Eye;
    if((bFieldRunner||(Clinical->Operational()&&Clinical->Drive.Slot>=0&&View==ERidgeCamera::Eye&&!bFitting))&&IsLocallyControlled()&&IsPlayerControlled())
    {
        View=ERidgeCamera::Eye;
        FieldCamera(Dt,Out);
    }
    else if(OwnerPC&&OwnerPC->Page==EFogPage::Depot&&OwnerPC->Quarters&&OwnerPC->Quarters->Inside())
    {
        const auto Origin=OwnerPC->Quarters->GetActorLocation();
        const FVector Focus=Origin+DepotFloor+FVector(0,0,91);
        Out.Location=Origin+DepotCamera;
        Out.Rotation=(Focus-Out.Location).Rotation();
        int32 Width=0,Height=0;
        OwnerPC->GetViewportSize(Width,Height);
        const float Aspect=Height>0?float(Width)/Height:16.f/9.f;
        // Compose against the same 1366 x 768 safe frame as the two HUD
        // columns, independent of the local player's field camera setting.
        Out.AspectRatioAxisConstraint=AspectRatio_MaintainXFOV;
        const double HalfWidth=128.*FMath::Max(1366.f/768.f,Aspect);
        Out.FOV=FMath::RadiansToDegrees(2.*FMath::Atan(HalfWidth/FVector::Dist(Focus,Out.Location)));
    }
    else if(View==ERidgeCamera::Eye)
    {
        Eye=FieldEye();
        Out.Location=Eye;Out.Rotation=Heading;Out.Rotation.Roll=Pose.Lean*7;
    }
    else
    {
        FRotator Boom=Heading;
        FVector Target=Anchor;
        if(View==ERidgeCamera::Front)
        {
            Target=Feet+FVector::UpVector*(FMath::Lerp(94.f,149.f,Zoom)-Pose.Crouch*(27+Zoom*21)-Pose.Prone*(62+Zoom*51))+Right*(Pose.Reach*49+Pose.Lean*10);
            Boom.Yaw+=180;Boom.Pitch=FMath::Clamp(Heading.Pitch*.48-5.,-50.,17.);
            Eye=Target-Boom.Vector()*FMath::Lerp(338.f,147.f,Zoom);
            if(const auto* PC=Cast<ARidgeController>(Controller);PC&&(PC->Page==EFogPage::Depot||PC->Page==EFogPage::Loadout))
            {
                // A longer lens in the depot avoids exaggerating the head. Keep the
                // same live character, world pose and collision sweep as the court.
                Target=Feet+FVector::UpVector*(96.f-Pose.Crouch*27-Pose.Prone*62);
                const bool Inspect=PC->Page==EFogPage::Loadout;
                const bool Close=Inspect&&PC->bInspectFit;
                const int Slot=FMath::Clamp(PC->Choice,0,7);
                const bool Head=Slot>=4&&Slot<=6;
                if(Close)Target.Z=Feet.Z+(Head?158.f:Slot==7?98.f:119.f)-Pose.Crouch*27-Pose.Prone*62;
                const float Yaw=Inspect?PC->FitYaw+15.f:15.f;
                Eye=Target+Front.RotateAngleAxis(Yaw,FVector::UpVector)*(Close?(Head?153.f:260.f):467.f)+FVector::UpVector*(Close?9.f:31.f);
                int32 Width=0,Height=0;
                PC->GetViewportSize(Width,Height);
                // UE's default horizontal FOV cuts off the boots on wide screens.
                const float Ratio=Height?float(Width)/Height:16.f/9.f;
                Out.FOV=FMath::RadiansToDegrees(2.f*FMath::Atan(FMath::Tan(FMath::DegreesToRadians(21.5f))*FMath::Max(1.f,Ratio*9/16)));
            }
        }
        else
        {
            Boom.Pitch=FMath::Clamp(Heading.Pitch-8.,-68.,38.);
            Eye=Target-Boom.Vector()*(bClose?232:353)+Right*(bClose?54:35);
            if(!bFieldRunner&&!bFitting&&GetWorld()->GetMapName().EndsWith(TEXT("Ridge06")))
                ClearStationCanopy(GetWorld(),Target,Eye,Boom);
        }
        FHitResult Hit;
        if(GetWorld()->SweepSingleByChannel(Hit,Target,Eye,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(11),FCollisionQueryParams(SCENE_QUERY_STAT(RidgeCamera),false,this)))
            Eye=Hit.Location;
        Out.Location=Eye;Out.Rotation=View==ERidgeCamera::Front?(Target-Eye).Rotation():Boom;
    }
    // Match the dry concrete and overcast steel tones across all three lenses.
    auto& Grade=Out.PostProcessSettings;
    Out.PostProcessBlendWeight=1.f;
    Grade.bOverride_ColorSaturation=true;
    const float Interior=OwnerPC&&OwnerPC->Quarters&&!bFitting&&!bFieldRunner?OwnerPC->Quarters->Shelter():0.f;
    Grade.ColorSaturation=FVector4(1.f,.98f,.95f,FMath::Lerp(.64f,.93f,Interior));
    Grade.bOverride_ColorContrast=true;
    Grade.ColorContrast=FVector4(1.f,1.f,1.f,1.037f);
    // The player camera owns these passes. Inventory thumbnails have no
    // history; using screen rays there would make identical cards disagree.
    // SM5 uses world-radius occlusion and the physical lamps for diffuse light.
    // Only smooth patches return screen reflections. Both respect the tier.
    Grade.bOverride_ReflectionMethod=true;
    Grade.ReflectionMethod=EReflectionMethod::ScreenSpace;
    Grade.bOverride_ScreenSpaceReflectionMaxRoughness=true;Grade.ScreenSpaceReflectionMaxRoughness=.51f;
    Grade.bOverride_ScreenSpaceReflectionQuality=true;Grade.ScreenSpaceReflectionQuality=78.f;
    Grade.bOverride_ScreenSpaceReflectionIntensity=true;Grade.ScreenSpaceReflectionIntensity=71.f;
    Grade.bOverride_AmbientOcclusionIntensity=true;Grade.AmbientOcclusionIntensity=.74f;
    Grade.bOverride_AmbientOcclusionRadiusInWS=true;Grade.AmbientOcclusionRadiusInWS=true;
    Grade.bOverride_AmbientOcclusionRadius=true;Grade.AmbientOcclusionRadius=36.f;
    Grade.bOverride_AmbientOcclusionBias=true;Grade.AmbientOcclusionBias=1.62f;
    Grade.bOverride_AmbientOcclusionQuality=true;Grade.AmbientOcclusionQuality=81.f;
    Grade.bOverride_BloomIntensity=true;Grade.BloomIntensity=.13f;
    Grade.bOverride_VignetteIntensity=true;Grade.VignetteIntensity=.22f;
    if(bFieldRunner&&!bFitting&&OwnerPC&&OwnerPC->LiveExpedition())
    {
        const auto ViewState=FFogInjuryView::Local(OwnerPC->Fog());
        Grade.ColorSaturation.W-=.37f*ViewState.Strain+.085f*ViewState.Impact;
        Grade.VignetteIntensity+=.29f*ViewState.Strain+.055f*ViewState.Impact;
    }
    if(!bFitting&&Clinical->Drive.bReady&&OwnerPC&&OwnerPC->Page==EFogPage::Field&&!OwnerPC->bBag)
    {
        const auto& Effects=Clinical->Drive;
        const auto& Exam=Clinical->Exam;
        if(!bFieldRunner&&!Exam.bUnknown&&Exam.Ready())
            Grade.VignetteIntensity+=.55f*FMath::Clamp(float(1.-Exam.HP/100.),0.f,1.f);
        const float Blur=Effects.Blur+FMath::Min(Effects.Dazzle*3.f,4.f);
        if(Blur>.035f)
        {
            Grade.bOverride_DepthOfFieldFocalDistance=true;Grade.DepthOfFieldFocalDistance=
                bFieldRunner?FMath::Lerp(85.f,9.f,FMath::SmoothStep(.035f,.6f,Blur)):9.f;
            Grade.bOverride_DepthOfFieldFstop=true;Grade.DepthOfFieldFstop=FMath::Clamp(19.f/Blur,.8f,64.f);
            Grade.bOverride_DepthOfFieldDepthBlurRadius=true;Grade.DepthOfFieldDepthBlurRadius=Blur*2.f;
            Grade.bOverride_DepthOfFieldDepthBlurAmount=true;Grade.DepthOfFieldDepthBlurAmount=.00035f;
        }
        if(Effects.Darkness>0.f)
        {
            Grade.bOverride_ColorGain=true;
            Grade.ColorGain=FVector4(1,1,1,1.-Effects.Darkness);
        }
    }
    if(OwnerPC&&OwnerPC->Quarters&&OwnerPC->Page==EFogPage::Field)
        OwnerPC->Quarters->Porthole(Out);
    UpdateGlass(Out.Location);
    LastCam=Out.Location;LastHeading=Out.Rotation;
}
