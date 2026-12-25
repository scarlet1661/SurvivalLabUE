#include "RidgeController.h"
#include "RidgeArticulation.h"
#include "FogPoint.h"
#include "FogRun.h"
#include "FogShotFX.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Animation/MorphTarget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/HUD.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"

#if !UE_BUILD_SHIPPING
#if WITH_EDITOR
#include "Rendering/SkeletalMeshRenderData.h"
#include "RidgePropShell.h"
#include "RidgeGloveCheck.h"
#include "Rendering/SkinWeightVertexBuffer.h"

namespace
{
    // Look for contacts on the actual moving webbing, not a chest bone or
    // a box around the vest. Check the whole worn mesh for glove clipping.
    bool CheckWebbing(ARidgeCharacter* Subject,int Layer,FString& Detail,bool* UnderLayerClear=nullptr)
    {
        using Shell=RidgeTest::FPropShell;
        auto* Body=Subject->GetMesh();
        auto* Fabric=Subject->Wearables.IsValidIndex(Layer)?Subject->Wearables[Layer].Get():nullptr;
        TArray<FVector3f> Glove,Kit;
        TArray<int8> Parts;
        if(!Fabric||Fabric->LeaderPoseComponent.Get()!=Body||!Fabric->IsVisible()||
            !RidgeTest::GloveSurface(Body,true,Glove,Parts)||!RidgeArticulation::ReadSurface(Fabric,Kit))return false;
        FBox Hands(ForceInit);
        for(int I=0;I<Parts.Num();++I)if(Parts[I]>=0)Hands+=FVector(Glove[I]);
        if(!Hands.IsValid)return false;
        Hands=Hands.ExpandBy(3.);
        const auto& Lod=Fabric->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        TArray<uint32> Indices;
        Lod.MultiSizeIndexContainer.GetIndexBuffer(Indices);
        const auto Local=Fabric->GetComponentTransform().GetRelativeTransform(Body->GetComponentTransform());
        TArray<Shell::FFacet> Straps,Faces;
        for(int I=2;I<Indices.Num();I+=3)
        {
            const int IA=Indices[I-2],IB=Indices[I-1],IC=Indices[I];
            if(!Kit.IsValidIndex(IA)||!Kit.IsValidIndex(IB)||!Kit.IsValidIndex(IC))return false;
            const auto A=Local.TransformPosition(FVector(Kit[IA]));
            const auto B=Local.TransformPosition(FVector(Kit[IB]));
            const auto C=Local.TransformPosition(FVector(Kit[IC]));
            const FBox Box=FBox(ForceInit)+A+B+C;
            if(!Box.Intersect(Hands)||((B-A)^(C-A)).SizeSquared()<1.e-10)continue;
            Faces.Add({A,B-A,C-A,Box});
            const auto& Positions=Lod.StaticVertexBuffers.PositionVertexBuffer;
            const auto Ref=(Positions.VertexPosition(IA)+Positions.VertexPosition(IB)+Positions.VertexPosition(IC))/3.f;
            if(Ref.Z>127.f&&Ref.Z<148.f&&FMath::Abs(Ref.Y)<15.f&&Ref.X>0.f)Straps.Add(Faces.Last());
        }
        double Gap[12];for(double& D:Gap)D=3.;
        for(int J=0;J<Parts.Num();++J)
        {
            const int Digit=Parts[J];
            if(Digit>=0)Gap[Digit]=Shell::Nearest(Straps,FVector(Glove[J]),Gap[Digit]);
        }
        int Contacts[2]={},Cuts[2]={};
        for(int D=0;D<12;++D)if(D%6&&Gap[D]<.8)++Contacts[D/6];
        Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0].MultiSizeIndexContainer.GetIndexBuffer(Indices);
        for(int I=2;I<Indices.Num();I+=3)
        {
            const int A=Indices[I-2],B=Indices[I-1],C=Indices[I];
            if(Parts[A]<0||Parts[B]<0||Parts[C]<0)continue;
            const FVector V[]={FVector(Glove[A]),FVector(Glove[B]),FVector(Glove[C])};
            const FBox Bounds=FBox(ForceInit)+V[0]+V[1]+V[2];
            for(const auto& Face:Faces)
            {
                if(!Bounds.Intersect(Face.Box))continue;
                FVector Point,Normal;
                const auto Intersects=[&](int J)
                {
                    return FMath::SegmentTriangleIntersection(V[J],V[(J+1)%3],Face.A,Face.A+Face.U,Face.A+Face.V,Point,Normal);
                };
                if(Intersects(0)||Intersects(1)||Intersects(2)){++Cuts[Parts[A]/6];break;}
            }
        }
        Detail=FString::Printf(TEXT("faces %d contacts %d/%d cuts %d/%d gap %.2f %.2f %.2f %.2f %.2f | %.2f %.2f %.2f %.2f %.2f"),
            Straps.Num(),Contacts[0],Contacts[1],Cuts[0],Cuts[1],Gap[1],Gap[2],Gap[3],Gap[4],Gap[5],Gap[7],Gap[8],Gap[9],Gap[10],Gap[11]);
        // The vest under a carrier must be clear too, but does not need to
        // touch the fingertips that rest on the outer carrier straps.
        if(UnderLayerClear)*UnderLayerClear=!Faces.IsEmpty()&&FMath::Max(Cuts[0],Cuts[1])<12;
        // A hooked glove also needs a thumb and index close enough to
        // hold the web. Two trailing fingers alone can pass the old test.
        const double Pinch=FMath::Max(FMath::Max(Gap[1],Gap[2]),FMath::Max(Gap[7],Gap[8]));
        return !Straps.IsEmpty()&&Pinch<1.05&&FMath::Min(Contacts[0],Contacts[1])>=3&&FMath::Max(Cuts[0],Cuts[1])<12;
    }

    // The coat-mounted straps should touch the shoulder. Only the rigid
    // upper pack, including its lifting loop, must clear the helmet.
    bool Headroom(USkeletalMeshComponent* Hat,USkeletalMeshComponent* PackLayer,FString& Result)
    {
        TArray<FVector3f> Lid,Bag;
        if(!RidgeArticulation::ReadSurface(Hat,Lid)||!RidgeArticulation::ReadSurface(PackLayer,Bag))return false;
        if(!PackLayer->LeaderPoseComponent.IsValid()||Hat->LeaderPoseComponent!=PackLayer->LeaderPoseComponent)return false;
        const auto& Data=PackLayer->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        const auto* Weights=PackLayer->GetSkinWeightBuffer(0);
        if(!Weights)return false;
        TArray<FVector3f> Upper;
        const auto& Ref=PackLayer->GetSkeletalMeshAsset()->GetRefSkeleton();
        const int PackId=Ref.FindBoneIndex(TEXT("Pack"));
        const auto& Rest=Data.StaticVertexBuffers.PositionVertexBuffer;
        for(const auto& Section:Data.RenderSections)
        {
            const int Key=Section.BoneMap.IndexOfByKey(PackId);
            if(Key==INDEX_NONE)continue;
            for(uint32 K=Section.BaseVertexIndex;K<Section.BaseVertexIndex+Section.NumVertices;++K)
            {
                const FVector3f R=Rest.VertexPosition(K);
                if(R.Z<119.f||R.X> -9.f)continue;
                if(Weights->GetBoneIndex(K,0)!=Key||Weights->GetBoneWeight(K,0)==0)continue;
                Upper.Add(Bag[K]);
            }
        }
        if(Upper.Num()<80||Lid.Num()<80)return false;
        // Use the deformed vertices on the same component-space axes.
        // A narrow gap can disappear in a side projection when leaning.
        float Gap=-1.e6f;
        FVector3f N=FVector3f::UpVector;
        auto Try=[&](FVector3f Axis)
        {
            Axis.Normalize();
            float Lo=1.e6f,Hi=-1.e6f;
            for(const auto& H:Lid)Lo=FMath::Min(Lo,H|Axis);
            for(const auto& P:Upper)Hi=FMath::Max(Hi,P|Axis);
            if(Lo-Hi>Gap){Gap=Lo-Hi;N=Axis;}
        };
        for(int D=0;D<=105;D+=15)
        {
            const float Angle=D*(UE_PI/180.f);
            for(int J=-1;J<=1;++J)Try({FMath::Cos(Angle),J*.35f,FMath::Sin(Angle)});
        }
        for(float Step=.18f;Step>.004f;Step*=.5f)
        {
            const auto Start=N;
            const auto Across=FVector3f::CrossProduct(Start,FVector3f::RightVector).GetSafeNormal();
            const auto Side=FVector3f::CrossProduct(Across,Start);
            for(int I=-1;I<=1;++I)for(int J=-1;J<=1;++J)
                if(I||J)Try(Start+Step*(Across*float(I)+Side*float(J)));
        }
        Result=FString::Printf(TEXT("separation=%.3f"),Gap);
        return Gap>.15f;
    }

    // Measure post-skin surfaces against both exported components. Every point
    // of the bag must be in front of the carrier plane, including the harness.
    bool CarryFit(USkeletalMeshComponent* Body,const TArray<FVector3f>& Skin,
        const TArray<TObjectPtr<USkeletalMeshComponent>>& Layers,UStaticMeshComponent* Spare,
        UStaticMeshComponent* Sleeve,const TArray<TObjectPtr<UStaticMeshComponent>>& Bands,bool Bag,FString& Report)
    {
        using namespace FogStore;
        if(!Spare||!Sleeve||!Spare->GetStaticMesh()||!Sleeve->GetStaticMesh()||
            Spare->GetAttachSocketName()!=(Bag?FName(TEXT("Pack")):FName(TEXT("Chest")))||
            Sleeve->GetAttachParent()!=Spare)return false;
        if(Bands.Num()!=8)return false;
        FVector Start[8],End[8];
        double Seat[8]={1000.,1000.,1000.,1000.,1000.,1000.,1000.,1000.};
        for(int I=0;I<Bands.Num();++I)
        {
            auto* Strip=Bands[I].Get();
            if(!Strip||!Strip->GetStaticMesh()||Strip->GetAttachParent()!=Spare||
               Strip->IsCollisionEnabled()||!Strip->IsVisible())return false;
            auto T=Strip->GetRelativeTransform();
            Start[I]=T.GetTranslation();
            End[I]=T.TransformPosition(FVector(100.,0.,0.));
        }
        for(int I:{0,3})
        {
            if(!End[I].Equals(Start[I+1],.24)||!Start[I].Equals(Start[I+2],.24))return false;
        }
        if(!End[4].Equals(Start[6],.21)||!End[5].Equals(Start[7],.21))return false;
        double ShellGap=1000.,Deep=0.;
        int Worst=-1;
        for(auto* Prop:{Spare,Sleeve})
        {
            const RidgeTest::FPropShell Shape(Prop);
            if(Shape.Faces.IsEmpty())return false;
            for(int Slot:{0,Pack,Vest,Rig,Helmet,Headset})
            {
                auto* Layer=Slot?Layers[Slot].Get():Body;
                if(!Layer)continue;
                TArray<FVector3f> Points;
                if(Slot&&(!Layer->IsVisible()||Layer->LeaderPoseComponent.Get()!=Body||
                    !RidgeArticulation::ReadSurface(Layer,Points)))return false;
                const auto ToPart=Layer->GetComponentTransform().GetRelativeTransform(Prop->GetComponentTransform());
                for(const auto& P:Slot?Points:Skin)
                {
                    const FVector V=ToPart.TransformPosition(FVector(P));
                    if(Prop==Spare&&(Bag?Slot==Pack:(!Slot||Slot==Vest)))
                    {
                        for(int I:{1,2,6,7})
                            Seat[I]=FMath::Min(Seat[I],FMath::PointDistToSegment(V,Start[I],End[I]));
                    }
                    if(Slot==Pack)ShellGap=FMath::Min(ShellGap,Shape.Bounds.Min.Y-V.Y);
                    const double D=Shape.Inset(V);
                    if(D>Deep){Deep=D;Worst=Slot;}
                }
            }
        }
        Report=FString::Printf(TEXT("packClear=%.3f burial=%.3f layer=%d"),Bag?ShellGap:-1.,Deep,Worst);
        Report+=FString::Printf(TEXT(" keeper=%.2f,%.2f,%.2f,%.2f"),Seat[1],Seat[2],Seat[6],Seat[7]);
        // Check the centreline of each return against the deformed surface.
        // A line farther than one centimetre from all points can leave an
        // exposed end even when the rifle itself clears the bag.
        for(int I:{1,2,6,7})if(Seat[I]>1.)return false;
        return (!Bag||(ShellGap>.02&&ShellGap<2.))&&Deep<.05;
    }

    struct FStockShell : RidgeTest::FPropShell
    {
        TArray<FFacet> Pad;
        explicit FStockShell(UStaticMeshComponent* Prop) : FPropShell(Prop,TEXT("FactoryStock"))
        {
            // The rubber heel and raised treads form the last centimetre
            // of the stock. Measure against their actual surface.
            for(const auto& F:Faces)
                if(F.Box.Max.X<=Bounds.Min.X+1.)
                    Pad.Add(F);
        }
        double PadDistance(const FVector& Point,double Best)const
        {
            return Nearest(Pad,Point,Best);
        }
    };
}
#endif
// Foot contact is measured in the world, not relative to the capsule. A
// stationary boot must not appear to slide when the camera reverses.
// Read each joint relative to its own parent. Moving the whole rifle, or
// changing the camera, cannot produce a passing finger measurement.
struct FFogGloveArc
{
    int Samples=0;
    FQuat Start[4],Last[4];
    double Range[4]{},Peak[4]{},GripGap=0.;
    FVector SupportGrip{};
    bool Sample(const ARidgeCharacter& Walker)
    {
        const auto* Mesh=Walker.GetMesh();
        const auto* Motion=Cast<USilverMotion>(Mesh->GetAnimInstance());
        const bool Short=Walker.UsingSidearm();
        if(!Motion||!Mesh->GetSkeletalMeshAsset())return false;
        if(Short)
        {
            if(!Walker.SideFrame||!Walker.SideFrame->IsVisible()||Walker.SideFrame->GetAttachSocketName()!=TEXT("Hand_R"))return false;
            const auto Hand=Walker.SideFrame->GetComponentTransform().InverseTransformPosition(Mesh->GetSocketLocation(TEXT("Hand_L")));
            if(!Samples)SupportGrip=Hand;
            GripGap=FMath::Max(GripGap,FVector::Dist(SupportGrip,Hand));
        }
        else if(!Walker.LinkProp||!Walker.LinkProp->IsVisible())return false;
        const auto& Ref=Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
        const auto& Pose=Motion->EvaluatedPose();
        static const FName Joints[]={TEXT("Middle_02_L"),TEXT("Middle_02_R"),TEXT("Hand_L"),TEXT("Hand_R")};
        for(int I=0;I<4;++I)
        {
            const int Bone=Mesh->GetBoneIndex(Joints[I]);
            if(Bone<=0)return false;
            const FQuat Local=Mesh->GetBoneTransform(Ref.GetParentIndex(Bone),FTransform::Identity).GetRotation().Inverse()*
                Mesh->GetBoneTransform(Bone,FTransform::Identity).GetRotation();
            if(!Samples)Start[I]=Last[I]=Local;
            Range[I]=FMath::Max(Range[I],FMath::RadiansToDegrees(Start[I].AngularDistance(Local)));
            Peak[I]=FMath::Max(Peak[I],FMath::RadiansToDegrees(Last[I].AngularDistance(Local)));
            Last[I]=Local;
            if(I>=2&&!Short)
            {
                const auto Grip=Walker.LinkProp->GetComponentTransform().TransformPosition(Pose.GripTarget(I==2?-1:1));
                GripGap=FMath::Max(GripGap,FVector::Dist(Grip,Mesh->GetSocketLocation(Joints[I])));
            }
        }
        ++Samples;
        return true;
    }
};

struct FFogStepProbe
{
    FFogGloveArc Glove[6];
    FVector LooseAt[2]{},LastJoint[2]{};
    double MaxJointStep=0.;
    int GloveFrame=0;
    int32 KneeStart=0,KneeSpent=0;
    uint32 KneeBrass=0;
    FVector Last[2]{},PreviousHip{};
    bool Grounded[2]{};
    int Count=0,Landings=0;
    double Slip=0.,Jump=0.,HipStep=0.,WristError=0.;
    FVector PreviousHand{};
    double PeakHandSpeed=0.,LeadSum=0.,Back=999.,Front=-999.,LowPad=999.,HighPad=-999.;
    int Cruise=0;
    FVector FootBone[2]{};
    double FlatSlip=0.,RollSpeed=0.,StepSpeed=0.,Redirect=0.,HipSpeed=0.;
    int FlatSamples[2]{},WeightedTurn=0,MovingCharge=0;
    void Sample(const ARidgeCharacter& Walker)
    {
        const auto* Mesh=Walker.GetMesh();
        const auto Hip=Mesh->GetSocketLocation(TEXT("Pelvis"))-Walker.FootPoint();
        if(Count)HipStep=FMath::Max(HipStep,FMath::Abs(PreviousHip.Z-Hip.Z));
        PreviousHip=Hip;
        for(int I=0;I<2;++I)
        {
            const auto& Foot=Walker.Contact[I];
            if(Count&&Foot.bPlanted)
            {
                const double Shift=FVector::Distance(Foot.World,Last[I]);
                if(Grounded[I])Slip=FMath::Max(Slip,Shift);
                else {Jump=FMath::Max(Jump,Shift);++Landings;}
            }
            Grounded[I]=Foot.bPlanted;
            Last[I]=Foot.World;
        }
        const auto* Motion=Cast<USilverMotion>(Mesh->GetAnimInstance());
        if(!Motion||!Walker.LinkProp||!Walker.LinkProp->IsVisible())WristError=999.;
        else
        {
            const auto& Sampled=Motion->EvaluatedPose();
            const int Side=Sampled.HandSide>0.f?-1:1;
            const auto Wrist=Mesh->GetSocketLocation(Side<0?TEXT("Hand_L"):TEXT("Hand_R"));
            const auto Grip=Walker.LinkProp->GetComponentTransform().TransformPosition(Sampled.GripTarget(Side));
            WristError=FMath::Max(WristError,FVector::Dist(Wrist,Grip));
        }
        ++Count;
    }
};

namespace
{
    // Integrate the actual response at two frame rates, with a shot every
    // fifth 30 Hz tick. No random level or player state is consumed here.
    bool CheckResponse(const FogStore::FBalance& Gun)
    {
        FRidgeRecoil Slow,Fast,Single,Steady;
        float Up=0,Wide=0,Low=0,Loose=0,Supported=0;
        for(int N=0;N<120;++N)
        {
            if(N<40&&N%5==0)
            {
                for(auto* R:{&Slow,&Fast,&Single,&Steady})
                    R->Fire(Gun.Vertical,Gun.Horizontal,Gun.Stability,R==&Single?2.58f:1.f,1.f,N?.1667f:5.f,14);
            }
            Slow.Tick(1.f/30.f);
            for(int J=0;J<4;++J)Fast.Tick(1.f/120.f);
            if(FVector::Dist(Slow.Sights(),Fast.Sights())>.0005)return false;
            Single.Tick(1.f/30.f);Steady.Tick(1.f/30.f);
            const auto A=Slow.Sights();
            Up=FMath::Max(Up,float(A.X));Wide=FMath::Max(Wide,float(FMath::Abs(A.Y)));
            Low=FMath::Min(Low,float(A.X));
            if(N<4)
            {
                Loose=FMath::Max(Loose,float(Single.Sights().Size()));
                Supported=FMath::Max(Supported,float(Steady.Sights().Size()));
            }
        }
        UE_LOG(LogTemp,Display,TEXT("RESPONSE_TRACE profile=%d peak=%.4f lateral=%.4f low=%.4f single=%.4f steady=%.4f"),
            Gun.Vertical,Up,Wide,Low,Loose,Supported);
        return Up>.6f&&Wide>.04f&&Low<-.01f&&Slow.Sights().Size()<.004&&Loose>Supported*2.38f;
    }
}

