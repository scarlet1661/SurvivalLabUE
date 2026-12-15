#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace
{
    float Ease(float A){A=FMath::Clamp(A,0.f,1.f);return A*A*(3-2*A);}
    float Change(float A,float B,float Dt,float Duration){return FMath::FInterpConstantTo(A,B,Dt,1.f/FMath::Max(.01f,Duration));}
    float Bell(float A){return FMath::Square(FMath::Sin(PI*FMath::Clamp(A,0.f,1.f)));}
    FQuat Turn(float Pitch,float Yaw=0,float Roll=0){return FRotator(Pitch,Yaw,Roll).Quaternion();}
    // The proxy owns a snapshot. Worker evaluation never dereferences a live pawn.
    struct FSilverProxy : public FAnimInstanceProxy
    {
        FRidgePose P;
        explicit FSilverProxy(UAnimInstance* A): FAnimInstanceProxy(A){}
        virtual void PreUpdate(UAnimInstance* Instance,float Dt) override
        {
            FAnimInstanceProxy::PreUpdate(Instance,Dt);
            if(auto* Owner=Cast<ARidgeCharacter>(Instance->TryGetPawnOwner()))P=Owner->Pose;
        }
        virtual bool Evaluate(FPoseContext& Output) override
        {
            Output.ResetToRefPose();
            auto& Pose=Output.Pose;
            const FBoneContainer& Bones=Pose.GetBoneContainer();
            const auto& Ref=Bones.GetReferenceSkeleton();
            if(Ref.GetNum()<29||Pose.GetNumBones()!=Ref.GetNum())return true;
            using FList=TArray<FTransform,TInlineAllocator<32>>;
            FList Rest,World;
            for(int32 I=0;I<Ref.GetNum();++I)
            {
                const auto& Local=Ref.GetRefBonePose()[I];const int32 Parent=Ref.GetParentIndex(I);
                Rest.Add(Parent<0? Local:Local*Rest[Parent]);
            }
            World=Rest;
            auto Id=[&](const TCHAR* Name){return Ref.FindBoneIndex(FName(Name));};
            const int Pelvis=Id(TEXT("Pelvis")),Spine=Id(TEXT("Spine")),Chest=Id(TEXT("Chest")),Neck=Id(TEXT("Neck")),Head=Id(TEXT("Head"));
            if(Pelvis<0||Spine<0||Chest<0||Neck<0||Head<0)return true;
            auto Base=[&](int I){return Ref.GetRefBonePose()[I]*World[Ref.GetParentIndex(I)];};
            auto Carry=[&](int I,const FQuat& Offset)
            {
                if(I<0)return;
                World[I]=Base(I);
                World[I].SetRotation((Offset*World[I].GetRotation()).GetNormalized());
            };
            auto Aim=[&](int I,int K,const FVector& From,const FVector& To)
            {
                const FVector Axis=(Rest[K].GetLocation()-Rest[I].GetLocation()).GetSafeNormal();
                const auto Delta=FQuat::FindBetweenNormals(Axis,(To-From).GetSafeNormal());
                World[I]=FTransform((Delta*Rest[I].GetRotation()).GetNormalized(),From);
            };
            // Two rigid segments, a stable pole and a reachable goal. No bone stretching.
            auto Pair=[&](int A,int B,int C,FVector To,FVector Pole,FQuat Rotation)
            {
                const FVector From=Base(A).GetLocation();
                const double Upper=(Rest[B].GetLocation()-Rest[A].GetLocation()).Size();
                const double Lower=(Rest[C].GetLocation()-Rest[B].GetLocation()).Size();
                const auto Delta=To-From;
                const auto D=Delta.GetSafeNormal();
                const double Dist=FMath::Clamp(Delta.Size(),FMath::Abs(Upper-Lower)+.15,Upper+Lower-.035);
                To=From+D*Dist;
                const double Projection=(Dist*Dist+Upper*Upper-Lower*Lower)/(2.*Dist);
                const auto Lateral=(Pole-D*(Pole|D)).GetSafeNormal();
                const auto Elbow=From+D*Projection+Lateral*FMath::Sqrt(FMath::Max(0.,Upper*Upper-Projection*Projection));
                Aim(A,B,From,Elbow);Aim(B,C,Elbow,To);
                World[C]=FTransform((Rotation*Rest[C].GetRotation()).GetNormalized(),To);
            };
            const float Cycle=P.Phase*2*PI;
            const float S=FMath::Sin(Cycle),K=FMath::Cos(Cycle);
            const float Breath=FMath::Sin(P.IdleTime*2.02f);
            const float Crouch=Ease(P.Crouch)*(1-P.Prone)*(1-P.Slide);
            const float Low=Ease(P.Prone);
            const float Step=P.Stride*(1-P.Airborne)*(1-P.Slide);
            const float Up=P.Up;
            const float Clamber=Up*Ease((P.UpAlpha-.06f)/.36f)*(1-Ease((P.UpAlpha-.62f)/.36f));
            const float Fold=Clamber*(1-Ease((P.UpHeight-15)/95.f));
            const float Over=Up*Ease((P.UpAlpha-.31f)*2.1f);
            const float Forward=P.Forward;
            const float Reach=P.Reach*(1-.51f*Low);
            const float Push=FMath::Cos(Cycle-PI*P.Support);
            const float LandingWeight=FMath::Cos(2*Cycle-2*PI*P.Support);
            const float CounterBeat=FMath::Cos(Cycle+.46f);
            const float Run=P.Run*Step*(1-Crouch)*(1-Low);
            const float Fast=P.Pace*Run;
            const float Drive=Step*4.1f+Run*2.f+Fast*2.3f;
            const float Twist=-Drive*CounterBeat*Forward+P.Pivot*.76f;
            const float Tilt=(Step*5.f+Run*5.f+Fast*7.8f+P.Impulse*8.2f)*Forward;
            const float Dip=Step*(4.7f+1.7f*LandingWeight)+Run*(1.9f+1.36f*LandingWeight)+Fast*(2.1f+.85f*LandingWeight);
            const float Roll=-Push*(3.2f*Step+Fast)+P.Right*Step*2;
            FVector Hip(-13*Crouch-11*P.Slide-40*Low-3.4*Step-2*Clamber+P.Impulse*1.4,
                Reach*29+P.Lean*3+Push*Step*(2.6f-Fast)+P.Right*Step,
                99.2f-Dip-43*Crouch-79*Low-61*P.Slide-14*P.Landing-10*P.Airborne-10*FMath::Abs(Reach)-14*Clamber-41*Fold);
            const FQuat Pelvic=Turn(-13*Crouch-75*Low+23*P.Slide-16*Clamber-12*Fold-Tilt*.18f,Twist,Roll);
            // Lower the hips if a rigid two-segment leg would otherwise shorten its step.
            // Use this rig's actual bind lengths so the boot remains on the ground.
            if(Low<.1f&&P.Airborne<.12f&&P.Slide<.1f&&Up<.12f)
            {
                for(int I=0;I<2;++I)
                {
                    const int A=Id(I?TEXT("Thigh_R"):TEXT("Thigh_L")),B=Id(I?TEXT("Shin_R"):TEXT("Shin_L")),C=Id(I?TEXT("Foot_R"):TEXT("Foot_L"));
                    if(A<0||B<0||C<0)return true;
                    const FVector Offset=Pelvic.RotateVector(Rest[A].GetLocation()-Rest[Pelvis].GetLocation());
                    const double Leg=FVector::Dist(Rest[A].GetLocation(),Rest[B].GetLocation())+
                        FVector::Dist(Rest[B].GetLocation(),Rest[C].GetLocation())-.42;
                    const double Span=FVector::DistSquared2D(Hip+Offset,P.Ankle[I]);
                    const double Roof=P.Ankle[I].Z+FMath::Sqrt(FMath::Max(0.,Leg*Leg-Span))-Offset.Z;
                    const double Excess=Hip.Z-FMath::Max(Roof,77.);
                    if(Excess>-3.)Hip.Z-=Excess>3.?Excess:FMath::Square(Excess+3.)/12.;
                }
            }
            World[Pelvis]=FTransform(Pelvic*Rest[Pelvis].GetRotation(),Hip);
            Carry(Spine,Turn(-14*Crouch-.49f*Tilt-5*Low+8*P.Slide-15*Clamber-7*Fold,-Twist*.77f,10*P.Lean+3*Reach-Roll*.6f-3*Step*P.Right));
            Carry(Chest,Turn(-8*Crouch-.33f*Tilt+Breath*1.1f-12*Clamber-8*Fold,-Twist*.89f+P.LookYaw*.22f,8*P.Lean+Reach*3+Roll*.33f));
            Carry(Neck,Turn(14*Crouch+.46f*Tilt+25*Low-13*P.Slide+16*Clamber,P.LookYaw*.23f,-4*P.Lean));
            const FVector HeadBase=Base(Head).GetLocation();
            World[Head]=FTransform(Turn(P.LookPitch*.7f-10*Low+Breath*.5f-5*Clamber-.14f*Tilt,P.LookYaw*.88f+P.Pivot*.16f,5*P.Lean+S*Step)*Rest[Head].GetRotation(),HeadBase);
            const float Flutter=FMath::Sin(Cycle*2-.73f)*Step;
            Carry(Id(TEXT("Pack")),Turn(2.2f*Flutter,1.4f*S*Run));
            Carry(Id(TEXT("Crest")),Turn(-Step*K));
            Carry(Id(TEXT("Tail_01")),Turn(3*Breath+3.4f*Flutter-9*Run-8*Fast-10*P.Airborne-4*Low,5*S*Step+4*P.Lean));
            Carry(Id(TEXT("Tail_02")),Turn(2*Breath+5.7f*Step*FMath::Sin(Cycle*2-1.54f)-10*Crouch-15*P.Airborne-38*Low,6*Step*FMath::Sin(Cycle-.85f)));
            Carry(Id(TEXT("Tail_03")),Turn(3*Breath+7.8f*Step*FMath::Sin(Cycle*2-2.47f)-18*Low,6*Step*FMath::Sin(Cycle-1.42f)+4*P.Lean+P.Impulse*3));
            for(int Side:{-1,1})
            {
                const bool L=Side<0;
                const int Thigh=Id(L?TEXT("Thigh_L"):TEXT("Thigh_R")),Shin=Id(L?TEXT("Shin_L"):TEXT("Shin_R")),Foot=Id(L?TEXT("Foot_L"):TEXT("Foot_R"));
                const int Clav=Id(L?TEXT("Clavicle_L"):TEXT("Clavicle_R")),Arm=Id(L?TEXT("Arm_L"):TEXT("Arm_R")),Elbow=Id(L?TEXT("Forearm_L"):TEXT("Forearm_R")),Hand=Id(L?TEXT("Hand_L"):TEXT("Hand_R"));
                if(Thigh<0||Shin<0||Foot<0||Clav<0||Arm<0||Elbow<0||Hand<0)return true;
                Carry(Id(L?TEXT("Temple_L"):TEXT("Temple_R")),Turn(2*S*Step+8*Low,2*K*Step));
                Carry(Id(L?TEXT("Eye_L"):TEXT("Eye_R")),Turn(P.LookPitch*.12f,P.LookYaw*.09f));
                const int I=L?0:1;
                const float Phase=FMath::Frac(P.Phase+(L?.5f:0.f));
                const float Lift=Bell((Phase-P.Support)/(1-P.Support))*Step;
                FVector Ankle=P.Ankle[I];
                const float Lead=L?1.f:-1.f;
                const FVector AirStep(Lead*(18+10*P.Arc)-5,Side*13,6.62f+(L?30:19)+P.Arc*(L?8:5));
                Ankle=FMath::Lerp(Ankle,AirStep,P.Airborne);
                Ankle=FMath::Lerp(Ankle,FVector(L?64:25,Side*18,7),P.Slide);
                Ankle=FMath::Lerp(Ankle,FVector(-126+Side*K*Step*10,Side*(28+S*Step*7),8+7*Lift),Low);
                const float Plant=L?Ease((P.UpAlpha-.43f)/.17f):Ease((P.UpAlpha-.62f)/.17f);
                const float FootH=L?FMath::Lerp(3.f,12.f,Plant):FMath::Lerp(-31.f,9.f,Plant);
                const float FootX=L?FMath::Lerp(1.f,18.f,Plant):FMath::Lerp(-16.f,4.f,Plant);
                Ankle=FMath::Lerp(Ankle,FVector(FootX,Side*15,FootH),Clamber);
                const auto Pole=FMath::Lerp(FVector(1,Side*(.21+Crouch*.12+Fold*.42),.1),FVector(.1,Side*1.2,-.65),Low);
                const float Toe=P.FootPitch[I]-P.Airborne*(L?9:25)-60*Low+37*P.Slide-19*Clamber*(1-Plant);
                Pair(Thigh,Shin,Foot,Ankle,Pole,Turn(Toe,P.FootYaw[I]+Side*(5+7*Crouch+11*Low),0));
                const float Swing=-Side*CounterBeat*Forward;
                Carry(Clav,Turn(3.5f*Step*Swing,Side*4*P.Carry-2.f*Run*CounterBeat));
                const FVector Shoulder=Base(Arm).GetLocation();
                const float Holding=P.Carry*(Side*P.HandSide>0?1.f:0.f);
                const float Bend=Run*(.72f+.28f*P.Pace);
                const float Beat=-Side*FMath::Cos(Cycle+.16f)*Forward;
                FVector Offset(6+Step*Swing*19+Bend*(6+Swing*4.5),
                    Side*(10.7+1.2*Breath+3*Crouch-Bend*(2.6+4.6*Swing))-P.Right*Step*5,
                    -45+Step*(3+5*Swing*Swing)+Bend*(21+11*Beat)-2*Fast+5*Crouch);
                FVector Palm=Shoulder+Offset;
                Palm=FMath::Lerp(Palm,Shoulder+FVector(22+Swing*11*Step,Side*11,-24),Crouch);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(L?-3:27,Side*18,L?-24:-12),P.Airborne);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(34-10*Run+7*Swing*Run,Side*(4+4*Run),-5+Breath-12*Run+7*Beat*Run),Holding);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(34,Side*5,-13),P.Interact*(L?.35f:1.f));
                Palm=FMath::Lerp(Palm,Hip+FVector(86+Side*Step*S*13,Side*22, -13+Lift*5),Low);
                Palm=FMath::Lerp(Palm,Hip+FVector(14,Side*32,-15),P.Slide);
                const float Grip=Up*Ease((P.UpAlpha-(L?0.f:.055f))/.19f)*(1-Ease((P.UpAlpha-(L?.54f:.64f))/.28f));
                Palm=FMath::Lerp(Palm,FVector(P.LipForward+6+12*Over,Side*22,P.UpHeight+6),Grip);
                Pair(Arm,Elbow,Hand,Palm,FVector(-1,Side*(.25f+.7f*Low),-.74f),Turn(9+Holding*(54-11*Run)+Low*64-Run*(36+Beat*14)+Grip*33,Side*5,Side*(5+Run*22)));
            }
            for(FCompactPoseBoneIndex Index:Pose.ForEachBoneIndex())
            {
                const int I=Bones.MakeMeshPoseIndex(Index).GetInt(),Parent=Ref.GetParentIndex(I);
                FTransform Local=Parent<0?World[I]:World[I].GetRelativeTransform(World[Parent]);
                Local.NormalizeRotation();
                if(I==Head&&P.bFirst)Local.SetScale3D(FVector(.0001f));
                Pose[Index]=Local;
            }
            return true;
        }
    };
}
FAnimInstanceProxy* USilverMotion::CreateAnimInstanceProxy(){return new FSilverProxy(this);}
void USilverMotion::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy){delete static_cast<FSilverProxy*>(Proxy);}

