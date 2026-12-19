#include "FogRun.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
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
        for(const double X:{-30.,30.})for(const double Y:{-43.,43.})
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
        const auto End=Next+Up*33.;
        auto Begin=Old+Site->GetActorUpVector()*33.;
        // Sweep horizontally from the higher base, then check the entire
        // destination. Keep pawns (including the puller) and walls solid.
        if(Up.Z>.999&&Site->GetActorUpVector().Z>.999)Begin.Z=End.Z;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(HaulClearance),false,Site);
        Q.AddIgnoredActor(Site->CaseWall.Get());
        const auto Shape=FCollisionShape::MakeBox(Half-FVector(.65,.65,1.35));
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
    const auto WallCentre=At+Rotation.RotateVector(FVector(0,0,33));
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

int32 AFogRun::FindGrip(FVector& At,FName& Bone)const
{
    Bone=NAME_None;
    if(!bReady||Sighting()||R().bEnded||R().Runners.IsEmpty()||!Player().IsActive()||!Local)return INDEX_NONE;
    auto* Ch=Player().Body.Get();
    if(!Ch||Player().Activity!=EFogActivity::None||Ch->Transit.IsBusy()||
        !Ch->GetCharacterMovement()->IsMovingOnGround()||Ch->Stance==ERidgeStance::Prone)return INDEX_NONE;
    const auto Eye=Ch->FieldEye(),Forward=Ch->AimHeading().Vector(),Feet=Ch->FootPoint();
    int Id=INDEX_NONE;
    double Best=1.e9;
    for(const auto& C:R().Caches)
    {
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
            const FVector Location=BaseFrame.TransformPosition(Grip);
            const FVector Normal=BaseFrame.TransformVectorNoScale(Grip.GetSafeNormal2D());
            if((Eye-Location).Dot(Normal)>0.)Consider(Location,NAME_None,22.);
        }
    }
    return Id;
}

void AFogRun::BeginHaul()
{
    if(Hauling()||!Local||Local->Page!=EFogPage::Field)return;
    FVector At;
    FName Joint;
    const int Id=FindGrip(At,Joint);
    auto* Site=Node(Id);
    auto* C=R().Cache(Id);
    auto* Ch=Local->Runner();
    if(!Site||!C||!Ch||Ch->bFreeLook||Ch->bSingleAim||Ch->bClose||Ch->Sprinting()||
        !Player().Condition.Sim.S.Abilities().bReload)return;
    if(C->FallenId>=0)
    {
        if(!Site->WakeFall(*C))return;
    }
    else if(!Site->FindCaseWall(*C)||Ch->GetMovementBaseObject()==Site->CaseWall->Shape.Get())return;
    auto Make=[&](const TCHAR* Key)
    {
        auto* Model=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Key,Key));
        if(!ensure(Model))return static_cast<UStaticMeshComponent*>(nullptr);
        auto* Part=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Part->SetStaticMesh(Model);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetVisibility(false);
        Part->RegisterComponent();
        return Part;
    };
    if(!TowWeb)TowWeb=Make(TEXT("HaulWeb"));
    if(!TowHook)TowHook=Make(TEXT("HaulHook"));
    if(!TowWeb||!TowHook)return;
    TowId=Id;
    TowBone=Joint;
    TowPoint=Site->GetActorTransform().InverseTransformPosition(At);
    TowLength=FMath::Clamp(FVector::Dist2D(Ch->FootPoint(),At),68.,119.);
    TowAge=0.f;
    TowProgress=0;
    C->ClaimedBy=0;
    Site->bTowed=true;
    Ch->bHauling=true;
    Local->bSprintLock=Local->bTapSprint=false;
    FieldCue(TEXT("haulclip"),.32f);
}

void AFogRun::EndHaul()
{
    if(!Hauling())return;
    auto* C=R().Cache(TowId);
    if(C&&C->ClaimedBy==0)C->ClaimedBy=INDEX_NONE;
    if(auto* Site=Node(TowId))
    {
        Site->bTowed=false;
        Site->StillTime=0;
        if(Site->Falling)Site->FallAge=0;
    }
    if(TowWeb)TowWeb->SetVisibility(false);
    if(TowHook)TowHook->SetVisibility(false);
    TowId=INDEX_NONE;
    TowBone=NAME_None;
    if(Local&&Local->Runner())
    {
        auto* Ch=Local->Runner();
        Ch->bHauling=false;
        Ch->Pose.DeskReach=0;
        FieldCue(TEXT("haulclip"),.21f,.79f);
    }
    if(C&&C->bRelocated)
    {
        Path.Gather(GetWorld(),R().MapId==1);
        NextHint=0;
        for(auto& Who:R().Runners)if(Who.Id&&Who.IsActive())Who.NextPlan=0;
    }
}

