#include "FogRun.h"
#include "FogBuddy.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkinnedAsset.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PhysicsEngine/BodyInstance.h"

namespace Haul
{
    constexpr double Reach=173.;
    const FVector Half=AFogPoint::CaseHalf();

    USkinnedMeshComponent* Body(AFogPoint* Site)
    {
        if(Site->Rest)return Site->Rest.Get();
        return Site->Falling.Get();
    }

    // The narrow sides of field_case have real tube handles, the long
    // sides have a raised lip. Do not select the invisible centre of the lid.
    static const FVector Anchors[]={{-34,0,30},{34,0,30},{0,-46,49},{0,46,49}};
    const FName Bones[]={
        TEXT("Chest"),TEXT("Pelvis"),TEXT("Forearm_L"),TEXT("Forearm_R"),
        TEXT("Hand_L"),TEXT("Hand_R"),TEXT("Foot_L"),TEXT("Foot_R")
    };

    bool Surface(AFogPoint* Site,const FVector& Near,FHitResult& Floor)
    {
        FCollisionQueryParams Q(SCENE_QUERY_STAT(HaulFloor),false,Site);
        if(auto* Wall=Site->CaseWall.Get())Q.AddIgnoredActor(Wall);
        return Site->GetWorld()->LineTraceSingleByObjectType(Floor,Near+FVector(0,0,19),Near-FVector(0,0,31),
            FCollisionObjectQueryParams(ECC_WorldStatic),Q)&&Floor.ImpactNormal.Z>.79;
    }

}

bool AFogPoint::TowStep(FFogCache& Cache,FVector Delta)
{
        using namespace Haul;
        auto* Site=this;
        const auto Old=Site->GetActorLocation();
        FHitResult Floor;
        if(!Surface(Site,Old+Delta,Floor))return false;
        const auto Up=Floor.ImpactNormal;
        auto Next=Floor.ImpactPoint;
        const auto Rotation=FRotationMatrix::MakeFromZX(Up,Site->GetActorForwardVector()).ToQuat();
        // Sample the whole footprint. Stop before crossing an unsupported
        // edge or tall riser and lift over small seams without sinking a corner.
        double Rise=0;
        const auto Box=ShellHalf();
        for(const double X:{4.-Box.X,Box.X-4.})for(const double Y:{4.-Box.Y,Box.Y-4.})
        {
            const FVector Foot=Next+Rotation.RotateVector(FVector(X,Y,0));
            FHitResult Under;
            if(!Surface(Site,Foot,Under))return false;
            const double Difference=Under.ImpactPoint.Z-Foot.Z;
            if(Difference>16.||Difference< -20.)return false;
            Rise=FMath::Max(Rise,Difference);
        }
        Next.Z+=Rise;
        if(FMath::Abs(Next.Z-Old.Z)>18.)return false;
        const auto End=Next+Up*Box.Z;
        auto Begin=Old+Site->GetActorUpVector()*Box.Z;
        // Sweep horizontally from the higher base, then check the entire
        // destination. Keep pawns (including the puller) and walls solid.
        if(Up.Z>.999&&Site->GetActorUpVector().Z>.999)Begin.Z=End.Z;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(HaulClearance),false,Site);
        Q.AddIgnoredActor(Site->CaseWall.Get());
        const auto Shape=FCollisionShape::MakeBox(Box-FVector(.65,.65,1.35));
        auto* World=Site->GetWorld();
        if(World->SweepTestByChannel(Begin,End,Rotation,ECC_Pawn,Shape,Q)||
            World->OverlapBlockingTestByChannel(End,Rotation,ECC_Pawn,Shape,Q))return false;
        return Site->MoveCase(Cache,Next,Rotation);
}

