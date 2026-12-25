#include "FogPoint.h"
#include "FogRun.h"
#include "FogRecord.h"
#include "FogStockModels.h"
#include "FogService.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "RidgeCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "RidgeFall.h"

namespace RidgeFall
{
    // The field suit has a shared animation skeleton and no imported physics asset.
    // Create simple convex primitives in the suit's own bone spaces. No render
    // triangles, navigation, player collision or world-space fixed fall clips.
    static UPhysicsAsset* BuildFromPose(USkinnedMeshComponent* Body,UObject* Outer,bool Pack,bool Helmet)
    {
        auto* Asset=NewObject<UPhysicsAsset>(Outer,NAME_None,RF_Transient);
        TMap<FName,int32> Index;
        const auto At=[&](FName N){return Body->GetSocketTransform(N);};
        auto Place=[&](FName Bone,FName Parent,FVector Start,FVector End,float Radius,float Weight,
                       float Swing,float Bend,float Twist)
        {
            if(Body->GetBoneIndex(Bone)<0||(!Parent.IsNone()&&!Index.Contains(Parent)))return;
            const auto Frame=At(Bone);
            FVector Span=End-Start;
            const auto Local=Frame.InverseTransformVectorNoScale(Span).GetSafeNormal();
            auto* Part=NewObject<USkeletalBodySetup>(Asset,NAME_None,RF_Transient);
            Part->BoneName=Bone;
            Part->PhysicsType=PhysType_Default;
            Part->CollisionTraceFlag=CTF_UseSimpleAsComplex;
            Part->DefaultInstance.SetMassOverride(Weight);
            Part->DefaultInstance.LinearDamping=.28f;
            Part->DefaultInstance.AngularDamping=3.65f;
            Part->DefaultInstance.bUseCCD=true;
            Part->DefaultInstance.SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
            Part->DefaultInstance.SetObjectType(ECC_PhysicsBody);
            Part->DefaultInstance.SetResponseToAllChannels(ECR_Ignore);
            Part->DefaultInstance.SetResponseToChannel(ECC_WorldStatic,ECR_Block);
            Part->DefaultInstance.SetResponseToChannel(ECC_WorldDynamic,ECR_Block);
            Part->DefaultInstance.SetResponseToChannel(ECC_PhysicsBody,ECR_Block);
            FKSphylElem Hull;
            Hull.Center=Frame.InverseTransformPosition((Start+End)*.5);
            Hull.Rotation=FRotationMatrix::MakeFromZ(Local).Rotator();
            Hull.Radius=Radius;
            Hull.Length=FMath::Max(1.,Span.Size()-Radius*1.45);
            Part->AggGeom.SphylElems.Add(Hull);
            const int N=Asset->SkeletalBodySetups.Add(Part);
            Index.Add(Bone,N);
            if(Parent.IsNone())return;
            auto* Joint=NewObject<UPhysicsConstraintTemplate>(Asset,NAME_None,RF_Transient);
            auto& Limit=Joint->DefaultInstance;
            Limit.ConstraintBone1=Bone;
            Limit.ConstraintBone2=Parent;
            Limit.JointName=Bone;
            const auto Axis=Span.GetSafeNormal();
            // Both local frames refer to the same joint in the last animation
            // frame, even for a crouching or turning actor.
            const FTransform Pivot(FRotationMatrix::MakeFromXY(Axis,Body->GetRightVector()).ToQuat(),Frame.GetLocation());
            Limit.SetRefFrame(EConstraintFrame::Frame1,Pivot.GetRelativeTransform(Frame));
            Limit.SetRefFrame(EConstraintFrame::Frame2,Pivot.GetRelativeTransform(At(Parent)));
            Limit.SetLinearXLimit(LCM_Locked,0);
            Limit.SetLinearYLimit(LCM_Locked,0);
            Limit.SetLinearZLimit(LCM_Locked,0);
            Limit.SetAngularSwing1Limit(ACM_Limited,Swing);
            Limit.SetAngularSwing2Limit(ACM_Limited,Bend);
            Limit.SetAngularTwistLimit(ACM_Limited,Twist);
            Limit.SetDisableCollision(true);
            Limit.SetProjectionParams(true,.45f,.2f,5.f,30.f);
#if WITH_EDITOR
            // Preview worlds explicitly reapply DefaultProfile. Match the cooked
            // joint settings instead of replacing limits with an empty profile.
            Joint->SetDefaultProfile(Limit);
#endif
            Asset->ConstraintSetup.Add(Joint);
            Asset->DisableCollision(N,Index[Parent]);
        };
        auto Pos=[&](const TCHAR* Key){return At(Key).GetLocation();};
        const auto Pelvis=Pos(TEXT("Pelvis")),Chest=Pos(TEXT("Chest")),Neck=Pos(TEXT("Neck")),Head=Pos(TEXT("Head"));
        const auto Spine=(Chest-Pelvis).GetSafeNormal();
        const auto Across=(Pos(TEXT("Arm_R"))-Pos(TEXT("Arm_L"))).GetSafeNormal();
        const auto Front=FVector::CrossProduct(Across,Spine).GetSafeNormal();
        const auto Hip=Pelvis+Spine*3.;
        const auto Ribs=FMath::Lerp(Chest,Neck,.35)-(Pack?3.:0.)*Front;
        Place(TEXT("Pelvis"),NAME_None,Hip-13.*Across,Hip+13.*Across,12.8f,17,0,0,0);
        Place(TEXT("Spine"),TEXT("Pelvis"),Pelvis+Spine*7.,Chest+Spine*6.,11.8f,11,17,20,14);
        Place(TEXT("Chest"),TEXT("Spine"),Ribs-15.*Across,Ribs+15.*Across,Pack?18.f:14.5f,19,19,18,17);
        Place(TEXT("Head"),TEXT("Chest"),Head+Spine*1.,Head+Spine*14.,Helmet?11.8f:10.f,5,32,34,36);
        for(bool LeftSide:{false,true})
        {
            const FName Arm=LeftSide?TEXT("Arm_L"):TEXT("Arm_R");
            const FName Lower=LeftSide?TEXT("Forearm_L"):TEXT("Forearm_R");
            const FName Hand=LeftSide?TEXT("Hand_L"):TEXT("Hand_R");
            const FName Leg=LeftSide?TEXT("Thigh_L"):TEXT("Thigh_R");
            const FName Shin=LeftSide?TEXT("Shin_L"):TEXT("Shin_R");
            const FName Foot=LeftSide?TEXT("Foot_L"):TEXT("Foot_R");
            const auto A=At(Arm).GetLocation(),E=At(Lower).GetLocation(),H=At(Hand).GetLocation();
            const auto L=At(Leg).GetLocation(),K=At(Shin).GetLocation(),F=At(Foot).GetLocation();
            Place(Arm,TEXT("Chest"),A,E,6.4f,2.9f,77,88,50);
            Place(Lower,Arm,E,H,5.2f,1.55f,57,64,31);
            Place(Hand,Lower,H,H+(H-E).GetSafeNormal()*10.,4.f,.61f,26,36,31);
            Place(Leg,TEXT("Pelvis"),L,K,8.9f,8.8f,24,49,19);
            Place(Shin,Leg,K,F,6.6f,4.6f,7,47,6);
            Place(Foot,Shin,F-6.*Front,F+14.*Front,5.8f,1.2f,16,30,20);
            if(!Index.Contains(Foot)||!Index.Contains(Hand))return nullptr;
            Asset->DisableCollision(Index[Leg],Index[TEXT("Spine")]);
            Asset->DisableCollision(Index[Arm],Index[TEXT("Spine")]);
        }
        if(Index.Num()!=16)return nullptr;
        Asset->DisableCollision(Index[TEXT("Pelvis")],Index[TEXT("Chest")]);
        Asset->DisableCollision(Index[TEXT("Head")],Index[TEXT("Spine")]);
        Asset->UpdateBodySetupIndexMap();
        Asset->UpdateBoundsBodiesArray();
        return Asset;
    }