void ARidgeCharacter::UpdatePose(float Dt)
{
    if(bMannequin&&IsValid(Mirrored)&&!Mirrored->bMannequin)
    {
        Pose=Mirrored->Pose;Pose.bFirst=false;
        GetMesh()->SetRelativeLocation(FVector(0,0,-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-2));
        return;
    }
    auto& P=Pose;
    const FVector Feet=FootPoint(),Delta=Feet-PrevFeet;PrevFeet=Feet;
    const float D=Delta.Size2D();
    const float Speed=GetVelocity().Size2D();
    const bool Ground=GetCharacterMovement()->IsMovingOnGround();
    const bool bStep=Ground&&!Transit.IsBusy()&&D>0.01f&&D<60.f&&Speed>5;
    const auto Move=GetActorTransform().InverseTransformVectorNoScale(GetVelocity().GetSafeNormal2D());
    P.Stride=FMath::FInterpTo(P.Stride,bStep?FMath::Clamp(Speed/108.f,.3f,1.f):0.f,Dt,14.f);
    if(bStep){P.Forward=Move.X;P.Right=Move.Y;}
    P.Crouch=Change(P.Crouch,Stance==ERidgeStance::Low?1:0,Dt,.30f);
    P.Prone=Change(P.Prone,Stance==ERidgeStance::Prone?1:0,Dt,bQuickDrop?.28f:1.04f);
    P.Lean=FMath::FInterpTo(P.Lean,float(Lean),Dt,bSlow?2.4f:10.f);
    P.Reach=Change(P.Reach,Reach,Dt,.38f);
    P.Slide=Change(P.Slide,Transit.Kind==ERidgeAction::Slide?1:0,Dt,.19f);
    P.Dodge=FMath::FInterpTo(P.Dodge,Transit.Kind==ERidgeAction::DodgeLeft?-1.f:Transit.Kind==ERidgeAction::DodgeRight?1.f:0.f,Dt,13.f);
    P.Airborne=Change(P.Airborne,GetCharacterMovement()->IsFalling()?1:0,Dt,.16f);
    P.Landing=Bell((Clock()-LastLand)/.28f);
    const float Yaw=GetActorRotation().Yaw;
    const float TurnDistance=FMath::FindDeltaAngleDegrees(PrevYaw,Yaw); PrevYaw=Yaw;
    TurnOffset=FMath::Clamp(TurnOffset-TurnDistance,-48.f,48.f);
    if(bStep||FMath::Abs(TurnOffset)>21||FMath::Abs(TurnDistance)<.02f)TurnOffset=FMath::FInterpTo(TurnOffset,0.f,Dt,5.f);
    P.Pivot=TurnOffset;
    UpdateFootwork(Dt,Delta,bStep,Ground);
    P.IdleTime=GetWorld()->GetTimeSeconds()+IdleOffset;
    if(!bFreeLook){FreeYaw=FMath::FInterpTo(FreeYaw,0,Dt,9);FreePitch=FMath::FInterpTo(FreePitch,0,Dt,9);}
    P.LookPitch=FMath::Clamp(float(GetBaseAimRotation().GetNormalized().Pitch)+FreePitch,-46.f,43.f);
    P.LookYaw=FreeYaw;
    P.bFirst=IsLocallyControlled()&&View==ERidgeCamera::Eye;
    P.Interact=Bell((Clock()-LastInteract)/.61f);
    const URidgePack* B=Pack();
    P.bPack=B&&B->Occupied()>0;
    P.HandSide=B&&B->bLeftHand?-1.f:1.f;
    P.Carry=Change(P.Carry,B&&B->bScanner?1:0,Dt,.22f);
    if(ScannerAsset)
    {
        const FName Socket=P.HandSide<0?TEXT("Hand_L"):TEXT("Hand_R");
        if(Scanner->GetAttachSocketName()!=Socket)Scanner->AttachToComponent(GetMesh(),FAttachmentTransformRules::SnapToTargetNotIncludingScale,Socket);
        Scanner->SetVisibility(P.Carry>.2f);
    }
    const bool Active=Transit.IsClimb();
    P.Up=Change(P.Up,Active?1:0,Dt,.14f);
    if(Active)
    {
        P.UpAlpha=TransitAlpha();P.bVault=Transit.Kind==ERidgeAction::Vault;
        P.UpHeight=Transit.Lip.Z-Feet.Z;P.LipForward=(Transit.Lip-Feet)|GetActorForwardVector();
    }
    else P.UpAlpha=1;
    const float Blink=FMath::Fmod(P.IdleTime,4.4f);
    if(!bMannequin)GetMesh()->SetMorphTarget(TEXT("Blink"),Blink<.21f?Bell(Blink/.21f):0.f);
    CameraZ=159-56*Ease(P.Crouch)*(1-Ease(P.Prone))-124*Ease(P.Prone)-24*P.Slide-8*P.Landing-64*P.Up*Bell(P.UpAlpha)-9*FMath::Abs(P.Reach)+(1.05f+.45f*P.Pace)*P.Stride*(-FMath::Cos(P.Phase*4*PI-P.Support*2*PI));
}