void AFogRun::TickHaul(float Dt)
{
    if(!Hauling())return;
    auto* Ch=Local?Local->Runner():nullptr;
    auto* C=R().Cache(TowId);
    auto* Site=Node(TowId);
    if(!Ch||!Site||!C||C->ClaimedBy!=0||!Player().IsActive()||Local->Page!=EFogPage::Field||
        Ch->Transit.IsBusy()||Player().Activity!=EFogActivity::None||
        !Ch->GetCharacterMovement()->IsMovingOnGround()||!Player().Condition.Sim.S.Abilities().bReload)
    {EndHaul();return;}
    TowAge+=Dt;
    const bool Person=C->FallenId>=0;
    auto* Rig=Site->Falling.Get();
    if(Person&&!Rig){EndHaul();return;}
    auto Anchor=[&]()
    {
        if(Person)
        {
            auto* Bone=Rig->GetBodyInstance(TowBone);
            const FVector Joint=Bone?Bone->GetUnrealWorldTransform().GetLocation():Rig->GetSocketLocation(TowBone);
            // Put the clasp on the nearest side of the belt rather than at
            // the internal joint. Apply the load at the same rigid body.
            if(TowBone==TEXT("Pelvis")||TowBone==TEXT("Chest"))
            {
                const auto Axis=(Rig->GetSocketLocation(TEXT("Chest"))-Rig->GetSocketLocation(TEXT("Pelvis"))).GetSafeNormal2D();
                const auto Side=FVector::CrossProduct(FVector::UpVector,Axis);
                return Joint+Axis*(TowBone==TEXT("Pelvis")?11.:0.)+Side*(TowBone==TEXT("Pelvis")?-13.:9.)+FVector(0,0,12);
            }
            return Joint+FVector(0,0,3);
        }
        return Site->GetActorTransform().TransformPosition(TowPoint);
    };
    auto End=Anchor();
    const FVector Base=Ch->FootPoint();
    const auto Ahead=Ch->AimHeading().Vector().GetSafeNormal2D();
    if(FVector::DistSquared2D(End,Base)>205.*205.||FMath::Abs(End.Z-Base.Z)>112.||
        (End-Base).GetSafeNormal2D().Dot(Ahead)<.26)
    {EndHaul();return;}
    const FVector Seek=Base+Ahead*TowLength;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(HaulTether),false,Ch);
    Q.AddIgnoredActor(Site);
    if(Site->CaseWall.IsValid())Q.AddIgnoredActor(Site->CaseWall.Get());
    if(GetWorld()->LineTraceTestByChannel(Base+FVector(0,0,66),End,ECC_Visibility,Q))
    {EndHaul();return;}
    const FVector Previous=C->Position;
    if(TowAge>.21f)
    {
        if(Person)
        {
            const auto Goal=Seek+FVector(0,0,47);
            const auto Speed=Rig->GetPhysicsLinearVelocity(TowBone);
            const auto Pull=((Goal-End)*127.-Speed*18.+FVector(0,0,950)).GetClampedToMaxSize(4800.);
            Rig->AddForce(Pull,TowBone,true);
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
    auto& Pose=Ch->Pose;
    Pose.DeskReach=FMath::SmoothStep(.03f,.26f,TowAge);
    // The wrist gives a little with each step that drags the load; standing, it holds still.
    Pose.DeskTurn=-12.f+4.f*Pose.Stride*FMath::Sin(Pose.Phase*2*PI);
    const bool Left=Pose.Carry>.1f&&Pose.HandSide>0;
    const float Waist=86.f-33.f*Pose.Crouch;
    const float Sign=Left?-1.f:1.f;
    Pose.DeskPalm=FVector(47.f+2.5f*Pose.Stride,Sign*14.f,Waist+4.f*Pose.Stride);
    // The webbing runs through the closed glove and leaves it past the little finger, lying flat across the
    // slot the fingers make. Both are fixed on the glove in its bind pose and follow the hand bone, the same
    // way FogAmmoCheck finds the thumb pad. At the load end it stops inside the hook's buckle.
    const FName Glove=Left?TEXT("Hand_L"):TEXT("Hand_R");
    const auto* Skin=Ch->GetMesh();
    if(!Skin||!Skin->GetSkinnedAsset()){EndHaul();return;}
    const auto& Ref=Skin->GetSkinnedAsset()->GetRefSkeleton();
    const int32 HandId=Ref.FindBoneIndex(Glove);
    if(HandId==INDEX_NONE){EndHaul();return;}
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
    const FVector BarAxis=Person?QAxis.GetAxisY():Site->GetActorQuat().RotateVector(
        FMath::Abs(TowPoint.X)>FMath::Abs(TowPoint.Y)?FVector::YAxisVector:FVector::XAxisVector);
    FQuat QHook=FRotationMatrix::MakeFromXY(End-Hand,BarAxis).ToQuat();
    if(QHook.GetAxisZ().Z<0)QHook*=FQuat(FVector::XAxisVector,PI);
    // The webbing has two equivalent faces. Share roll between the
    // hand and buckle without spinning the connector off the grab bar.
    FQuat Flat=QHook;
    if(Flat.GetAxisY().Dot(QAxis.GetAxisY())<0.)Flat*=FQuat(FVector::XAxisVector,PI);
    const FQuat WebAxis=FQuat::Slerp(QAxis,Flat,.53f);
    const bool Taut=TowAge>.16f&&Span.SizeSquared()>16;
    if(Taut)
    {
        TowWeb->SetWorldTransform(FTransform(WebAxis,Hand,FVector(Span.Size()/100.,1,1)));
        TowHook->SetWorldTransform(FTransform(QHook,End));
    }
    TowWeb->SetVisibility(Taut);TowHook->SetVisibility(Taut);
    TowProgress+=Person?float(Ch->GetVelocity().Size2D())*Dt:float(FVector::Dist(Previous,C->Position));
    if(TowProgress>72.f)
    {
        TowProgress=0;
        FieldCue(Person?TEXT("haulcloth"):TEXT("haulscrape"),Person?.175f:.15f,.98f+.07f*FMath::Sin(TowAge*5.f));
    }
}