bool AFogPoint::FindCaseWall(const FFogCache& C)
{
    if(CaseWall.IsValid())return true;
    if(C.FallenId>=0||(C.Serial>=Fog::FirstDrop&&!C.bSupply))return false;
    if(C.bSupply)
    {
        auto* Solid=GetWorld()->SpawnActorDeferred<ARidgeBarrier>(ARidgeBarrier::StaticClass(),
            FTransform(GetActorLocation()+FVector(0,0,33)),this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!Solid)return false;
        Solid->HalfSize=Haul::Half;
        Solid->FinishSpawning(FTransform(GetActorLocation()+FVector(0,0,33)));
        CaseWall=Solid;
    }
    else
    {
        // Both field maps author the shell and its static blocker separately.
        // Match by centre AND all three dimensions before either one moves.
        for(TActorIterator<ARidgeBarrier> It(GetWorld());It;++It)
            if(It->Shape->Bounds.Origin.Equals(GetActorLocation()+FVector(0,0,33),1.1)&&
                It->Shape->Bounds.BoxExtent.Equals(Haul::Half,1.1))
            {
                if(CaseWall.IsValid()){CaseWall.Reset();return false;}
                CaseWall=*It;
            }
    }
    if(!CaseWall.IsValid())return false;
    CaseWall->Shape->SetMobility(EComponentMobility::Movable);
    return true;
}

bool AFogPoint::MoveCase(FFogCache& C,FVector At,FQuat Rotation)
{
    if(!FindCaseWall(C))return false;
    const auto WallCentre=At+Rotation.RotateVector(FVector(0,0,ShellHalf().Z));
    auto* Wall=CaseWall.Get();
    const auto Previous=Wall->GetActorTransform();
    Wall->SetActorLocationAndRotation(WallCentre,Rotation,false,nullptr,ETeleportType::TeleportPhysics);
    if(!Wall->GetActorLocation().Equals(WallCentre,.1))return false;
    SetActorLocationAndRotation(At,Rotation,false,nullptr,ETeleportType::TeleportPhysics);
    if(!GetActorLocation().Equals(At,.1))
    {
        Wall->SetActorTransform(Previous,false,nullptr,ETeleportType::TeleportPhysics);
        return false;
    }
    C.bRelocated=true;
    C.Position=GetActorLocation();
    C.CaseRotation=GetActorQuat();
    return true;
}

int32 AFogRun::FindGrip(FVector& At,FName& Bone,int32 RunnerId)const
{
    Bone=NAME_None;
    if(!bReady||Sighting()||R().bEnded||!R().Runners.IsValidIndex(RunnerId)||!R().Runners[RunnerId].IsActive()||!Local)return INDEX_NONE;
    auto* Ch=R().Runners[RunnerId].Body.Get();
    if(!Ch||R().Runners[RunnerId].Activity!=EFogActivity::None||Ch->Transit.IsBusy()||
        !Ch->GetCharacterMovement()->IsMovingOnGround()||Ch->Stance==ERidgeStance::Prone)return INDEX_NONE;
    const auto Eye=Ch->FieldEye(),Forward=Ch->AimHeading().Vector(),Feet=Ch->FootPoint();
    int Id=INDEX_NONE;
    double Best=1.e9;
    for(const auto& C:R().Caches)
    {
        if(C.bLabDisplay||(R().MapId==Fog::Lab&&C.Serial==Fog::AccessDesk))continue;
        const bool Remains=C.FallenId>=0;
        if(C.ClaimedBy>=0||(!Remains&&!C.bSupply&&C.Serial>=Fog::FirstDrop)||
            FVector::DistSquared(Feet,C.Position)>275.*275.)continue;
        auto* Site=Node(C.Serial);
        if(!Site)continue;
        const auto Consider=[&](FVector P,FName Joint,double Span)
        {
            if(FVector::DistSquared2D(P,Feet)>Haul::Reach*Haul::Reach||FMath::Abs(P.Z-Feet.Z)>102.)return;
            const double Along=(P-Eye).Dot(Forward);
            if(Along<25.)return;
            const double Miss=(Eye+Forward*Along-P).Size();
            const double Score=Miss+.026*Along;
            if(Score>=Best||Miss>Span+.04*Along)return;
            FHitResult Hit;
            FCollisionQueryParams Q(SCENE_QUERY_STAT(HaulSight),false,Ch);
            Q.AddIgnoredActor(Site);
            if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,P,ECC_Visibility,Q)&&
                FVector::Dist(Hit.ImpactPoint,P)>7.)return;
            Best=Score;At=P;Bone=Joint;Id=C.Serial;
        };
        if(Remains)
        {
            auto* Mesh=Haul::Body(Site);
            if(!Mesh)continue;
            for(FName Joint:Haul::Bones)Consider(Mesh->GetSocketLocation(Joint),Joint,
                Joint==TEXT("Chest")||Joint==TEXT("Pelvis")?25.:15.);
        }
        else for(const auto& Grip:Haul::Anchors)
        {
            const auto& BaseFrame=Site->GetActorTransform();
            const FVector Location=BaseFrame.TransformPosition(Grip*(Site->ShellHalf()/Haul::Half));
            const FVector Normal=BaseFrame.TransformVectorNoScale(Grip.GetSafeNormal2D());
            if((Eye-Location).Dot(Normal)>0.)Consider(Location,NAME_None,22.);
        }
    }
    return Id;
}

