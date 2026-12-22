#include "ClinicRig.h"
#include "ClinicBody.h"
#include "ClinicForm.h"
#include "ClinicShell.h"
#include "RidgeCharacter.h"
#include "RidgeFall.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    void Cosmetic(UPrimitiveComponent& Shape)
    {
        Shape.SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shape.SetGenerateOverlapEvents(false);
        Shape.SetCanEverAffectNavigation(false);
        Shape.SetMobility(EComponentMobility::Movable);
    }

    UInstancedStaticMeshComponent* Effects(ARidgeCharacter& Body,float Shade)
    {
        auto* Layer=NewObject<UInstancedStaticMeshComponent>(&Body);
        Cosmetic(*Layer);
        Layer->SetupAttachment(Body.GetRootComponent());
        Layer->SetCastShadow(false);
        Layer->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_ServiceIndicator.M_ServiceIndicator"));
        auto* Ink=UMaterialInstanceDynamic::Create(Parent,Layer);
        Ink->SetVectorParameterValue(TEXT("Condition"),FLinearColor(Shade,Shade,Shade,1.f));
        Layer->SetMaterial(0,Ink);
        Layer->RegisterComponent();
        return Layer;
    }

    void RefreshLayer(UInstancedStaticMeshComponent& Layer,const TArray<FTransform>& Set)
    {
        if(Layer.GetInstanceCount()==Set.Num())
        {
            if(!Set.IsEmpty())Layer.BatchUpdateInstancesTransforms(0,Set,true,true,true);
            return;
        }
        Layer.ClearInstances();
        if(Set.Num())Layer.AddInstances(Set,false,true,false);
    }
}

