#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeArticulation.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "RidgeSession.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

#if !UE_BUILD_SHIPPING
#if WITH_EDITOR
#include "BoneWeights.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/MorphTarget.h"
#include "Rendering/SkinWeightVertexBuffer.h"

// GetCPUSkinnedVertices refreshes the animation proxy. While packing
// that can sample the next stroke with the prop still on the previous
// one. Read the evaluated matrices and active leather shapes in place.
bool RidgeArticulation::ReadSurface(USkeletalMeshComponent* Body,TArray<FVector3f>& Points)
{
    const auto* Model=Body?Body->GetSkeletalMeshAsset():nullptr;
    const auto* Mesh=Model?Model->GetResourceForRendering():nullptr;
    if(!Mesh||Mesh->LODRenderData.IsEmpty())return false;
    const auto& Lod=Mesh->LODRenderData[0];
    const auto* Weights=Body->GetSkinWeightBuffer(0);
    if(!Weights||!Weights->GetNeedsCPUAccess()||!Lod.StaticVertexBuffers.PositionVertexBuffer.GetAllowCPUAccess())return false;
    TArray<FMatrix44f> Transforms;
    Body->GetCurrentRefToLocalMatrices(Transforms,0);
    if(Transforms.IsEmpty())return false;
    USkinnedMeshComponent::ComputeSkinnedPositions(Body,Points,Transforms,Lod,*Weights);
    if(Points.Num()!=int(Lod.GetNumVertices()))return false;
    for(const auto& Target:Body->ActiveMorphTargets)
    {
        if(!Target.Key||!Body->MorphTargetWeights.IsValidIndex(Target.Value)||!Target.Key->HasDataForLOD(0))return false;
        const float Amount=Body->MorphTargetWeights[Target.Value];
        if(FMath::Abs(Amount)<.0001f)continue;
        for(const auto& D:Target.Key->GetMorphTargetDeltas(0))
        {
            const int J=int(D.SourceIdx);
            if(!Points.IsValidIndex(J))return false;
            int Section=INDEX_NONE,Offset=INDEX_NONE;
            Lod.GetSectionFromVertexIndex(J,Section,Offset);
            if(!Lod.RenderSections.IsValidIndex(Section))return false;
            const auto& Map=Lod.RenderSections[Section].BoneMap;
            for(uint32 I=0;I<Weights->GetMaxBoneInfluences();++I)
            {
                const float W=Weights->GetBoneWeight(J,I)*UE::AnimationCore::InvMaxRawBoneWeightFloat;
                if(W==0.f)continue;
                const int Bone=Weights->GetBoneIndex(J,I);
                if(!Map.IsValidIndex(Bone)||!Transforms.IsValidIndex(Map[Bone]))return false;
                Points[J]+=FVector3f(Transforms[Map[Bone]].TransformVector(D.PositionDelta))*(Amount*W);
            }
        }
    }
    return true;
}