namespace Haul
{
static bool Prepare(AActor* Run,FFogTether& Rope)
{
    auto Make=[&](const TCHAR* Key)
    {
        auto* Model=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Key,Key));
        if(!ensure(Model))return static_cast<UStaticMeshComponent*>(nullptr);
        auto* Part=NewObject<UStaticMeshComponent>(Run,NAME_None,RF_Transient);
        Part->SetStaticMesh(Model);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetVisibility(false);
        Part->RegisterComponent();
        return Part;
    };
    if(!Rope.TowWeb)Rope.TowWeb=Make(TEXT("HaulWeb"));
    if(!Rope.TowHook)Rope.TowHook=Make(TEXT("HaulHook"));
    return Rope.TowWeb&&Rope.TowHook;
}

static bool Connect(FFogTether& Rope,ARidgeCharacter* Ch,bool Left,const FVector& End,AFogPoint* Site=nullptr)
{
    // The webbing runs through the closed glove and leaves it past the little finger, lying flat across the
    // slot the fingers make. Both are fixed on the glove in its bind pose and follow the hand bone, the same
    // way FogAmmoCheck finds the thumb pad. At the load end it stops inside the hook's buckle.
    const FName Glove=Left?TEXT("Hand_L"):TEXT("Hand_R");
    const auto* Skin=Ch->GetMesh();
    if(!Skin||!Skin->GetSkinnedAsset())return false;
    const auto& Ref=Skin->GetSkinnedAsset()->GetRefSkeleton();
    const int32 HandId=Ref.FindBoneIndex(Glove);
    if(HandId==INDEX_NONE)return false;
    FQuat Bind=FQuat::Identity;
    for(int32 I=HandId;I>=0;I=Ref.GetParentIndex(I))Bind=Ref.GetRefBonePose()[I].GetRotation()*Bind;
    auto Fist=Skin->GetSocketTransform(Glove);
    Fist.SetRotation(Fist.GetRotation()*Bind.Inverse());
    const double Middle=Left?1.:-1.;
    const FVector Hand=Fist.TransformPosition(FVector(-1.5,Middle*3.8,-8.6));
    const auto QAxis=FRotationMatrix::MakeFromXY(End-Hand,Fist.TransformVectorNoScale(FVector(0.1,Middle*0.87,0.49))).ToQuat();
    const FVector Span=End-QAxis.GetAxisX()*5.-Hand;
    // The carabiner stands square to what it is clipped round, open side up: on a field case its tow bar (along
    // the case's Y at the narrow ends, along X at the long sides). On a fallen body it follows the webbing, so
    // the buckle stays flat on it.
    const FVector BarAxis=!Site?QAxis.GetAxisY():Site->GetActorQuat().RotateVector(
        FMath::Abs(Rope.TowPoint.X)>FMath::Abs(Rope.TowPoint.Y)?FVector::YAxisVector:FVector::XAxisVector);
    FQuat QHook=FRotationMatrix::MakeFromXY(End-Hand,BarAxis).ToQuat();
    if(QHook.GetAxisZ().Z<0)QHook*=FQuat(FVector::XAxisVector,PI);
    // The webbing has two equivalent faces. Share roll between the
    // hand and buckle without spinning the connector off the grab bar.
    FQuat Flat=QHook;
    if(Flat.GetAxisY().Dot(QAxis.GetAxisY())<0.)Flat*=FQuat(FVector::XAxisVector,PI);
    const FQuat WebAxis=FQuat::Slerp(QAxis,Flat,.53f);
    const bool Taut=Rope.TowAge>.16f&&Span.SizeSquared()>16;
    if(Taut)
    {
        Rope.TowWeb->SetWorldTransform(FTransform(WebAxis,Hand,FVector(Span.Size()/100.,1,1)));
        Rope.TowHook->SetWorldTransform(FTransform(QHook,End));
    }
    Rope.TowWeb->SetVisibility(Taut);Rope.TowHook->SetVisibility(Taut);
    return true;
}
}