void UClinicRig::Clear()
{
    for(auto& Item:Worn)if(IsValid(Item))Item->DestroyComponent();
    Worn.Reset();
    for(auto* Part:{Rim.Get(),Fill.Get(),Dust.Get(),Sparks.Get()})if(IsValid(Part))Part->DestroyComponent();
    Rim=Fill=Dust=Sparks=nullptr;
    Flecks.Reset();NextDrop.Reset();Ticket=0;Fit=0;
}
void UClinicRig::Wear(ARidgeCharacter& Body,const FClinicRecord& Report)
{
    uint32 Key=1;
    for(const auto& Plate:Report.Pads)
        Key=HashCombineFast(Key,Plate.Protects()?Plate.Tier*256+int(Plate.Maximum):0);
    for(int I=3;I<9;I++)Key=HashCombineFast(Key,Report.Valid(I)?1:2);
    if(Key==Fit)return;
    Fit=Key;
    for(auto& Item:Worn)if(IsValid(Item))Item->DestroyComponent();
    Worn.Reset();
    auto* Skin=Body.GetMesh();
    using namespace Clinic;
    auto Mount=[&](int Index,FName Bone,FVector P,FRotator R,FVector Size)
    {
        const auto& Armor=Report.Pads[Index];
        if(!Armor.Protects()||!Report.Valid(FClinicShell::Part(Bone)))return;
        auto* Article=NewObject<UProceduralMeshComponent>(&Body);
        Cosmetic(*Article);
        Article->SetupAttachment(Skin,Bone);
        Article->SetRelativeTransform(FTransform(R,P,Size)*FClinicShell::Reference(Skin->GetSkeletalMeshAsset(),Bone).Inverse());
        FClinicForm Geo;
        if(Index==Helmet)Geo.Helmet(Armor.Tier,Armor.Maximum);
        else Geo.Plate(Armor.Tier,Armor.Maximum);
        Geo.Skin(*Article);
        Article->RegisterComponent();Worn.Add(Article);
    };
    const FRotator Ahead=FRotator::ZeroRotator;
    Mount(Helmet,TEXT("Head"),{0,0,163.5},Ahead,FVector::OneVector);
    for(int J:{-1,1})
    {
        const FRotator Way(0,J<0?180.:0.,0);
        double Outer=12.2;
        const int Start=J>0?Front:Rear;
        for(int Offset=2;Offset>=0;--Offset)
        {
            const int Index=Start+Offset;
            if(!Report.Pads[Index].Protects())continue;
            Outer+=FClinicForm::Depth(Report.Pads[Index].Maximum);
            Mount(Index,TEXT("Chest"),{Outer*J,0,131.},Way,FVector::OneVector);
            Outer+=.42;
        }
        Mount(J>0?AbdFront:AbdRear,TEXT("Spine"),{J*10.6,0,111.},Way,{.64,.92,.68});
        Mount(Side,TEXT("Chest"),{0,15.2*J,125.},{0.,J*90.,0.},{.65,.74,.69});
        const bool L=J<0;
        Mount(Shoulder,L?TEXT("Arm_L"):TEXT("Arm_R"),{-.6,24.4*J,130.},{0.,J*90.,0.},{.61,.72,.77});
        Mount(Foot,L?TEXT("Foot_L"):TEXT("Foot_R"),{7.,12.*J,9.1},{80.,0,0},{.55,.54,.79});
        Mount(Leg,L?TEXT("Thigh_L"):TEXT("Thigh_R"),{8.15,10.*J,73.},Ahead,{.68,.65,1.17});
        Mount(Leg,L?TEXT("Shin_L"):TEXT("Shin_R"),{6.36,12.*J,33.},Ahead,{.64,.54,1.26});
    }
}
FVector UClinicRig::Location(const USkeletalMeshComponent& Skin,const FClinicRecord& Report,const FClinicContact& Hit)
{
    if(Report.Valid(Hit.Region)&&!Hit.Bone.IsNone())
        return Skin.GetSocketTransform(Hit.Bone).TransformPosition(Hit.Local);
    static const FName Near[]={TEXT("Head"),TEXT("Chest"),TEXT("Spine"),TEXT("Arm_L"),TEXT("Arm_R"),
        TEXT("Thigh_L"),TEXT("Thigh_R"),TEXT("Shin_L"),TEXT("Shin_R")};
    if(!Report.Parts.IsValidIndex(Hit.Region))return Skin.GetSocketLocation(TEXT("Chest"));
    if(Report.Valid(Hit.Region))return Skin.GetSocketLocation(Near[Hit.Region]);
    if(Hit.Region>=Clinic::LeftArm&&Hit.Region<Clinic::RegionCount&&Skin.GetWorld())
    {
        const auto* Rules=Skin.GetWorld()->GetSubsystem<UClinicRules>();
        if(Rules&&Rules->Shell)
        {
            int Part=Hit.Region;
            if(Part>=Clinic::LeftCalf&&!Report.Valid(Part-2))Part-=2;
            const auto& Spot=Rules->Shell->Remaining[Part];
            return FClinicShell::Anchor(Skin,Spot.Bone).TransformPosition(Spot.Rest);
        }
    }
    return Skin.GetSocketLocation(TEXT("Chest"));
}
void UClinicRig::Injury(ARidgeCharacter& Body,const FClinicRecord& Report,float Dt)
{
    Age+=Dt;
    auto* Skin=Body.GetMesh();
    TArray<FTransform> Rings,Pins,Light,Dark;
    for(const auto& Hit:Report.Marks)
    {
        if(Hit.Bone.IsNone())continue;
        auto At=Location(*Skin,Report,Hit);
        if(Hit.Ticket>Ticket)
        {
            Ticket=Hit.Ticket;Burst=0;
            if(Report.bMarks)
            {
                Burst=Hit.bBlocked?6:18;
                for(int I=0;I<Burst;I++)
                {
                    const auto V=Wind.VRand()*Wind.FRandRange(42,153)-Hit.Incoming*53.+FVector(0,0,31.);
                    Flecks.Add({At,V,float(Wind.FRandRange(.13f,.33f)),Hit.bBlocked});
                }
            }
        }
        if(!Report.Valid(Hit.Region))continue;
        // Keep the physical contact in bone space. Project the visible dot a few
        // millimetres outwards, past any actual plates above that contact.
        double Distance=.32;
        if(Hit.Surface>=Clinic::Front&&Hit.Surface<=Clinic::Rear3)
        {
            const int First=Hit.Surface<=Clinic::Front3?Clinic::Front:Clinic::Rear;
            for(int I=First;I<First+3;++I)
                if(Report.Pads[I].Protects())Distance+=FClinicForm::Depth(Report.Pads[I].Maximum)+.6;
        }
        else if(Report.Pads.IsValidIndex(Hit.Surface)&&Report.Pads[Hit.Surface].Protects())Distance+=2.;
        const auto Normal=Hit.LocalNormal.IsNearlyZero()?-Hit.Incoming:
            Skin->GetSocketTransform(Hit.Bone).TransformVectorNoScale(Hit.LocalNormal);
        At+=Normal*Distance;
        Rings.Emplace(FQuat::Identity,At,FVector(.029));
        Pins.Emplace(FQuat::Identity,At+Normal*.59,FVector(.020));
    }
    if(Report.bMarks&&Report.Alive()&&!Report.bPaused)
    {
        TSet<int> Active;
        for(int I=0;I<Report.Parts.Num();I++)for(const auto& W:Report.Parts[I].Wounds)
        {
            if(!W.bBleeding)continue;
            Active.Add(W.Id);
            auto& When=NextDrop.FindOrAdd(W.Id);
            if(Age<When)continue;
            const double Step=W.bHeavy?.10:.27;
            When=When>0.?When+Step:Age+Step;
            if(When<=Age)When=Age+Step; // Never burst a backlog after a long frame.
            auto Site=W.Contact;Site.Region=I;
            const auto V=Wind.VRand()*10.+FVector(0,0,-9.);
            Flecks.Add({Location(*Skin,Report,Site),V,.42f,false});Count++;
        }
        for(auto It=NextDrop.CreateIterator();It;++It)if(!Active.Contains(It.Key()))It.RemoveCurrent();
    }
    else NextDrop.Reset();
    if(!Report.bMarks)Flecks.Reset();
    if(Report.Marks.IsEmpty()&&!Report.Bleeding())Flecks.Reset();
    for(int I=Flecks.Num()-1;I>=0;--I)
    {
        auto& F=Flecks[I];F.Left-=Dt;
        if(F.Left<=0){Flecks.RemoveAtSwap(I);continue;}
        F.Velocity.Z-=575.*Dt;F.At+=F.Velocity*Dt;
        (F.bBlocked?Light:Dark).Emplace(FQuat::Identity,F.At,FVector(.011,.011,.016)*FMath::Min(1.f,12.f*F.Left));
    }
    if(!Rim&&Rings.IsEmpty()&&Light.IsEmpty()&&Dark.IsEmpty())return;
    if(!Rim)
    {
        Rim=Effects(Body,.814f);Fill=Effects(Body,.012f);
        Dust=Effects(Body,.05f);Sparks=Effects(Body,1.15f);
    }
    RefreshLayer(*Rim,Rings);RefreshLayer(*Fill,Pins);RefreshLayer(*Dust,Dark);RefreshLayer(*Sparks,Light);
}
void UClinicRig::Fall(ARidgeCharacter& Body,const FClinicContact& Hit)
{
    auto* Skin=Body.GetMesh();
    if(bFallen||!Skin->GetSkeletalMeshAsset())return;
    auto* Model=RidgeFall::BuildFallAsset(Skin,false,Body.Clinical->Exam.Pads[Clinic::Helmet].Protects());
    if(!ensure(Model))return;
    Home=Skin->GetRelativeTransform();Previous=Skin->GetPhysicsAsset();
    bFallen=true;
    Body.GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Skin->SetPhysicsAsset(Model,true);
    Skin->SetCollisionProfileName(TEXT("Ragdoll"));
    Skin->SetCollisionResponseToAllChannels(ECR_Ignore);
    Skin->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Skin->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    Skin->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
    Skin->SetSimulatePhysics(true);
    Skin->SetAllBodiesSimulatePhysics(true);
    Skin->SetAllBodiesPhysicsBlendWeight(1.f);
    const FVector Momentum=Hit.Incoming.GetSafeNormal()*Hit.Force*2.8; // cm/s
    Skin->SetAllPhysicsLinearVelocity(Hit.Velocity+Momentum);
    if(!Momentum.IsNearlyZero())
    {
        const FName Tip=Skin->GetBodyInstance(Hit.Bone)?Hit.Bone:FName(TEXT("Chest"));
        const auto Lever=(Hit.World-Skin->GetCenterOfMass(Tip)).GetClampedToMaxSize(36.);
        Skin->AddAngularImpulseInRadians((Lever^Momentum)*.0018,Tip,true);
    }
    Skin->WakeAllRigidBodies();
}

