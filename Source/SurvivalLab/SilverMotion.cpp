#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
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
        bool bFieldKit=false;
        explicit FSilverProxy(UAnimInstance* A): FAnimInstanceProxy(A){}
        virtual void PreUpdate(UAnimInstance* Instance,float Dt) override
        {
            FAnimInstanceProxy::PreUpdate(Instance,Dt);
            if(auto* Owner=Cast<ARidgeCharacter>(Instance->TryGetPawnOwner()))
            {
                P=Owner->Pose;
                bFieldKit=!Owner->bMannequin&&!Owner->IsSilver();
                if(!Owner->bMannequin)Owner->ComputeLedgePose(P);
            }
            else if(const auto* Display=Cast<USilverMotion>(Instance);Display&&Display->DisplayMask>=0)
            {
                P=FRidgePose{};
                P.FittingPose((Display->DisplayMask&1)!=0,(Display->DisplayMask&2)!=0);
                bFieldKit=Display->bDisplay06;
            }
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
            const auto& Wall=P.Ledge;
            const float Up=Wall.Weight;
            const float BendUp=Wall.Bend*Up;
            const float Forward=P.Forward;
            const float Reach=P.Reach*(1-.51f*Low);
            const float Push=FMath::Cos(Cycle-PI*P.Support);
            const float LandingWeight=FMath::Cos(2*Cycle-2*PI*P.Support);
            const float CounterBeat=FMath::Cos(Cycle+.46f);
            const float Run=P.Run*Step*(1-Crouch)*(1-Low);
            const float Fast=P.Pace*Run;
            const float Drive=Step*4.4f+Run*1.7f+Fast*1.2f;
            const float Twist=-Drive*CounterBeat*Forward+P.Pivot*.76f;
            const float Tilt=(Step*4.3f+Run*3.3f+Fast*6.7f+P.Impulse*7.3f)*Forward;
            const float Dip=Step*(4.7f+1.7f*LandingWeight)+Run*(1.9f+1.36f*LandingWeight)+Fast*(2.1f+.85f*LandingWeight);
            const float Roll=-Push*(2.7f*Step+.6f*Fast)+P.Right*Step*2;
            FVector Hip(-9*Crouch-11*P.Slide-40*Low-3.4*Step+P.Impulse*1.4,
                Reach*38+P.Lean*3+Push*Step*(2.5f-.44f*Fast)+P.Right*Step,
                99.2f-Dip-43*Crouch-79*Low-61*P.Slide-14*P.Landing-10*P.Airborne-(13.2f-11.f*Crouch)*FMath::Abs(Reach));
            // The pack leaves one shoulder low and the weight on one leg.
            // Fade out at the start of any action. Keep the support targets,
            // control rotation and capsule independent of the rest pose.
            const float RestBlend=bFieldKit&&!P.bFirst?Ease(1.f-1.8f*(P.Stride+P.Crouch+P.Prone+P.Slide+
                P.Airborne+P.Landing+P.Dodge+P.Interact+P.Guard+P.Emit+P.Carry+P.Up+Up+FMath::Abs(P.Lean)+
                FMath::Abs(P.Pivot)+FMath::Abs(P.Reach))):0.f;
            const float Shift=RestBlend*(1.62f+.47f*FMath::Sin(P.IdleTime*.88f));
            Hip+=FVector(-.81f*RestBlend,Shift,-.88f*RestBlend);
            Hip=FMath::Lerp(Hip,Wall.Hip,Up);
            const FQuat Pelvic=Turn(-13*Crouch-75*Low+23*P.Slide-.43f*BendUp-Tilt*.18f,Twist+Up*Wall.Twist+3.7f*RestBlend,Roll-Shift*.72f);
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
            Carry(Spine,Turn(-14*Crouch-.49f*Tilt-5*Low+8*P.Slide-.35f*BendUp,-Twist*.77f-.66f*Up*Wall.Twist,10*P.Lean+3*Reach-Roll*.6f-3*Step*P.Right));
            Carry(Chest,Turn(-8*Crouch-.33f*Tilt+Breath*1.1f-.22f*BendUp,-Twist*.89f-.63f*Up*Wall.Twist+P.LookYaw*.22f-10.4f*RestBlend,8*P.Lean+Reach*3+Roll*.33f+1.78f*Shift));
            Carry(Neck,Turn(14*Crouch+.46f*Tilt+25*Low-13*P.Slide+BendUp*.51f,P.LookYaw*.23f,-4*P.Lean));
            const FVector HeadBase=Base(Head).GetLocation();
            World[Head]=FTransform(Turn(P.LookPitch*.7f-10*Low+Breath*.5f-.34f*BendUp-.14f*Tilt,P.LookYaw*.88f+P.Pivot*.16f+1.8f*RestBlend,5*P.Lean+S*Step+.54f*Shift)*Rest[Head].GetRotation(),HeadBase);
            const float Flutter=FMath::Sin(Cycle*2-.73f)*Step;
            Carry(Id(TEXT("Pack")),Turn(2.2f*Flutter,1.4f*S*Run));
            Carry(Id(TEXT("Crest")),Turn(-Step*K));
            Carry(Id(TEXT("Tail_01")),Turn(3*Breath+3.4f*Flutter-9*Run-8*Fast-10*P.Airborne-4*Low-.44f*BendUp,5*S*Step+4*P.Lean));
            Carry(Id(TEXT("Tail_02")),Turn(2*Breath+5.7f*Step*FMath::Sin(Cycle*2-1.54f)-10*Crouch-15*P.Airborne-38*Low,6*Step*FMath::Sin(Cycle-.85f)));
            Carry(Id(TEXT("Tail_03")),Turn(3*Breath+7.8f*Step*FMath::Sin(Cycle*2-2.47f)-18*Low,6*Step*FMath::Sin(Cycle-1.42f)+4*P.Lean+P.Impulse*3));
            for(int Side:{-1,1})
            {
                const bool L=Side<0;
                const int Thigh=Id(L?TEXT("Thigh_L"):TEXT("Thigh_R")),Shin=Id(L?TEXT("Shin_L"):TEXT("Shin_R")),Foot=Id(L?TEXT("Foot_L"):TEXT("Foot_R"));
                const int Clav=Id(L?TEXT("Clavicle_L"):TEXT("Clavicle_R")),Arm=Id(L?TEXT("Arm_L"):TEXT("Arm_R")),Elbow=Id(L?TEXT("Forearm_L"):TEXT("Forearm_R")),Hand=Id(L?TEXT("Hand_L"):TEXT("Hand_R"));
                if(Thigh<0||Shin<0||Foot<0||Clav<0||Arm<0||Elbow<0||Hand<0)return true;
                Carry(Id(L?TEXT("Temple_L"):TEXT("Temple_R")),Turn(2*S*Step+8*Low,2*K*Step));
                // Carry the fitted sclera with the head. A rotating patch pierced
                // the lids in diagonal gaze, particularly during the closing blink.
                Carry(Id(L?TEXT("Eye_L"):TEXT("Eye_R")),FQuat::Identity);
                const int I=L?0:1;
                const float Phase=FMath::Frac(P.Phase+(L?.5f:0.f));
                const float Lift=Bell((Phase-P.Support)/(1-P.Support))*Step;
                FVector Ankle=P.Ankle[I];
                const float Flight=FMath::Clamp((P.Arc+1)*.5f,0.f,1.f);
                const FVector AirStep(L?-11.f+7.f*Flight:-30.f,Side*11.7f,6.62f+(L?17:16)+Flight*(L?6:12));
                Ankle=FMath::Lerp(Ankle,AirStep,P.Airborne);
                Ankle=FMath::Lerp(Ankle,FVector(L?64:25,Side*18,7),P.Slide);
                Ankle=FMath::Lerp(Ankle,FVector(-126+Side*K*Step*10,Side*(28+S*Step*7),8+7*Lift),Low);
                Ankle=FMath::Lerp(Ankle,Wall.Ankle[I],Up);
                const auto Pole=FMath::Lerp(FVector(1,Side*FMath::Lerp(.16f+.075f*Crouch-.07f*Run+.44f*P.Airborne,Wall.Knee[I],Up),.1),FVector(.1,Side*1.2,-.65),Low);
                const float Toe=FMath::Lerp(P.FootPitch[I]-P.Airborne*(L?9:25)-60*Low+37*P.Slide,Wall.Pitch[I],Up);
                Pair(Thigh,Shin,Foot,Ankle,Pole,Turn(Toe,P.FootYaw[I]+Side*(4.5f+4*Crouch+11*Low-3*Run),0));
                const float Swing=-Side*CounterBeat*Forward;
                Carry(Clav,Turn(3.5f*Step*Swing,Side*1.5f*P.Carry*(1-Run)-2.7f*Run*CounterBeat));
                const FVector Shoulder=Base(Arm).GetLocation();
                const float Holding=P.Carry*(Side*P.HandSide>0?1.f:0.f)*(1-Up)*(1-Run)*(1-P.Airborne);
                const float Beat=-Side*FMath::Cos(Cycle+.18f)*Forward;
                FVector Offset(5+Step*Swing*17,
                    Side*(9.1+.75*Breath+3*Crouch)-P.Right*Step*4,
                    -45+Step*(3+4*Swing*Swing)+5*Crouch);
                Offset+=RestBlend*FVector(L?6.1f:-1.3f,Side*(L?2.24f:2.82f),L?2.41f:.45f);
                const float Ahead=.5f+.5f*Swing;
                const float Curl=Ahead*Ahead;
                const FVector Pump(10+Swing*(18+4.8f*Fast)+4.7f*Ahead,Side*(10.f-9.f*Curl+Fast-1.8f*Beat),
                    -33+19.f*Curl+4.f*Beat+4*Fast);
                FVector Palm=Shoulder+FMath::Lerp(Offset,Pump,Run);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(22+Swing*11*Step,Side*11,-24),Crouch);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(L?-3:27,Side*18,L?-24:-12),P.Airborne);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(21+Swing*Step*15,Side*6,-26+Breath),Holding);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(34,Side*5,-13),P.Interact*(L?.35f:1.f));
                const bool Device=Side*P.HandSide>0;
                if(Device)Palm=FMath::Lerp(Palm,Shoulder+FVector(46,Side*3,-6),P.Emit);
                Palm=FMath::Lerp(Palm,Shoulder+(Device?FVector(22,-Side*9,2):FVector(23,-Side*11,-13)),P.Guard);
                Palm=FMath::Lerp(Palm,Hip+FVector(86+Side*Step*S*13,Side*22, -13+Lift*5),Low);
                Palm=FMath::Lerp(Palm,Hip+FVector(14,Side*32,-15),P.Slide);
                // Both palms follow one moving frame. The support hand lifts
                // for inspection, changes sides at the chest and yields to IK
                // on a climb. The same frame drives the visible carried object.
                const float Present=P.bField?Ease(P.Carry)*(1-Up):0;
                if(Present>0)
                {
                    const float Focused=Ease(P.Focus);
                    const auto Axis=P.LinkRotation.Quaternion();
                    const float Handoff=Bell(P.SwitchHands);
                    const float Travel=Run*(1-Focused);
                    const float Along=32+Focused*4-7.8f*Travel-3*P.Interact-7*Handoff-2.55f*P.Emit;
                    const float Across=(11-7.8f*Focused+4.3f*Travel)*(1-Handoff);
                    const FVector Origin=World[Chest].GetLocation()+FVector(0,5.2*Reach+6*P.Lean,16.5f-10*Low-4.6*P.Slide);
                    const auto Pivot=Origin+Axis.RotateVector(FVector(Along,P.HandSide*Across,-.25f+
                        5.2f*Focused+Breath*.46f-2.f*P.Guard-2.9f*Travel+K*Step*.63f));
                    const auto BraceAt=Pivot+Axis.RotateVector(FVector(11,-P.HandSide*7.6f,-1.2f));
                    const auto Passing=FMath::Lerp(Device?Pivot:BraceAt,Device?BraceAt:Pivot,Ease(P.SwitchHands));
                    const auto ReachTo=Shoulder+FVector(38,Side*6,-17);
                    const auto CarryAt=Device?Passing:FMath::Lerp(Passing,ReachTo,P.Interact*.92f);
                    Palm=FMath::Lerp(Palm,CarryAt,Present);
                }
                const float Grip=Wall.Grip[I]*Up;
                const float Brace=P.bVault&&L?1.f:0.f;
                const float PushOff=Ease((P.UpAlpha-.37f)/.15f)*(1-Ease((P.UpAlpha-.68f)/.23f));
                const float SwingFree=(P.bVault&&L)?0.f:PushOff;
                const auto Sweep=Shoulder+FVector(9-22*Brace+SwingFree*(L?8:-20),Side*(12+8*Brace+SwingFree*6),-32+9*Brace+SwingFree*12);
                Palm=FMath::Lerp(Palm,Sweep,Up);
                const auto GripAt=Wall.Lip+FVector(-1,Side*Wall.Span,4.8f);
                Palm=FMath::Lerp(Palm,GripAt,Grip);
                // Reach over the top before rolling the fingers forward onto it.
                const float Arc=Grip*(1-Grip);
                const float LiftToLip=FMath::Clamp(float(GripAt.Z-Sweep.Z)*2.0f,34.f,164.f);
                // The longer gloved fingers clear the lip before the wrist
                // arrives. Both corrections vanish exactly at full contact.
                Palm.Z+=Arc*(LiftToLip+(bFieldKit?10.6f:0.f));
                Palm.X-=Arc*38.f;
                auto Wrist=Turn(9+Holding*39+Low*64+Run*(42+21*Beat),Side*(5-Run*(14+Beat*8)),Side*(5+Run*6));
                if(Present>0)Wrist=FQuat::Slerp(Wrist,P.LinkRotation.Quaternion()*
                    (Device?Turn(44,-Side*6,Side*7):Turn(59,-Side*26,-Side*39)),Present);
                const auto Flat=Turn(0,0,-Side*81)*Turn(87,Side*4);
                const auto ElbowPole=FMath::Lerp(FVector(-1,Side*(.22f+.7f*Low-.11f*Run+.48f*Present),-.74f-.39f*Present),FVector(-1,Side*.94f,.23f),Up);
                const float Uncurl=Grip+(bFieldKit?.59f*Arc:0.f);
                Pair(Arm,Elbow,Hand,Palm,ElbowPole,FQuat::Slerp(Wrist,Flat,Uncurl));
            }
            if(FMath::Abs(Wall.Align)>.001f)
            {
                const FTransform Facing(Turn(0,Wall.Align));
                for(auto& Bone:World)Bone*=Facing;
            }
            const int PackBone=Id(TEXT("Pack"));
            for(FCompactPoseBoneIndex Index:Pose.ForEachBoneIndex())
            {
                const int I=Bones.MakeMeshPoseIndex(Index).GetInt(),Parent=Ref.GetParentIndex(I);
                FTransform Local=Parent<0?World[I]:World[I].GetRelativeTransform(World[Parent]);
                Local.NormalizeRotation();
                if((I==Head&&P.bFirst)||(I==PackBone&&bFieldKit&&!P.bPack))Local.SetScale3D(FVector(.0001f));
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
    // First move the boot out, follow with the hips. On release return
    // weight to the fixed leg before the free foot settles.
    StepReach=Change(StepReach,Reach,Dt,Reach?.415f:.337f);
    P.Reach=FMath::Sign(StepReach)*Ease(FMath::Abs(StepReach));
    P.Slide=Change(P.Slide,Transit.Kind==ERidgeAction::Slide?1:0,Dt,.19f);
    P.Dodge=FMath::FInterpTo(P.Dodge,Transit.Kind==ERidgeAction::DodgeLeft?-1.f:Transit.Kind==ERidgeAction::DodgeRight?1.f:0.f,Dt,13.f);
    P.Airborne=Change(P.Airborne,GetCharacterMovement()->IsFalling()?1:0,Dt,.16f);
    // Extend the legs before touching a low platform. The visual blend follows
    // the walkable surface under the next footfall, not a global jump timer.
    const auto* Movement=Cast<URidgeMotion>(GetCharacterMovement());
    if(Movement&&!Movement->PlatformIn.IsZero()&&Movement->Velocity.Z<0)
    {
        const FVector Horizontal(Movement->Velocity.X,Movement->Velocity.Y,0);
        const FVector At=Feet+(Horizontal*.1f).GetClampedToMaxSize(28.f);
        FHitResult Surface;
        if(GetWorld()->LineTraceSingleByChannel(Surface,At+FVector(0,0,3),At-FVector(0,0,56),
            ECC_Pawn,FCollisionQueryParams(SCENE_QUERY_STAT(RidgeLanding),false,this))&&Movement->IsWalkable(Surface))
        {
            const float Gap=FMath::Max(0.f,float(Feet.Z-Surface.ImpactPoint.Z));
            const float Down=FMath::Max(1.f,float(-Movement->Velocity.Z));
            const float ToFloor=2.f*Gap/(Down+FMath::Sqrt(Down*Down-2.f*Movement->GetGravityZ()*Gap));
            P.Airborne=FMath::Min(P.Airborne,FMath::SmoothStep(.025f,.184f,ToFloor));
        }
    }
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
    P.Guard=FMath::SmoothStep(0.f,.18f,FMath::Min(ScreenRemaining,2.4f-ScreenRemaining));
    P.Emit=Bell((Clock()-LastFieldSend)/.32f);
    const URidgePack* B=Pack();
    P.bField=bFieldRunner||bFitting;
    P.bPack=(bFieldRunner||bFitting)?bWearingPack:GetWorld()->GetMapName().EndsWith(TEXT("Ridge06"));
    const float Chosen=B&&B->bLeftHand?-1.f:1.f;
    if(P.HandSide!=Chosen&&P.Carry>.4f)P.SwitchHands=1.f;
    P.HandSide=Chosen;
    P.SwitchHands=Change(P.SwitchHands,0,Dt,.29f);
    P.Carry=Change(P.Carry,B&&B->bScanner?1:0,Dt,.26f);
    P.Focus=Change(P.Focus,bClose&&P.bField?1:0,Dt,.23f);
    const float Rest=1.f-Ease(P.Focus);
    const float Motion=P.Stride*P.Run*(1-P.Crouch)*(1-P.Prone);
    const float ReachAcross=Bell(P.SwitchHands);
    const float HandBreath=FMath::Sin(P.IdleTime*2.05f);
    P.LinkRotation=FRotator(FMath::Clamp(float(AimHeading().Pitch),-66.f,68.f)
        -Rest*(3.6f+17*Motion+1.4f*P.Stride)-15*P.Interact+P.Emit*2.4f+HandBreath*.45f-15*P.Guard,
        P.LookYaw-P.HandSide*(25*Motion+13*P.Interact)*Rest,
        -P.HandSide*(2.f+12*Motion)*Rest-6*ReachAcross+P.Lean*7);
    ComputeLedgePose(P);
    const bool bTraversing=Transit.IsClimb();
    P.Up=Change(P.Up,bTraversing?1:0,Dt,.14f);
    if(bTraversing)
    {
        P.UpAlpha=TransitAlpha();P.bVault=Transit.Kind==ERidgeAction::Vault;
        P.UpHeight=Transit.Lip.Z-Feet.Z;P.LipForward=(Transit.Lip-Feet)|GetActorForwardVector();
    }
    else P.UpAlpha=1;
    if(IrisSurface && GetNetMode()!=NM_DedicatedServer)
    {
        // Faster closing than opening. A short double blink breaks the metronome.
        const float T=FMath::Fmod(P.IdleTime,14.6f);
        auto Lid=[T](float At)
        {
            return Ease((T-At)/.075f)-Ease((T-At-.105f)/.137f);
        };
        const float Blink=Lid(2.81f)+Lid(6.57f)+.88f*Lid(6.93f)+Lid(11.74f);
        GetMesh()->SetMorphTarget(TEXT("Blink"),Blink);
        const float Effort=FMath::Max(P.Stride*P.Run,P.Ledge.Weight);
        GetMesh()->SetMorphTarget(TEXT("A"),Effort*(.129f+.054f*FMath::Sin(4.1f*P.IdleTime)));
        if(IrisSurface)
        {
            // A 29 mm patch in the authored model. Small idle glances settle
            // before the next blink and yield to intentional look input.
            const float Idle=(1-P.Stride)*(1-P.Up)*(1-P.Airborne)*(1-P.Prone)*
                (1-Ease((FMath::Abs(P.LookYaw)+FMath::Abs(P.LookPitch))*.055f));
            auto Glance=[T](float At,float Hold)
            {
                return Ease((T-At)/.108f)-Ease((T-At-Hold)/.17f);
            };
            const float Shift=Idle*(.037f*Glance(1.36f,.78f)-.049f*Glance(3.94f,1.12f)+.032f*Glance(9.54f,.94f));
            const float U=FMath::Clamp(.0014f*P.LookYaw-.00085f*P.Pivot+Shift,-.118f,.118f);
            const float V=FMath::Clamp(.00163f*P.LookPitch-.023f*Idle*Glance(8.90f,.81f),-.078f,.078f);
            IrisSurface->SetVectorParameterValue(TEXT("GazeUV"),FLinearColor(U,V,0.f,0.f));
        }
    }
    CameraZ=159-56*Ease(P.Crouch)*(1-Ease(P.Prone))-124*Ease(P.Prone)-24*P.Slide-8*P.Landing-9*FMath::Abs(P.Reach)+(1.05f+.45f*P.Pace)*P.Stride*(-FMath::Cos(P.Phase*4*PI-P.Support*2*PI));
    CameraZ=FMath::Lerp(CameraZ,float(P.Ledge.Hip.Z)+57.f-P.Ledge.Bend*.4f,P.Ledge.Weight);
}