// A living patient retains the replicated pawn and medical simulation.
// Only the visible strap is shared with the loose cargo / body drag.
void UFogBuddy::Towing(ARidgeCharacter& Ch,float Dt)
{
    if(Mark.Pulling>=0&&!Mark.Outcome)
    {
        for(TActorIterator<ARidgeCharacter> It(Ch.GetWorld());It;++It)
        {
            if(It->Buddy->Mark.Id!=Mark.Pulling||It->Buddy->Mark.CarriedBy!=Mark.Id)continue;
            const auto* Mesh=It->GetMesh();
            if(!Mesh||!Mesh->GetSkinnedAsset()||!Haul::Prepare(&Ch,Strap))break;
            if(Strap.TowAge<=0.f)Ch.Cue(TEXT("haulclip"),.29f);
            Strap.TowAge+=Dt;
            const auto Chest=Mesh->GetSocketLocation(TEXT("Chest"));
            const auto Spine=(Chest-Mesh->GetSocketLocation(TEXT("Pelvis"))).GetSafeNormal2D();
            const auto Attach=Chest+FVector::CrossProduct(FVector::UpVector,Spine)*9.+FVector(0,0,16);
            auto& Pose=Ch.Pose;
            const auto Relative=Ch.GetActorTransform().InverseTransformPosition(Attach);
            const bool Left=Pose.Carry>.1f&&Pose.HandSide>0;
            // Grip alongside the thigh while moving away from the casualty.
            Pose.DeskPalm=FVector(FMath::Clamp(Relative.X*.36,-8.,43.),Left?-32.:32.,76.-30.*Pose.Crouch+3.*Pose.Stride);
            Pose.DeskReach=FMath::SmoothStep(.01f,.25f,Strap.TowAge);
            if(!Haul::Connect(Strap,&Ch,Left,Attach))break;
            Strap.TowId=Mark.Pulling;
            return;
        }
    }
    if(Strap.TowAge>0.f)
    {
        if(Strap.TowWeb)Strap.TowWeb->SetVisibility(false);
        if(Strap.TowHook)Strap.TowHook->SetVisibility(false);
        Strap.TowAge=0.f;Strap.TowId=INDEX_NONE;
    }
}

static bool ReachForGrip(ARidgeCharacter& Body,float Age)
{
    auto& Pose=Body.Pose;
    Pose.DeskReach=FMath::SmoothStep(.03f,.26f,Age);
    // The wrist gives a little with each step that drags the load; standing, it holds still.
    Pose.DeskTurn=-12.f+4.f*Pose.Stride*FMath::Sin(Pose.Phase*2*PI);
    const bool Left=Pose.Carry>.1f&&Pose.HandSide>0;
    const float Waist=86.f-33.f*Pose.Crouch;
    const float Sign=Left?-1.f:1.f;
    Pose.DeskPalm=FVector(47.f+2.5f*Pose.Stride,Sign*14.f,Waist+4.f*Pose.Stride);
    return Left;
}

void AFogRun::ArmGrip()
{
    if(!Local||Local->Page!=EFogPage::Field||Hauling()||bLabChoice||GripSite>=0||!bReady||Player().Exit>=0)return;
    FVector At;
    FName Joint;
    const int Id=FindGrip(At,Joint);
    if(Id<0)return;
    const int Focus=Near(Player());
    if((Focus>=0&&Focus!=Id)||(Focus<0&&(PassageFocused()||CanReachWatch())))return;
    GripSite=Id;GripJoint=Joint;GripTime=0.f;
}