    UPhysicsAsset* BuildFallAsset(USkeletalMeshComponent* Body,bool Pack,bool Helmet)
    {
        return BuildFromPose(Body,Body,Pack,Helmet);
    }
}

namespace
{
    // Ignore pawns and triggers. The search anchor must sit on the surface
    // supporting the torso, never on a player walking past the body.
    bool FloorAt(AFogPoint* Owner,const FVector& Above,FHitResult& Floor)
    {
        return Owner->GetWorld()->LineTraceSingleByObjectType(Floor,Above,Above-FVector(0,0,260),
            FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionQueryParams(SCENE_QUERY_STAT(FogFallFloor),false,Owner));
    }
    void Passive(UPrimitiveComponent* Part)
    {
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}
void AFogPoint::BeginFall(FFogCache& C,ARidgeCharacter& Who,const FVector& Push)
{
    if(Falling||Rest||!Who.BodyAsset)return;
    Falling=NewObject<USkeletalMeshComponent>(this,NAME_None,RF_Transient);
    const FTransform Last=Who.GetMesh()->GetComponentTransform();
    Falling->SetWorldTransform(Last);
    Passive(Falling);
    Falling->SetSkeletalMesh(Who.BodyAsset);
    Falling->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Falling->SetAnimInstanceClass(USilverMotion::StaticClass());
    Falling->RegisterComponent();
    if(auto* Motion=Cast<USilverMotion>(Falling->GetAnimInstance()))
    {
        Motion->DisplayPose=Who.Pose;
        Motion->DisplayPose.bFirst=false;
        Motion->bDisplay06=true;
    }
    Falling->TickAnimation(0.f,false);
    Falling->RefreshBoneTransforms();
    C.RestBones=Falling->GetComponentSpaceTransforms();
    C.RestTransform=Falling->GetComponentTransform();
    auto* Asset=RidgeFall::BuildFallAsset(Falling,C.Rank(FogStore::Pack)>0,C.Rank(FogStore::Helmet)>0);
    if(!ensure(Asset))
    {
        Falling->DestroyComponent();Falling=nullptr;
        C.FallenId=INDEX_NONE;ShowStock(C,true);
        return;
    }
    Falling->SetPhysicsAsset(Asset,true);
    Falling->SetCollisionProfileName(TEXT("Ragdoll"));
    Falling->SetCollisionObjectType(ECC_PhysicsBody);
    Falling->SetCollisionResponseToAllChannels(ECR_Ignore);
    Falling->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Falling->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    Falling->SetCollisionResponseToChannel(ECC_PhysicsBody,ECR_Block);
    Falling->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
    Falling->SetSimulatePhysics(true);
    Falling->SetAllBodiesSimulatePhysics(true);
    Falling->SetAllBodiesPhysicsBlendWeight(1.f);
    const FVector Drift=Who.GetVelocity().GetClampedToMaxSize(820.);
    Falling->SetAllPhysicsLinearVelocity(Drift+Push*.25);
    // On a non-impact collapse retain the incoming motion. Let knees
    // buckle under the pelvis, without kicking the chest across the floor.
    if(!Push.IsNearlyZero())Falling->AddImpulse(Push,TEXT("Chest"),true);
    else if(Who.Stance!=ERidgeStance::Prone&&Who.GetCharacterMovement()->IsMovingOnGround())
    {
        const auto Axis=Who.GetActorRightVector();
        const double Speed=Who.Stance==ERidgeStance::Standing?1.:.45;
        // Start the roll around the planted feet, on the side that is
        // already bearing the weight. Running momentum needs no extra tilt.
        const FVector Support=(Falling->GetSocketLocation(TEXT("Foot_L"))+Falling->GetSocketLocation(TEXT("Foot_R")))*.5;
        const FVector Balance=Falling->GetSocketLocation(TEXT("Chest"))-Support;
        const double TipSide=(Balance|Axis)<0.?-1.:1.;
        const FVector Roll=-Who.GetActorForwardVector()*TipSide*1.08*Speed*FMath::Clamp(1.-Drift.Size2D()/110.,0.,1.);
        for(const auto& Part:Asset->SkeletalBodySetups)
        {
            const auto Bone=Part->BoneName;
            const FVector Radius=Falling->GetCenterOfMass(Bone)-Support;
            Falling->SetPhysicsLinearVelocity(Roll^Radius,true,Bone);
            Falling->SetPhysicsAngularVelocityInRadians(Roll,true,Bone);
        }
        Falling->SetPhysicsLinearVelocity(FVector(0,0,-98.*Speed),true,TEXT("Pelvis"));
        for(FName Leg:{FName(TEXT("Thigh_L")),FName(TEXT("Thigh_R"))})
            Falling->SetPhysicsAngularVelocityInRadians(Axis*(-2.7*Speed),true,Leg);
        for(FName Shin:{FName(TEXT("Shin_L")),FName(TEXT("Shin_R"))})
            Falling->SetPhysicsAngularVelocityInRadians(Axis*(2.1*Speed),true,Shin);
    }
    Falling->WakeAllRigidBodies();
    ShowRemains(C);
}
bool AFogPoint::WakeFall(const FFogCache& C)
{
    if(Falling)return true;
    if(!Rest||C.RestBones.IsEmpty())return false;
    auto* Base=Cast<USkeletalMesh>(Rest->GetSkinnedAsset());
    if(!Base||Base->GetRefSkeleton().GetNum()!=C.RestBones.Num())return false;
    // Build the constraints around the actual resting joints. This also
    // covers F6 recovery, where the original skeletal component is gone.
    auto* Live=NewObject<USkeletalMeshComponent>(this,NAME_None,RF_Transient);
    Passive(Live);
    Live->SetWorldTransform(C.RestTransform);
    Live->SetSkeletalMesh(Base);
    Live->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    auto* Rig=RidgeFall::BuildFromPose(Rest,Live,C.Rank(FogStore::Pack)>0,C.Rank(FogStore::Helmet)>0);
    if(!Rig){Live->DestroyComponent();return false;}
    Live->RegisterComponent();
    Live->SetPhysicsAsset(Rig,true);
    Live->SetCollisionProfileName(TEXT("Ragdoll"));
    Live->SetCollisionObjectType(ECC_PhysicsBody);
    Live->SetCollisionResponseToAllChannels(ECR_Ignore);
    for(auto Channel:{ECC_WorldStatic,ECC_WorldDynamic,ECC_PhysicsBody})Live->SetCollisionResponseToChannel(Channel,ECR_Block);
    Live->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
    Live->SetSimulatePhysics(true);
    Live->SetAllBodiesSimulatePhysics(true);
    Live->SetAllBodiesPhysicsBlendWeight(1.f);
    const auto& Ref=Base->GetRefSkeleton();
    for(const auto& Part:Rig->SkeletalBodySetups)
    {
        const int Index=Ref.FindBoneIndex(Part->BoneName);
        auto* Rigid=Live->GetBodyInstance(Part->BoneName);
        if(!Rigid||!C.RestBones.IsValidIndex(Index)){Live->DestroyComponent();return false;}
        Rigid->SetBodyTransform(C.RestBones[Index]*C.RestTransform,ETeleportType::TeleportPhysics);
    }
    Live->SetAllPhysicsLinearVelocity(FVector::ZeroVector);
    Live->WakeAllRigidBodies();
    Falling=Live;
    FallAge=StillTime=0;
    // Keep the final pose on screen until Chaos has supplied bone transforms.
    Falling->SetVisibility(false);
    return true;
}
void AFogPoint::FollowFall(FFogCache& C,float Dt)
{
    if(!Falling||Dt<=0)return;
    if(Rest)
    {
        if(!Falling->GetSocketLocation(TEXT("Pelvis")).Equals(Rest->GetSocketLocation(TEXT("Pelvis")),43.)&&FallAge<.09f)
        {
            FallAge+=Dt;
            return;
        }
        Falling->SetVisibility(true);
        ShowRemains(C);
        Rest->DestroyComponent();
        Rest=nullptr;
    }
    FallAge+=Dt;
    const auto Hip=Falling->GetSocketLocation(TEXT("Pelvis"));
    FHitResult Floor;
    const bool Supported=FloorAt(this,Hip+FVector(0,0,7),Floor);
    C.Position=Supported?Floor.ImpactPoint:Hip-FVector(0,0,14);
    SetActorLocation(C.Position);
    C.RestBones=Falling->GetComponentSpaceTransforms();
    C.RestTransform=Falling->GetComponentTransform();
    const bool Low=Supported&&Hip.Z-C.Position.Z<39.;
    const bool Quiet=Low&&Falling->GetPhysicsLinearVelocity(TEXT("Pelvis")).SizeSquared()<64&&
        Falling->GetPhysicsLinearVelocity(TEXT("Head")).SizeSquared()<100&&
        Falling->GetPhysicsLinearVelocity(TEXT("Chest")).SizeSquared()<64;
    StillTime=Quiet?StillTime+Dt:0.f;
    if(FallenProp)SetFallenProp(Falling,C);
    if(bTowed){StillTime=0;return;}
    if(!Low||FallAge<1.1f||(StillTime<.42f&&Falling->IsAnyRigidBodyAwake()&&FallAge<6.f))return;
    // Transfer the final post-physics pose once. No repeated solver or animation
    // costs for inactive bodies. Attachments are moved before the old mesh goes.
    USkeletalMeshComponent* Old=Falling;
    Falling=nullptr;
    ShowRemains(C);
    if(!Rest){Falling=Old;return;}
    Old->DestroyComponent();
}
void AFogPoint::ShowRemains(const FFogCache& C)
{
    using namespace FogStore;
    Frame->SetVisibility(false);Lid->SetVisibility(false);
    if(!Falling&&!Rest)
    {
        if(C.RestBones.IsEmpty())return;
        auto* Base=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Ridge/Trail/SK_PatrolBase.SK_PatrolBase"));
        if(!ensure(Base&&Base->GetRefSkeleton().GetNum()==C.RestBones.Num()))return;
        Rest=NewObject<UPoseableMeshComponent>(this,NAME_None,RF_Transient);
        Passive(Rest);
        Rest->SetWorldTransform(C.RestTransform);
        Rest->SetSkinnedAssetAndUpdate(Base);
        Rest->RegisterComponent();
        const auto& Ref=Base->GetRefSkeleton();
        for(int I=0;I<C.RestBones.Num();++I)
            Rest->SetBoneTransformByName(Ref.GetBoneName(I),C.RestBones[I],EBoneSpaces::ComponentSpace);
        Rest->RefreshBoneTransforms();
        Rest->UpdateBounds();
        Rest->SetComponentTickEnabled(false);
    }
    USkinnedMeshComponent* Leader=Falling?static_cast<USkinnedMeshComponent*>(Falling.Get()):Rest.Get();
    WornLayers.SetNum(Safe);
    for(int Slot=Pack;Slot<Safe;++Slot)
    {
        const int Quality=C.Rank(Slot);
        auto& Layer=WornLayers[Slot];
        if(!Quality)
        {
            if(Layer){Layer->DestroyComponent();Layer=nullptr;}
            continue;
        }
        const auto* Key=Dispatch::Names[OutfitModel(Slot,Quality)];
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Trail/SK_%s.SK_%s"),Key,Key));
        if(!ensure(Mesh))continue;
        if(!Layer)
        {
            Layer=NewObject<USkeletalMeshComponent>(this,NAME_None,RF_Transient);
            Passive(Layer);
            Layer->SetupAttachment(Leader);
            Layer->SetSkeletalMesh(Mesh);
            Layer->RegisterComponent();
        }
        else
        {
            if(Layer->GetAttachParent()!=Leader)
                Layer->AttachToComponent(Leader,FAttachmentTransformRules::SnapToTargetIncludingScale);
            if(Layer->GetSkeletalMeshAsset()!=Mesh)Layer->SetSkeletalMesh(Mesh);
        }
        Layer->SetLeaderPoseComponent(Leader,true);
        Layer->bUseAttachParentBound=true;
    }
    // A loose prop has no pickup of its own. Only this body's authoritative
    // inventory can give it to a player, and looting it removes its visual.
    if(!C.Rank(Primary))
    {
        if(FallenProp){ShowSeated(FallenProp,INDEX_NONE);FallenProp->DestroyComponent();FallenProp=nullptr;}
        return;
    }
    if(!FallenProp)
    {
        FallenProp=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Passive(FallenProp);FallenProp->SetupAttachment(Frame);FallenProp->RegisterComponent();
    }
    const int Type=FogService::CurrentModel(Kind(Primary,C.Rank(Primary)),C.Rating.Details[Primary]);
    if(Type<0||Type>=int(UE_ARRAY_COUNT(Dispatch::Names)))return;
    const auto* Key=Dispatch::Names[Type];
    auto* Model=LoadObject<UStaticMesh>(nullptr,*Dispatch::ExhibitPath(Key));
    if(!ensure(Model))return;
    FallenProp->SetStaticMesh(Model);
    ShowSeated(FallenProp,C.Rating.Details[Primary].Seated);
    SetFallenProp(Leader,C);
}
void AFogPoint::SetFallenProp(USkinnedMeshComponent* Leader,const FFogCache& C)
{
    UStaticMesh* Model=FallenProp->GetStaticMesh();
    if(!Model||!Leader)return;
    const auto Side=(Leader->GetSocketLocation(TEXT("Hand_R"))-C.Position).GetSafeNormal2D();
    const FVector Place=C.Position+Side*49.;
    FHitResult Surface;
    if(FloorAt(this,Place+FVector(0,0,38),Surface))
    {
        const auto Up=Surface.ImpactNormal;
        const auto Axis=FVector::CrossProduct(Up,Side.IsNearlyZero()?FVector::RightVector:Side).GetSafeNormal();
        const auto Flat=FRotationMatrix::MakeFromYX(Up,Axis).ToQuat();
        const auto Bounds=Model->GetBounds();
        FallenProp->SetWorldLocationAndRotation(Surface.ImpactPoint+Up*(Bounds.BoxExtent.Y+.35)-
            Flat.RotateVector(Bounds.Origin),Flat);
    }
    else FallenProp->SetRelativeLocation(FVector(0,0,5));
}