// Independent of the contact solver. Include the actual tread, sides of the
// last and boot shaft, also when a planted boot rolls away from the centreline.
bool RidgeArticulation::BootHeights(USkeletalMeshComponent* Mesh,const FPlane& Floor,double& Left,double& Right,double* Knees,double* ToeTread)
{
    const auto* Asset=Mesh?Mesh->GetSkeletalMeshAsset():nullptr;
    const auto* Render=Asset?Asset->GetResourceForRendering():nullptr;
    if(!Render||!Render->LODRenderData.Num())return false;
    const auto& Data=Render->LODRenderData[0];
    const auto* Weights=Mesh->GetSkinWeightBuffer(0);
    const auto& Positions=Data.StaticVertexBuffers.PositionVertexBuffer;
    if(!Weights||!Weights->GetNeedsCPUAccess()||!Positions.GetAllowCPUAccess())return false;
    TArray<FMatrix44f> Matrices;
    TArray<FVector3f> Skin;
    Mesh->GetCurrentRefToLocalMatrices(Matrices,0);
    if(Matrices.IsEmpty())return false;
    USkinnedMeshComponent::ComputeSkinnedPositions(Mesh,Skin,Matrices,Data,*Weights);
    const auto& Transform=Mesh->GetComponentTransform();
    double Limits[2]={1.e6,1.e6};
    if(Knees)Knees[0]=Knees[1]=1.e6;
    if(ToeTread)ToeTread[0]=ToeTread[1]=1.e6;
    for(int J=0;J<Skin.Num();++J)
    {
        const auto Bind=Positions.VertexPosition(J);
        const bool Pad=Knees&&Bind.Z>46.f&&Bind.Z<61.f;
        if(!Pad&&Bind.Z>18.f)continue;
        const int Side=Bind.Y>0.f?1:0;
        const double Distance=Floor.PlaneDot(Transform.TransformPosition(FVector(Skin[J])));
        auto& Height=(Pad?Knees:Limits)[Side];
        Height=FMath::Min(Height,Distance);
        // Probe the entire real toe tread beyond the ball, including both
        // corners and their partial bend weights. A rectangular projection
        // at x=19 sits outside the rounded 06 toe when the ankle turns over.
        if(ToeTread&&Bind.X>=13.f&&Bind.Z<4.f)
            ToeTread[Side]=FMath::Min(ToeTread[Side],Distance);
    }
    if(ToeTread&&(ToeTread[0]>=1.e6||ToeTread[1]>=1.e6))return false;
    if(Limits[0]>=1.e6||Limits[1]>=1.e6)return false;
    Left=Limits[0];Right=Limits[1];return true;
}
#endif
// A review camera observes the actual post-animation sockets. It never affects movement axes.
void ARidgeController::StrideBench()
{
    auto* Ch=Runner();
    auto* Body=Ch->GetMesh();
    if(!Body||!Ch->BodyAsset)return;
    const auto Feet=Ch->FootPoint();
    const auto Vel=Ch->GetVelocity();
    const bool Draw=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const bool Review=FParse::Param(FCommandLine::Get(),TEXT("RidgeGaitView"));
    const bool WalkView=Review&&FParse::Param(FCommandLine::Get(),TEXT("RidgeWalkView"));
    const bool Grid=WalkView&&FParse::Param(FCommandLine::Get(),TEXT("RidgeStepGrid"));
    const bool Wide=Review&&FParse::Param(FCommandLine::Get(),TEXT("RidgeFullStride"));
    const bool Cross=Review&&FParse::Param(FCommandLine::Get(),TEXT("RidgeCrossStride"));
    const bool Boots=Cross&&FParse::Param(FCommandLine::Get(),TEXT("RidgeBootView"));
    auto* M=Ch->GetCharacterMovement();
    if(Stage==0)
    {
        if(Elapsed<.62f)return;
        Ch->SetActorLocation(WalkView?FVector(-1250,0,92):FVector(-1160,986,92),false,nullptr,ETeleportType::TeleportPhysics);
        M->StopMovementImmediately();Ch->ResetCamera();SetControlRotation(FRotator::ZeroRotator);
        bAutoManageActiveCameraTarget=false;
        auto* Observe=GetWorld()->SpawnActor<ACameraActor>();
        Observe->GetCameraComponent()->SetFieldOfView(WalkView?72.f:Wide||Cross?89.f:Review?79.f:66.f);
        Observe->GetCameraComponent()->bConstrainAspectRatio=false;
        if(auto* Hud=GetHUD())Hud->bShowHUD=false;
        SetViewTarget(Observe);
        StrideData=TEXT("t,stage,x,y,z,speed,yaw,phase,stance,sprinting,air,action");
        for(auto Key:{TEXT("Pelvis"),TEXT("Spine"),TEXT("Chest"),TEXT("Head"),TEXT("Thigh_L"),TEXT("Shin_L"),TEXT("Foot_L"),TEXT("Thigh_R"),TEXT("Shin_R"),TEXT("Foot_R"),
            TEXT("Arm_L"),TEXT("Forearm_L"),TEXT("Hand_L"),TEXT("Arm_R"),TEXT("Forearm_R"),TEXT("Hand_R"),TEXT("Tail_03")})
        {
            if(Body->GetBoneIndex(Key)<0){Require(false,FString(TEXT("Expected bone "))+Key);EndBench();return;}
            for(auto Axis:{TEXT("_x"),TEXT("_y"),TEXT("_z")})StrideData+=FString(TEXT(","))+Key+Axis;
        }
        if(Review)
        {
            const auto* Mesh=Body->GetSkeletalMeshAsset();
            const auto& Ref=Mesh->GetRefSkeleton();
            if(!RidgeArticulation::HasPatrolJoints(Ref)){Require(false,TEXT("missing patrol joints"));EndBench();return;}
            const auto* Render=Mesh->GetResourceForRendering();
            if(!Render||Render->LODRenderData.Num()!=3){Require(false,TEXT("missing patrol body detail levels"));EndBench();return;}
            for(int L=0;L<3;++L)
            {
                const auto& LOD=Render->LODRenderData[L];
                int Count=0;
                for(int J=0;J<Ref.GetNum();++J)
                {
                    const auto Name=Ref.GetBoneName(J).ToString();
                    if(!Name.StartsWith(TEXT("Ball_"))&&!Name.Contains(TEXT("Twist_"))&&
                        !Name.StartsWith(TEXT("Patella_"))&&
                        !Name.StartsWith(TEXT("Thumb_"))&&!Name.StartsWith(TEXT("Index_"))&&
                        !Name.StartsWith(TEXT("Middle_"))&&!Name.StartsWith(TEXT("Ring_"))&&!Name.StartsWith(TEXT("Little_")))continue;
                    if(LOD.RenderSections.ContainsByPredicate([J](const auto& S){return S.BoneMap.Contains(J);}))++Count;
                }
                Require(Count==38,FString::Printf(TEXT("LOD %d maps %d of 38 articulated joints into the skin"),L,Count));
            }
            StrideData+=TEXT(",rollL,rollR,heelL,heelR,ballL,ballR,toeL,toeR,bendL,bendR,indexL,indexR,pinkyL,pinkyR,wristL,wristR,cuffL,cuffR,outerL,outerR,meshL,meshR,kneeL,kneeR,virtualTipL,virtualTipR");
        }
        if(WalkView)StrideData+=TEXT(",plantL,plantR,ankleL,ankleR");
        if(Grid)StrideData+=TEXT(",kg,slope,load,forward,right,pivot,soleLx,soleLy,soleRx,soleRy,yawL,yawR,eye");
        StrideData+=TEXT("\n");
        Advance();return;
    }
    FVector Look=Feet+FVector(0,0,94);
    if(Cross)
    {
        Look.Z-=Ch->Pose.Crouch*20+Ch->Pose.Prone*29;
        Look.X-=Ch->Pose.Prone*35.;
        if(Boots)Look=Feet+FVector(-7.-95.*Ch->Pose.Prone,0.,19.);
    }
    const auto Cam=GetViewTarget();
    if(Cam&&Cam!=Ch)
    {
        const auto Here=Look+(WalkView?(Stage<=2?FVector(400,0,52):Stage==3?FVector(0,400,52):Stage==4?FVector(-400,0,52):FVector(-300,265,52)):
            Boots?FVector(-76,-46,49):Cross?(Stage<4?FVector(215,13,1):Stage<6?FVector(30,-202,1):FVector(39,-216,43)):
            Wide?(Stage<3?FVector(0,202,-2):Stage<4?FVector(180,101,1):FVector(-161,132,1)):
            Review?(Stage<3?FVector(28,188,3):Stage<4?FVector(122,147,6):FVector(-79,172,6)):
            Stage<3?FVector(276,187,18):Stage<5?FVector(-276,187,18):Stage<12?FVector(95,-356,26):FVector(-111,-320,39));
        Cam->SetActorLocationAndRotation(Here,(Look-Here).Rotation());
    }
    StrideData+=FString::Printf(TEXT("%.5f,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.6f,%d,%d,%d,%d"),
        Overall,Stage,Feet.X,Feet.Y,Feet.Z,Vel.Size2D(),Ch->GetActorRotation().Yaw,Ch->Pose.Phase,int32(Ch->Stance),Ch->Sprinting(),M->IsFalling(),int32(Ch->Transit.Kind));
    for(auto Key:{TEXT("Pelvis"),TEXT("Spine"),TEXT("Chest"),TEXT("Head"),TEXT("Thigh_L"),TEXT("Shin_L"),TEXT("Foot_L"),TEXT("Thigh_R"),TEXT("Shin_R"),TEXT("Foot_R"),
        TEXT("Arm_L"),TEXT("Forearm_L"),TEXT("Hand_L"),TEXT("Arm_R"),TEXT("Forearm_R"),TEXT("Hand_R"),TEXT("Tail_03")})
    {
        const FVector Point=Body->GetSocketLocation(FName(Key));
        StrideData+=FString::Printf(TEXT(",%.4f,%.4f,%.4f"),Point.X,Point.Y,Point.Z);
    }
    if(Review)
    {
        double Contact[26]{};
        FVector Sole[2];
        double Heading[2]{};
        Contact[20]=Contact[21]=Contact[22]=Contact[23]=100.;
#if WITH_EDITOR
        const auto& Floor=M->CurrentFloor;
        const FPlane Ground=Grid&&Floor.IsWalkableFloor()?FPlane(Floor.HitResult.ImpactPoint,Floor.HitResult.ImpactNormal):FPlane(Feet,FVector::UpVector);
        if(!RidgeArticulation::BootHeights(Body,Ground,Contact[20],Contact[21],Contact+22,Contact+6))
        {
            Require(false,TEXT("editor LOD0 foot samples unavailable"));EndBench();return;
        }
#endif
        for(int I=0;I<2;++I)
        {
            const FName Name(I?TEXT("Foot_R"):TEXT("Foot_L"));
            const auto Actual=Body->GetSocketTransform(Name);
            const auto Frame=Body->GetBoneTransform(Body->GetBoneIndex(Name),FTransform::Identity);
            const auto& Ref=Body->GetSkeletalMeshAsset()->GetRefSkeleton();
            auto Bind=Ref.GetRefBonePose()[Body->GetBoneIndex(Name)];
            for(int J=Ref.GetParentIndex(Body->GetBoneIndex(Name));J>=0;J=Ref.GetParentIndex(J))Bind*=Ref.GetRefBonePose()[J];
            const auto Axis=(Frame.GetRotation()*Bind.GetRotation().Inverse()).GetForwardVector();
            Contact[I]=Axis.Rotation().Pitch;
            const auto Shin=Body->GetSocketLocation(I?TEXT("Shin_R"):TEXT("Shin_L"));
            const FQuat Shoe=Actual.GetRotation()*Bind.GetRotation().Inverse();
            if(Grid)
            {
                Sole[I]=Actual.TransformPosition(Bind.InverseTransformPosition(FVector(0.,Bind.GetLocation().Y,0.)));
                Heading[I]=Shoe.GetForwardVector().Rotation().Yaw;
            }
            Contact[I+16]=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
                (Shin-Actual.GetLocation()).GetSafeNormal()|Shoe.GetUpVector(),-1.,1.)));
            Contact[I+18]=(I?1.:-1.)*Axis.Y;
            const auto Skin=[&](double X){return Actual.TransformPosition(Bind.InverseTransformPosition(FVector(X,Bind.GetLocation().Y,0))).Z-Feet.Z;};
            Contact[I+2]=Skin(-6.);Contact[I+4]=Skin(12.);
            const FName Ball(I?TEXT("Ball_R"):TEXT("Ball_L"));
            auto Angle=[&](FName Joint)
            {
                const int B=Body->GetBoneIndex(Joint);
                const auto Relative=Body->GetBoneTransform(B,FTransform::Identity).GetRelativeTransform(
                    Body->GetBoneTransform(Ref.GetParentIndex(B),FTransform::Identity));
                return FMath::RadiansToDegrees(Relative.GetRotation().AngularDistance(Ref.GetRefBonePose()[B].GetRotation()));
            };
            Contact[I+8]=Angle(Ball);
            Contact[I+10]=Angle(I?TEXT("Index_02_R"):TEXT("Index_02_L"));
            Contact[I+12]=Angle(I?TEXT("Little_02_R"):TEXT("Little_02_L"));
            Contact[I+14]=Angle(I?TEXT("LowerTwist_R"):TEXT("LowerTwist_L"));
            {
                auto Base=Ref.GetRefBonePose()[Body->GetBoneIndex(Ball)]*Bind;
                Contact[I+24]=Body->GetSocketTransform(Ball).TransformPosition(Base.InverseTransformPosition(FVector(19.,Bind.GetLocation().Y,0))).Z-Feet.Z;
#if !WITH_EDITOR
                Contact[I+6]=Contact[I+24];
#endif
            }
        }
        for(double V:Contact)StrideData+=FString::Printf(TEXT(",%.4f"),V);
        if(WalkView)
        {
            if(FMath::Abs(FRotator::NormalizeAxis(Ch->GetActorRotation().Yaw-Ch->PrevYaw))>.01||
                !Feet.Equals(Ch->PrevFeet,.01))
            {
                Require(false,TEXT("walk sample root no longer matches the evaluated pose"));EndBench();return;
            }
            for(const auto& Boot:Ch->Contact)StrideData+=Boot.bPlanted?TEXT(",1"):TEXT(",0");
            for(int I=0;I<2;++I)
            {
                const FVector Foot=Body->GetSocketLocation(I?TEXT("Foot_R"):TEXT("Foot_L"));
                StrideData+=FString::Printf(TEXT(",%.4f"),FVector::Dist2D(Foot,Ch->Contact[I].World));
            }
        }
        if(Grid)
            StrideData+=FString::Printf(TEXT(",%.3f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.3f,%.3f,%.3f"),
                Ch->Pack()?Ch->Pack()->Kg():-1.f,M->CurrentFloor.HitResult.ImpactNormal.X,
                Ch->Pose.GearLoad,Ch->Pose.Forward,Ch->Pose.Right,Ch->Pose.Pivot,
                Sole[0].X,Sole[0].Y,Sole[1].X,Sole[1].Y,Heading[0],Heading[1],Ch->FieldEye().Z);
    }
    StrideData+=TEXT("\n");
    auto Shot=[&](int When,int Index,float At)
    {
        if(Stage!=When||Elapsed<At||Subtest>=Index)return;
        Subtest=Index;
        if(Draw)TakeFrame(FString::Printf(TEXT("motion-%02d"),Index));
    };
    if(!Review)
    {
        Shot(1,1,.3f);Shot(2,2,.51f);Shot(2,3,1.32f);Shot(2,4,1.41f);
        Shot(3,5,.8f);Shot(3,6,.88f);Shot(3,7,.96f);Shot(3,8,1.04f);
        Shot(4,9,.34f);Shot(5,10,.34f);Shot(7,11,.4f);Shot(8,12,.4f);
        Shot(10,13,.31f);Shot(10,14,.84f);Shot(12,15,.47f);
        Shot(12,16,.81f);Shot(12,17,1.11f);Shot(12,18,1.40f);
    }
    auto Down=[&](FKey Key){Inject(Key,true);};
    auto Up=[&](FKey Key){Inject(Key,false);};
    auto Tap=[&](FKey Key){Down(Key);Up(Key);};