void AFogRun::UpdateGrip(float Dt)
{
    FVector At;
    FName Joint;
    const int Focus=Near(Player());
    if(!Local||Local->Page!=EFogPage::Field||bLabChoice||Player().Exit>=0||
        FindGrip(At,Joint)!=GripSite||Joint!=GripJoint||(Focus>=0&&Focus!=GripSite)||
        (Focus<0&&(PassageFocused()||CanReachWatch())))
    {
        EndHaul();return;
    }
    GripTime+=Dt;
    if(GripTime<GripDelay)
    {
        ReachForGrip(*Player().Body.Get(),GripTime);
        return;
    }
    const int Expected=GripSite;
    EndHaul();
    BeginHaul(0,Expected);
}

void AFogRun::BeginHaul(int32 RunnerId,int32 Expected)
{
    if(Hauling(RunnerId)||!Local||(!RunnerId&&Local->Page!=EFogPage::Field))return;
    FVector At;
    FName Joint;
    const int Id=FindGrip(At,Joint,RunnerId);
    if(Id<0||(Expected>=0&&Id!=Expected))return;
    auto* Site=Node(Id);
    auto* C=R().Cache(Id);
    auto* Ch=R().Runners[RunnerId].Body.Get();
    if(!Site||!C||!Ch||Ch->UsingSidearm()||Ch->HandlingKnife()||Ch->bFreeLook||Ch->bSingleAim||Ch->bClose||Ch->Sprinting()||
        !R().Runners[RunnerId].Condition.Sim.S.Abilities().bReload)return;
    if(C->FallenId>=0)
    {
        if(!Site->WakeFall(*C))return;
    }
    else if(!Site->FindCaseWall(*C)||Ch->GetMovementBaseObject()==Site->CaseWall->Shape.Get())return;
    auto& Rope=Tethers.FindOrAdd(RunnerId);
    if(!Haul::Prepare(this,Rope))return;
    Rope.TowId=Id;
    Rope.TowBone=Joint;
    Rope.TowPoint=Site->GetActorTransform().InverseTransformPosition(At);
    Rope.TowLength=FMath::Clamp(FVector::Dist2D(Ch->FootPoint(),At),68.,119.);
    // The held interval already played the reach. Do not delay tension twice.
    Rope.TowAge=!RunnerId&&Expected>=0?GripDelay:0.f;
    Rope.TowProgress=0;
    C->ClaimedBy=RunnerId;
    Site->bTowed=true;
    Ch->bHauling=true;
    if(!RunnerId)Local->bSprintLock=Local->bTapSprint=false;
    SignalCue(R().Runners[RunnerId],TEXT("haulclip"),.32f);
}

void AFogRun::EndHaul(int32 RunnerId)
{
    if(!RunnerId&&GripSite>=0)
    {
        if(Player().Body.IsValid()&&Player().Activity==EFogActivity::None)Player().Body->Pose.DeskReach=0;
        GripSite=INDEX_NONE;GripJoint=NAME_None;GripTime=0.f;
    }
    if(!Hauling(RunnerId))return;
    auto& Rope=Tethers.FindChecked(RunnerId);
    auto* C=R().Cache(Rope.TowId);
    if(C&&C->ClaimedBy==RunnerId)C->ClaimedBy=INDEX_NONE;
    if(auto* Site=Node(Rope.TowId))
    {
        Site->bTowed=false;
        Site->StillTime=0;
        if(Site->Falling)Site->FallAge=0;
    }
    if(Rope.TowWeb)Rope.TowWeb->SetVisibility(false);
    if(Rope.TowHook)Rope.TowHook->SetVisibility(false);
    Rope.TowId=INDEX_NONE;
    Rope.TowBone=NAME_None;
    if(auto* Ch=R().Runners[RunnerId].Body.Get())
    {
        Ch->bHauling=false;
        Ch->Pose.DeskReach=0;
        SignalCue(R().Runners[RunnerId],TEXT("haulclip"),.21f,.79f);
    }
    if(C&&C->bRelocated)
    {
        Path.Gather(GetWorld(),R().MapId==1);
        NextHint=0;
        for(auto& Who:R().Runners)if(Who.Id&&Who.IsActive())Who.NextPlan=0;
    }
}