void UClinicRig::Restore(ARidgeCharacter& Body)
{
    if(!bFallen)return;
    auto* Skin=Body.GetMesh();
    Skin->SetAllBodiesPhysicsBlendWeight(0.f);
    Skin->SetAllBodiesSimulatePhysics(false);
    Skin->SetSimulatePhysics(false);
    Skin->SetCollisionProfileName(TEXT("CharacterMesh"));
    Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Skin->SetPhysicsAsset(Previous,true);
    if(Skin->GetAttachParent()!=Body.GetRootComponent())Skin->AttachToComponent(Body.GetRootComponent(),FAttachmentTransformRules::KeepRelativeTransform);
    Home.SetTranslation(Body.FootPoint()-Body.GetActorLocation());
    Skin->SetRelativeTransform(Home,false,nullptr,ETeleportType::TeleportPhysics);
    Body.GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    bFallen=false;
    Previous=nullptr;
}

void UClinicRig::Update(ARidgeCharacter& Body,UClinicBody& State,float Dt)
{
    const auto& S=State.Exam;
    if(!S.Ready()||!S.bDummy)return;
    if(!S.bDead&&bFallen)Restore(Body);
    const int Mask=State.Drive.Lost;
    if(Mask!=Lost)
    {
        static const FName Bones[]={TEXT("Arm_L"),TEXT("Arm_R"),TEXT("Thigh_L"),TEXT("Thigh_R"),TEXT("Shin_L"),TEXT("Shin_R")};
        for(int I=0;I<6;I++)
        {
            const int Flag=1<<(I+3);
            if(!((Lost^Mask)&Flag))continue;
            if(Mask&Flag)Body.GetMesh()->HideBoneByName(Bones[I],EPhysBodyOp::PBO_None);
            else Body.GetMesh()->UnHideBoneByName(Bones[I]);
        }
        Lost=Mask;
    }
    Wear(Body,S);
    if(!S.bHidden)Injury(Body,S,Dt);
    else
    {
        Flecks.Reset();NextDrop.Reset();
        if(!S.Marks.IsEmpty())Ticket=S.Marks.Last().Ticket;
        for(auto* Layer:{Rim.Get(),Fill.Get(),Dust.Get(),Sparks.Get()})
            if(Layer&&Layer->GetInstanceCount())Layer->ClearInstances();
    }
    if(S.bDead&&!bFallen)Fall(Body,State.DeathHit);
}

void UClinicBody::UpdateRig(ARidgeCharacter& Body,float Dt)
{
    if(!Rig)Rig=NewObject<UClinicRig>(this);
    Rig->Update(Body,*this,Dt);
    bFallen=Rig->bFallen;
}