void ARidgeController::MotionBench()
{
    using namespace FogStore;
    auto* Ch=Runner();
    auto* Run=Fog();
    if(!Ch||!Ch->LinkProp||!Run||!Run->bReady)return;
    auto& W=Run->Player();
    auto& S=Run->R();
    const auto& P=Ch->Pose;
    auto* Move=Ch->GetCharacterMovement();
    auto* Mesh=Ch->GetMesh();
    auto Tap=[&](FKey Key){Inject(Key,true);Inject(Key,false);};
    auto Check=[&](bool Ok,const FString& Name)
    {
        Require(Ok,Name);
        if(!Ok)
        {
            UE_LOG(LogTemp,Error,TEXT("MOTION_FAIL stage=%d case=%d elapsed=%.3f local=%s vel=%s stance=%d transit=%d shot=%d"),
                Stage,Subtest,Elapsed,*(Ch->FootPoint()-KitOrigin).ToCompactString(),*Ch->GetVelocity().ToCompactString(),
                int(Ch->Stance),int(Ch->Transit.Kind),W.Charge);
            EndBench();
        }
        return Ok;
    };
    const FVector Ground(0,0,1900);
    struct FCoverPose { double Distance,Yaw=0.,Pitch=0.; bool Low=false,Aim=false; };
    static constexpr FCoverPose Cover[]={
        {109},{88},{68},{52},{36},{36,0,0,true,true},{68,0,0,true},{36,0,-22,false,true},
        {36,41},{36,-41},{52,32},{52,-32},{36,49,-14,true,true},{36,-49,-14,true,true},
        {68,28,0,true},{68,-28,0,true},{36,20},{36,-20},
        {68,20},{68,-20},{77,28},{77,-28},{79,28,-10,true,true},{79,-28,-10,true,true},
        {80,41},{80,-41},{60,41},{60,-41},{52,56},{52,-56},{68,46},{68,-46},
        {36,55},{36,-55},{68,0,0,true,true},{68,0,0,false,true},
        {81,23},{81,-23},{84,15},{84,-15}
    };
    constexpr int32 PosesPerSide=UE_ARRAY_COUNT(Cover);
    static constexpr FCoverPose Handoffs[]={
        {36},{36,41},{36,-41},{36,0,0,true,true},{36,41,-14,true,true},{36,-41,-14,true,true},
        {52,32},{52,-32},{68,20},{68,-20},{80},{77,28},{77,-28}
    };
    auto BarrelGap=[&]()
    {
        // Signed clearance from the solid half-planes at the wall lip.
        // The smallest gap along the segment must be at an end or where
        // the distances to the front and top surface are equal.
        const auto A=Ch->LinkProp->GetComponentTransform().TransformPosition(FVector(-8,0,8));
        const auto B=Ch->SignalPoint();
        const auto Gap=[&](const FVector& V){return FMath::Max(KitOrigin.X+68.-V.X,V.Z-KitOrigin.Z-160.);};
        const double Span=(B.X-A.X)+(B.Z-A.Z);
        double Result=FMath::Min(Gap(A),Gap(B));
        if(FMath::Abs(Span)>1.e-6)
        {
            const double T=((KitOrigin.X+68.-A.X)-(A.Z-KitOrigin.Z-160.))/Span;
            if(T>0.&&T<1.)Result=FMath::Min(Result,Gap(FMath::Lerp(A,B,T)));
        }
        return float(Result);
    };
#if WITH_EDITOR
    auto CheckCoveredHands=[&]()
    {
        FString Why;
        double Leading=-UE_DOUBLE_BIG_NUMBER;
        const bool Clear=RidgeTest::GloveSeparation(Mesh,Why,&Leading);
        const double Margin=KitOrigin.X+68.-Leading;
        if(!Clear||Margin<0.)
            Require(false,FString::Printf(TEXT("stance %d/%d grip %.2f glove to wall %.3f %s"),Stage,Subtest,P.GripSide(),Margin,*Why));
        ++SamplePatches;
    };
#endif
    auto MagazineGap=[&]()
    {
        const auto* Installed=Ch->MagazineProp.Get();
        if(!Installed||!Installed->IsVisible()||!Installed->GetStaticMesh())return -200.f;
        // The magazine hangs below the top of this wall. Test the complete
        // installed part independently of the rotating barrel centreline.
        const auto Bounds=Installed->GetStaticMesh()->GetBoundingBox().TransformBy(Installed->GetComponentTransform());
        return float(KitOrigin.X+68.-Bounds.Max.X);
    };
    auto Slab=[&](const FVector& Centre,const FVector& Size,double Grade)
    {
        auto* Object=NewObject<UStaticMeshComponent>(Run);
        Object->SetMobility(EComponentMobility::Movable);
        Object->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        Object->SetWorldLocationAndRotation(Centre,FRotator(Grade,0,0));
        Object->SetWorldScale3D(Size/100.);
        Object->SetCollisionProfileName(TEXT("BlockAll"));
        Object->SetCanEverAffectNavigation(false);
        Object->RegisterComponent();
        return Object;
    };
    auto Stand=[&](FVector Here)
    {
        ResetHeld();
        Ch->Modifiers(false,false,0,0,false);
        Ch->SetPosture(ERidgeStance::Standing,false);
        Move->StopMovementImmediately();
        Ch->SetActorLocationAndRotation(Here+FVector(0,0,95),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator::ZeroRotator);
        Move->SetMovementMode(MOVE_Walking);
        Move->bForceNextFloorCheck=true;
    };
    auto Obstacle=[&](FVector Base,double Height,double Depth)
    {
        auto* Wall=GetWorld()->SpawnActor<ARidgeBarrier>(Base+FVector(68+Depth,0,Height*.5),FRotator::ZeroRotator);
        if(!Check(Wall!=nullptr,TEXT("isolated climb face")))return false;
        Wall->Shape->SetBoxExtent({Depth,140,Height*.5},true);
        Wall->Lane=7;Wall->Tags.AddUnique(TEXT("Obstacle"));
        auto* Skin=Slab(Wall->GetActorLocation(),FVector(2*Depth,280,Height),0);
        Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        return true;
    };
    const auto Feet=Ch->FootPoint();
    if(Stage>=282&&Stage<=285&&Ch->Transit.IsClimb()&&Ch->LinkProp->IsVisible()&&P.Ledge.Point>0.f)
    {
        const auto* LiveMagazine=Ch->MagazineProp.Get();
        if(!LiveMagazine||!LiveMagazine->GetStaticMesh()||!LiveMagazine->IsVisible()){Check(false,TEXT("climb magazine missing"));return;}
        const auto Bounds=LiveMagazine->GetStaticMesh()->GetBoundingBox().TransformBy(LiveMagazine->GetComponentTransform());
        const auto& Edge=Ch->Transit.Lip;
        const float Gap=FMath::Max(Edge.X-Bounds.Max.X,Bounds.Min.Z-Edge.Z);
        KitMin=FMath::Min(KitMin,Gap);
        if(Gap<1.5f)UE_LOG(LogTemp,Display,TEXT("LEDGE_MAG lane=%d t=%.3f point=%.2f gap=%.2f x=%.2f z=%.2f"),
            Subtest,Ch->TransitAlpha(),P.Ledge.Point,Gap,Edge.X-Bounds.Max.X,Bounds.Min.Z-Edge.Z);
    }
    const auto Velocity=Ch->GetVelocity();
    const bool Ramps=FParse::Param(FCommandLine::Get(),TEXT("RidgeRampView"));
    const bool HandMotion=FParse::Param(FCommandLine::Get(),TEXT("RidgeHandMotion"));
    const bool SequenceShot=Ramps&&FParse::Param(FCommandLine::Get(),TEXT("RidgeMotionClip"));
#if WITH_EDITOR
    const auto Survey=[&]()
    {
        // The upper face of the surveyed slab is independent of the pawn's floor result.
        const FVector Normal=FRotator(Subtest==1?-16.:Subtest==2?16.:0.,0,0).Quaternion().GetUpVector();
        return FPlane(Ground+FVector(0,1300*Subtest,-20)+Normal*20.,Normal);
    };
#endif
    if(Ramps&&((Stage>=11&&Stage<=14)||Stage>=120))
    {
        auto* Observer=Cast<ACameraActor>(GetViewTarget());
        if(!Observer){Check(false,TEXT("lost external ramp lens"));return;}
        const FVector View=Feet+(Stage>=120?FVector(-27.,0.,35.):FVector(0.,0.,80.));
        const FVector Lens=View+FVector(24.,226.,-13.);
        Observer->SetActorLocationAndRotation(Lens,(View-Lens).Rotation());
        if(SequenceShot&&(Stage==11||Stage==12||Stage==13))
            TakeFrame(FString::Printf(TEXT("load-%04d"),StepProbe->Count++));
    }
    const auto Grip=[&](){return Mesh->GetMorphTarget(TEXT("Grip_R"));};
    const auto Cup=[&](){return Mesh->GetMorphTarget(TEXT("Cup_L"));};
    if(HandMotion&&StepProbe&&(Stage==6||Stage==7||Stage==13||Stage==252||Stage==254))
    {
        const int Row=Stage==252?4:Stage==254?5:Stage==13?(Subtest==0?2:Subtest==1&&Elapsed>.46?3:-1):Stage==6?0:1;
        if(Row>=0&&!StepProbe->Glove[Row].Sample(*Ch))
        {Check(false,TEXT("visible weapon and animated wrist and finger chains"));return;}
        if(Ramps)
        {
            auto* Lens=Cast<ACameraActor>(GetViewTarget());
            if(!Lens){Check(false,TEXT("hand motion observer"));return;}
            const FVector Aim=(Mesh->GetSocketLocation(TEXT("Hand_L"))+Mesh->GetSocketLocation(TEXT("Hand_R")))*.5;
            const auto Eye=Aim+FVector(65.,Subtest==1?-100.:100.,14.);
            Lens->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        }
        const int Frame=FMath::FloorToInt(Elapsed*12.);
        const int Mark=Stage*1000+Subtest*100+Frame;
        if(Mark!=StepProbe->GloveFrame)
        {
            StepProbe->GloveFrame=Mark;
            TakeFrame(FString::Printf(TEXT("glove-%d-%d-%02d"),Stage,Subtest,Frame));
        }
    }
    // Include the intermediate angles as well as the hard stops. The neck
    // reaches its limit well before the player's view reaches its limit.
    using EPosture=ERidgeStance;
    struct FMountView { EPosture Stance; float Pitch; };
    constexpr auto OnFoot=EPosture::Standing,Squat=EPosture::Low,Lying=EPosture::Prone;
    constexpr FMountView MountViews[]={
        {OnFoot,0},{OnFoot,0},{OnFoot,0},{OnFoot,-35},{Squat,0},{Lying,0},{OnFoot,0},{OnFoot,0},
        {Squat,-46},{Lying,27},{Squat,-72},{Squat,43},{Lying,-17},
        {OnFoot,0},{OnFoot,0},{OnFoot,0},{OnFoot,0},{OnFoot,0}, // right and left grips
        {Squat,-23},{Squat,20},{Lying,-8},{Lying,12},{OnFoot,-19},{OnFoot,28},
        {OnFoot,-46},{OnFoot,-59},{OnFoot,-72},{OnFoot,43},{OnFoot,58},{OnFoot,72},
        {Squat,-34},{Squat,-58},{Squat,-64},{Squat,32},{Squat,58},{Squat,72},
        {Lying,43},{Lying,58},{Lying,72}
    };
    constexpr FMountView MatchedViews[]={
        {Lying,0},{Lying,27},{OnFoot,0},{Lying,72},{Squat,58},{OnFoot,58}
    };
    constexpr FMountView MixedViews[]={{Lying,0},{Lying,27},{Lying,72},{Squat,58}};
    constexpr int PackTiers=3;
    constexpr int FirstPack=UE_ARRAY_COUNT(MountViews);
    constexpr int FirstMixed=FirstPack+PackTiers*UE_ARRAY_COUNT(MatchedViews);
    constexpr int FirstTurn=FirstMixed+PackTiers*UE_ARRAY_COUNT(MixedViews);
    constexpr FMountView Turns[]={{Lying,0},{Squat,58},{OnFoot,0},{Lying,72}};
    constexpr int TurnKits=5;
    constexpr int ShoulderViewsPerSide=FirstTurn+TurnKits*UE_ARRAY_COUNT(Turns);
    const auto Yaw=[&](){return FRotator::NormalizeAxis(Ch->GetActorRotation().Yaw);};
    switch(Stage)
    {
    case 0:
    {
        if(Elapsed<.76)return;
        if(!Check(S.bPractice&&!S.bEnded&&W.Charge==30&&P.bFirst&&Voyage()->Ledger.Revision==0,
            TEXT("isolated live field loadout, common player rig")))return;
        const auto A=Balance(1,{}),B=Balance(2,{}),C=Balance(3,{}),D=Balance(-1,{});
        FFogSpec Brace;Brace.Butt=2;Brace.Grip=1;Brace.Guard=2;
        const auto E=Balance(2,Brace);
        if(!Check(A.RaiseTime()<C.RaiseTime()&&B.Vertical<A.Vertical&&B.Horizontal<C.Horizontal&&B.Stability>A.Stability&&
            D.Velocity<A.Velocity&&A.Velocity<B.Velocity&&C.Velocity>B.Velocity&&D.MOA>A.MOA&&B.MOA>C.MOA&&
            B.RPM()!=C.RPM()&&E.Vertical<B.Vertical&&E.Horizontal<B.Horizontal&&E.Stability>B.Stability&&E.MOA<B.MOA,
            TEXT("three actions and relief loadout have distinct handling, rate, speed, grouping and physical part changes")))return;
        for(const auto& Gun:{A,B,C,D})if(!Check(CheckResponse(Gun),
            FString::Printf(TEXT("30/120Hz recoil, crossing and release, one-hand loss, %d m/s"),Gun.Velocity)))return;
        FFogBodyState Patient;
        auto Exert=[&](float Speed){Patient.Update(.01f,100.f,Speed,0,0,1.f,100.f,100.f);};
        for(int I=0;I<10;++I)Exert(540);
        const float TapBeat=Patient.Beat;
        for(int I=0;I<290;++I)Exert(540);
        const float Running=Patient.Beat;
        for(int I=0;I<120;++I)Exert(0);
        const float Easing=Patient.Beat;
        for(int I=0;I<2250;++I)Exert(0);
        if(!Check(FMath::Abs(TapBeat-71.f)<.05f&&Running>99.f&&Easing>95.f&&Patient.Beat<72.f,
            FString::Printf(TEXT("BPM 0.10s %.1f 3s %.1f after 1.2s %.1f recovered %.1f"),TapBeat,Running,Easing,Patient.Beat)))return;
        // Keep one real rival available for the observer runs below.
        for(auto& Other:S.Runners)if(Other.Id)
        {
            if(auto* AI=Other.Pilot.Get()){AI->StopRace();AI->SetActorTickEnabled(false);}
            Other.NextPlan=Other.NextSignal=1.e5f;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeCrowdProfile")))
        {
            if(!Check(!FApp::UseFixedTimeStep()&&S.Runners.Num()==9&&GetViewTarget()==Ch,
                TEXT("live frame clock, local view and eight opponents")))return;
            Stand(FVector(-4820,0,0)); // Both maps use the west entrance.
            Subtest=0;Advance(200);break;
        }
        Slab(Ground-FVector(0,0,20),{4200,1500,40},0);
        for(int N=1;N<=2;++N)Slab(Ground+FVector(0,1300*N,-20),{3600,780,40},N==1?-16:16);
        Stand(Ground-FVector(1300,0,0));
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFormView")))
        {
            if(!Check(S.Runners.Num()>1&&S.Runners[1].Body.IsValid()&&S.Runners[1].Pilot.IsValid(),
                TEXT("primary form observer has a second field rig")))return;
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
            auto& Peer=S.Runners[1];
            Run->Abort(Peer);Peer.Target=INDEX_NONE;
            auto* Subject=Peer.Body.Get();
            Subject->GetCharacterMovement()->StopMovementImmediately();
            Subject->SetActorLocationAndRotation(Ground+FVector(0,0,95),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Peer.Pilot->SetControlRotation(FRotator::ZeroRotator);
            Subject->bClose=true;
            Subject->Modifiers(false,false,0,0,false);
            Subject->GetMesh()->SetForcedLOD(1);
            Subtest=FParse::Param(FCommandLine::Get(),TEXT("RidgeSleeve"))?1:0;Advance(320);return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeSingleArm")))
        {
            auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
            if(!Check(Lens!=nullptr,TEXT("one-arm observer")))return;
            Ch->View=ERidgeCamera::Follow;
            Lens->GetCameraComponent()->bConstrainAspectRatio=false;
            Lens->GetCameraComponent()->SetFieldOfView(49);
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
            SetViewTarget(Lens);
            Subtest=0;Advance(290);return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeLedgePoint")))
        {
            Subtest=0;ClockProbe=S.Sent;Advance(280);return;
        }
        const bool ReviewSteps=FParse::Param(FCommandLine::Get(),TEXT("RidgeStepView"));
        const bool ReviewTurn=FParse::Param(FCommandLine::Get(),TEXT("RidgeTurnView"));
        if(ReviewTurn||ReviewSteps||FParse::Param(FCommandLine::Get(),TEXT("RidgeRunView")))
        {
            auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
            if(!Check(Lens&&Ch->Pack(),TEXT("observer for running load comparison")))return;
            Ch->View=ERidgeCamera::Follow;
            Lens->GetCameraComponent()->bConstrainAspectRatio=false;
            Lens->GetCameraComponent()->SetFieldOfView(72);
            if(ReviewTurn)
            {
                const auto Eye=Ch->FootPoint()+FVector(305,-174,105);
                Lens->SetActorLocationAndRotation(Eye,(Ch->FootPoint()+FVector(0,0,88)-Eye).Rotation());
                Lens->GetCameraComponent()->SetFieldOfView(55);
            }
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
            SetViewTarget(Lens);
            ClockProbe=0;Subtest=0;Advance(ReviewTurn?240:ReviewSteps?220:210);break;
        }
        const bool ReviewRig=FParse::Param(FCommandLine::Get(),TEXT("RidgeRigView"));
        const bool ReviewCollar=FParse::Param(FCommandLine::Get(),TEXT("RidgeCollarView"));
        if(ReviewRig||ReviewCollar||FParse::Param(FCommandLine::Get(),TEXT("RidgeShoulderView")))
        {
            auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
            if(!Check(Lens&&S.Runners.IsValidIndex(1)&&S.Runners[1].IsActive(),TEXT("shoulder review uses a live opponent")))return;
            Lens->GetCameraComponent()->bConstrainAspectRatio=false;
            Lens->GetCameraComponent()->SetFieldOfView(44);
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
            SetViewTarget(Lens);
            Subtest=0;Advance(ReviewRig?180:ReviewCollar?190:80);break;
        }
        Advance();break;
    }
    // Inspect the same actual field assembly at eye, shoulder and glove distance.
#include "FogSleeveCheck.inl"
    // One relief rifle and three primary families with factory and two accessory sets.
    case 320: case 321: case 322: case 323: case 324: case 325: case 326:
    {
        const int Family=Subtest?(Subtest-1)%3+1:0;
        const int Kit=Subtest?(Subtest-1)/3:0;
        auto& Peer=S.Runners[1];
        auto* Subject=Peer.Body.Get();
        if(!Subject||!Subject->LinkProp){Check(false,TEXT("field model subject lost"));return;}
        if(Stage==320)
        {
            W.Worn.Rank[Primary]=Family?Family:-1;
            auto& Part=W.Worn.Details[Primary];
            Part.Mod=Part.Sight=Part.Guard=Part.Butt=Part.Grip=Kit;
            Ch->DressOutfit(W.Worn,false,W.OtherMagazine);
            Run->ApplyCargo(W);
            Peer.Worn=W.Worn;
            Subject->DressOutfit(Peer.Worn,false,Peer.OtherMagazine);
            Advance();return;
        }
        if(Stage==321)
        {
            if(Elapsed<.85)return;
            static const TCHAR* BodyNames[]={TEXT("SM_FieldLoan"),TEXT("SM_LineLink"),TEXT("SM_HillShade"),TEXT("SM_TideStone")};
            UStaticMesh* Model=Ch->LinkProp->GetStaticMesh();
            if(!Check(Model&&Model->GetName().StartsWith(BodyNames[Family])&&Subject->LinkProp->GetStaticMesh()==Model&&
                GetViewTarget()==Ch&&P.bFirst&&Ch->LinkProp->IsVisible()&&Subject->LinkProp->IsVisible(),
                FString::Printf(TEXT("matched primary %d kit %d player %s peer %s"),Family,Kit,*GetNameSafe(Model),
                    *GetNameSafe(Subject->LinkProp->GetStaticMesh()))))return;
            const FVector Size=Model->GetBoundingBox().GetSize();
            if(!Check(Size.X>50&&Size.X<145&&Size.Y<25&&Size.Z<55&&Ch->LinkProp->GetNumMaterials()>1,
                FString::Printf(TEXT("body span %.2f x %.2f x %.2f cm materials %d"),Size.X,Size.Y,Size.Z,Ch->LinkProp->GetNumMaterials())))return;
            if(!Check(Ch->HeldLayers.Num()==(Kit?FogStore::Mounts:0)&&Ch->HeldLayers.Num()==Subject->HeldLayers.Num(),
                TEXT("same set of fitted parts on both rigs")))return;
            for(int I=0;I<Ch->HeldLayers.Num();++I)
            {
                const auto* Local=Ch->HeldLayers[I].Get();
                const auto* External=Subject->HeldLayers[I].Get();
                if(!Check(Local&&External&&Local->GetStaticMesh()&&External->GetStaticMesh()==Local->GetStaticMesh()&&
                    Local->IsVisible()&&External->IsVisible()&&Local->GetAttachParent()==Ch->LinkProp&&External->GetAttachParent()==Subject->LinkProp,
                    FString::Printf(TEXT("matching visible attachment %d"),I)))return;
            }
            TakeFrame(FString::Printf(TEXT("form-eye-%02d"),Subtest));
            Advance();return;
        }
        if(Elapsed<.15)return;
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        if(Stage==322)
        {
            Lens=GetWorld()->SpawnActor<ACameraActor>();
            if(!Check(Lens!=nullptr,TEXT("primary form lens")))return;
            Lens->GetCameraComponent()->bConstrainAspectRatio=false;
            Lens->GetCameraComponent()->SetFieldOfView(45);
            SetViewTarget(Lens);
        }
        if(!Lens){Check(false,TEXT("lost primary inspection lens"));return;}
        if(Stage==322||Stage==324)
        {
            const auto Model=Subject->LinkProp->GetComponentTransform();
            const FVector Point=Model.TransformPosition(Stage==322?FVector(12,0,3):FVector(26,0,3));
            const FVector Orbit=Model.TransformVectorNoScale(Stage==322?FVector(5,145,12):FVector(25,-64,13));
            Lens->SetActorLocationAndRotation(Point+Orbit,(-Orbit).Rotation());
        }
        if(Stage==323)
        {
            TakeFrame(FString::Printf(TEXT("form-side-%02d"),Subtest));
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeSleeve"))){Advance(330);return;}
        }
        if(Stage==325)TakeFrame(FString::Printf(TEXT("form-detail-%02d"),Subtest));
        if(Stage==326)
        {
            SetViewTarget(Ch);Lens->Destroy();
            if(++Subtest<10){Advance(320);return;}
            Check(true,TEXT("completed four primary close views"));EndBench();return;
        }
        Advance();return;
    }
    case 290:
        if(Elapsed<.95)return;
        if(!Check(P.SwitchHands==0&&(P.HandSide<0)==(Subtest!=0)&&Ch->LinkProp->IsVisible(),TEXT("shoulder ready before release")))return;
        StepProbe=MakeShared<FFogStepProbe>();
        ClockProbe=-1;bObserved=false;
        Inject(EKeys::MiddleMouseButton,true);Inject(EKeys::RightMouseButton,true);
        Advance();return;
    case 291: case 292: case 293: case 294: case 295: case 296:
    {
        auto& Sample=*StepProbe;
        const int FreeSide=Subtest?1:-1;
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        const auto* Anim=Cast<USilverMotion>(Mesh->GetAnimInstance());
        if(!Lens||!Anim||!Ch->LinkProp->IsVisible()){Check(false,TEXT("missing active arm rig"));return;}
        const FVector Chest=Mesh->GetSocketLocation(TEXT("Chest"));
        const FVector Look=Chest+FVector(7,0,-9);
        const FVector At=Look+FVector(175.,FreeSide*158.,10.);
        Lens->SetActorLocationAndRotation(At,(Look-At).Rotation());
        const FVector Joint[]={Mesh->GetSocketLocation(Subtest?TEXT("Forearm_R"):TEXT("Forearm_L"))-Chest,
                               Mesh->GetSocketLocation(Subtest?TEXT("Hand_R"):TEXT("Hand_L"))-Chest};
        const auto Hand=Mesh->GetSocketLocation(Subtest?TEXT("Hand_L"):TEXT("Hand_R"));
        const auto Expected=Ch->LinkProp->GetComponentTransform().TransformPosition(Anim->EvaluatedPose().GripTarget(-FreeSide));
        Sample.WristError=FMath::Max(Sample.WristError,FVector::Dist(Hand,Expected));
        for(int I=0;I<2;++I)
        {
            if(Sample.Count)Sample.MaxJointStep=FMath::Max(Sample.MaxJointStep,FVector::Dist(Sample.LastJoint[I],Joint[I]));
            Sample.LastJoint[I]=Joint[I];
        }
        ++Sample.Count;
        const int Picture=FMath::FloorToInt(Elapsed*8.);
        if(Picture!=ClockProbe)
        {
            ClockProbe=Picture;
            TakeFrame(FString::Printf(TEXT("arm-%d-%d-%02d"),Subtest,Stage-290,Picture));
        }
        const double D0=FVector::Dist(Sample.LooseAt[0],Joint[0]),D1=FVector::Dist(Sample.LooseAt[1],Joint[1]);
        if(Stage==291)
        {
            if(Elapsed<.65)return;
            if(!Check(P.Single>.98&&FreeSide*Joint[1].Y>16.&&Joint[1].Z< -18.,TEXT("empty hand hangs clear of rifle")))return;
            Sample.LooseAt[0]=Joint[0];Sample.LooseAt[1]=Joint[1];
            Inject(EKeys::Down,true);Advance();return;
        }
        if(Stage==292)
        {
            if(Elapsed<1.12)return;
            Inject(EKeys::Down,false);
            if(!Check(P.Single>.98&&P.LookPitch< -31.&&D0>1.5&&D1>3.,
                FString::Printf(TEXT("look down with free elbow %.2f wrist %.2f cm, pitch %.2f"),D0,D1,P.LookPitch)))return;
            Tap(EKeys::LeftShift);Advance();return;
        }
        if(Stage==293)
        {
            if(Elapsed<.68)return;
            if(!Check(P.Single>.98&&P.Crouch>.94&&D0>4.&&D1>9.&&Joint[1].Y*FreeSide>24.,
                FString::Printf(TEXT("low elbow %.2f wrist %.2f cm, outside %.2f"),D0,D1,Joint[1].Y*FreeSide)))return;
            Tap(EKeys::LeftShift);Inject(EKeys::Up,true);Advance();return;
        }
        if(Stage==294)
        {
            if(Elapsed<1.38)return;
            Inject(EKeys::Up,false);
            if(!Check(P.Crouch<.03&&P.LookPitch>6.&&Ch->bSingleAim,TEXT("rise and point up")))return;
            Tap(EKeys::SpaceBar);Advance();return;
        }
        if(Stage==295)
        {
            if(Move->IsFalling())
            {
                if(Ch->bSingleAim||Ch->bClose){Check(false,TEXT("pointing active in air"));return;}
                if(P.Single<.02&&D1>15.)bObserved=true;
            }
            if(Elapsed<1.5)return;
            if(!Check(bObserved&&P.Single>.98&&Move->IsMovingOnGround(),TEXT("jump guards the rifle then frees support arm on landing")))return;
            Inject(EKeys::RightMouseButton,false);Inject(EKeys::MiddleMouseButton,false);Advance();return;
        }
        if(Elapsed<.75)return;
        const auto GripAt=Ch->LinkProp->GetComponentTransform().TransformPosition(Anim->EvaluatedPose().GripTarget(FreeSide));
        const double ReturnGap=FVector::Dist(GripAt,Joint[1]+Chest);
        if(!Check(P.Single<.01&&ReturnGap<1.&&Sample.WristError<1.&&Sample.MaxJointStep<19.,
            FString::Printf(TEXT("side %d over %d frames, main gap %.3f, support return %.3f, max elbow/wrist step %.2f cm"),
                FreeSide,Sample.Count,Sample.WristError,ReturnGap,Sample.MaxJointStep)))return;
        if(!Subtest){Tap(EKeys::H);++Subtest;Advance(290);return;}
        Require(Voyage()->Ledger.Revision==0&&W.Charge==30,TEXT("completed bilateral one-arm transitions"));
        EndBench();return;
    }
    case 280:
    {
        const bool Low=Subtest==2;
        KitOrigin=Ground+FVector(-1300+Subtest*700,0,0);
        Stand(KitOrigin);
        if(!Obstacle(KitOrigin,Low?55.:Subtest?160.:108.,Low?22.:101.))return;
        if((Subtest==1)!=Ch->Pack()->bLeftHand)Tap(EKeys::H);
        bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.6f;
        KitMin=100.f;bObserved=false;Advance();return;
    }
    case 281:
    {
        if(Elapsed<.7f)return;
        FRidgeTransit Plan;
        const auto Wanted=Subtest==2?ERidgeAction::Vault:ERidgeAction::Climb;
        if(!Check(Ch->ProbeLedge(Plan)==ERidgeApproach::Grip&&Plan.Kind==Wanted&&
            Ch->LinkProp->IsVisible()&&P.SwitchHands==0&&P.HandSide==(Subtest==1?-1.f:1.f),
            FString::Printf(TEXT("armed at obstacle %d, type %d hand %.1f"),Subtest,int(Plan.Kind),P.HandSide)))return;
        if(!Subtest)Inject(EKeys::MiddleMouseButton,true);
        Inject(EKeys::SpaceBar,true);Advance();return;
    }
    case 282:
        if(!Ch->Transit.IsClimb()&&Elapsed<.52f)return;
        if(!Check(Ch->Transit.IsClimb(),TEXT("point trial entered transit")))return;
        if(Subtest)
        {
            Inject(EKeys::RightMouseButton,true);
            Inject(EKeys::MiddleMouseButton,true);
        }
        Inject(Subtest==1?EKeys::Left:EKeys::Right,true);
        Advance();return;
    case 283:
    {
        const bool Low=Subtest==2,Left=Subtest==1;
        const float A=Ch->TransitAlpha();
        if(A<.31f&&Ch->Transit.IsClimb())return;
        Inject(Left?EKeys::Left:EKeys::Right,false);
        Inject(EKeys::LeftMouseButton,true);
        TakeFrame(FString::Printf(TEXT("ledge-%d-point"),Subtest));
        if(!Check(Ch->Transit.IsClimb()&&!Ch->bClose&&Ch->AimZoom()<.01f&&Ch->ScopeBlend()<.01f&&
            (Low?!Ch->bSingleAim&&Ch->bFreeLook:Ch->bSingleAim&&P.Single>.95f&&Ch->LinkProp->IsVisible()),
            FString::Printf(TEXT("independent ledge point %d weight=%.2f shown=%d zoom=%.2f"),Subtest,P.Single,
                Ch->LinkProp->IsVisible(),Ch->AimZoom())))return;
        if(!Low)
        {
            const auto Fixed=Mesh->GetSocketLocation(Left?TEXT("Hand_R"):TEXT("Hand_L"));
            const auto Free=Mesh->GetSocketLocation(Left?TEXT("Hand_L"):TEXT("Hand_R"));
            const FVector Pad=Ch->Transit.Lip+FVector(-1,Left?P.Ledge.Span:-P.Ledge.Span,4);
            const auto Frame=Ch->LinkProp->GetComponentTransform();
            const double Slip=FVector::Distance(Pad,Fixed);
            const double Gap=FVector::Distance(Frame.TransformPosition(P.GripTarget(Left?-1:1)),Free);
            const double AimError=FMath::Abs(FMath::FindDeltaAngleDegrees(Frame.Rotator().Yaw,Ch->AimHeading().Yaw));
            const FVector View=Ch->AimHeading().UnrotateVector(Frame.GetLocation()-Ch->FieldEye());
            UE_LOG(LogTemp,Display,TEXT("LEDGE_POSE %d view=%s hand=%s axis=%s"),Subtest,*View.ToCompactString(),
                *(Free-Ch->Transit.Lip).ToCompactString(),*Frame.Rotator().ToCompactString());
            if(!Check(Slip<4.&&Gap<.5&&Free.Z>Pad.Z+10.&&View.X>24.&&FVector::Distance(Free,Pad)>34.&&AimError<2.&&
                FMath::Abs(Ch->GetActorRotation().Yaw)<.5&&Ch->FreeYaw*(Left?-1:1)>6.&&Ch->SignalPoint().Z>Pad.Z,
                FString::Printf(TEXT("ledge support %d slip=%.2f grip=%.2f yaw=%.2f eye=%.2f muzzle=%.2f"),
                    Subtest,Slip,Gap,AimError,Ch->FreeYaw,Ch->SignalPoint().Z-Pad.Z)))return;
            ProbeOrigin=Fixed;
        }
        Tap(EKeys::H);
        Advance();return;
    }
    case 284:
        if(Elapsed<.068f)return;
        if(!Check(Ch->Transit.IsClimb()&&W.Charge==30&&S.Sent==ClockProbe&&!bLiveTrigger&&
            !Ch->HasWeaponSupport(true)&&!Ch->bClose&&Ch->AimZoom()<.01f&&Ch->Pack()->bLeftHand==(Subtest==1)&&
            (Subtest==2||FVector::Distance(ProbeOrigin,Mesh->GetSocketLocation(Subtest?TEXT("Hand_R"):TEXT("Hand_L")))<2.),
            TEXT("no fire or zoom and planted palm stays put")))return;
        Inject(EKeys::MiddleMouseButton,false);Inject(EKeys::RightMouseButton,false);
        Inject(EKeys::SpaceBar,false);Advance();return;
    case 285:
        if(Ch->Transit.IsClimb()&&Elapsed<2.f)return;
        if(Elapsed<.51f)return;
        if(!Check(!Ch->Transit.IsBusy()&&Move->IsMovingOnGround()&&!bLiveTrigger&&!Ch->bSingleAim&&
            P.Single<.01f&&Ch->LinkProp->IsVisible()&&W.Charge==30&&S.Sent==ClockProbe&&
            FMath::Abs(Feet.Z-Ground.Z-(Subtest==2?0.:Subtest?160.:108.))<3.,
            TEXT("settled without delayed trigger or stale pointing")))return;
        if(Subtest!=2)Require(KitMin>1.5f&&KitMin<100.f,
            FString::Printf(TEXT("ledge magazine clearance lane %d minimum %.2f cm"),Subtest,KitMin));
        Inject(EKeys::LeftMouseButton,false);
        if(++Subtest<3){Advance(280);return;}
        Require(Voyage()->Ledger.Revision==0,TEXT("completed ledge pointing on both sides and a low vault"));
        EndBench();return;
    case 240: TurnBench(false);return;
    case 220: case 221: case 222: case 223: case 224: case 225: case 226:
    case 227: case 228: case 229: case 230: case 231: case 232: case 233: case 234:
    {
        // One continuous take. Reverse during a real reload, brake, reverse
        // sideways, then crouch during both a settled and a moving wide step.
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        if(!Lens){Check(false,TEXT("missing stride observer"));return;}
        const FVector Look=Feet+FVector(0,0,89);
        const FVector Eye=Look+FVector(332.,-194.,16.);
        Lens->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
        const int Sample=FMath::FloorToInt(Elapsed*12);
        if(ClockProbe<Sample)
        {
            ClockProbe=Sample;
            TakeFrame(FString::Printf(TEXT("step-%d-%02d"),Stage-220,Sample));
        }
        if(Stage==220)
        {
            if(Elapsed<.65f)return;
            if(!Check(Move->IsMovingOnGround()&&W.Charge==30&&W.ReadyMag()>=0&&Run->Pulse(0)&&W.Charge==29,
                TEXT("partially used magazine before moving reload")))return;
            StepProbe=MakeShared<FFogStepProbe>();
            Inject(EKeys::W,true);ClockProbe=0;Advance();return;
        }
        auto& Probe=*StepProbe;
        const FVector Hip=Mesh->GetSocketLocation(TEXT("Pelvis"))-Feet;
        const auto L=Mesh->GetSocketLocation(TEXT("Foot_L")),R=Mesh->GetSocketLocation(TEXT("Foot_R"));
        const auto& A=Ch->Contact[0];const auto& B=Ch->Contact[1];
        const double Hz=1./GetWorld()->GetDeltaSeconds();
        if(W.Activity==EFogActivity::Charge&&Velocity.X< -40.)++Probe.MovingCharge;
        for(int I=0;I<2;++I)
        {
            auto& Before=Probe.FootBone[I];
            const auto Foot=I?R:L;
            if(Probe.Count&&Probe.Grounded[I]&&Ch->Contact[I].bPlanted)
            {
                const double Distance=FVector::Dist2D(Foot,Before);
                // A rolling ankle moves around the ball or heel. Check the
                // unwrapped shoe separately over the level running surface.
                if(Stage<=227&&FMath::Max(Before.Z,Foot.Z)-Feet.Z<6.72)
                {
                    ++Probe.FlatSamples[I];
                    Probe.FlatSlip=FMath::Max(Probe.FlatSlip,Distance);
                }
                if(Stage==223&&FMath::Abs(Velocity.X)<80.)
                {
                    ++Probe.WeightedTurn;
                    Probe.RollSpeed=FMath::Max(Probe.RollSpeed,Distance*Hz);
                }
            }
            if(Stage==229||Stage==233)
                Probe.Redirect=FMath::Max(Probe.Redirect,FMath::Abs(Foot.X-Before.X)*Hz);
            if(Stage>=228)Probe.StepSpeed=FMath::Max(Probe.StepSpeed,FVector::Dist(Foot,Before)*Hz);
            Before=Foot;
        }
        if(Probe.Count&&Stage<228)Probe.HipSpeed=FMath::Max(Probe.HipSpeed,FVector::Dist(Probe.PreviousHip,Hip)*Hz);
        Probe.Sample(*Ch);
        UE_LOG(LogTemp,Verbose,TEXT("STEP_PATH %d %.4f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %.3f %.3f %.3f %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),
            Stage,Elapsed,Feet.X,Feet.Y,Hip.X,Hip.Y,Hip.Z,Velocity.X,Velocity.Y,
            int(A.bPlanted),L.X,L.Y,L.Z-Feet.Z,int(B.bPlanted),R.X,R.Y,R.Z-Feet.Z,P.ReloadPhase,P.Reach,P.Crouch,P.Focus);
        switch(Stage)
        {
        case 221:
            if(Elapsed<.85f)return;
            if(!Check(Velocity.X>100.,TEXT("on the move before R")))return;
            Tap(EKeys::R);break;
        case 222:
            if(Elapsed<.72f)return;
            if(!Check(Velocity.X>50.&&W.Activity==EFogActivity::Charge&&P.ReloadPhase>0.f,TEXT("walking through magazine removal")))return;
            Inject(EKeys::W,false);Inject(EKeys::S,true);break;
        case 223:
            if(Elapsed<3.4f)return;
            if(!Check(Velocity.X< -60.&&W.Activity==EFogActivity::None&&W.Charge==30&&W.Worn.Assigned(Rifle(0,29))==1,
                TEXT("moving backward with new magazine and old one stored once")))return;
            Inject(EKeys::S,false);break;
        case 224: case 227:
            if(Elapsed<.82f)return;
            if(!Check(Velocity.Size2D()<1.&&A.bPlanted&&B.bPlanted,TEXT("two settled feet at stop")))return;
            if(Stage==224)Inject(EKeys::A,true);
            else {Inject(EKeys::RightMouseButton,true);Inject(EKeys::LeftAlt,true);Inject(EKeys::D,true);}
            break;
        case 225:
            if(Elapsed<.88f)return;
            if(!Check(Velocity.Y< -85.,TEXT("left strafe before reversing")))return;
            Inject(EKeys::A,false);Inject(EKeys::D,true);break;
        case 226:
            if(Elapsed<1.08f)return;
            if(!Check(Velocity.Y>85.,TEXT("right strafe after reversing")))return;
            Inject(EKeys::D,false);break;
        case 228: case 232:
            if(Elapsed<(Stage==228?.68f:.17f))return;
            if(!Check(Stage==228?P.Reach>.98f&&P.Focus>.9f:P.Reach<-.05f,TEXT("step active before Shift")))return;
            Tap(EKeys::LeftShift);break;
        case 229: case 233:
            if(Elapsed<.65f)return;
            if(!Check(P.Crouch>.99f&&P.Focus>.9f&&(Stage==229?P.Reach>.98f:P.Reach<-.98f),
                TEXT("held step and sight survive Shift")))return;
            Inject(Stage==229?EKeys::D:EKeys::A,false);Inject(EKeys::LeftAlt,false);
            Inject(EKeys::RightMouseButton,false);break;
        case 230: case 234:
            if(Elapsed<.78f)return;
            if(!Check(FMath::Abs(P.Reach)<.01f&&A.bPlanted&&B.bPlanted,TEXT("feet return under hips after release")))return;
            if(Stage==234)
            {
                Require(Probe.MovingCharge>3&&Probe.FlatSamples[0]>12&&Probe.FlatSamples[1]>12&&Probe.FlatSlip<.12,
                    FString::Printf(TEXT("reverse reload for %d frames, flat plant %d/%d worst shift %.3f cm"),
                        Probe.MovingCharge,Probe.FlatSamples[0],Probe.FlatSamples[1],Probe.FlatSlip));
                Require(Probe.WeightedTurn&&Probe.RollSpeed<50.&&Probe.HipSpeed<180.,
                    FString::Printf(TEXT("braking ankle %.2f cm/s across %d frames, pelvis %.2f cm/s"),
                        Probe.RollSpeed,Probe.WeightedTurn,Probe.HipSpeed));
                Require(Probe.Redirect<160.&&Probe.StepSpeed<350.,
                    FString::Printf(TEXT("wide crouch redirects %.2f cm/s, peak step %.2f cm/s"),
                        Probe.Redirect,Probe.StepSpeed));
                Require(Probe.Landings>=6&&Probe.Slip<.05&&Fails==0,FString::Printf(
                    TEXT("completed moving reload and step reversals, %d contacts, slide %.3f cm, height step %.3f cm"),
                    Probe.Landings,Probe.Slip,Probe.HipStep));
                EndBench();return;
            }
            Tap(EKeys::LeftShift);break;
        case 231:
            if(Elapsed<.6f)return;
            Inject(EKeys::RightMouseButton,true);Inject(EKeys::LeftAlt,true);Inject(EKeys::A,true);break;
        }
        ClockProbe=0;Advance();return;
    }
    case 210: case 211: case 212: case 213:
    {
        // Four passes over the same lane. The rifle moves through the
        // actual pack, then the pack is loaded and the same rifle re-fitted.
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        if(!Lens){Check(false,TEXT("lost running observer"));return;}
        const FVector Look=Feet+FVector(0,0,90);
        const FVector Eye=Look+FVector(202.,-346.,48.);
        Lens->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
        const int Sample=FMath::FloorToInt(Elapsed*10);
        if(ClockProbe<Sample)
        {
            ClockProbe=Sample;
            TakeFrame(FString::Printf(TEXT("run-%d-%d-%02d"),Subtest,Stage-210,Sample));
        }
        const bool Rifle=Subtest==0||Subtest==3;
        const float Kg=Ch->FieldMass+Ch->Pack()->Kg();
        if(Stage==210)
        {
            if(Elapsed<.6f)return;
            if(!Check(!P.bFirst&&Move->IsMovingOnGround()&&Ch->LinkProp->IsVisible()==Rifle&&
                W.bEquipped==Rifle&&(Rifle?P.Carry>.99f:P.Carry<.01f),
                FString::Printf(TEXT("run outfit %d %.2f kg carry %.2f"),Subtest,Kg,P.Carry)))return;
            StepProbe=MakeShared<FFogStepProbe>();
            Tap(EKeys::CapsLock);Inject(EKeys::W,true);ClockProbe=0;Advance();return;
        }
        const auto Bone=[&](FName Name){return Mesh->GetSocketLocation(Name)-Feet;};
        const auto Shoulder=Bone(TEXT("Arm_R"));
        const auto Chest=Bone(TEXT("Chest"));
        const auto Hand=Bone(TEXT("Hand_L"));
        const auto Elbow=Bone(TEXT("Forearm_L"));
        const auto Gun=Ch->LinkProp->GetComponentTransform();
        const auto Socket=Rifle?Gun.InverseTransformPosition(Shoulder+Feet):FVector::ZeroVector;
        UE_LOG(LogTemp,Verbose,TEXT("RUN_STEP %d %d %.4f %.2f %.2f %.2f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f"),
            Subtest,Stage,Elapsed,Kg,Velocity.X,P.Carry,Chest.X-Bone(TEXT("Pelvis")).X,Shoulder.Z-Chest.Z,
            Hand.X-Chest.X,Hand.Y-Chest.Y,Hand.Z-Chest.Z,Elbow.X-Chest.X,Elbow.Y-Chest.Y,Elbow.Z-Chest.Z,Socket.Z,P.LinkRotation.Pitch);
        if(Stage==211||Stage==212)
        {
            auto& Probe=*StepProbe;
            const auto LocalHand=Hand-Chest;
            if(Probe.Count)Probe.PeakHandSpeed=FMath::Max(Probe.PeakHandSpeed,
                FVector::Dist(LocalHand,Probe.PreviousHand)/GetWorld()->GetDeltaSeconds());
            Probe.PreviousHand=LocalHand;
            Probe.Sample(*Ch);
            if(Stage==211)
            {
                if(Elapsed>.91f)
                {
                    Probe.LeadSum+=Chest.X-Bone(TEXT("Pelvis")).X;
                    ++Probe.Cruise;
                    Probe.Back=FMath::Min(Probe.Back,LocalHand.X);
                    Probe.Front=FMath::Max(Probe.Front,LocalHand.X);
                    Probe.LowPad=FMath::Min(Probe.LowPad,Socket.Z);
                    Probe.HighPad=FMath::Max(Probe.HighPad,Socket.Z);
                }
                if(Elapsed<1.65f)return;
                if(!Check(Ch->Sprinting()&&Velocity.X>370.&&P.Run>.95f,TEXT("run reaches sprint")))return;
                const double Swing=Probe.Front-Probe.Back;
                const double Lead=Probe.LeadSum/FMath::Max(1,Probe.Cruise);
                if(!Check(Probe.Cruise>10&&(Rifle?(Swing>1.&&Swing<8.&&Probe.LowPad>7.&&Probe.HighPad<16.):Swing>12.),
                    FString::Printf(TEXT("cruise %d, hand sweep %.2f cm, pad Z %.2f..%.2f cm"),
                        Subtest,Swing,Probe.LowPad,Probe.HighPad)))return;
                if(Subtest<2)KitOrigin[Subtest]=Lead;
                else if(!Check(Lead>KitOrigin[3-Subtest]+.35,
                    FString::Printf(TEXT("load shifts chest over pelvis %.2f to %.2f cm"),KitOrigin[3-Subtest],Lead)))return;
                Inject(EKeys::W,false);ClockProbe=0;Advance();return;
            }
            if(Elapsed<.8f)return;
            if(!Check(Probe.PeakHandSpeed<300.&&P.RunHold<.05f,
                FString::Printf(TEXT("wrist settles after run %d, peak %.2f cm/s"),Subtest,Probe.PeakHandSpeed)))return;
            if(!Check(Velocity.Size2D()<1&&P.Run<.03f&&(!Rifle||Probe.WristError<1.),
                FString::Printf(TEXT("stopped after run %d in %d samples, support wrist %.3f cm"),Subtest,Probe.Count,
                    Rifle?Probe.WristError:0.)))return;
            if(Subtest==3)
            {
                Require(W.Charge==30&&W.bEquipped&&Fails==0,TEXT("completed running load comparison"));
                EndBench();return;
            }
            if(Subtest==0)
            {
                if(!Check(Run->ChangeWear(Kind(Primary,W.Worn.Rank[Primary]),INDEX_NONE,true)&&!W.bEquipped,
                    TEXT("stowed running rifle")))return;
            }
            else if(Subtest==1)
            {
                // The stored rifle takes eight cells. Fill the remaining
                // shapes with plates, regulators and small optics in turn.
                for(int K:{PlateKind(3),Regulator,Optics})
                    while(Ch->FieldMass+Ch->Pack()->Kg()<Kg+8.f&&Run->FitsExtra(W,K))
                    {
                        W.Spares.Add(K);Run->ApplyCargo(W);
                    }
                if(!Check(Ch->FieldMass+Ch->Pack()->Kg()>Kg+5.f,
                    FString::Printf(TEXT("filled pack %.2f to %.2f kg"),Kg,Ch->FieldMass+Ch->Pack()->Kg())))return;
            }
            else
            {
                const int Tile=W.Layout.IndexOfByPredicate([](const FFogTile& T){return IsGear(T.Kind)&&SlotOf(T.Kind)==Primary;});
                if(!Check(Tile>=0&&Run->ChangeWear(W.Layout[Tile].Kind,INDEX_NONE,false,Tile)&&W.bEquipped,
                    TEXT("refitted running rifle from pack")))return;
            }
            ClockProbe=0;Advance();return;
        }
        if(Elapsed<.8f)return;
        Stand(Ground-FVector(1300,0,0));++Subtest;ClockProbe=0;Advance(210);return;
    }
    case 200: case 201: case 202: case 203:
    {
        // Keep the same map, HUD, local first-person rig and eight ticking
        // characters. Only move the four outer runners out of view.
        // Reverse order for the second comparison to expose warm-up bias.
        constexpr int Counts[]={4,8,8,4};
        constexpr int Samples=500;
        const int Visible=Counts[Subtest];
        if(Stage==200)
        {
            for(int I=1;I<=8;++I)
            {
                auto& Peer=S.Runners[I];
                auto* Actor=Peer.Body.Get();
                auto* Pilot=Peer.Pilot.Get();
                if(!Check(Peer.IsActive()&&Actor&&Pilot,TEXT("crowd opponent joined")))return;
                Run->Abort(Peer);Peer.Target=INDEX_NONE;
                Peer.NextPlan=Peer.NextSignal=1.e5f;
                Peer.Worn.Rank[Primary]=2;
                for(int Slot:{FogStore::Pack,Vest,Rig,Helmet,Headset})Peer.Worn.Rank[Slot]=2;
                Actor->DressOutfit(Peer.Worn,false,Peer.OtherMagazine);
                const double Lateral=(I%2?1:-1)*(65+130*((I-1)/2));
                const FVector Here=I<=Visible?FVector(-3925.,Lateral,95.):FVector(-4720.,Lateral*2.,95.);
                const FRotator Facing(0.,180.+(I%2?15.:-15.),0.);
                auto* Travel=Actor->GetCharacterMovement();
                Travel->StopMovementImmediately();
                Actor->SetActorLocationAndRotation(Here,Facing,false,nullptr,ETeleportType::TeleportPhysics);
                Travel->SetMovementMode(MOVE_Walking);Travel->bForceNextFloorCheck=true;
                Pilot->SetControlRotation(Facing);
                Actor->bClose=I%2==0;
            }
            Advance();break;
        }
        if(Stage==201)
        {
            if(Elapsed<1.f)return;
            // Read the actual mesh decisions before the timing window. Do not force a level here.
            if(Subtest==1)
            {
                for(int I=1;I<=Visible;++I)
                {
                    const auto* Actor=S.Runners[I].Body.Get();
                    if(!Actor)continue;
                    FString LODTrace;
                    for(const auto& Layer:Actor->Wearables)
                    {
                        if(!Layer||!Layer->GetSkeletalMeshAsset())continue;
                        LODTrace+=FString::Printf(TEXT(" %s=%d"),*Layer->GetSkeletalMeshAsset()->GetName(),Layer->GetPredictedLODLevel());
                    }
                    const auto* ObservedMesh=Actor->GetMesh();
                    const auto& View=PlayerCameraManager->GetCameraLocation();
                    const auto Radius=ObservedMesh->Bounds.SphereRadius;
                    const double Distance=FVector::Distance(View,ObservedMesh->Bounds.Origin);
                    UE_LOG(LogTemp,Display,TEXT("CROWD_LOD i=%d dist=%.1f r=%.1f projected=%.3f body=%d%s"),
                        I,Distance,Radius,Radius/FMath::Max(Distance,1.),ObservedMesh->GetPredictedLODLevel(),*LODTrace);
                }
            }
            TakeFrame(FString::Printf(TEXT("crowd-%d-%d"),Subtest,Visible));
            Advance();break;
        }
        if(Stage==202)
        {
            if(Elapsed<1.5f)return;
            FrameTimes.Reset(Samples);SamplePatches=0;
            ClockProbe=FPlatformTime::Seconds();
            Advance();break;
        }
        const double Now=FPlatformTime::Seconds();
        FrameTimes.Add(float(1000.*(Now-ClockProbe)));ClockProbe=Now;
        // Check actual onscreen rendering, not shadow visibility. No log
        // writes, disk captures or synchronous GPU readbacks while timing.
        int Rendered=0;
        const double Cutoff=GetWorld()->GetTimeSeconds()-.25;
        for(int I=1;I<=8;++I)
        {
            auto* Actor=S.Runners[I].Body.Get();
            if(!Actor||!S.Runners[I].IsActive()){Check(false,TEXT("lost a crowd actor"));return;}
            if(Actor->GetMesh()->GetLastRenderTimeOnScreen()<Cutoff)continue;
            bool Equipped=I<=Visible&&Actor->LinkProp&&Actor->LinkProp->IsVisible();
            for(int Slot:{FogStore::Pack,Vest,Rig,Helmet,Headset})
            {
                const auto* Layer=Actor->Wearables.IsValidIndex(Slot)?Actor->Wearables[Slot].Get():nullptr;
                Equipped&=Layer&&Layer->IsVisible()&&Layer->LeaderPoseComponent.Get()==Actor->GetMesh();
            }
            if(Equipped)++Rendered;
            else {Check(false,FString::Printf(TEXT("unexpected or unequipped crowd actor %d"),I));return;}
        }
        if(Rendered==Visible)++SamplePatches;
        if(FrameTimes.Num()<Samples)break;
        FrameTimes.Sort();
        double Total=0.;int Long=0;
        for(float Ms:FrameTimes){Total+=Ms;Long+=Ms>1000./30.;}
        UE_LOG(LogTemp,Display,TEXT("CROWD_FRAME map=%d block=%d visible=%d frames=%d confirmed=%d mean=%.3f median=%.3f p95=%.3f p99=%.3f max=%.3f over33=%d fps=%.1f"),
            S.MapId,Subtest,Visible,Samples,SamplePatches,Total/Samples,FrameTimes[Samples/2],
            FrameTimes[Samples*95/100-1],FrameTimes[Samples*99/100-1],FrameTimes.Last(),Long,1000.*Samples/Total);
        if(!Check(SamplePatches==Samples&&FrameTimes[0]>0.f&&GetViewTarget()==Ch,
            TEXT("all measured frames have the requested visible equipped opponents")))return;
        if(++Subtest<UE_ARRAY_COUNT(Counts)){Advance(200);break;}
        Require(Subtest==UE_ARRAY_COUNT(Counts),TEXT("completed live crowd frame profile"));
        // The timing window is closed. Use the actual player's optic, with no
        // forced level on the opponent, to test the return to close detail.
        W.Worn.Rank[Primary]=2;
        W.Worn.Details[Primary].Sight=2;
        Ch->DressOutfit(W.Worn,false,W.OtherMagazine);
        Run->ApplyCargo(W);Advance(204);return;
    }
    case 204:case 205:case 206:
    {
        if(Elapsed<1.1f)return;
        const auto* Actor=S.Runners[1].Body.Get();
        if(!Check(Actor&&Actor->GetMesh(),TEXT("central opponent retained")))return;
        const int Level=Actor->GetMesh()->GetPredictedLODLevel();
        const bool Scoped=Stage==205;
        if(!Check(Scoped?Ch->ScopeBlend()>.95f&&Level==0:Ch->ScopeBlend()<.05f&&Level>=1,
            FString::Printf(TEXT("crowd optic stage %d FOV %.1f opponent LOD %d"),Stage,PlayerCameraManager->GetFOVAngle(),Level)))return;
        for(const auto& Layer:Actor->Wearables)
            if(Layer&&Layer->GetSkeletalMeshAsset()&&!Check(Layer->GetPredictedLODLevel()==Level,
                FString::Printf(TEXT("%s follows LOD %d"),*Layer->GetSkeletalMeshAsset()->GetName(),Level)))return;
        TakeFrame(FString::Printf(TEXT("crowd-optic-%d"),Stage));
        if(Stage==206){EndBench();return;}
        Inject(EKeys::RightMouseButton,!Scoped);
        Advance();return;
    }
    case 180: case 181: case 182: case 183: case 184:
    case 186: case 187: case 188:
    {
        auto& Peer=S.Runners[1];
        auto* Actor=Peer.Body.Get();
        auto* Pilot=Peer.Pilot.Get();
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        if(!Actor||!Pilot||!Lens||!Actor->Pack()){Check(false,TEXT("webbing test requires an active opponent"));return;}
        const int RigTier=Subtest==7?3:Subtest<=3?Subtest:0;
        const int VestTier=Subtest>3?FMath::Min(3,int(Subtest)-3):0;
        const bool Equipped=RigTier||VestTier;
        if(Stage==180)
        {
            Run->Abort(Peer);Peer.Target=INDEX_NONE;Peer.NextPlan=Peer.NextSignal=1.e5f;
            auto* Travel=Actor->GetCharacterMovement();
            Travel->StopMovementImmediately();
            Actor->SetActorLocationAndRotation(Ground+FVector(0,0,98),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Travel->SetMovementMode(MOVE_Walking);
            Travel->bForceNextFloorCheck=true;
            Pilot->SetControlRotation(FRotator::ZeroRotator);
            if(!Check(Actor->SetPosture(ERidgeStance::Standing,false),TEXT("standing idle review")))return;
            Peer.Worn=FFogEquipment{};
            Peer.Worn.Rank[FogStore::Rig]=RigTier;
            Peer.Worn.Rank[FogStore::Vest]=VestTier;
            Peer.bEquipped=Peer.bHasPack=false;
            Actor->Pack()->bScanner=false;
            Actor->bClose=false;
            Actor->Modifiers(false,false,0,0,false);
            Actor->DressOutfit(Peer.Worn);
            Actor->GetMesh()->SetForcedLOD(1);
            Actor->IdleOffset=5.1f-GetWorld()->GetTimeSeconds();
            const FVector Orbit(170,0,7);
            Lens->SetActorLocationAndRotation(Ground+FVector(0,0,122)+Orbit,(-Orbit).Rotation());
            Advance();break;
        }
        auto* Body=Actor->GetMesh();
        const auto& Pose=Actor->Pose;
        const auto Chest=Body->GetSocketLocation(TEXT("Chest"));
        const auto L=Body->GetSocketLocation(TEXT("Hand_L"))-Chest;
        const auto R=Body->GetSocketLocation(TEXT("Hand_R"))-Chest;
        if(Stage==181)
        {
            if(Pose.IdleTime<6.f)return;
            if(!Check(!Pose.bEyePose&&Pose.bRig==Equipped&&Pose.Carry<.03f&&FMath::Max(L.Z,R.Z)<-17.,
                FString::Printf(TEXT("webbing rest %d carry %.2f rig %d z %.2f/%.2f"),Subtest,Pose.Carry,int(Pose.bRig),L.Z,R.Z)))return;
            if(Subtest==3)TakeFrame(TEXT("rest-free"));
            Advance();break;
        }
        if(Stage==182)
        {
            if(Pose.IdleTime<8.8f)return;
            TakeFrame(FString::Printf(TEXT("strap-front-%d"),Subtest));
            if(Equipped)
            {
                FString Info;
#if WITH_EDITOR
                const bool Seated=CheckWebbing(Actor,RigTier?FogStore::Rig:FogStore::Vest,Info);
                Require(Seated,FString::Printf(TEXT("webbing fit %d %s"),Subtest,*Info));
                if(RigTier&&VestTier)
                {
                    bool Clear=false;
                    CheckWebbing(Actor,FogStore::Vest,Info,&Clear);
                    Require(Clear,FString::Printf(TEXT("webbing vest below carrier %s"),*Info));
                }
#endif
                Require(FMath::Min(L.Z,R.Z)>-3.&&FMath::Max(L.Z,R.Z)<11.&&L.Y<-7.&&R.Y>7.,
                    FString::Printf(TEXT("webbing level %d L=%s R=%s"),Subtest,*L.ToCompactString(),*R.ToCompactString()));
            }
            else Require(FMath::Max(L.Z,R.Z)<-17.,TEXT("bare hands do not grip absent webbing"));
            Advance();break;
        }
        if(Stage==183)
        {
            const FVector Orbit(93,-85,12);
            Lens->SetActorLocationAndRotation(Chest+FVector(5,0,0)+Orbit,(-Orbit).Rotation());
            Advance();break;
        }
        if(Stage==184)
        {
            if(Elapsed<.23f)return;
            TakeFrame(FString::Printf(TEXT("strap-side-%d"),Subtest));
            if(Equipped)
            {
                // Skip only the stationary part of the hold. Play the whole
                // staggered release through the regular pose and glove paths.
                Actor->IdleOffset=18.25f-GetWorld()->GetTimeSeconds();
                Advance(186);break;
            }
        }
        if(Stage==186)
        {
            if(Pose.IdleTime<18.62f)return;
#if WITH_EDITOR
            FString Info;
            const bool Seated=CheckWebbing(Actor,RigTier?FogStore::Rig:FogStore::Vest,Info);
            Require(Seated,FString::Printf(TEXT("webbing sustained %d %s"),Subtest,*Info));
#endif
            Advance();break;
        }
        if(Stage==187)
        {
            if(Pose.IdleTime<19.46f)return;
            Require(L.Z<R.Z-4.&&L.Z>-38.&&R.Z>-12.,
                FString::Printf(TEXT("webbing staggered release %d z %.2f/%.2f"),Subtest,L.Z,R.Z));
            if(Subtest==7)TakeFrame(TEXT("strap-open"));
            Advance();break;
        }
        if(Stage==188)
        {
            if(Pose.IdleTime<20.68f)return;
            Require(FMath::Max(L.Z,R.Z)<-17.&&Pose.RigHold(true)==0.f&&Pose.RigHold(false)==0.f,
                FString::Printf(TEXT("webbing released %d z %.2f/%.2f"),Subtest,L.Z,R.Z));
            if(Subtest==7)TakeFrame(TEXT("strap-clear"));
        }
        if(++Subtest<8){Advance(180);break;}
        Advance(185);break;
    }
    case 185:
        if(Elapsed<.18f)return;
        Require(Subtest==8,TEXT("completed empty and equipped webbing review"));
        EndBench();return;
    case 190: case 191: case 192: case 193:
    {
        // Look at both sides of the same fitted actor. Leave the head bare
        // so that the collar line remains visible even with the heavy pack.
        auto& Peer=S.Runners[1];
        auto* Actor=Peer.Body.Get();
        auto* Pilot=Peer.Pilot.Get();
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        if(!Actor||!Pilot||!Lens||!Actor->Pack()){Check(false,TEXT("collar observer and subject"));return;}
        const int Kit=Subtest/2;
        const bool Left=Subtest%2!=0;
        const float Pitch=Kit==3?43.f:0.f;
        if(Stage==190)
        {
            Run->Abort(Peer);Peer.Target=INDEX_NONE;Peer.NextPlan=Peer.NextSignal=1.e5f;
            auto* Travel=Actor->GetCharacterMovement();
            Travel->StopMovementImmediately();
            Actor->SetActorLocationAndRotation(Ground+FVector(0,0,98),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Travel->SetMovementMode(MOVE_Walking);
            Travel->bForceNextFloorCheck=true;
            if(!Check(Actor->SetPosture(ERidgeStance::Standing,false),TEXT("standing for collar review")))return;
            Pilot->SetControlRotation(FRotator(Pitch,0,0));
            Actor->Pack()->bLeftHand=Left;
            Actor->bClose=Kit!=0;
            Actor->Modifiers(false,false,0,0,false);
            Peer.Worn.Rank[Helmet]=Peer.Worn.Rank[Mask]=Peer.Worn.Rank[Headset]=0;
            Peer.Worn.Rank[FogStore::Vest]=Kit?3:0;
            Peer.Worn.Rank[FogStore::Pack]=Peer.Worn.Rank[FogStore::Rig]=Kit>=2?3:0;
            Actor->DressOutfit(Peer.Worn,false,Peer.OtherMagazine);
            Actor->GetMesh()->SetForcedLOD(1);
            Advance();break;
        }
        auto* Body=Actor->GetMesh();
        const auto& Pose=Actor->Pose;
        const auto Bone=[&](const TCHAR* Name){return Body->GetSocketLocation(Name);};
        const FVector Neck=Bone(TEXT("Neck"));
        if(Stage==191)
        {
            if(Elapsed<1.12f)return;
            const FVector Orbit=Kit<2?FVector(Left?-159.:159.,0,0):FVector(99.,Left?-126.:126.,-19.);
            Lens->SetActorLocationAndRotation(Neck+FVector(0,0,-2)+Orbit,(-Orbit).Rotation());
            Advance();break;
        }
        if(Stage==192&&Elapsed<.18f)return;
        const bool Before=Stage==192;
        if(Before&&!Check(!Pose.bEyePose&&Pose.Carry>.98f&&Pose.SwitchHands<.01f&&(Pose.HandSide<0)==Left&&
            (Kit?Pose.Focus>.98f:Pose.Focus<.02f)&&FMath::Abs(Pose.WorkPitch-Pitch)<1.f,
            FString::Printf(TEXT("collar %d ready hand %.1f carry %.2f focus %.2f tilt %.1f"),Subtest,
                Pose.HandSide,Pose.Carry,Pose.Focus,Pose.WorkPitch)))return;
        // Test the arm segments throughout travel. This catches an elbow
        // cutting back into the torso even when both end positions pass.
        const auto L=Bone(TEXT("Arm_L")),R=Bone(TEXT("Arm_R"));
        const auto Clearance=[&](FVector Shoulder,FVector Elbow)
        {
            FVector ArmPoint,TorsoPoint;
            FMath::SegmentDistToSegmentSafe(Shoulder,Elbow,Bone(TEXT("Chest")),Neck,ArmPoint,TorsoPoint);
            return FVector::Dist(ArmPoint,TorsoPoint);
        };
        const double Gap=FMath::Min(Clearance(L,Bone(TEXT("Forearm_L"))),Clearance(R,Bone(TEXT("Forearm_R"))));
        const double Collar=FMath::Min(FVector::Dist(L,Bone(TEXT("Clavicle_L"))),FVector::Dist(R,Bone(TEXT("Clavicle_R"))));
        const double Span=FVector::Dist(L,R),Length=FVector::Dist(Neck,Bone(TEXT("Head")));
        Require(FMath::Abs(Length-12.03)<.08&&Gap>12.&&Collar>9.&&Span>30.&&Span<52.,
            FString::Printf(TEXT("collar %d phase %.3f neck %.2f clavicle %.2f span %.2f clearance %.2f"),
                Subtest,Pose.SwitchHands,Length,Collar,Span,Gap));
        if(Before)
        {
            TakeFrame(FString::Printf(TEXT("collar-%d-before"),Subtest));
            Actor->ServerHand();
            Advance();break;
        }
        if(!bObserved&&FMath::Abs(Pose.SwitchHands-.5f)<.08f)
        {
            TakeFrame(FString::Printf(TEXT("collar-%d-transfer"),Subtest));
            bObserved=true;
        }
        if(Elapsed<.58f)return;
        if(!Check(bObserved&&Pose.SwitchHands<.01f&&(Pose.HandSide<0)!=Left,
            FString::Printf(TEXT("collar transfer %d reached opposite shoulder"),Subtest)))return;
        TakeFrame(FString::Printf(TEXT("collar-%d-after"),Subtest));
        Advance(++Subtest<8?190:194);break;
    }
    case 194:
        if(Elapsed<.2f)return;
        Require(Subtest==8,TEXT("completed collar and shoulder transfer review"));
        EndBench();return;
    case 80: case 81: case 82:
    {
        // A side, front or rear observer sees the real opponent, including the
        // head and gear that cannot be inspected from the first-person camera.
        auto& Peer=S.Runners[1];
        auto* Subject=Peer.Body.Get();
        auto* Pilot=Peer.Pilot.Get();
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        if(!Lens||!Subject||!Pilot||!Subject->Pack()){Check(false,TEXT("shoulder review subject and lens"));return;}
        const int Sample=Subtest%ShoulderViewsPerSide;
        const bool Left=Subtest>=ShoulderViewsPerSide;
        const double GripSign=Left?-1.:1.;
        const int Front=Sample==14?1:(Sample==15||Sample==16?2:0);
        const bool Turning=Sample>=FirstTurn;
        const int TurnKit=Turning?(Sample-FirstTurn)%TurnKits:0;
        const bool Sight=Sample!=0&&Sample!=7&&!Turning;
        const bool Detail=Sample>=13&&Sample<18;
        const auto [Stance,Pitch]=Sample<FirstPack?MountViews[Sample]:
            Sample<FirstMixed?MatchedViews[(Sample-FirstPack)/PackTiers]:
            Turning?Turns[(Sample-FirstTurn)/TurnKits]:
            MixedViews[(Sample-FirstMixed)/PackTiers];
        // Matched kit, then the deepest helmet with lighter packs and vice versa.
        const int WebTier=Turning?TurnKit%4:Sample>=FirstPack?1+(Sample-FirstPack)%PackTiers:0;
        const int ShellTier=Turning?FMath::Max(1,WebTier):Sample<FirstMixed?WebTier:(WebTier==PackTiers?1:PackTiers);
        if(Stage==80)
        {
            Run->Abort(Peer);Peer.Target=INDEX_NONE;
            Peer.NextPlan=Peer.NextSignal=1.e5f;
            auto* Travel=Subject->GetCharacterMovement();
            Travel->StopMovementImmediately();
            Subject->SetActorLocationAndRotation(Ground+FVector(0,0,Subject->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f),
                FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Travel->SetMovementMode(MOVE_Walking);
            Travel->bForceNextFloorCheck=true;
            if(!Check(Subject->SetPosture(Stance,false),TEXT("review posture has floor clearance")))return;
            Pilot->SetControlRotation(FRotator(Pitch,0,0));
            Subject->Pack()->bLeftHand=Left;
            Subject->bClose=Sight;Subject->Modifiers(false,false,0,0,false);
            Subject->bFreeLook=Turning;
            Subject->FreeYaw=Turning?float(54.*GripSign):0.f;
            Peer.Worn.Rank[Helmet]=Sample==6?2:ShellTier;
            Peer.Worn.Rank[FogStore::Pack]=WebTier;
            Peer.Worn.Rank[FogStore::Rig]=Peer.Worn.Rank[FogStore::Vest]=Turning?(TurnKit?3-WebTier%3:0):WebTier;
            Peer.Worn.Rank[Headset]=Sample==6?2:WebTier;
            Peer.Worn.Rank[OtherPrimary]=WebTier||Turning?1+(Sample/PackTiers)%3:0;
            Peer.OtherMagazine=WebTier||Turning?Rifle(1):INDEX_NONE;
            Peer.Worn.Details[OtherPrimary].Sight=Turning?1:0;
            Peer.Worn.Details[OtherPrimary].Mod=Turning?2:0;
            Peer.Worn.Rank[Mask]=0;
            Peer.Worn.Details[Primary].Guard=Front;
            if(Detail)Peer.Worn.Details[Primary].Grip=Sample==13||Sample==17?2:0;
            Subject->DressOutfit(Peer.Worn,false,Peer.OtherMagazine);
            Subject->GetMesh()->SetForcedLOD(1);
            Advance();break;
        }
        auto* Body=Subject->GetMesh();
        const auto& Pose=Subject->Pose;
        const auto Head=Body->GetSocketLocation(TEXT("Head"));
        if(Stage==81)
        {
            // Only the first kit in each turn group transitions posture. The
            // other four change equipment on the same settled pose.
            if(Elapsed<(TurnKit>0?.38f:1.12f))return;
            const auto Model=Subject->LinkProp->GetComponentTransform();
            const bool Wide=Sample>=24;
            const bool RearView=WebTier||Turning;
            const FVector Point=RearView?Head-(Stance==Lying?FVector(43,0,-8):FVector(25,0,33)):
                Wide?Subject->FootPoint()+FVector(0,0,Stance==ERidgeStance::Prone?48:Stance==ERidgeStance::Low?70:95):
                Detail?Model.TransformPosition(FVector(20,0,4)):Head+FVector(9,GripSign*3,-6);
            const FVector Orbit=RearView?(Stance==Lying?FVector(-53,145*GripSign,127):FVector(-164,126*GripSign,27)):
                Wide?FVector(16,467*GripSign,43):Sample==16?Model.TransformVectorNoScale(FVector(30.,37.*GripSign,-14.)):
                Detail?Model.TransformVectorNoScale(FVector(18.,-46.*GripSign,7.)):
                Sample==2||Sample==6?FVector(76,-69*GripSign,20):
                Sample==7?FVector(-88,37*GripSign,16):FVector(5,99*GripSign,Stance==ERidgeStance::Prone?22:4);
            Lens->SetActorLocationAndRotation(Point+Orbit,(-Orbit).Rotation());
            Advance();break;
        }
        if(Elapsed<.16f)return;
        if(!Check(!Pose.bEyePose&&Subject->LinkProp&&Subject->LinkProp->IsVisible()&&
            (Pose.HandSide<0)==Left&&(Sight?Pose.Focus>.98f:Pose.Focus<.02f)&&
            Subject->Stance==Stance&&FMath::Abs(Pose.PackPitch-Pitch)<1.f&&
            FMath::Abs(Pose.WorkPitch-FMath::Clamp(Pitch,-46.f,43.f))<1.f,
            FString::Printf(TEXT("shoulder sample %d hand %.1f focus %.2f stance %d tilt %.1f"),Subtest,
                Pose.HandSide,Pose.Focus,int(Subject->Stance),Pose.WorkPitch)))return;
        const auto Frame=Subject->LinkProp->GetComponentTransform();
        const auto Local=[&](const TCHAR* Joint){return Frame.InverseTransformPosition(Body->GetSocketLocation(Joint));};
        const auto Face=Local(TEXT("Head")),Shoulder=Local(Left?TEXT("Arm_L"):TEXT("Arm_R"));
        const auto Eye=Frame.InverseTransformPosition(Subject->FieldEye());
#if WITH_EDITOR
        // A bone can be clear even when the cloth over the shoulder has
        // gone right through the prop. Measure the end pad and cheek edge
        // directly in the space shared by the inventory and held meshes.
        TArray<FVector3f> Skin;
        if(!Check(RidgeArticulation::ReadSurface(Body,Skin),TEXT("current pose surface without re-evaluating the skeleton")))return;
        const auto ToModel=Body->GetComponentTransform().GetRelativeTransform(Frame);
        const auto& Bind=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0].StaticVertexBuffers.PositionVertexBuffer;
        if(!Check(Skin.Num()>0&&int32(Bind.GetNumVertices())==Skin.Num(),TEXT("high-detail shoulder geometry available")))return;
        if(WebTier)
        {
            FString Report;
            const bool Valid=Headroom(Subject->Wearables[Helmet],Subject->Wearables[FogStore::Pack],Report);
            // Keep all clearances as hard failures but sample every side,
            // pose and loadout so a single miss cannot hide the other arm.
            Require(Valid,FString::Printf(TEXT("pack fit %d tier %d hat %d %s"),Subtest,WebTier,ShellTier,*Report));
            FString EarReport;
            const bool Cups=Headroom(Subject->Wearables[Headset],Subject->Wearables[FogStore::Pack],EarReport);
            Require(Cups,FString::Printf(TEXT("ear fit %d tier %d %s"),Subtest,WebTier,*EarReport));
        }
        if(WebTier||Turning)
        {
            FString CarryReport;
            const bool Clear=CarryFit(Body,Skin,Subject->Wearables,Subject->Slung,Subject->SlungMagazine,Subject->CarryBands,WebTier!=0,CarryReport);
            double SoleLeft=0.,SoleRight=0.,Knees[2]{};
            const bool Pads=RidgeArticulation::BootHeights(Body,FPlane(Ground,FVector::UpVector),SoleLeft,SoleRight,Knees);
            Require(Pads&&FMath::Min(Knees[0],Knees[1])>-.15&&FMath::Max(Knees[0],Knees[1])<150.,
                FString::Printf(TEXT("knee height %d left %.2f right %.2f"),Subtest,Knees[0],Knees[1]));
            Require(Clear&&(!Turning||(Pose.LookYaw*GripSign>50.&&
                (Stance==Lying?Pose.Prone>.99f:Pose.Prone<.01f)&&(Stance!=Squat||Pose.Crouch>.99f))),FString::Printf(TEXT("sling fit %d tier %d yaw %.1f %s"),Subtest,WebTier,Pose.LookYaw,*CarryReport));
        }
        const FStockShell Shell(Subject->LinkProp);
        if(!Check(!Shell.Pad.IsEmpty()&&Shell.Bounds.Min.X< -30.,TEXT("rendered stock shell is available")))return;
        double ShoulderGap=100.,Intrusion=0.,Cheek=0.;
        FVector PadNear(0),PadHere(0);
        FVector BindDeep=FVector::ZeroVector;
        const FVector Iris(6.81,GripSign*3.23,159.87);
        double Match=100.;
        FVector Cornea=FVector::ZeroVector;
        for(int J=0;J<Skin.Num();++J)
        {
            const auto RestPoint=Bind.VertexPosition(J);
            if(RestPoint.Z<106.f)continue;
            const FVector At=ToModel.TransformPosition(FVector(Skin[J]));
            const double Offset=FVector::DistSquared(FVector(RestPoint),Iris);
            if(Offset<Match){Match=Offset;Cornea=At;}
            if(At.X< -48.||At.X> -6.)continue;
            const double Across=FMath::Abs(At.Y);
            if(Across>12.)continue;
            if(RestPoint.Z<145.f&&RestPoint.Y*GripSign>2.)
            {
                const double Gap=Shell.PadDistance(At,ShoulderGap);
                if(Gap<ShoulderGap){ShoulderGap=Gap;PadNear=FVector(RestPoint);PadHere=At;}
            }
            const double Depth=Shell.Inset(At);
            if(Depth>Intrusion)
            {
                BindDeep=FVector(RestPoint);
                Intrusion=Depth;
            }
            if(RestPoint.Z>=148.)Cheek=FMath::Max(Cheek,Depth);
        }
        const auto Neck=Local(TEXT("Neck"));
        const double Length=FVector::Distance(Neck,Face);
        if(Sight&&ShoulderGap>=1.)
            UE_LOG(LogTemp,Display,TEXT("PAD_NEAR %d bind=%s live=%s"),Subtest,*PadNear.ToCompactString(),*PadHere.ToCompactString());
        UE_LOG(LogTemp,Display,TEXT("PAD sample=%d shoulder=%.2f depth=%.2f cheek=%.2f rest=%s"),
            Subtest,ShoulderGap,Intrusion,Cheek,*BindDeep.ToCompactString());
        UE_LOG(LogTemp,Display,TEXT("IRIS sample=%d bind=%.2f neck=%.2f eye=%s root=%s"),
            Subtest,FMath::Sqrt(Match),Length,*Cornea.ToCompactString(),*Neck.ToCompactString());
        if(Sight)
        {
            // Allow for the thickness of the fabric. Neither the cheek nor
            // the eye can be substituted for the padded shoulder.
            Require(ShoulderGap<1.&&Intrusion<.70&&Cheek<.08,
                FString::Printf(TEXT("rendered pad %d gap %.2f jacket %.2f cheek %.2f"),Subtest,ShoulderGap,Intrusion,Cheek));
            if(!Check(Match<.04&&FMath::Abs(Length-12.03)<.08&&FMath::Abs(Cornea.Y)<.7&&
                FMath::Abs(Cornea.Z-FRidgePose::DisplayHeight)<.5,
                FString::Printf(TEXT("sighting eye %d offset %.2f %.2f neck %.2f"),Subtest,Cornea.Y,Cornea.Z-FRidgePose::DisplayHeight,Length)))return;
        }
#endif
        if(Detail)
        {
            const bool Handle=Front==2;
            const float Closed=Body->GetMorphTarget(Left?TEXT("Fore_R"):TEXT("Fore_L"));
            const float Wrapped=Body->GetMorphTarget(Left?TEXT("Cup_R"):TEXT("Cup_L"));
            const auto Off=Local(Left?TEXT("Hand_R"):TEXT("Hand_L"));
#if WITH_EDITOR
            // The wrist target can be correct while fingers cut straight through
            // the post. Only the offscreen shoulder review samples deformed skin.
            if(Sample<=15)
            {
                const auto Target=Handle?(Left?TEXT("Fore_R"):TEXT("Fore_L")):(Left?TEXT("Cup_R"):TEXT("Cup_L"));
                const auto* Morph=Body->GetSkeletalMeshAsset()->FindMorphTarget(Target);
                if(!Check(Morph!=nullptr,TEXT("the active support pose is present on this mesh")))return;
                int32 Near=0,Far=0,Around=0,Inside=0;
                for(const auto& D:Morph->GetMorphTargetDeltas(0))
                {
                    if(D.PositionDelta.IsNearlyZero(.025f)||!Skin.IsValidIndex(D.SourceIdx))continue;
                    const FVector K=ToModel.TransformPosition(FVector(Skin[D.SourceIdx]));
                    const double Y=K.Y*GripSign;
                    if(Handle)
                    {
                        if(K.X>=18.&&K.X<23.5)
                        {
                            Near+=FMath::Abs(Y+2.)<.65;
                            Far+=FMath::Abs(Y-2.)<.8;
                        }
                        Around+=FMath::Abs(Y)<1.9&&FMath::Abs(K.X-22.88-.11*K.Z)<.8;
                        // Inset cores of the support and the top collar.
                        Inside+=FMath::Abs(Y)<1.5&&K.X>19.&&K.X<22.4+.1*K.Z&&K.Z>-4.4&&K.Z<2.3;
                        Inside+=FMath::Abs(Y)<2.&&K.X>18.1&&K.X<24.6&&K.Z>4.09;
                    }
                    else
                    {
                        Near+=Y< -2.2&&Y> -5.1&&K.Z>7.5;
                        Far+=Y>2.1&&Y<5.4&&K.Z>6.;
                        Around+=FMath::Abs(Y)<1.9&&K.Z>2.2&&K.Z<4.9;
                        Inside+=FMath::Abs(Y)<1.91&&K.Z>5.25&&K.Z<10.&&K.X>15.;
                    }
                }
                if(!Check(Near>5&&Far>5&&Around>5&&Inside==0,
                    FString::Printf(TEXT("support guard %d near %d far %d wrap %d inside %d"),Front,Near,Far,Around,Inside)))return;
            }
#endif
            const bool Found=Subject->HeldLayers.ContainsByPredicate([](const auto& Layer){
                return Layer&&Layer->GetStaticMesh()&&Layer->GetStaticMesh()->GetName()==TEXT("SM_WheelGuard");
            });
            if(!Check(Found==Handle&&Pose.bFrontGrip==Handle&&
                (Handle?Closed>.95f&&Wrapped<.03f&&FMath::Abs(Off.Y)<5.:
                Wrapped>.95f&&Closed<.03f&&FMath::Abs(Off.Y)>6.),
                FString::Printf(TEXT("guard %d contact on %s, closed %.3f wrap %.3f at %s"),Front,
                    Left?TEXT("right"):TEXT("left"),Closed,Wrapped,*Off.ToCompactString())))return;
        }
        const double PalmGap=FVector::Dist(Local(Left?TEXT("Hand_R"):TEXT("Hand_L")),Pose.GripTarget(Left?1:-1));
        UE_LOG(LogTemp,Display,TEXT("MOUNT sample=%d face=%s arm=%s eye=%s grip=%.2f"),Subtest,
            *Face.ToCompactString(),*Shoulder.ToCompactString(),*Eye.ToCompactString(),PalmGap);
        // In weapon space the shoulder must stay behind the pad and on the
        // same side. The mouth or eye must never replace the shoulder pivot.
        const bool Seated=Shoulder.X<-29.&&Shoulder.X>-49.&&Shoulder.Y*GripSign>0.&&
            Shoulder.Z>-7.&&Shoulder.Z<20.&&Face.Y*GripSign<-6.&&Face.Z>4.;
        if(!Check(PalmGap<1.&&(!Sight||(Seated&&FMath::Abs(Eye.Y)<.5&&FMath::Abs(Eye.Z-FRidgePose::DisplayHeight)<.5)),
            TEXT("support palm, stock clearance and observer sightline")))return;
        if(!Check(Body->GetMorphTarget(Left?TEXT("Wield_L"):TEXT("Wield_R"))>.97f&&
            Body->GetMorphTarget(Left?TEXT("Wield_R"):TEXT("Wield_L"))<.01f&&
            FMath::Abs(Body->GetMorphTarget(Left?TEXT("IndexOut_L"):TEXT("IndexOut_R"))-(Sight?0.f:1.f))<.03f,
            TEXT("only the hand on the grip seats its thumb and changes the index with the sights")))return;
        TakeFrame(FString::Printf(TEXT("mount-%s-%d"),Left?TEXT("left"):TEXT("right"),Sample));
        if(++Subtest<ShoulderViewsPerSide*2){Advance(80);break;}
        Advance();break;
    }
    case 83:
        if(Elapsed<.2f)return;
        Require(Subtest==ShoulderViewsPerSide*2,TEXT("both shoulders and sight alignment verified"));
        EndBench();return;
    case 1:
        if(Elapsed<.48)return;
        if(!Check(Move->IsMovingOnGround()&&Grip()>.97&&Cup()>.95&&W.WornMass()>6,
            FString::Printf(TEXT("glove contact grip %.3f support %.3f"),Grip(),Cup())))return;
        KitOrigin=Feet;
        Inject(EKeys::W,true);Advance(29);break;
    case 29:
        if(Elapsed<.98)return;
        if(!Check(P.Run>.92f&&FMath::Abs(Yaw())<.01,TEXT("forward stride before free look")))return;
        KitPeak=P.LinkRotation.Yaw;
        Inject(EKeys::MiddleMouseButton,true);Inject(EKeys::Right,true);Advance(2);break;
    case 2:
    {
        if(Elapsed<1.12)return;
        Inject(EKeys::W,false);Inject(EKeys::Right,false);
        if(!Check(Ch->bFreeLook&&FMath::IsNearlyEqual(Ch->FreeYaw,62.f,.05f)&&FMath::IsNearlyEqual(P.LookYaw,62.f,.1f)&&FMath::Abs(Yaw())<.01&&
            Feet.X-KitOrigin.X>454&&FMath::Abs(Feet.Y-KitOrigin.Y)<1.&&FMath::Abs(Ch->WeaponHeading().Yaw)<.01&&
            FMath::Abs(P.LinkRotation.Yaw-KitPeak)<.75,FString::Printf(TEXT("free look clamps at %.1f, moves straight %.1f cm, gun yaw %.2f"),
                Ch->FreeYaw,Feet.X-KitOrigin.X,P.LinkRotation.Yaw)))return;
        Advance(30);break;
    }
    case 30:
    {
        if(Elapsed<.76)return;
        if(!Check(FMath::Abs(P.LinkRotation.Yaw)<1.f&&FMath::IsNearlyEqual(Ch->FreeYaw,62.f,.05f),TEXT("weapon returns from run to forward ready, gaze stays to the right")))return;
        const auto Tip=Ch->SignalPoint();
        Run->Pulse(0);
        if(!Check(!S.Pulses.IsEmpty()&&W.Charge==29,TEXT("field release still functions during free look")))return;
        const auto& L=S.Pulses.Last();
        if(!Check(FVector::Dist(L.At,Tip)<.01&&L.Travel.GetSafeNormal().X>.998&&FMath::Abs(L.Travel.Size()-84500.)<1,
            FString::Printf(TEXT("actual muzzle and heading with head turned, %.2f m/s"),L.Travel.Size()*.01)))return;
        if(!Check(Mesh->GetMorphTarget(TEXT("IndexOut_R"))>.97f,TEXT("looking aside leaves the ready finger straight")))return;
        KitPeak=0.f;KitMin=1.f;
        TakeFrame(TEXT("motion-freelook"));Advance(3);break;
    }
    case 3:
        KitPeak=FMath::Max(KitPeak,float(Mesh->GetMorphTarget(TEXT("IndexArc_R"))));
        KitMin=FMath::Min(KitMin,float(Mesh->GetMorphTarget(TEXT("IndexOut_R"))));
        if(Elapsed<.65)return;
        if(!Check(KitPeak>.45f&&KitMin<.09f&&Mesh->GetMorphTarget(TEXT("IndexOut_R"))>.97f,
            FString::Printf(TEXT("hip shot bends and recovers the finger, peak arc %.3f extension %.3f"),KitPeak,KitMin)))return;
        KitPeak=0;KitMin=1.f;
        Inject(EKeys::RightMouseButton,true);Advance();break;
    case 4:
        if(Elapsed>.3f)
        {
            const float Fold=Mesh->GetMorphTarget(TEXT("Grip_L"));
            KitPeak=FMath::Max(KitPeak,Fold);KitMin=FMath::Min(KitMin,Fold);
        }
        if(Elapsed<.81)return;
        if(!Check(Grip()>.97f&&Cup()<.05f&&KitMin>.23f&&KitPeak<.66f&&KitPeak-KitMin>.005f,
            FString::Printf(TEXT("support fingers relax clear of barrel and move while shooting hand stays seated, %.3f..%.3f"),KitMin,KitPeak)))return;
        if(!Check(Ch->bSingleAim&&P.Single>.97&&FMath::Abs(Ch->WeaponHeading().Yaw-62)<1.2&&FMath::Abs(Yaw())<.05&&
            PlayerCameraManager->GetFOVAngle()>79.5&&FMath::Abs(P.LinkRotation.Yaw-62.f)<1.2f,
            FString::Printf(TEXT("one-hand transition follows gaze %.2f, sight yaw %.2f FOV %.1f"),
                Ch->WeaponHeading().Yaw,P.LinkRotation.Yaw,PlayerCameraManager->GetFOVAngle())))return;
        TakeFrame(TEXT("motion-single"));
        Inject(EKeys::RightMouseButton,false);Inject(EKeys::MiddleMouseButton,false);Advance();break;
    case 5:
        if(Elapsed<.85)return;
        if(!Check(Ch->FreeYaw<.04&&P.Single<.01&&FMath::Abs(Yaw())<.05&&FMath::Abs(Ch->WeaponHeading().Yaw)<.1&&
            !Ch->bClose&&Move->IsMovingOnGround(),TEXT("bounded free look releases back to original body direction")))return;
        if(!Check(Grip()>.97f&&Cup()>.95f&&Mesh->GetMorphTarget(TEXT("Grip_L"))<.05f,
            TEXT("released hand returns to fore-end after single-hand aim")))return;
        if(HandMotion)
        {
            StepProbe=MakeShared<FFogStepProbe>();
            if(Ramps)
            {
                auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
                if(!Check(Lens!=nullptr,TEXT("external jump and knee camera")))return;
                Ch->View=ERidgeCamera::Follow;Lens->GetCameraComponent()->SetFieldOfView(44);
                Lens->GetCameraComponent()->bConstrainAspectRatio=false;
                if(auto* Hud=GetHUD())Hud->bShowHUD=false;
                SetViewTarget(Lens);
            }
        }
        KitOrigin=Feet;KitMin=Grip();KitPeak=0;MaxZ=0;ClockProbe=0;
        Tap(EKeys::SpaceBar);Advance();break;
    case 6:
    {
        if(P.Airborne>.5f&&!bObserved)
        {
                const auto SentAtLift=S.Sent;
                const auto BrassAtLift=Ch->Ejections;
                const auto Sequence=W.LoadedLayers;
                Inject(EKeys::RightMouseButton,true);
                Inject(EKeys::J,true);
                if(!Check(Move->IsFalling()&&!bLiveTrigger&&!Run->Pulse(0,true)&&!Run->Pulse(0)&&
                    S.Sent==SentAtLift&&Ch->Ejections==BrassAtLift&&W.Charge==29&&W.LoadedLayers==Sequence,
                    TEXT("a jump rejects a new trigger and automatic follow-up without consuming a cartridge, sending or ejecting")))return;
                bObserved=true;TakeFrame(TEXT("motion-jump"));
        }
        if(bObserved&&Move->IsFalling())
        {
            if(Held.Contains(EKeys::RightMouseButton))++ClockProbe;
            if(Ch->bClose||P.Focus>.01f){Check(false,TEXT("aim was raised between takeoff and landing"));return;}
        }
        KitMin=FMath::Min(KitMin,Grip());
        KitPeak=FMath::Max(KitPeak,P.AirDrop);
        MaxZ=FMath::Max(MaxZ,float(Feet.Z-KitOrigin.Z));
        if(!bObserved||!Move->IsMovingOnGround()||P.Landing<.32f){if(Elapsed>1.6)Check(false,TEXT("missing jump recovery"));return;}
        if(!Check(MaxZ>55&&MaxZ<65&&KitMin<.90f&&KitPeak>.63f&&Cup()<.91f,
            FString::Printf(TEXT("rise fall landing, apex %.1f grip %.2f fall %.2f cup %.2f"),MaxZ,KitMin,KitPeak,Cup())))return;
        if(!Check(ClockProbe>=2&&Held.Contains(EKeys::RightMouseButton)&&Ch->bClose,
            FString::Printf(TEXT("held aim down for %d falling frames then resumes on support, held %d close %d focus %.2f"),
                int(ClockProbe),Held.Contains(EKeys::RightMouseButton),Ch->bClose,P.Focus)))return;
        Inject(EKeys::RightMouseButton,false);
        TakeFrame(TEXT("motion-land"));Tap(EKeys::SpaceBar);Advance();break;
    }
    case 7:
        if(Elapsed<.42)return;
        if(!Check(Move->IsMovingOnGround()&&Feet.Z<KitOrigin.Z+2&&Grip()>.97&&Cup()>.95,
            TEXT("landing cannot chain a free second jump, finger contact restored")))return;
        if(!Check(!bLiveTrigger&&W.Charge==29,TEXT("no queued fire on landing with the key held")))return;
        Inject(EKeys::J,false);Advance();break;
    case 8:
        if(!Check(!Held.Contains(EKeys::J)&&W.Charge==29,TEXT("release after landing clears the rejected trigger")))return;
        Tap(EKeys::J);Advance();break;
    case 9:
        if(!Check(W.Charge==28,TEXT("a fresh press works after the landing")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeKneeFire")))
        {
            StepProbe=MakeShared<FFogStepProbe>();
            Slab(Ground+FVector(2110,1300,-680),{1360,700,40},0);
            Subtest=0;Advance(260);return;
        }
        Subtest=0;Advance(10);break;
    case 260:
    {
        const double X=Subtest==2?885.:-1050.;
        Stand(Ground+FVector(X,Subtest?1300.:0.,1.6+(Subtest?X*FMath::Tan(FMath::DegreesToRadians(-16.)):0.)));
        Advance();return;
    }
    case 261:
        if(Elapsed<.7f)return;
        if(!Check(Move->IsMovingOnGround()&&!Ch->Transit.IsBusy()&&!W.bSemi,TEXT("grounded automatic rifle before knee fire")))return;
        // Controller-level mouse events in the isolated viewport, without
        // capturing or moving the desktop pointer.
        bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.7;
        StepProbe->KneeStart=W.Charge;
        Tap(EKeys::CapsLock);Inject(EKeys::W,true);Advance();return;
    case 262:
        if(Elapsed<1.08f)return;
        if(!Check(Ch->Sprinting()&&Velocity.X>420,TEXT("sprint into the knee with a rifle")))return;
        Tap(EKeys::LeftMouseButton);
        Advance(270);return;
    case 270:
        if(!Check(W.Charge==StepProbe->KneeStart&&!bLiveTrigger,TEXT("no firing while sprinting")))return;
        Tap(EKeys::LeftShift);Inject(EKeys::W,false);Advance(263);return;
    case 263:
        if(Elapsed<.02f)return;
        if(!Check(Ch->Transit.Kind==ERidgeAction::Slide,TEXT("entered knee before aiming")))return;
        Inject(EKeys::MiddleMouseButton,true);
        Tap(EKeys::LeftMouseButton);
        Advance(271);return;
    case 271:
        if(!Check(Ch->bFreeLook&&!Ch->bClose&&W.Charge==StepProbe->KneeStart&&!bLiveTrigger,
            TEXT("look alone cannot fire from a knee glide")))return;
        Inject(EKeys::RightMouseButton,true);
        Inject(EKeys::Right,true);Advance(272);return;
    case 272:
        if(!Check(Ch->bSingleAim&&!Ch->bFreeLook&&Ch->bClose,
            FString::Printf(TEXT("single-hand knee input lane=%d mode=%d single=%d"),Subtest,int(Move->MovementMode),Ch->bSingleAim)))return;
        Advance(264);return;
    case 264:
        if(Elapsed<.099f)return;
        Inject(EKeys::Right,false);
        if(!Check(Ch->Transit.Kind==ERidgeAction::Slide&&P.Single>.28f&&Ch->FreeYaw>2.f,
            FString::Printf(TEXT("knee gaze and hand respond during travel single=%.3f head=%.2f"),P.Single,Ch->FreeYaw)))return;
        Inject(EKeys::LeftMouseButton,true);
        Advance(273);return;
    case 273:
        if(!Check(Held.Contains(EKeys::LeftMouseButton)&&bLiveTrigger&&W.Charge==StepProbe->KneeStart-1,
            TEXT("fresh mouse press fires from a single-handed glide")))return;
        Advance(265);return;
    case 265:
    {
        if(Elapsed<(Subtest?.39f:.13f))return;
        StepProbe->KneeSpent=StepProbe->KneeStart-W.Charge;
        const auto Wrist=Ch->LinkProp->GetComponentTransform().InverseTransformPosition(Mesh->GetSocketLocation(TEXT("Hand_R")));
        const double Contact=FVector::Dist(Wrist,P.GripTarget(1));
        const auto Barrel=Ch->LinkProp->GetComponentTransform();
        const auto Eye=Barrel.InverseTransformPosition(Ch->FieldEye());
        const auto Sight=Barrel.InverseTransformVectorNoScale(Ch->AimHeading().Vector());
        const auto NearSight=Eye+Sight*((-8.-Eye.X)/FMath::Max(.01,Sight.X));
        TakeFrame(FString::Printf(TEXT("knee-burst-%d"),Subtest));
        if(!Check(NearSight.Z>16.||FMath::Abs(NearSight.Y)>7.,
            FString::Printf(TEXT("clear above or beside receiver lane=%d eye=%s ray=%s"),Subtest,
                *Eye.ToCompactString(),*NearSight.ToCompactString())))return;
        if(!Check(Ch->Transit.Kind==ERidgeAction::Slide&&Ch->bSingleAim&&P.Single>.94f&&
            StepProbe->KneeSpent>=(Subtest?4:2)&&bLiveTrigger&&S.Sent==30-W.Charge&&
            FMath::Abs(Yaw())<1.f&&Cup()<.1f&&Grip()>.9f&&Contact<1.&&
            FMath::Abs(FMath::FindDeltaAngleDegrees(Ch->WeaponHeading().Yaw,double(P.LinkRotation.Yaw)))<3.,
            FString::Printf(TEXT("knee burst lane=%d shots=%d single=%.2f yaw=%.2f cup=%.2f grip=%.2f wrist=%.2f aim=%.2f barrel=%.2f"),
                Subtest,StepProbe->KneeSpent,P.Single,Yaw(),Cup(),Grip(),Contact,Ch->WeaponHeading().Yaw,P.LinkRotation.Yaw)))return;
        if(Subtest==2){Advance(267);return;}
        if(Subtest==1)Inject(EKeys::RightMouseButton,false);
        else Inject(EKeys::LeftMouseButton,false);
        Advance();return;
    }
    case 266:
        if(Elapsed<.23f)return;
        if(!Check(!bLiveTrigger&&W.Charge==StepProbe->KneeStart-StepProbe->KneeSpent&&
            (Subtest?Ch->bFreeLook&&!Ch->bSingleAim&&Ch->Transit.Kind==ERidgeAction::Slide:Move->IsMovingOnGround()),
            TEXT("release of trigger or pointing stops the burst")))return;
        Inject(EKeys::RightMouseButton,false);Inject(EKeys::MiddleMouseButton,false);Inject(EKeys::LeftMouseButton,false);
        if(Subtest==1)
        {
            const FVector Top=Feet+FVector(100,0,-29);
            Slab(Top+FVector(350,0,-20),{700,710,40},0);
        }
        Advance(269);return;
    case 267:
        if(!Move->IsFalling()){if(Elapsed>2.)Check(false,TEXT("no ungrounded knee exit"));return;}
        StepProbe->KneeSpent=StepProbe->KneeStart-W.Charge;
        StepProbe->KneeBrass=Ch->Ejections;
        if(!Check(!Ch->Transit.IsBusy()&&!Run->Pulse(0,true)&&!Run->Pulse(0),
            TEXT("leaving a ramp cuts off both fire paths")))return;
        Advance();return;
    case 268:
        if(Move->IsFalling())
        {
            if(bLiveTrigger||Ch->bSingleAim||Ch->bClose){Check(false,TEXT("trigger and aim must drop after leaving the lip"));return;}
            bObserved=true;
        }
        if(Elapsed<.78f)return;
        if(!Check(bObserved&&Move->IsMovingOnGround()&&Held.Contains(EKeys::LeftMouseButton)&&!bLiveTrigger&&
            W.Charge==StepProbe->KneeStart-StepProbe->KneeSpent&&S.Sent==30-W.Charge&&Ch->Ejections==StepProbe->KneeBrass,
            TEXT("no air shots, extra ejections or queued fire on touching down")))return;
        Inject(EKeys::LeftMouseButton,false);Advance(274);return;
    case 274:
        Tap(EKeys::LeftMouseButton);Advance();return;
    case 275:
        Require(W.Charge==StepProbe->KneeStart-StepProbe->KneeSpent-1,TEXT("knee fire ends with a fresh supported shot"));
        EndBench();return;
    case 269:
        if(!Move->IsMovingOnGround()||Ch->Transit.IsBusy())
        {if(Elapsed>1.65f)Check(false,TEXT("failed to brake between knee fire lanes"));return;}
        ++Subtest;Advance(260);return;
    case 10:
    {
        if(Ramps&&!Subtest&&!HandMotion)
        {
            auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
            if(!Check(Lens!=nullptr,TEXT("isolated ramp camera")))return;
            if(SequenceShot)StepProbe=MakeShared<FFogStepProbe>();
            Ch->View=ERidgeCamera::Follow;
            Lens->GetCameraComponent()->bConstrainAspectRatio=false;
            Lens->GetCameraComponent()->SetFieldOfView(81);
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
            SetViewTarget(Lens);
        }
        ClockProbe=0;
        const double X=-680;
        const double Height=Subtest==0?0.:X*FMath::Tan(FMath::DegreesToRadians(Subtest==1?-16.:16.));
        Stand(Ground+FVector(X,Subtest*1300,Height+1.6));Advance();break;
    }
    case 11:
        if(Elapsed<.55)return;
        if(Ramps&&!SequenceShot)TakeFrame(FString::Printf(TEXT("rest-%d"),Subtest));
        if(!Check(Move->IsMovingOnGround()&&Ch->Stance==ERidgeStance::Standing,TEXT("grounded before sprint")))return;
#if WITH_EDITOR
        // A pose read at the start of the tick already sees the first
        // stride next time around. Check both planted boots before sending W.
        if(Subtest)
        {
            double L=0.,R=0.;
            if(!RidgeArticulation::BootHeights(Mesh,Survey(),L,R))
            {Check(false,TEXT("standing slope samples unavailable"));return;}
            if(!Check(FMath::Min(L,R)>-.15&&FMath::Max(L,R)<.55&&Velocity.Size2D()<1.f,
                FString::Printf(TEXT("standing tread lane=%d L=%.3f R=%.3f speed=%.3f"),Subtest,L,R,Velocity.Size2D())))return;
        }
        KitMin=999;KitPeak=-999;
#endif
        Tap(EKeys::CapsLock);Inject(EKeys::W,true);KitOrigin=Feet;Advance();break;
    case 12:
        if(Ramps&&ClockProbe<4&&Elapsed>=.48+.16*ClockProbe)
        {
            if(!Ch->LinkProp){Check(false,TEXT("missing carried rifle on ramp"));return;}
            const auto Gun=Ch->LinkProp->GetComponentTransform();
            const auto At=[&](FName Joint){return Gun.InverseTransformPosition(Mesh->GetSocketLocation(Joint));};
            const auto Face=At(TEXT("Head")),Arm=At(TEXT("Arm_R"));
            const double Gap=FVector::Dist(At(TEXT("Hand_L")),P.GripTarget(-1));
            if(!Check(Face.Z>15.&&Arm.Z>0.&&Arm.Z<18.&&Gap<1.,
                FString::Printf(TEXT("running carry lane=%d t=%.2f face=%.2f arm=%.2f palm=%.2f"),Subtest,Elapsed,Face.Z,Arm.Z,Gap)))return;
            if(!SequenceShot)TakeFrame(FString::Printf(TEXT("ramp-%d-%d"),Subtest,int(ClockProbe)));
            ++ClockProbe;
        }
#if WITH_EDITOR
        if(Subtest&&Elapsed<1.15)
        {
            const FPlane Floor=Survey();
            double L=0.,R=0.;
            if(!RidgeArticulation::BootHeights(Mesh,Floor,L,R))
            {
                Check(false,TEXT("slope samples unavailable"));return;
            }
            const float Lower=float(FMath::Min(L,R));
            KitMin=FMath::Min(KitMin,Lower);
            if(Elapsed>.4)KitPeak=FMath::Max(KitPeak,Lower);
        }
#endif
        if(Elapsed<1.16)return;
        if(Ramps)
        {
            // The previous stop can leave either foot supporting the first
            // step. Ask for each lead when it is actually out in front.
            // Do not advance the test by writing pose or contact state.
            const int Lead=Subtest==2?1:0;
            if(P.Ankle[Lead].X-P.Ankle[1-Lead].X<18.)
            {
                if(Elapsed>1.86)Check(false,TEXT("sprinting leg never reaches the requested lead"));
                return;
            }
            if(!Check((Mesh->GetSocketLocation(Lead?TEXT("Foot_R"):TEXT("Foot_L"))-
                       Mesh->GetSocketLocation(Lead?TEXT("Foot_L"):TEXT("Foot_R"))).X>0.,
                      TEXT("requested boot is ahead in the rendered sprint pose")))return;
        }
#if WITH_EDITOR
        if(Subtest&&!Check(KitMin>-.15f&&KitMin<.55f&&KitPeak>1.f,FString::Printf(
            TEXT("sprint tread lane=%d worst=%.3f flight=%.3f"),Subtest,KitMin,KitPeak)))return;
#endif
        if(!Check(Ch->Sprinting()&&Velocity.X>430&&Velocity.X<555,
            FString::Printf(TEXT("approach speed %.1f on lane %d"),Velocity.X,Subtest)))return;
        if(!Check(!Run->Pulse(0)&&!Run->Pulse(0,true)&&W.Charge==28,
            TEXT("sprinting blocks a fresh shot and automatic follow-up on every grade")))return;
        KitOrigin=Feet;KitPeak=0;KitMin=1;ClockProbe=0;
        Tap(EKeys::LeftShift);Inject(EKeys::W,false);Advance();break;
    case 13:
    {
        if(Ch->Transit.Kind==ERidgeAction::Slide)
        {
            // Input reaches the actual movement tick one frame after the
            // viewport key event. Measure from that replicated takeoff,
            // never count the last pre-kneel sprint step as a slide.
            KitOrigin=Ch->Transit.Start-FVector(0,0,Ch->Spec.CrouchHalfHeight+2);
            KitMin=FMath::Min(Cup(),KitMin);
            KitPeak=FMath::Max(KitPeak,Ch->KneeSpeed);
            if(!bObserved&&P.Kneel>.62f)
            {
                const auto Started=Ch->Transit.StartTime;
                const auto Speed=Ch->KneeSpeed;
                Tap(EKeys::LeftShift);
                Inject(EKeys::LeftShift,true);
                if(!Check(Ch->Transit.Kind==ERidgeAction::Slide&&Ch->Transit.StartTime==Started&&
                    Ch->KneeSpeed==Speed&&Ch->Stance==ERidgeStance::Low,
                    FString::Printf(TEXT("repeating and holding Shift cannot restart knee motion on lane %d"),Subtest)))return;
                bObserved=true;
                if(!Subtest&&!SequenceShot)TakeFrame(TEXT("motion-knee"));
            }
            if(Ramps&&P.Slide>.999f&&Elapsed>.24&&Elapsed<.36)
            {
                if(ClockProbe++==0&&!SequenceShot)TakeFrame(FString::Printf(TEXT("knee-%d"),Subtest));
#if WITH_EDITOR
                double L=0.,R=0.,K[2]{};
                if(!RidgeArticulation::BootHeights(Mesh,Survey(),L,R,K)){Check(false,TEXT("settled knee geometry unavailable"));return;}
                if(!Check(P.LeadBoot==(Subtest==2?1:0),TEXT("the sprinting foot leads the knee drop")))return;
                const double Sole=P.LeadBoot?R:L,Toe=P.LeadBoot?L:R,Pad=K[1-P.LeadBoot];
                if(!Check(FMath::Min3(Sole,Toe,Pad)>-.15&&FMath::Max3(Sole,Toe,Pad)<.75,
                    FString::Printf(TEXT("knee tread lane=%d t=%.3f lead=%d sole=%.3f toe=%.3f pad=%.3f"),
                        Subtest,Elapsed,P.LeadBoot,Sole,Toe,Pad)))return;
#endif
            }
        }
        if(Elapsed<.96)return;
        if(Ramps&&!Check(ClockProbe>=2,TEXT("sustained paired knee and toe support")))return;
        Inject(EKeys::LeftShift,false);
        const float Distance=Feet.X-KitOrigin.X;
        const float Fall=KitOrigin.Z-Feet.Z;
        const bool Flat=Distance>104&&Distance<111&&FMath::Abs(Fall)<2;
        const bool Up=Distance>82&&Distance<90&&Fall< -10;
        const bool Down=Distance>335&&Fall>74&&Ch->Transit.Kind==ERidgeAction::Slide&&Ch->KneeSpeed>301;
        if(!Check(bObserved&&KitMin<.88&&KitPeak<=550.01f&&Ch->Stance==ERidgeStance::Low&&
            (Subtest==1?Down:Move->IsMovingOnGround()&&!Ch->Transit.IsBusy()&&Velocity.Size()<1&&(Subtest==2?Up:Flat)),
            FString::Printf(TEXT("lane %d knee travel %.1f cm drop %.1f peak %.1f finger %.2f"),Subtest,Distance,Fall,KitPeak,KitMin)))return;
        Advance();break;
    }
    case 14:
        if(Subtest==1)
        {
            // Let the same simulation carry the knee onto a level runout.
            if(!bObserved)
            {
                const FVector Top=Feet+FVector(170,0,-49);
                Slab(Top+FVector(390,0,-20),{780,710,40},0);
                bObserved=true;
            }
            if(Elapsed<1.17f)return;
            if(!Check(Move->IsMovingOnGround()&&!Ch->Transit.IsBusy()&&Velocity.Size()<1,
                TEXT("a downhill glide brakes to crouch once the floor levels out")))return;
        }
        if(++Subtest<3){Advance(10);return;}
        if(HandMotion&&!Ramps)
        {
            // A real draw on the same isolated field kit. Sample the second
            // grip profile as well as the long gun before leaving the case.
            Stand(Ground-FVector(1040,0,0));
            W.Worn.Rank[SideSlot]=1;
            Ch->DressOutfit(W.Worn,false,W.OtherMagazine);
            Run->ApplyCargo(W);
            Subtest=0;Advance(250);return;
        }
        if(HandMotion)
        {
            Advance(255);return;
        }
        if(Ramps){Subtest=0;Advance(120);return;}
        Stand(Ground+FVector(180,0,0));Advance();break;
    case 250:
        if(Elapsed<.62f)return;
        Tap(EKeys::Nine);Advance();return;
    case 251:
        // With a rifle in hand the sling must take the weight before the
        // short draw begins. Wait for the actual draw, with a bounded timeout.
        if(P.SideDraw<1.f&&Elapsed<1.f)return;
        if(!Check(P.SideDraw>.99f&&Ch->bSideOut&&Move->IsMovingOnGround(),TEXT("pistol held on the practice lane")))return;
        Tap(EKeys::SpaceBar);Advance();return;
    case 252:
        if(P.Airborne>.5f)bObserved=true;
        if(Elapsed<1.12f)return;
        if(!Check(bObserved&&Move->IsMovingOnGround(),TEXT("jump and recover with a sidearm")))return;
        Tap(EKeys::CapsLock);Inject(EKeys::W,true);Advance();return;
    case 253:
        if(Elapsed<1.15f)return;
        if(!Check(Ch->Sprinting(),TEXT("sprint with pistol before knee drop")))return;
        Tap(EKeys::LeftShift);Inject(EKeys::W,false);Advance();return;
    case 254:
        if(P.Slide>.8f)bObserved=true;
        if(Elapsed<.95f)return;
        if(!Check(bObserved&&P.Slide<.01f&&Ch->Stance==ERidgeStance::Low,TEXT("pistol recovers to crouch")))return;
        Advance();return;
    case 255:
        {
            for(int I=0;I<(Ramps?4:6);++I)
            {
                const auto& G=StepProbe->Glove[I];
                Require(G.Samples>5&&G.Range[0]>.4&&G.Range[1]>.4&&G.Range[2]>.7&&G.Range[3]>.7&&G.GripGap<3.,
                    FString::Printf(TEXT("glove arc phase=%d n=%d fingers=%.2f/%.2f wrists=%.2f/%.2f peak=%.2f/%.2f/%.2f/%.2f contact=%.3f"),
                        I,G.Samples,G.Range[0],G.Range[1],G.Range[2],G.Range[3],G.Peak[0],G.Peak[1],G.Peak[2],G.Peak[3],G.GripGap));
            }
            Require(Fails==0,TEXT("completed moving glove review"));
            if(!Ramps){EndBench();return;}
            if(auto* Lens=Cast<ACameraActor>(GetViewTarget()))Lens->GetCameraComponent()->SetFieldOfView(81);
            Subtest=0; Advance(120);return;
        }
    case 120:
        Stand(Ground+FVector(0,Subtest*1300,1.6));
        SetControlRotation(FRotator(Subtest==1?-16.:Subtest==2?16.:0.,0.,0.));
        Advance();break;
    case 121:
        if(Elapsed<.5f)return;
        // A teleport swaps the test surface, it does not reset the pose.
        if(P.Prone>.001f||P.Crouch>.001f)
        {
            if(Elapsed>1.4f)Check(false,TEXT("failed to stand before testing the new slope"));
            return;
        }
        if(!Check(Ch->SetPosture(ERidgeStance::Prone,false),TEXT("slope prone clearance")))return;
        KitMin=KitPeak=100.f;
        Advance();break;
    case 122:
#if WITH_EDITOR
        {
            double L=0.,R=0.,K[2]{};
            if(!RidgeArticulation::BootHeights(Mesh,Survey(),L,R,K)){Check(false,TEXT("changing pose geometry unavailable"));return;}
            KitMin=FMath::Min(KitMin,float(FMath::Min(L,R)));
            KitPeak=FMath::Min(KitPeak,float(FMath::Min(K[0],K[1])));
        }
#endif
        if(Elapsed<1.2f)return;
        TakeFrame(FString::Printf(TEXT("low-%d"),Subtest));
#if WITH_EDITOR
        if(!Check(KitMin>-.15f&&KitPeak>-.15f,FString::Printf(
            TEXT("descending to prone lane=%d sole=%.3f knee=%.3f"),Subtest,KitMin,KitPeak)))return;
        {
            double L=0,R=0,K[2]{};
            if(!RidgeArticulation::BootHeights(Mesh,Survey(),L,R,K)){Check(false,TEXT("prone slope sample unavailable"));return;}
            if(!Check(P.Prone>.99f&&FMath::Min(L,R)>-.15&&FMath::Max(L,R)<.55&&
                FMath::Min(K[0],K[1])>-.15&&FMath::Max(K[0],K[1])<.55,
                FString::Printf(TEXT("prone tread lane=%d L=%.3f R=%.3f LK=%.3f RK=%.3f"),Subtest,L,R,K[0],K[1])))return;
        }
#endif
        Advance();break;
    case 123:
        if(Elapsed<.2f)return;
        if(++Subtest<3){Advance(120);return;}
        StepProbe.Reset();
        Require(Subtest==3,TEXT("completed both ramp directions"));
        EndBench();return;
    case 15:
    {
        if(Elapsed<.58)return;
        KitOrigin=Feet;
        if(!Obstacle(KitOrigin,160.,101.))return;
        // In this offscreen replay only the captured field routes LMB to
        // PressTrigger. No desktop cursor capture is requested.
        bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.6f;
        SamplePatches=0;
        Subtest=0;KitPeak=KitMin=200.f;ClockProbe=S.Sent;Advance(84);break;
    }
    case 84:
    {
        const auto& Trial=Cover[Subtest%PosesPerSide];
        Stand(KitOrigin+FVector(68.-Trial.Distance,0,0));
        if(Trial.Low)Tap(EKeys::LeftShift);
        Ch->SetActorRotation(FRotator(0,Trial.Yaw,0));
        SetControlRotation(FRotator(Trial.Pitch,Trial.Yaw,0));
        if(Trial.Aim)Inject(EKeys::RightMouseButton,true);
        Advance();break;
    }
    case 85:
    {
        if(Elapsed<.64f)return;
#if WITH_EDITOR
        CheckCoveredHands();
#endif
        const auto Eye=Ch->FieldEye(),Tip=Ch->SignalPoint();
        const double Front=KitOrigin.X+68.;
        const auto Top=KitOrigin.Z+160.;
        const auto& Trial=Cover[Subtest%PosesPerSide];
        if(!Check(Ch->LinkProp->IsVisible()&&((P.HandSide<0)==(Subtest>=PosesPerSide))&&Eye.X<Front-4.&&
            (P.Crouch>.85f)==Trial.Low&&(P.Focus>.85f)==Trial.Aim&&FMath::Abs(Yaw()-Trial.Yaw)<1.,
            FString::Printf(TEXT("wall stance %d visible and on the correct shoulder"),Subtest)))return;
        // Check the installed barrel all the way to the visible muzzle,
        // including positions below the eye where the optical axis is clear.
        const float Gap=BarrelGap();
        KitMin=FMath::Min(KitMin,Gap);
        const float MagGap=MagazineGap();
        KitPeak=FMath::Min(KitPeak,MagGap);
        UE_LOG(LogTemp,Display,TEXT("FIELD_CLEARANCE slot=%d wall=%.1f eye=%.1f,%.1f tip=%.1f,%.1f nearest=%.2f mag=%.2f retreat=%.2f aim=%.2f"),
            Subtest,Front-Feet.X,Front-Eye.X,Eye.Z-Top,Front-Tip.X,Tip.Z-Top,Gap,MagGap,P.Crowded,P.Focus);
        if(Subtest==2||Subtest==4||Subtest==5||Subtest==7||Subtest==8||Subtest==PosesPerSide+4)
            TakeFrame(FString::Printf(TEXT("motion-face-wall-%02d"),Subtest));
        if(Subtest%PosesPerSide>=2&&Subtest%PosesPerSide<=7)
        {
            Tap(EKeys::LeftMouseButton);
            if(!Check(P.Crowded>.06f&&bCaptured&&W.Charge==28&&S.Sent==ClockProbe,
                TEXT("tucked weapon cannot fire across cover or lose a round")))return;
        }
        Inject(EKeys::RightMouseButton,false);
        ++Subtest;
        if(Subtest==PosesPerSide)Tap(EKeys::H);
        if(Subtest<2*PosesPerSide){Advance(84);break;}
        auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
        if(!Check(Lens!=nullptr,TEXT("external contact review camera")))return;
        Lens->GetCameraComponent()->bConstrainAspectRatio=false;
        Lens->GetCameraComponent()->SetFieldOfView(51);
        const FVector At=KitOrigin+FVector(40,0,129),From=KitOrigin+FVector(51,-204,157);
        Lens->SetActorLocationAndRotation(From,(At-From).Rotation());
        MaxZ=200;Subtest=0;ProbeOrigin=FVector(1000.,1000.,0.);
        Ch->View=ERidgeCamera::Follow;SetViewTarget(Lens);Advance(86);break;
    }
    case 86:
    {
        const auto& Trial=Handoffs[Subtest/2];
        Stand(KitOrigin+FVector(68.-Trial.Distance,0,0));
        if(Trial.Low)Tap(EKeys::LeftShift);
        Ch->SetActorRotation(FRotator(0,Trial.Yaw,0));
        SetControlRotation(FRotator(Trial.Pitch,Trial.Yaw,0));
        if(Trial.Aim)Inject(EKeys::RightMouseButton,true);
        Advance(87);break;
    }
    case 87:
    {
        if(Elapsed<.65)return;
        const auto& Trial=Handoffs[Subtest/2];
        if(!Check(P.HandSide<0&&FMath::Abs(Yaw()-Trial.Yaw)<1.&&(P.Crouch>.85f)==Trial.Low&&(P.Focus>.85f)==Trial.Aim,
            FString::Printf(TEXT("contact transfer starts on the left, yaw %.0f low %d"),Trial.Yaw,int(Trial.Low))))return;
        Tap(EKeys::H);Advance(88);break;
    }
    case 88:
    {
#if WITH_EDITOR
        CheckCoveredHands();
#endif
        const float MagGap=MagazineGap();
        KitPeak=FMath::Min(KitPeak,MagGap);
        MaxZ=FMath::Min(MaxZ,BarrelGap());
        if(P.SwitchHands>0.f)
        {
            const auto Bone=[&](FName Name){return Mesh->GetSocketLocation(Name);};
            const auto BodyAxis=[&](const FVector& V){return FMath::PointDistToSegment(V,Bone(TEXT("Pelvis")),Bone(TEXT("Neck")));};
            const auto& Frame=Ch->LinkProp->GetComponentTransform();
            const FVector L=Bone(TEXT("Hand_L")),RHand=Bone(TEXT("Hand_R"));
            const double WristGap=FMath::Min(BodyAxis(L),BodyAxis(RHand));
            double Beam=1000.;
            for(double X:{-28.,-19.,-8.,0.,10.,22.})Beam=FMath::Min(Beam,BodyAxis(Frame.TransformPosition({X,0.,7.})));
            ProbeOrigin.X=FMath::Min(ProbeOrigin.X,Beam);
            ProbeOrigin.Y=FMath::Min(ProbeOrigin.Y,WristGap);
            const auto* Anim=Cast<USilverMotion>(Mesh->GetAnimInstance());
            if(!Anim){Check(false,TEXT("armed transfer has a sampled pose"));return;}
            const auto& Hands=Anim->EvaluatedPose();
            ProbeOrigin.Z=FMath::Max3(ProbeOrigin.Z,FVector::Dist(Frame.TransformPosition(Hands.GripTarget(-1)),L),
                FVector::Dist(Frame.TransformPosition(Hands.GripTarget(1)),RHand));
            const double WallGap=KitOrigin.X+68.-FMath::Max(L.X,RHand.X);
            if(WallGap<4.||Beam<=15.||WristGap<=8.||ProbeOrigin.Z>=1.||MagGap<1.f||BarrelGap()<2.5f)
                UE_LOG(LogTemp,Warning,TEXT("FIELD_TRANSFER dir=%d hand=%.2f mag=%.2f barrel=%.2f spine=%.2f hands=%.2f drift=%.2f wall=%.2f"),
                    Subtest,P.GripSide(),MagGap,BarrelGap(),Beam,WristGap,ProbeOrigin.Z,WallGap);
            if(WallGap<4.){Check(false,TEXT("wrist stays inside the cover face"));return;}
            if(!bObserved&&P.SwitchHands<.52f)
            {
                if(Subtest<2)TakeFrame(Subtest?TEXT("motion-face-wall-reverse"):TEXT("motion-face-wall-exchange"));
                if(Subtest==9)TakeFrame(TEXT("motion-face-wall-diagonal"));
                bObserved=true;
            }
        }
        if(Elapsed<.71)return;
        if(!Check(bObserved&&P.SwitchHands==0.f&&(P.HandSide>0)==(Subtest%2==0),TEXT("hand transfer at wall completes")))return;
        ++Subtest;
        if(Subtest%2){Tap(EKeys::H);Advance(88);break;}
        if(Subtest==2)TakeFrame(TEXT("motion-face-wall-side"));
        Inject(EKeys::RightMouseButton,false);
        if(Subtest<2*int32(UE_ARRAY_COUNT(Handoffs))){Advance(86);break;}
        Advance();break;
    }
    case 89:
    {
#if WITH_EDITOR
        if(!Check(!Fails&&SamplePatches>2*PosesPerSide+2*int32(UE_ARRAY_COUNT(Handoffs)),
            FString::Printf(TEXT("gloves clear wall, chest and legs over %d samples"),SamplePatches)))return;
#endif
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        Ch->View=ERidgeCamera::Eye;SetViewTarget(Ch);
        if(Lens)Lens->Destroy();
        if(!Check(ProbeOrigin.X>15.&&ProbeOrigin.Y>8.&&ProbeOrigin.Z<1.,
            FString::Printf(TEXT("transfer spine=%.2f hands=%.2f drift=%.2f"),ProbeOrigin.X,ProbeOrigin.Y,ProbeOrigin.Z)))return;
        if(!Check(KitMin>=2.5f&&MaxZ>=2.5f&&MaxZ<200.f&&KitPeak>=1.f,
            FString::Printf(TEXT("barrel clears solid face on both shoulders by %.2f cm, transfer %.2f cm, magazine %.2f cm"),KitMin,MaxZ,KitPeak)))return;
        Tap(EKeys::H);
        Stand(KitOrigin-FVector(142.,0.,0.));Advance(90);break;
    }
    case 90:
        if(Elapsed<.7f)return;
        if(!Check(P.Crowded<.01f&&P.HandSide>0,TEXT("free shoulder before moving into cover")))return;
        KitPeak=KitMin=200.f;
        Inject(EKeys::W,true);Advance();break;
    case 91:
    case 92:
    case 93:
    {
        KitMin=FMath::Min(KitMin,BarrelGap());
        KitPeak=FMath::Min(KitPeak,MagazineGap());
        const float Distance=float(KitOrigin.X+68.-Feet.X);
        if(Stage==91)
        {
            if(Distance>40.f&&Elapsed<2.2)return;
            Inject(EKeys::W,false);
            if(!Check(Distance<=40.f&&P.Crowded>.7f,TEXT("walk into solid wall brings the weapon in")))return;
            Inject(EKeys::RightMouseButton,true);Advance();break;
        }
        if(Stage==92)
        {
            if(Elapsed<.55f)return;
            Tap(EKeys::LeftMouseButton);
            if(!Check(P.Focus>.9f&&P.Crowded>.7f&&bCaptured&&W.Charge==28&&S.Sent==ClockProbe,
                TEXT("holding aim into the wall does not bypass the obstruction")))return;
            Inject(EKeys::S,true);Advance();break;
        }
        if(Distance<175.f&&Elapsed<2.8)return;
        Inject(EKeys::S,false);
        if(!Check(Distance>=175.f&&KitMin>=2.5f&&KitPeak>=1.f,
            FString::Printf(TEXT("walking to and back from cover clears barrel %.2f cm magazine %.2f cm"),KitMin,KitPeak)))return;
        Advance();break;
    }
    case 94:
    {
        if(Elapsed<.38f)return;
        if(!Check(P.Focus>.9f&&P.Crowded<.01f&&bCaptured&&W.Charge==28&&S.Sent==ClockProbe,
            FString::Printf(TEXT("holding aim after backing clear, focus %.2f retreat %.3f rounds %d"),P.Focus,P.Crowded,W.Charge)))return;
        Tap(EKeys::LeftMouseButton);
        Advance();break;
    }
    case 95:
    {
        // Inject goes through UE's input tick, including the release.
        if(!Check(P.Focus>.9f&&P.Crowded<.01f&&W.Charge==27&&S.Sent==ClockProbe+1&&!bLiveTrigger,
            TEXT("backing clear restores the held sight and a fresh trigger press")))return;
        bCaptured=false;
        Inject(EKeys::RightMouseButton,false);
        Stand(KitOrigin);Advance(16);break;
    }
    case 16:
    {
        if(Elapsed<.68)return;
        FRidgeTransit Plan;
        if(!Check(Ch->ProbeLedge(Plan)==ERidgeApproach::Grip&&Plan.Kind==ERidgeAction::Climb,TEXT("160 cm wall requires a climb")))return;
        KitPeak=KitMin=MaxZ=0;Inject(EKeys::SpaceBar,true);Advance();break;
    }
    case 17:
    {
        if(Ch->Transit.IsClimb()&&P.Ledge.Weight>.77f)
        {
            const auto Head=Mesh->GetSocketLocation(TEXT("Head"));
            const auto Eye=Ch->FieldEye();
            KitPeak=FMath::Max(KitPeak,float(FMath::Abs(Eye.Z-Head.Z-4.1)));
            KitMin=FMath::Max(KitMin,float(FVector::Dist(Ch->LastCam,Head)));
            MaxZ=FMath::Max(MaxZ,float(FMath::Abs(Ch->LastHeading.Pitch)));
            if(!bObserved&&Ch->TransitAlpha()>.38f){TakeFrame(TEXT("motion-climb"));bObserved=true;}
        }
        if(Elapsed<2.18)return;
        Inject(EKeys::SpaceBar,false);
        if(!Check(bObserved&&Move->IsMovingOnGround()&&FMath::Abs(Feet.Z-KitOrigin.Z-160)<3&&KitPeak<3&&KitMin<25&&MaxZ<.7,
            FString::Printf(TEXT("climb camera face Z error %.2f cm head gap %.1f cm aim %.2f"),KitPeak,KitMin,MaxZ)))return;
        Stand(Ground+FVector(-1350,-390,0));Advance();break;
    }
    case 18:
        if(Elapsed<.61)return;
        bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.6f;
        InjectLook(211,0);KitPeak=0;KitMin=0;KitOrigin=Feet;Advance();break;
    case 19:
        KitPeak=FMath::Max(KitPeak,FMath::Abs(float(Yaw())-KitMin));KitMin=float(Yaw());
        if(Elapsed<.14)return;
        if(!Check(FMath::IsNearlyEqual(float(Yaw()),23.f,.08f)&&KitPeak<=FMath::Min(36.f,845.f*GetWorld()->GetDeltaSeconds()+.05f)&&
            RemainingLook.IsNearlyZero()&&
            FMath::Abs(FRotator::NormalizeAxis(GetControlRotation().Yaw)-Yaw())<1.,
            FString::Printf(TEXT("211 counts, bounded body step %.2f, settled %.2f degrees"),KitPeak,Yaw())))return;
        bCaptured=false;Stand(KitOrigin);Advance();break;
    case 20:
        if(Elapsed<.45)return;
        Tap(EKeys::CapsLock);Inject(EKeys::W,true);Advance();break;
    case 21:
        if(Elapsed<1.25)return;
        KitPeak=Velocity.X;KitMin=Ch->Vitals->Status.Stamina;
        Tap(EKeys::SpaceBar);Advance();break;
    case 22:
        if(Elapsed<.145)return;
        if(!Check(Move->IsFalling()&&Velocity.X>200&&Velocity.X<KitPeak*.93f&&Ch->Vitals->Status.Stamina<KitMin-4.f,
            FString::Printf(TEXT("sprint jump %.1f to %.1f cm/s, cost %.1f"),KitPeak,Velocity.X,KitMin-Ch->Vitals->Status.Stamina)))return;
        // Keep W down through a quarter turn. Turning the camera in midair
        // must not rotate the existing sprint velocity or grant another push.
        KitPeak=Velocity.X;KitOrigin=Feet;bObserved=false;
        bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.6f;
        InjectLook(820,0);Advance();break;
    case 23:
        if(!bObserved&&Elapsed>=.235f)
        {
            bCaptured=false;Inject(EKeys::W,false);
            if(!Check(Move->IsFalling()&&FMath::Abs(Yaw()-89.38)<.15&&RemainingLook.IsNearlyZero()&&
                Feet.X-KitOrigin.X>KitPeak*.17&&Velocity.X>KitPeak*.8&&Velocity.Y>1.&&
                Velocity.Y<KitPeak*.20&&Velocity.Size2D()<KitPeak*1.08,
                FString::Printf(TEXT("air turn %.2f keeps takeoff momentum %.1f to %.1f/%.1f, forward %.1f cm"),
                    Yaw(),KitPeak,Velocity.X,Velocity.Y,Feet.X-KitOrigin.X)))return;
            bObserved=true;
        }
        if(Elapsed<1.42)return;
        if(!Check(bObserved&&Move->IsMovingOnGround()&&!Ch->Transit.IsBusy(),
            TEXT("air turn settles on the landing without entering traversal")))return;
        Stand(Ground+FVector(-1260,-350,0));Advance();break;
    case 24:
        if(Elapsed<.5)return;
        Inject(EKeys::W,true);Advance();break;
    case 25:
        if(Elapsed<.74)return;
        KitPeak=Velocity.X;Inject(EKeys::W,false);Inject(EKeys::S,true);Advance();break;
    case 26:
        if(Elapsed<.055)return;
        if(!Check(Velocity.X>30&&Velocity.X<KitPeak&&P.ForwardLoad<0,
            FString::Printf(TEXT("reversing direction still carries forward %.1f to %.1f"),KitPeak,Velocity.X)))return;
        Advance();break;
    case 27:
        if(Elapsed<.74)return;
        if(!Check(Velocity.X<-125&&P.Stride>.7,TEXT("backpedal commits after braking")))return;
        Inject(EKeys::S,false);Advance();break;
    case 28:
        if(Elapsed<.59)return;
        if(!Check(Velocity.Size()<.1&&FMath::Abs(P.ForwardLoad)<.1&&Voyage()->Ledger.Revision==0,TEXT("rest without personal writes")))return;
        if(!Check(Ch->Pack()&&W.bHasPack,TEXT("motion load uses a worn backpack")))return;
        Subtest=0;MaxZ=Ch->Pack()->Kg();Advance(31);break;
    case 31:
    {
        // Measure ordinary input on the same lane before loading, while
        // carrying two spare vests, and after returning both to the fixture.
        const int32 Extra=Kind(Vest,3);
        if(Subtest==1)
        {
            for(int32 I=0;I<2;++I)
            {
                if(!Check(Run->FitsExtra(W,Extra),TEXT("heavy kit fits a real backpack slot")))return;
                W.Spares.Add(Extra);Run->ApplyCargo(W);
            }
        }
        if(Subtest==2)
        {
            if(!Check(W.Spares.Num()>=2&&W.Spares.Last()==Extra&&W.Spares.Last(1)==Extra,
                TEXT("both spare vests remain in the pack")))return;
            W.Spares.SetNum(W.Spares.Num()-2);Run->ApplyCargo(W);
        }
        if(!Check(FMath::IsNearlyEqual(Ch->Pack()->Kg(),MaxZ+(Subtest==1?13.2f:0.f),.06f),
            FString::Printf(TEXT("motion pass %d pack %.2f kg"),Subtest,Ch->Pack()->Kg())))return;
        Stand(Ground+FVector(-1470,-350,0));Advance();break;
    }
    case 32:
        if(Elapsed<.50)return;
        if(!Check(Move->IsMovingOnGround()&&Velocity.IsNearlyZero(),TEXT("start load comparison at rest")))return;
        Inject(EKeys::W,true);Advance();break;
    case 33:
        if(!bObserved&&Elapsed>=.25f)
        {
            if(!Subtest)KitMin=Velocity.X;
            if(!Check(Velocity.X>60&&(Subtest==1?Velocity.X<KitMin*.94:FMath::Abs(Velocity.X-KitMin)<2.),
                FString::Printf(TEXT("start load pass %d velocity %.1f cm/s vs %.1f"),Subtest,Velocity.X,KitMin)))return;
            bObserved=true;
        }
        if(Elapsed<.81)return;
        if(!Check(bObserved&&Velocity.X>185&&Velocity.X<301,TEXT("running before load comparison brake")))return;
        KitOrigin=FVector(Feet.X,Velocity.X,0);Inject(EKeys::W,false);Advance();break;
    case 34:
    {
        // Both trials coast through 160 cm/s from different top speeds.
        // Interpolate the crossing instead of seeding a velocity in the test.
        if(!bObserved&&Velocity.X<=160.)
        {
            if(!Check(KitOrigin.Y>160.,TEXT("valid bracket for coasting speed")))return;
            KitOrigin.Z=FMath::Lerp(KitOrigin.X,Feet.X,(KitOrigin.Y-160.)/(KitOrigin.Y-Velocity.X));
            bObserved=true;
        }
        KitOrigin.X=Feet.X;KitOrigin.Y=Velocity.X;
        if(Elapsed<.54)return;
        const double Distance=Feet.X-KitOrigin.Z;
        if(!Subtest)KitPeak=Distance;
        if(!Check(bObserved&&Velocity.Size()<.1&&Distance>3.&&
            (Subtest==1?Distance>KitPeak*1.08:FMath::Abs(Distance-KitPeak)<.1),
            FString::Printf(TEXT("brake from 160 load pass %d distance %.2f cm vs %.2f cm"),Subtest,Distance,KitPeak)))return;
        if(++Subtest<3){Advance(31);break;}
        if(!Check(Voyage()->Ledger.Revision==0,TEXT("motion load comparison leaves player storage untouched")))return;
        Subtest=0;
        Inject(EKeys::Q,true);Advance(40);break;
    }
    case 40:
    case 41:
    {
        if(Elapsed<.68)return;
        const bool Right=Stage==41;
        const double Direction=Right?1.:-1.;
        const auto Lateral=[&](const FVector& Where){return Direction*FVector::DotProduct(Where-Feet,Ch->GetActorRightVector());};
        const double Eye=Lateral(Ch->FieldEye());
        const double Face=Lateral(Mesh->GetSocketLocation(TEXT("Head")));
        const double Arm=Lateral(Mesh->GetSocketLocation(Right?TEXT("Forearm_R"):TEXT("Forearm_L")));
        if(!Check(P.Lean*Direction>.97&&Eye>33.5&&Eye<39&&FMath::Abs(Face-Eye)<.8&&Arm<=Eye+4.5&&
            (!Right||FMath::Abs(KitMin-Eye)<2.5),FString::Printf(TEXT("%s peek eye %.2f head %.2f elbow %.2f cm shoulder %.2f palm %.2f"),
                Right?TEXT("right"):TEXT("left"),Eye,Face,Arm,Lateral(Mesh->GetSocketLocation(Right?TEXT("Arm_R"):TEXT("Arm_L"))),
                Lateral(Mesh->GetSocketLocation(Right?TEXT("Hand_R"):TEXT("Hand_L"))))))return;
        const double Wrist=Lateral(Mesh->GetSocketLocation(Right?TEXT("Hand_R"):TEXT("Hand_L")));
        if(!Check(Wrist<=Eye+4.5&&(Subtest?P.HandSide<0:P.HandSide>0),
            FString::Printf(TEXT("outside wrist remains tucked relative to the face, hand %d side %d difference %.2f cm"),
                int(P.HandSide),int(Direction),Wrist-Eye)))return;
        if(!Subtest)TakeFrame(Right?TEXT("motion-peek-r"):TEXT("motion-peek-l"));
        else TakeFrame(Right?TEXT("motion-swap-r"):TEXT("motion-swap-l"));
        if(!Right){KitMin=Eye;Inject(EKeys::Q,false);Inject(EKeys::E,true);Advance();break;}
        Inject(EKeys::E,false);Advance();break;
    }
    case 42:
        if(Elapsed<.58)return;
        if(!Check(FMath::Abs(P.Lean)<.01&&FMath::Abs(FVector::DotProduct(Ch->FieldEye()-Feet,Ch->GetActorRightVector()))<1.,
            TEXT("release returns face to stance without a sidestep")))return;
        if(!Subtest){Tap(EKeys::H);Advance();break;}
        Tap(EKeys::H);Subtest=0;Stand(Ground+FVector(-1320,0,0));Advance(50);break;
    case 43:
        if(Elapsed<.96f)return;
        if(!Check(P.HandSide<0&&P.SwitchHands<.02f,TEXT("left shoulder ready before mirrored peeks")))return;
        Subtest=1;
        Inject(EKeys::Q,true);Advance(40);break;
    case 50:
    {
        if(Elapsed<.48f)return;
        if(!Check(Move->IsMovingOnGround()&&Velocity.Size()<1.f&&FMath::Abs(P.Lean)<.01f,
            TEXT("grounded reset before reverse")))return;
        const int Mode=Subtest%4;
        if(Mode==0)Inject(EKeys::LeftControl,true);
        if(Mode==2)Tap(EKeys::CapsLock);
        Inject(Mode==3?EKeys::A:EKeys::W,true);
        StepProbe=MakeShared<FFogStepProbe>();
        Advance();break;
    }
    case 51:
    case 52:
    {
        const int Mode=Subtest%4;
        const float RunUp=Subtest<4?1.f:Subtest<8?.865f:1.13f;
        auto& Probe=*StepProbe;
        if(Stage==51)
        {
            if(Elapsed<RunUp)return;
            const double Speed=Mode==3?-Velocity.Y:Velocity.X;
            if(!Check(Speed>48&&(Mode!=2||Ch->Sprinting())&&(Mode!=0||Ch->bWalk),
                FString::Printf(TEXT("approach case %d axis %.1f"),Subtest,Speed)))return;
            Probe.Sample(*Ch);
            Inject(Mode==3?EKeys::A:EKeys::W,false);
            Inject(Mode==3?EKeys::D:EKeys::S,true);
            Advance();break;
        }
        Probe.Sample(*Ch);
        if(Elapsed<1.08f)return;
        const double Speed=Mode==3?Velocity.Y:-Velocity.X;
        if(!Check(Speed>40&&Probe.Count>=30&&Probe.Landings>0,FString::Printf(
            TEXT("completed reverse %d speed %.1f on %d contacts"),Subtest,Speed,Probe.Landings)))return;
        const double Frame=GetWorld()->GetDeltaSeconds();
        Require(Probe.Jump<=FMath::Max(3.,360.*Frame)&&Probe.Slip<.05,
            FString::Printf(TEXT("step case %02d max landing %.3f cm, slide %.3f cm, pelvis %.3f cm"),Subtest,Probe.Jump,Probe.Slip,Probe.HipStep));
        Require(Probe.WristError<=1.,FString::Printf(TEXT("first person reversing support hand %02d gap %.3f cm"),Subtest,Probe.WristError));
        Inject(Mode==3?EKeys::D:EKeys::S,false);
        if(Mode==0)Inject(EKeys::LeftControl,false);
        Stand(Ground+FVector(-1320,0,0));
        if(++Subtest<12){Advance(50);break;}
        Subtest=0;Advance();break;
    }
    case 53:
    case 54:
    {
        // Observe the other rig as drawn by the local client. No camera-pose
        // correction, teleport or speculative target is used while sampling.
        if(!S.Runners.IsValidIndex(1)||!S.Runners[1].IsActive()||!S.Runners[1].Pilot.IsValid()||!S.Runners[1].Body.IsValid())
        {
            Check(false,TEXT("live opponent on the same map"));return;
        }
        auto& Opponent=S.Runners[1];
        auto* Actor=Opponent.Body.Get();
        const bool Sight=Subtest%2!=0,Left=Subtest>=2;
        if(Stage==53)
        {
            auto* Pilot=Opponent.Pilot.Get();
            Run->Abort(Opponent);Opponent.NextPlan=Opponent.NextSignal=1.e5f;
            Opponent.Target=INDEX_NONE;
            Actor->GetCharacterMovement()->StopMovementImmediately();
            Actor->SetActorLocationAndRotation(Ground+FVector(-995,-348,95),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            Actor->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Actor->GetCharacterMovement()->bForceNextFloorCheck=true;
            Pilot->SetControlRotation(FRotator::ZeroRotator);
            Actor->Pack()->bLeftHand=Left;
            Actor->bClose=Sight;Actor->Modifiers(false,true,0,0,false);
            SetControlRotation(FRotator(-9,-37,0));
            StepProbe=MakeShared<FFogStepProbe>();
            Advance();break;
        }
        Actor->MoveAxes(1,0);
        if(Elapsed<1.f)return;
        auto& Probe=*StepProbe;
        if(!Probe.Count)
        {
            const auto& Pose=Actor->Pose;
            if(!Check(!Pose.bEyePose&&Pose.Stride>.52f&&(Pose.HandSide<0)==Left&&(Sight?Pose.Focus>.98f:Pose.Focus<.02f),
                FString::Printf(TEXT("third-person gait %d phase %.2f focus %.2f hand %.1f"),Subtest,Pose.Stride,Pose.Focus,Pose.HandSide)))return;
            TakeFrame(FString::Printf(TEXT("motion-observer-%d"),Subtest));
        }
        Probe.Sample(*Actor);
        if(Elapsed<2.27f)return;
        Require(Probe.WristError<=1.&&Probe.Count>=30,FString::Printf(
            TEXT("third-person support case %d gap %.3f cm across %d frames"),Subtest,Probe.WristError,Probe.Count));
        if(++Subtest<4){Advance(53);break;}
        StepProbe.Reset();Stand(Ground+FVector(-1320,0,0));Advance();break;
    }
    case 55:
    case 56:
    case 57:
    case 58:
    case 59:
    case 60:
    {
        // Measure the frustum in first person from the actual viewport. A
        // pulled-back lens cannot legitimately expose a hidden opponent.
        if(Elapsed<.57f)return;
        auto* Other=S.Runners[1].Body.Get();
        if(!Other){Check(false,TEXT("opponent remains on the raised lane"));return;}
        int Wpx=0,Hpx=0;
        GetViewportSize(Wpx,Hpx);
        const FVector Here=Ground+FVector(-1320,0,0);
        if(Stage==55)
        {
            FVector Origin=FVector::ZeroVector,Ray=FVector::ZeroVector;
            if(!Check(Wpx>0&&Hpx>0&&Ch->ActionDistance<.01f&&
                DeprojectScreenPositionToWorld(Wpx*.94f,Hpx*.5f,Origin,Ray)&&Ray.X>.2,
                TEXT("unshifted first-person view supplies a physical edge ray")))return;
            KitOrigin=Ray/Ray.X;
            Other->SetActorLocation(Here+FVector(300,300*KitOrigin.Y+31,95),false,nullptr,ETeleportType::TeleportPhysics);
            Other->GetCharacterMovement()->StopMovementImmediately();
            Other->GetCharacterMovement()->bForceNextFloorCheck=true;
            Slab(Here+FVector(70,-42,110),{20,100,220},0);
            Inject(EKeys::E,true);Advance();break;
        }
        const auto Eye=Ch->FieldEye();
        const auto Head=Other->GetMesh()->GetSocketLocation(TEXT("Head"));
        const auto Relative=Ch->AimHeading().UnrotateVector(Head-Eye);
        FVector2D Pixel=FVector2D::ZeroVector;
        const bool InPicture=ProjectWorldLocationToScreen(Head,Pixel)&&Pixel.X>0&&Pixel.X<Wpx&&Pixel.Y>0&&Pixel.Y<Hpx;
        const bool Allowed=ActionSight(Other,Eye);
        TSet<FPrimitiveComponentId> Hidden;
        UpdateHiddenComponents(Eye,Hidden);
        const bool Drawn=!Hidden.Contains(Other->GetMesh()->GetPrimitiveSceneId());
        const FHitResult Contact(Other,Other->GetCapsuleComponent(),Head,(Eye-Head).GetSafeNormal());
        const bool VisibleImpact=Run->ShotFX&&Run->ShotFX->CanSeeStrike(Contact);
        if(!Check(Ch->ActionDistance>58.f&&P.Lean>.95f&&Relative.X>0,
            FString::Printf(TEXT("physical peek stage %d pull %.1f lean %.2f"),Stage,Ch->ActionDistance,P.Lean)))return;
        const double Frac=Relative.Y/Relative.X/KitOrigin.Y*.88;
        if(Stage==56)
        {
            if(!Check(InPicture&&Frac>.74&&Frac<.98,TEXT("observer sees a real target just inside the first-person view")))return;
            Require(Allowed&&Drawn,FString::Printf(TEXT("clear physical edge %.3f of half width stays visible at %dx%d"),Frac,Wpx,Hpx));
            Require(VisibleImpact,TEXT("clothing feedback visible at a physically visible point"));
            TakeFrame(TEXT("motion-clear-edge"));Advance();break;
        }
        if(Stage==57)
        {
            Slab(FMath::Lerp(Eye,Head,.425),{12,45,184},0);
            Advance();break;
        }
        if(Stage==58)
        {
            Require(InPicture&&!Allowed&&!Drawn,TEXT("a narrow blocker on the physical ray hides the body during pullback"));
            Require(!VisibleImpact,TEXT("no clothing feedback through the blocker"));
            TakeFrame(TEXT("motion-blocked-edge"));Advance();break;
        }
        if(Stage==59)
        {
            Other->SetActorLocation(Here+FVector(220,220*1.36*KitOrigin.Y+31,95),false,nullptr,ETeleportType::TeleportPhysics);
            Advance();break;
        }
        Require(Frac>1.04&&!Allowed&&!Drawn,TEXT("open area outside the first-person view does not expose an opponent"));
        Require(!VisibleImpact,TEXT("no clothing feedback beyond the physical view in pullback"));
        Inject(EKeys::E,false);Subtest=0;Advance();break;
    }
    case 61:
    case 62:
    {
        // Inspect the world mesh, its three LODs and the actual follower
        // components, with the normal player camera on the same lane.
        auto& Peer=S.Runners[1];
        auto* Subject=Peer.Body.Get();
        auto* AI=Peer.Pilot.Get();
        if(!Subject||!AI){Check(false,TEXT("observer has a live subject"));return;}
        const int MovingKit=Subtest>=10?(Subtest-10)/3+1:0;
        const int Glance=MovingKit?(Subtest-10)%3:-1;
        const int Ear=MovingKit?MovingKit:Subtest==3||Subtest==5?1:Subtest==4||Subtest==6?2:Subtest==7?3:0;
        const int Hat=MovingKit?(MovingKit==3?3:0):Subtest>=5&&Subtest<=7?Subtest-4:0;
        const int Shield=MovingKit>=2?MovingKit:Subtest==7?3:0;
        const int Lod=Subtest>=8&&Subtest<=9?Subtest-7:0;
        auto* ViewMesh=Subject->GetMesh();
        if(Stage==61)
        {
            const FVector Anchor=Ground+FVector(-184,0,0);
            Stand(Anchor);
            AI->StopRace();
            const FRotator Turn(0,Subtest==1||Subtest==3?135:Subtest==2||Subtest==4?94:180,0);
            Subject->SetActorLocationAndRotation(Anchor+FVector(101,0,95),Turn,false,nullptr,ETeleportType::TeleportPhysics);
            auto* Motion=Subject->GetCharacterMovement();
            Motion->StopMovementImmediately();
            Motion->SetMovementMode(MOVE_Walking);
            Motion->bForceNextFloorCheck=true;
            AI->SetControlRotation(Turn);Subject->bClose=false;
            Subject->bFreeLook=MovingKit!=0;
            Subject->FreePitch=Glance==0?-45:0;
            Subject->FreeYaw=Glance==1?-58:Glance==2?58:0;
            Subject->Modifiers(false,false,0,0,false);
            Peer.Worn.Rank[Helmet]=Hat;Peer.Worn.Rank[Headset]=Ear;Peer.Worn.Rank[Mask]=Shield;
            Subject->DressOutfit(Peer.Worn,false,Peer.OtherMagazine);
            ViewMesh->SetForcedLOD(Lod+1);
            Advance();break;
        }
        if(Elapsed<.82f||(ViewMesh->GetMorphTarget(TEXT("Blink"))>.08f&&Elapsed<1.2f))return;
        const auto Follower=[&](int Slot,int Rank)
        {
            auto* Layer=Subject->Wearables.IsValidIndex(Slot)?Subject->Wearables[Slot].Get():nullptr;
            if(!Rank)return !Layer;
            const auto Key=FString::Printf(TEXT("SK_%s%d"),Slot==Helmet?TEXT("Helmet"):Slot==Headset?TEXT("EarSet"):TEXT("Mask"),Rank);
            return Layer&&Layer->IsVisible()&&Layer->LeaderPoseComponent.Get()==ViewMesh&&
                Layer->GetSocketTransform(TEXT("Head")).Equals(ViewMesh->GetSocketTransform(TEXT("Head")),.01f)&&
                Layer->GetSkeletalMeshAsset()&&Layer->GetSkeletalMeshAsset()->GetName()==Key;
        };
        if(!Check(Subject->WornCode==Peer.Worn.Appearance()&&ViewMesh->GetPredictedLODLevel()==Lod&&
            ViewMesh->GetSkeletalMeshAsset()&&ViewMesh->GetSkeletalMeshAsset()->GetFName()==TEXT("SK_PatrolBase")&&
            Follower(Helmet,Hat)&&Follower(Headset,Ear)&&Follower(Mask,Shield),FString::Printf(
            TEXT("observer head %d hat %d ear %d mask %d actual LOD %d"),Subtest,Hat,Ear,Shield,ViewMesh->GetPredictedLODLevel())))return;
        if(Subtest==0||Subtest==8||Subtest==9)
        {
            const auto* Body=ViewMesh->GetSkeletalMeshAsset();
            for(const TCHAR* Key:{TEXT("Blink"),TEXT("Glance"),TEXT("Strain"),TEXT("Grip_L"),TEXT("Grip_R"),TEXT("Cup_L"),TEXT("Cup_R"),
                TEXT("Gather_L"),TEXT("Gather_R"),TEXT("ThumbPress_L"),TEXT("ThumbPress_R"),TEXT("Cradle_L"),TEXT("Cradle_R"),
                TEXT("Enclose_L"),TEXT("Enclose_R"),TEXT("Hook_L"),TEXT("Hook_R"),TEXT("Clasp_L"),TEXT("Clasp_R"),
                TEXT("Wield_L"),TEXT("Wield_R"),TEXT("IndexOut_L"),TEXT("IndexOut_R"),TEXT("IndexArc_L"),TEXT("IndexArc_R")})
            {
                const auto* Target=Body->FindMorphTarget(FName(Key));
                if(!Check(Target&&Target->HasDataForLOD(Lod),
                    FString::Printf(TEXT("observer %s actually deforms LOD %d"),Key,Lod)))return;
            }
        }
        TakeFrame(FString::Printf(TEXT("motion-face-%02d"),Subtest));
        if(++Subtest<19){Advance(61);break;}
        Subject->bFreeLook=false;Subject->FreePitch=Subject->FreeYaw=0;
        ViewMesh->SetForcedLOD(0);Advance(63);break;
    }
    case 63: case 64: case 65: case 66: case 67: case 68: case 69: case 70: case 71:
    {
        // A live controller looks over a real half-wall. Input, line of sight
        // and the visible pose must agree even on the frame stance changes.
        auto& Peer=S.Runners[1];
        auto* Subject=Peer.Body.Get();
        auto* AI=Peer.Pilot.Get();
        if(!Subject||!AI){Check(false,TEXT("active rival on the sight line"));return;}
        const FVector Slot=Ground+FVector(-740,-550,0);
        const FVector Barrier=Slot-FVector(100,0,0);
        const FVector Eye=RidgeRace::Eyes(*Subject);
        const auto& Posture=Subject->Pose;
        const auto Ready=[&](){return AI->HasContact()&&Subject->bClose&&Posture.Focus>.6f;};
        const auto Detail=[&](){return FString::Printf(TEXT("eye %.1f head %.1f sees %d raised %d focus %.2f task %d busy %d"),
            Eye.Z-Ground.Z,Subject->FieldEye().Z-Ground.Z,int(AI->HasContact()),int(Subject->bClose),
            Posture.Focus,int(Peer.Activity),int(AI->bHandsBusy));};
        switch(Stage)
        {
        case 63:
        {
            Stand(Slot-FVector(410,0,0));
            AI->StopRace();AI->Watch();
            AI->SightRadius=850;AI->ReactionSeconds=.48f;AI->HalfViewDegrees=65;
            const FRotator Turn(0,180,0);
            Subject->SetActorLocationAndRotation(Slot+FVector(0,0,95),Turn,false,nullptr,ETeleportType::TeleportPhysics);
            auto* Motion=Subject->GetCharacterMovement();
            Motion->StopMovementImmediately();Motion->SetMovementMode(MOVE_Walking);Motion->bForceNextFloorCheck=true;
            AI->SetControlRotation(Turn);
            Subject->SetPosture(ERidgeStance::Low,false);
            Slab(Barrier+FVector(0,0,66),{12,260,132},0);
            Advance();break;
        }
        case 64:
        {
            if(Elapsed<.72f)return;
            FVector Spot;
            if(!Check(Eye.Equals(Subject->FieldEye(),.01)&&Eye.Z<Ground.Z+130&&
                !RidgeRace::Visible(*Subject,*Ch,Eye,AI->GetControlRotation().Vector(),.4,850,Spot),
                TEXT("low eye cannot see through half-wall ")+Detail()))return;
            AI->SetActorTickEnabled(true);Advance();break;
        }
        case 65:
            if(Elapsed<.21f)return;
            if(!Check(!AI->HasContact()&&!Subject->bClose,TEXT("no target in cover ")+Detail()))return;
            Subject->SetPosture(ERidgeStance::Standing,false);
            if(!Check(RidgeRace::Eyes(*Subject).Equals(Subject->FieldEye(),.01)&&RidgeRace::Eyes(*Subject).Z<Ground.Z+130,
                TEXT("stance request cannot jump eye past cover ")+Detail()))return;
            Advance();break;
        case 66:
            if(Eye.Z<Ground.Z+130&&AI->HasContact()){Check(false,TEXT("premature contact ")+Detail());return;}
            if(Elapsed<.18f&&Subject->bClose){Check(false,TEXT("no instant aiming on appearance"));return;}
            if(Elapsed<1.22f)return;
            if(!Check(Ready()&&Eye.Equals(Subject->FieldEye(),.01),TEXT("acquire and shoulder ")+Detail()))return;
            TakeFrame(TEXT("motion-rival-sight"));Advance();break;
        case 67:
            Peer.Condition.Sim.S.Dazzle=.95f;Advance();break;
        case 68:
            if(Elapsed<.34f)return;
            if(!Check(!AI->HasContact()&&!Subject->bClose&&Posture.Focus<.28f,TEXT("flash breaks aim ")+Detail()))return;
            Peer.Condition.Sim.S.Dazzle=0;Advance();break;
        case 69:
            if(Elapsed<1.14f)return;
            if(!Check(Ready(),TEXT("reacquire after glare ")+Detail()))return;
            Peer.Charge=0;Advance();break;
        case 70:
            if(Elapsed<.31f)return;
            if(!Check((Peer.Activity==EFogActivity::Charge||Peer.Activity==EFogActivity::PackRounds)&&
                !Subject->bClose&&AI->bHandsBusy&&Posture.Focus<.33f,TEXT("lower to change magazine ")+Detail()))return;
            Slab(Barrier+FVector(0,0,116),{12,260,232},0);
            Advance();break;
        case 71:
            if(Elapsed<.72f)return;
            if(!Check(!AI->HasContact()&&!Subject->bClose,TEXT("solid cover clears sight ")+Detail()))return;
            AI->StopRace();
            Stand(Ground+FVector(-1640,492,0));
            if(W.ReadyMag()<0&&!Check(W.Worn.PutPocket(RifleFull),TEXT("test spare fits a real pocket")))return;
            Advance(110);break;
        }
        break;
    }
    case 110:
        if(Elapsed<.5f)return;
        Tap(EKeys::CapsLock);Inject(EKeys::W,true);Advance();break;
    case 111:
        if(Elapsed<1.f)return;
        if(!Check(Ch->Sprinting()&&Velocity.X>400&&W.ReadyMag()>=0&&W.Charge==27,
            TEXT("run with a spare and a partially fired magazine")))return;
        ClockProbe=S.Sent;
        Tap(EKeys::J);Tap(EKeys::R);Advance();break;
    case 112:
        if(Elapsed<.25f)return;
        if(!Check(W.Activity==EFogActivity::Charge&&Ch->Sprinting()&&S.Sent==ClockProbe&&!bLiveTrigger,
            TEXT("real sprint input rejects a shot but begins the reload without stopping")))return;
        Inject(EKeys::W,false);Advance();break;
    case 113:
        if(Elapsed<3.9f)return;
        if(!Check(W.Activity==EFogActivity::None&&W.Charge>0&&W.Worn.Assigned(Rifle(0,27))==1&&S.Sent==ClockProbe,
            TEXT("the reload finishes with the old 27-round magazine returned exactly once")))return;
        EndBench();break;
    }
}
#endif