void AFogRun::TickHaul(float Dt,int32 RunnerId)
{
    if(!Hauling(RunnerId))return;
    auto& Rope=Tethers.FindChecked(RunnerId);
    auto* Ch=R().Runners[RunnerId].Body.Get();
    auto* C=R().Cache(Rope.TowId);
    auto* Site=Node(Rope.TowId);
    if(!Ch||!Site||!C||C->ClaimedBy!=RunnerId||!R().Runners[RunnerId].IsActive()||(!RunnerId&&Local->Page!=EFogPage::Field)||
        Ch->Transit.IsBusy()||R().Runners[RunnerId].Activity!=EFogActivity::None||
        !Ch->GetCharacterMovement()->IsMovingOnGround()||!R().Runners[RunnerId].Condition.Sim.S.Abilities().bReload)
    {EndHaul(RunnerId);return;}
    Rope.TowAge+=Dt;
    const bool Person=C->FallenId>=0;
    auto* Rig=Site->Falling.Get();
    if(Person&&!Rig){EndHaul(RunnerId);return;}
    auto Anchor=[&]()
    {
        if(Person)
        {
            auto* Bone=Rig->GetBodyInstance(Rope.TowBone);
            const FVector Joint=Bone?Bone->GetUnrealWorldTransform().GetLocation():Rig->GetSocketLocation(Rope.TowBone);
            // Put the clasp on the nearest side of the belt rather than at
            // the internal joint. Apply the load at the same rigid body.
            if(Rope.TowBone==TEXT("Pelvis")||Rope.TowBone==TEXT("Chest"))
            {
                const auto Axis=(Rig->GetSocketLocation(TEXT("Chest"))-Rig->GetSocketLocation(TEXT("Pelvis"))).GetSafeNormal2D();
                const auto Side=FVector::CrossProduct(FVector::UpVector,Axis);
                return Joint+Axis*(Rope.TowBone==TEXT("Pelvis")?11.:0.)+Side*(Rope.TowBone==TEXT("Pelvis")?-13.:9.)+FVector(0,0,12);
            }
            return Joint+FVector(0,0,3);
        }
        return Site->GetActorTransform().TransformPosition(Rope.TowPoint);
    };
    auto End=Anchor();
    const FVector Base=Ch->FootPoint();
    const auto Ahead=Ch->AimHeading().Vector().GetSafeNormal2D();
    if(FVector::DistSquared2D(End,Base)>205.*205.||FMath::Abs(End.Z-Base.Z)>112.||
        (End-Base).GetSafeNormal2D().Dot(Ahead)<.26)
    {EndHaul(RunnerId);return;}
    const FVector Seek=Base+Ahead*Rope.TowLength;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(HaulTether),false,Ch);
    Q.AddIgnoredActor(Site);
    if(Site->CaseWall.IsValid())Q.AddIgnoredActor(Site->CaseWall.Get());
    if(GetWorld()->LineTraceTestByChannel(Base+FVector(0,0,66),End,ECC_Visibility,Q))
    {EndHaul(RunnerId);return;}
    const FVector Previous=C->Position;
    if(Rope.TowAge>.21f)
    {
        if(Person)
        {
            const auto Goal=Seek+FVector(0,0,47);
            const auto Speed=Rig->GetPhysicsLinearVelocity(Rope.TowBone);
            const auto Pull=((Goal-End)*127.-Speed*18.+FVector(0,0,950)).GetClampedToMaxSize(4800.);
            Rig->AddForce(Pull,Rope.TowBone,true);
            // Transfer some of the weight through the harness rather than
            // accelerating the small wrist body hard enough to stretch joints.
            const FVector Trunk=Rig->GetSocketLocation(TEXT("Pelvis"));
            const auto Tow=(Seek-Trunk).GetSafeNormal2D();
            const double Load=FMath::Clamp((Seek-End).Size2D()*91.,0.,2700.);
            Rig->AddForce(Tow*Load+FVector(0,0,520),TEXT("Pelvis"),true);
            Rig->AddForce(Tow*(Load*.73)+FVector(0,0,590),TEXT("Chest"),true);
        }
        else
        {
            const auto Delta=(Seek-End)*FVector(1,1,0);
            const FVector Move=(Delta*(1.-FMath::Exp(-Dt*10.))).GetClampedToMaxSize(184.*Dt);
            const int Steps=FMath::Clamp(FMath::CeilToInt(Move.Size()/6.),1,8);
            for(int I=0;I<Steps&&Move.SizeSquared()>.025;++I)
            {
                const auto Step=Move/Steps;
                if(Site->TowStep(*C,Step))continue;
                const bool X=FMath::Abs(Step.X)>.05&&Site->TowStep(*C,{Step.X,0,0});
                const bool Y=FMath::Abs(Step.Y)>.05&&Site->TowStep(*C,{0,Step.Y,0});
                if(!X&&!Y)break;
            }
        }
    }
    End=Anchor();
    const bool Left=ReachForGrip(*Ch,Rope.TowAge);
    if(!Haul::Connect(Rope,Ch,Left,End,Person?nullptr:Site)){EndHaul(RunnerId);return;}
    Rope.TowProgress+=Person?float(Ch->GetVelocity().Size2D())*Dt:float(FVector::Dist(Previous,C->Position));
    if(Rope.TowProgress>72.f)
    {
        Rope.TowProgress=0;
        SignalCue(R().Runners[RunnerId],Person?TEXT("haulcloth"):TEXT("haulscrape"),Person?.175f:.15f,.98f+.07f*FMath::Sin(Rope.TowAge*5.f));
    }
}