#include "RidgeStepGrid.inl"
    if(WalkView&&Stage<50)
    {
        // Keep the observer world-aligned so a turn cannot be masked by orbiting the camera.
        const int32 Sample=FMath::FloorToInt(Elapsed*12.f);
        if(Draw&&Sample>Subtest)
        {
            TakeFrame(FString::Printf(TEXT("walk-%d-%02d"),Stage,Sample));
            Subtest=Sample;
        }
        if(Stage==1&&Elapsed>=.5f){Down(EKeys::LeftControl);Down(EKeys::W);Subtest=0;Advance();}
        else if(Stage>=2&&Stage<=4&&Elapsed>=1.6f)
        {
            Require(Ch->bWalk&&FMath::Abs(Vel.X-150.)<4.&&M->IsMovingOnGround(),TEXT("walking at ground speed in observer view"));
            Subtest=0;Advance();
        }
        else if(Stage==5)
        {
            const float Angle=-68.f*FMath::Sin(2.f*PI*FMath::Min(1.f,Elapsed/4.f));
            SetControlRotation(FRotator(0.f,Angle,0.f));
            if(Elapsed>=4.f)
            {
                Require(Ch->bWalk&&Vel.Size2D()>125.&&M->IsMovingOnGround(),TEXT("walking out of both bends"));
                Up(EKeys::W);Up(EKeys::LeftControl);Subtest=0;Advance();
            }
        }
        else if(Stage==6&&Elapsed>=.95f)
        {
            Require(Vel.Size2D()<1&&M->IsMovingOnGround(),TEXT("standing after a curved walk"));
            Advance(50);
        }
        return;
    }
    if(Cross&&Stage<50)
    {
        if(Draw)TakeFrame(FString::Printf(TEXT("cross-%04d"),Subtest++));
        switch(Stage)
        {
        case 1:if(Elapsed>=.65f){Down(EKeys::LeftControl);Down(EKeys::A);Advance();}break;
        case 2:if(Elapsed>=1.37f)
        {
            Require(Vel.Y<-85,TEXT("left stride at walking speed"));
            Up(EKeys::A);Down(EKeys::D);Advance();
        }break;
        case 3:if(Elapsed>=1.52f)
        {
            Require(Vel.Y>85,TEXT("reversed lateral footing"));
            Up(EKeys::D);Down(EKeys::S);Advance();
        }break;
        case 4:if(Elapsed>=1.19f)
        {
            Require(Vel.X<-85,TEXT("back pedal"));
            Up(EKeys::S);Up(EKeys::LeftControl);Tap(EKeys::LeftShift);Down(EKeys::W);Advance();
        }break;
        case 5:if(Elapsed>=1.53f)
        {
            Require(Vel.X>85&&Ch->Stance==ERidgeStance::Low,TEXT("step forward in low stance"));
            Up(EKeys::W);Tap(EKeys::Z);Advance();
        }break;
        case 6:if(Elapsed>=1.03f)
        {
            Require(Ch->Pose.Prone>.98f,TEXT("descend from crouch"));
            Down(EKeys::W);Advance();
        }break;
        case 7:if(Elapsed>=1.42f)
        {
            Require(Vel.X>30&&Ch->Stance==ERidgeStance::Prone,TEXT("prone locomotion"));
            Up(EKeys::W);Tap(EKeys::LeftShift);Advance();
        }break;
        case 8:if(Elapsed>=1.05f)
        {
            Require(Ch->Stance==ERidgeStance::Low,TEXT("rise to low stance"));
            Tap(EKeys::LeftShift);Advance();
        }break;
        case 9:if(Elapsed>=.86f)
        {
            Require(Ch->Stance==ERidgeStance::Standing&&Vel.Size2D()<1,TEXT("return to planted standing"));
            Advance(50);
        }break;
        default:break;
        }
        return;
    }
    if(Review&&Stage<50)
    {
        if(Draw)TakeFrame(FString::Printf(TEXT("gait-%04d"),Subtest++));
        switch(Stage)
        {
        case 1:if(Elapsed>=.47f){Down(EKeys::LeftControl);Down(EKeys::W);Advance();}break;
        case 2:if(Elapsed>=2.62f)
        {
            Require(Ch->bWalk&&FMath::Abs(Vel.X-150.)<4.,TEXT("walk review at control speed"));
            Up(EKeys::LeftControl);Advance();
        }break;
        case 3:if(Elapsed>=1.75f)
        {
            Require(FMath::Abs(Vel.X-300.)<6.,TEXT("jog review at standard speed"));
            Tap(EKeys::CapsLock);Advance();
        }break;
        case 4:if(Elapsed>=1.36f)
        {
            Require(Ch->Sprinting()&&Vel.X>535,TEXT("sprint review at full speed"));
            Up(EKeys::W);Tap(EKeys::CapsLock);Advance();
        }break;
        case 5:if(Elapsed>=1.05f)
        {
            Require(Vel.Size2D()<1&&M->IsMovingOnGround(),TEXT("review reaches planted idle"));
            Advance(50);
        }break;
        default:break;
        }
        return;
    }
    if(Stage>=20&&Stage<50)
    {
        const int Trial=(Stage-20)/3;
        switch((Stage-20)%3)
        {
            case 0:
                if(Elapsed<.45f)break;
                Ch->SetActorLocation(FVector(-1130,986,92),false,nullptr,ETeleportType::TeleportPhysics);
                M->StopMovementImmediately();Ch->ResetCamera();SetControlRotation(FRotator::ZeroRotator);
                Down(EKeys::W);if(Trial<7)Tap(EKeys::CapsLock);Advance();break;
            case 1:
                if(Elapsed>1.18f+.071f*Trial)
                {
                    Up(EKeys::W);if(Trial<7)Tap(EKeys::CapsLock);Advance();
                }
                break;
            case 2:
                if(Elapsed>.9f)
                {
                    Require(Vel.Size2D()<1&&M->IsMovingOnGround()&&Feet.X>-830,FString::Printf(TEXT("staggered stop %d"),Trial));
                    Advance();
                }
                break;
        }
        return;
    }
    switch(Stage)
    {
        case 1:if(Elapsed>.51f){Down(EKeys::W);Advance();}break;
        case 2:if(Elapsed>2.12f)
        {
            Require(Vel.X>294&&Vel.X<306,TEXT("normal running speed from rest"));
            Tap(EKeys::CapsLock);Advance();
        }break;
        case 3:if(Elapsed>1.82f)
        {
            Require(Vel.X>535&&Ch->Sprinting(),TEXT("sprint remains distinct"));
            Up(EKeys::W);Tap(EKeys::CapsLock);Advance();
        }break;
        case 4:if(Elapsed>.95f)
        {
            Require(Vel.Size2D()<1,TEXT("braked to standing"));
            ProbeOrigin=Feet;Advance();
        }break;
        case 5:
            SetControlRotation(FRotator(0,118*FMath::SmoothStep(0.f,.79f,Elapsed),0));
            if(Elapsed>.87f)Advance();
            break;
        case 6:if(Elapsed>.63f)
        {
            Require(FVector::Dist2D(Feet,ProbeOrigin)<1,TEXT("pivot does not drag collision root"));
            Down(EKeys::LeftAlt);Down(EKeys::D);Down(EKeys::E);Advance();
        }break;
        case 7:if(Elapsed>.62f){Tap(EKeys::LeftShift);Advance();}break;
        case 8:if(Elapsed>.56f)
        {
            Require(Ch->Stance==ERidgeStance::Low&&Ch->Reach==1&&Ch->Pose.Reach>.98f,TEXT("cross-step survives Shift"));
            Up(EKeys::E);Up(EKeys::D);Up(EKeys::LeftAlt);Tap(EKeys::LeftShift);Advance();
        }break;
        case 9:if(Elapsed>.65f)
        {
            Require(Ch->Reach==0&&FMath::Abs(Ch->Pose.Reach)<.01f,TEXT("step recovers before jumping"));
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeStops")))
            {Down(EKeys::LeftAlt);Down(EKeys::A);Advance(14);}
            else {Tap(EKeys::SpaceBar);Advance();}
        }break;
        case 14:if(Elapsed>.23f)
        {
            Require(Ch->Reach<0&&Ch->Pose.Reach<-.15f,TEXT("opposite step begins before interruption"));
            Up(EKeys::A);Up(EKeys::LeftAlt);Advance();
        }break;
        case 15:if(Elapsed>.63f)
        {
            Require(Ch->Reach==0&&Ch->Pose.Ankle[0].Y> -19,TEXT("interrupted step returns to stance"));
            Down(EKeys::LeftAlt);Down(EKeys::A);Advance();
        }break;
        case 16:if(Elapsed>.66f)
        {
            Require(Ch->Reach<0&&Ch->Pose.Ankle[0].Y< -72,TEXT("left cross-step reaches full width"));
            Up(EKeys::A);Up(EKeys::LeftAlt);Down(EKeys::W);Advance();
        }break;
        case 17:if(Elapsed>.36f){Up(EKeys::W);Advance();}break;
        case 18:if(Elapsed>.75f)
        {
            Require(Ch->Reach==0&&Vel.Size2D()<1,TEXT("moving from a wide step comes to rest"));
            Tap(EKeys::SpaceBar);Advance(10);
        }break;
        case 10:
            MaxZ=FMath::Max(MaxZ,float(Feet.Z));
            if(Elapsed>1.21f)
            {
                Require(MaxZ>54&&M->IsMovingOnGround(),TEXT("jump to grounded recovery"));
                SetControlRotation(FRotator::ZeroRotator);Tap(EKeys::F3);Advance();
            }break;
        case 11:if(Elapsed>.64f){Down(EKeys::W);Down(EKeys::SpaceBar);Advance();}break;
        case 12:
            if(Ch->Transit.IsClimb())bObserved=true;
            if(Elapsed>1.8f&&bObserved&&!Ch->Transit.IsBusy())
            {
                Up(EKeys::W);Up(EKeys::SpaceBar);Advance();
            }
            else if(Elapsed>4){Require(false,TEXT("climb sequence"));EndBench();}
            break;
        case 13:if(Elapsed>.83f)
        {
            Require((Ch->Record()->LaneBits&2)!=0,TEXT("real climb, lane 02"));
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeStops")))Advance(20);else Advance(50);
        }break;
        case 50:
        {
            FString Folder=FPaths::ProjectSavedDir()/TEXT("RidgeTests"),Group;
            if(FParse::Value(FCommandLine::Get(),TEXT("RidgeProofGroup="),Group))
            {
                for(TCHAR Letter:Group)if(!FChar::IsAlnum(Letter)&&Letter!='-'&&Letter!='_'){Require(false,TEXT("invalid proof group"));EndBench();return;}
                Folder/=Group.Left(48);
            }
            const auto File=Folder/TEXT("stride.csv");
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
            Require(FFileHelper::SaveStringToFile(StrideData,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("saved post-evaluation bone metrics"));
#if WITH_EDITOR
            if(Review)
            {
                const auto* Anim=Cast<USilverMotion>(Body->GetAnimInstance());
                Require(Anim&&Anim->ReportSolveCost(),TEXT("sampled the operator body solve after warmup"));
            }
#endif
            EndBench();break;
        }
        default:break;
    }
}
#endif