bool AFogRun::PilotGrip(FFogRunner& W,float Dt,bool Available)
{
    auto* AI=W.Pilot.Get();
    auto* Ch=W.Body.Get();
    const float Now=R().Elapsed;
    const bool Pulling=Hauling(W.Id);
    const bool Ready=Available&&!Ch->Transit.IsBusy()&&!Ch->UsingSidearm()&&!Ch->HandlingKnife()&&
        Ch->GetCharacterMovement()->IsMovingOnGround()&&Ch->Stance!=ERidgeStance::Prone&&!Ch->Sprinting()&&
        W.Charge>0&&!W.bMail&&!W.bEcho&&W.Link>42.f;
    // Back away with the box before searching when the stop recently drew
    // fire. Use the real handles, and abandon this attempt if contested.
    if(AI->PullCase<0)
    {
        if(!Ready||Now-W.LastHit>3.f||Now<AI->NextGrip||W.Target<0||W.Visited.Contains(W.Target))return false;
        const auto* C=R().Cache(W.Target);
        if(!C||C->RoomSlot>=0||C->ClaimedBy>=0||C->bSearched||C->FallenId>=0||
            FVector::DistSquared2D(C->Position,Ch->FootPoint())>162.*162.||Near(W)!=W.Target)return false;
        AI->PullCase=W.Target;
        AI->NextGrip=Now+8.f;
        AI->GripUntil=Now+.85f;
    }
    const auto* Site=Node(AI->PullCase);
    const auto* Box=R().Cache(AI->PullCase);
    if(!Ready||!Site||!Box||Now>=AI->GripUntil||W.Target!=AI->PullCase||
       Box->bSearched||Box->ClaimedBy!=(Pulling?W.Id:INDEX_NONE)||
       (AI->BackStep&&!Pulling))
    {
        EndHaul(W.Id);
        AI->PullCase=INDEX_NONE;
        AI->BackStep=false;
        W.NextPlan=Now;
        return false;
    }
    W.LastMoved=Now;
    if(!Pulling)
    {
        Ch->bFreeLook=Ch->bClose=Ch->bSingleAim=false;
        const auto Base=Site->GetActorTransform();
        const FVector Eye=Ch->FieldEye();
        FVector Best=FVector::ZeroVector;
        double Nearest=DBL_MAX;
        for(const auto& Point:Haul::Anchors)
        {
            const auto Here=Base.TransformPosition(Point);
            if((Eye-Here).Dot(Base.TransformVectorNoScale(Point.GetSafeNormal2D()))<=0.)continue;
            const double D=FVector::DistSquared(Eye,Here);
            if(D<Nearest){Best=Here;Nearest=D;}
        }
        if(Nearest==DBL_MAX)return true;
        AI->Face(*Ch,Best-Eye,Dt);
        BeginHaul(W.Id,AI->PullCase);
        if(Hauling(W.Id))
        {
            AI->GripUntil=Now+.79f;
            AI->BackStep=true;
        }
    }
    return true;
}
