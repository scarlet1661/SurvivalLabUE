#include "RidgeCharacter.h"
#include "RidgeGait.h"
#include "RidgeShortHold.h"
#include "RidgeSight.h"
#include "RidgeArticulation.h"
#include "ClinicBody.h"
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
#include "Misc/ScopeExit.h"

namespace
{
    float Ease(float A){A=FMath::Clamp(A,0.f,1.f);return A*A*(3-2*A);}
    // In a low inspection the magazine cannot hang vertically between
    // the cheek and the floor. Cant the entire held frame, including both
    // grips, and roll it upright again before a sight or hand-off takes over.
    float LowInspection(const FRidgePose& P)
    {
        if(!P.bSightFrame||P.Prone<=0.f)return 0.f;
        const float Blocked=FMath::SmoothStep(.04f,.46f,P.Crowded);
        const float Down=FMath::SmoothStep(0.f,10.f,-P.WorkPitch)*(1.f-Ease(P.Focus));
        // SwitchHands counts down. A new transfer starts at one, with the
        // previous hand still on the stock. Release the low cant around
        // mid-transfer and settle it symmetrically on the new shoulder.
        const float Passing=1.f-FMath::Abs(2.f*P.SwitchHands-1.f);
        const float Busy=Ease(P.ReloadWeight()+P.DrawWeight()+Passing+P.Interact+P.Single+P.Cast+P.Aid.Blend);
        return Ease(P.Prone)*FMath::Max(Down,Blocked)*(1.f-Busy);
    }
    // One look has two parts. The eyes acquire the point first, then
    // recenter as the neck catches up. Positive Glance moves to his left.
    float RestLook(float Time,bool Eyes)
    {
        const float At=FMath::Fmod(Time,19.35f);
        const auto Look=[=](float Start,float Degrees,float Hold)
        {
            const float T=At-Start;
            const float Head=Ease(T/.72f)-Ease((T-Hold)/.93f);
            if(!Eyes)return Degrees*Head;
            const float Target=Ease((T+.26f)/.105f)-Ease((T-Hold+.12f)/.23f);
            return -.045f*Degrees*(Target-.77f*Head);
        };
        return Look(2.55f,9.4f,1.18f)+Look(8.54f,-12.4f,1.51f)+Look(15.24f,6.2f,.96f);
    }

    // A gloved thumb rests near the belt for a moment on a transfer of
    // weight. No gesture may compete for a busy hand or a worn prop.
    float RestHand(const FRidgePose& P,bool Left)
    {
        if(!P.bField||P.bRig||P.bPack||P.bAtCounter||P.Pistol||P.Recline>=0.f)return 0.f;
        const float Free=Ease(1.f-1.8f*(P.Occupied()+P.Handling()+P.Carry+P.Blade));
        if(Free<=0.f)return 0.f;
        const float T=FMath::Fmod(P.IdleTime,38.7f);
        const float At=T-(Left?14.58f:3.34f);
        return Free*(Ease(At/(Left?1.24f:.94f))-Ease((At-(Left?2.98f:1.87f))/1.12f));
    }
    float Change(float A,float B,float Dt,float Duration){return FMath::FInterpConstantTo(A,B,Dt,1.f/FMath::Max(.01f,Duration));}
    float Bell(float A){return FMath::Square(FMath::Sin(PI*FMath::Clamp(A,0.f,1.f)));}
    FQuat Turn(float Pitch,float Yaw=0,float Roll=0){return FRotator(Pitch,Yaw,Roll).Quaternion();}
    // Solve directly on the measured lower mattress in cabin coordinates.
    // The upper bunk starts at 138 cm. Roll onto the supporting elbow before
    // the head crosses the rail, swing the boots clear of the ladder in turn.
    template<class TBones,class TPair>
    void SolveBerth(const FRidgePose& Pose,const FReferenceSkeleton& Ref,const TBones& Bind,TBones& Solved,
        const RidgeArticulation::FJoints& Joints,TPair Pair)
    {
        const float T=Pose.Recline;
        const auto Step=[T](float A,float B){return FMath::SmoothStep(A,B,T);};
        const float Sit=Step(.0f,.32f);
        const float Dip=Bell(T/.36f);
        const float Roll=Step(.285f,.622f);
        const float Settle=Step(.59f,1.f);
        const float Breathe=FMath::Sin(Pose.IdleTime*1.42f);
        const auto Back=FQuat::Slerp(FQuat::Slerp(Turn(-16.f*Sit-22.f*Dip,90.f),Turn(-18,90,55),Roll),
            Turn(83.f+.42f*Breathe,0.f,-1.5f),Settle).GetNormalized();
        const auto Pelvic=FQuat::Slerp(Turn(-7.f*Dip,90.f),Turn(87.f,0.f,0.f),Step(.38f,.94f));
        // Cross the raised bedding at the edge, then settle into the gap
        // between the rolled sheet and the folded watch sweater.
        const float Transfer=Bell((T-.56f)/.29f);
        const FVector Hip(-93-6*Roll-1.5*Settle,-70-51*Sit-11*Roll-21*Settle,
            99-32*Sit+3.5*Roll+3.3*Settle+10*Settle*(1.-Settle)+1.1*Transfer);
        const int Pelvis=Joints.Pelvis;
        Solved=Bind;
        Solved[Pelvis]=FTransform(Pelvic*Bind[Pelvis].GetRotation(),Hip);
        const auto PoseBone=[&](int Index,const FQuat& Frame)
        {
            if(Index<0)return;
            const auto Parent=Ref.GetParentIndex(Index);
            const auto Point=Ref.GetRefBonePose()[Index]*Solved[Parent];
            Solved[Index]=FTransform((Frame*Bind[Index].GetRotation()).GetNormalized(),Point.GetLocation());
        };
        PoseBone(Joints.Spine,Back);
        PoseBone(Joints.Chest,Back*Turn(1.2f*Breathe-5.f*Dip));
        PoseBone(Joints.Neck,Back*Turn(-9.f*Roll+28.f*Settle));
        PoseBone(Joints.Head,Back*Turn(-7.f*Sit-8.f*Roll+3.f*Settle,-13.f*Roll-8.f*Settle));
        for(int I=0;I<2;++I)
        {
            const bool L=I==0;
            const double Side=L?-1.:1.;
            const int Shoulder=Joints.Side[L?0:1].Clavicle;
            const int Arm=Joints.Side[L?0:1].Arm,Elbow=Joints.Side[L?0:1].Forearm,Hand=Joints.Side[L?0:1].Hand;
            const int Thigh=Joints.Side[L?0:1].Thigh,Shin=Joints.Side[L?0:1].Shin,Shoe=Joints.Side[L?0:1].Foot;
            if(Shoulder<0||Arm<0||Elbow<0||Hand<0||Thigh<0||Shin<0||Shoe<0)continue;
            PoseBone(Shoulder,Back*Turn(0,Side*2.2f));
            const float Lift=T-(L?0.f:.082f);
            const float Raise=FMath::SmoothStep(.345f,.592f,Lift);
            const float Cross=FMath::SmoothStep(.565f,.776f,Lift);
            const float Land=FMath::SmoothStep(.75f,.912f,Lift);
            const auto Boot=FMath::Lerp(FMath::Lerp(FVector(-93-14*Side,-64+5*Sit,7),
                FVector(-54-12*Side,-72,83),Raise),FVector(-34,-155+Side*12,86),Cross)+
                FVector(25+Side*2,0,-5.5)*Land;
            const auto Pole=FMath::Lerp(FVector(-Side*.12,1.,.2),FVector(.12,Side*.23,1.),Raise);
            Pair(Thigh,Shin,Shoe,Boot,Pole,FQuat::Slerp(Turn(0,90+Side*6),Turn(67,Side*18,-Side*7),Raise));
            const auto HandStand=FVector(-93-27*Side,-60,78);
            // Brace the right palm on the turned-back sheet before rolling,
            // then lift it off the fabric to transfer weight to the elbow.
            const auto AtEdge=L?FVector(-59,-85,83):FVector(-130,-129,63.1);
            const auto Down=L?FVector(-101,-163,88.6+.7*Breathe):FVector(-100,-123.4,62.1);
            const float Reach=Step(L?.33f:.63f,.96f);
            const auto Palm=FMath::Lerp(FMath::Lerp(HandStand,AtEdge,Sit),Down,Reach)+
                FVector(0,0,(L?12.:6.)*4*Reach*(1-Reach));
            const auto SidePole=L?FMath::Lerp(FVector(.58,-.94,-.33),FVector(-.33,-.54,-.46),Roll):
                FMath::Lerp(FVector(-.65,.6,-.25),FVector(-.12,1.,-.28),Step(.27f,.65f));
            const auto Brace=Turn(6,5,-83)*Turn(86,4);
            const auto Wrist=FQuat::Slerp(Turn(9,90),L?Turn(55,66,-55):Brace,Sit);
            Pair(Arm,Elbow,Hand,Palm,SidePole,FQuat::Slerp(Wrist,L?Turn(68,75,-74):Turn(2,16,-82)*Turn(86,4),Settle));
        }
        // Carry optional hair, kit and twist bones from the corrected parents.
        for(int I=0;I<Ref.GetNum();++I)
        {
            const int Parent=Ref.GetParentIndex(I);
            if(Parent>=0&&Solved[I].Equals(Bind[I],1.e-6))
                Solved[I]=Ref.GetRefBonePose()[I]*Solved[Parent];
        }
        for(auto& Bone:Solved)Bone*=Pose.BunkSpace;
    }

    // The proxy owns a snapshot. Worker evaluation never dereferences a live pawn.
    struct FSilverProxy : public FAnimInstanceProxy
    {
        using FList=TArray<FTransform,TInlineAllocator<68>>;
        FList Rest;
        RidgeArticulation::FJoints Joints{};
        const FReferenceSkeleton* BoundSkeleton=nullptr;
        uint16 BoundSerial=0;
        FRidgePose Live;
        bool bFieldKit=false;
        float RigHeld[2]={0,0},RigClock=0;
#if WITH_EDITOR && !UE_BUILD_SHIPPING
        const bool bSampleCost=FParse::Param(FCommandLine::Get(),TEXT("RidgeStride"));
        TArray<double> SolveUs;
#endif
        explicit FSilverProxy(UAnimInstance* A): FAnimInstanceProxy(A){}
        virtual void PreUpdate(UAnimInstance* Instance,float Dt) override
        {
            FAnimInstanceProxy::PreUpdate(Instance,Dt);
            if(auto* Owner=Cast<ARidgeCharacter>(Instance->TryGetPawnOwner()))
            {
                Live=Owner->Pose;
                if(Instance->GetSkelMeshComponent()==Owner->ShadowBody)Live.bFirst=false;
                bFieldKit=!Owner->bMannequin&&!Owner->IsSilver();
                if(!Owner->bMannequin)Owner->ComputeLedgePose(Live);
            }
            else if(const auto* Display=Cast<USilverMotion>(Instance))
            {
                Live=Display->DisplayPose;
                bFieldKit=Display->bDisplay06;
            }
        }
        virtual bool Evaluate(FPoseContext& Output) override
        {
#if WITH_EDITOR && !UE_BUILD_SHIPPING
            const uint64 Start=bSampleCost?FPlatformTime::Cycles64():0;
            ON_SCOPE_EXIT
            {
                if(bSampleCost)SolveUs.Add(FPlatformTime::ToSeconds64(FPlatformTime::Cycles64()-Start)*1.e6);
            };
#endif
            FPatrolElevation Lift;
            if(bFieldKit&&Live.Focus>0.f&&Live.PackPitch!=Live.WorkPitch)
            {
                auto Fit=Live;
                if(Lift.Resolve(Fit))return SolvePose(Output,Fit,&Lift);
            }
            return SolvePose(Output,Live,nullptr);
        }
        bool SolvePose(FPoseContext& Output,const FRidgePose& P,const FPatrolElevation* Elevation)
        {
            Output.ResetToRefPose();
            auto& Pose=Output.Pose;
            const FBoneContainer& Bones=Pose.GetBoneContainer();
            const auto& Ref=Bones.GetReferenceSkeleton();
            // A compact pose may legitimately omit unweighted display bones at a
            // reduced LOD. Solve in the reference skeleton and write only the
            // compact indices supplied by the engine.
            if(Ref.GetNum()<5||!Pose.GetNumBones())return true;
            // Rebind on a mesh or required-bones change. Keep this per proxy:
            // the shadow body, displays and practice dummies can use different meshes.
            if(BoundSkeleton!=&Ref||BoundSerial!=Bones.GetSerialNumber()||Rest.Num()!=Ref.GetNum())
            {
                Joints.Bind(Ref);
                Rest.Reset(Ref.GetNum());
                for(int32 I=0;I<Ref.GetNum();++I)
                {
                    const auto& Local=Ref.GetRefBonePose()[I];
                    const int32 Parent=Ref.GetParentIndex(I);
                    Rest.Add(Parent<0?Local:Local*Rest[Parent]);
                }
                BoundSkeleton=&Ref;
                BoundSerial=Bones.GetSerialNumber();
            }
            FList World=Rest;
            const int Pelvis=Joints.Pelvis,Spine=Joints.Spine,Chest=Joints.Chest,Neck=Joints.Neck,Head=Joints.Head;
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
            const FVector FloorAxis=P.TreadTilt.GetUpVector();
            const auto Height=[&](const FVector& Position)
            {
                return FVector::DotProduct(Position,FloorAxis)-P.TreadZero*FloorAxis.Z;
            };
            // Two rigid segments, a stable pole and a reachable goal. No bone stretching.
            auto Pair=[&](int A,int B,int C,FVector To,FVector Pole,FQuat Rotation,float Roll=0.f,float Grounded=0.f,double Pad=7.8)
            {
                const FVector From=Base(A).GetLocation();
                const double Upper=(Rest[B].GetLocation()-Rest[A].GetLocation()).Size();
                const double Lower=(Rest[C].GetLocation()-Rest[B].GetLocation()).Size();
                const auto Delta=To-From;
                const auto D=Delta.GetSafeNormal();
                const double Dist=FMath::Clamp(Delta.Size(),FMath::Abs(Upper-Lower)+.15,Upper+Lower-.035);
                To=From+D*Dist;
                const double Projection=(Dist*Dist+Upper*Upper-Lower*Lower)/(2.*Dist);
                FVector Lateral=(Pole-D*(Pole|D)).GetSafeNormal();
                if(Lateral.IsNearlyZero())Lateral=D.GetSafeNormal2D().IsNearlyZero()?FVector::ForwardVector:
                    FVector::CrossProduct(D,FVector::UpVector).GetSafeNormal();
                const auto Center=From+D*Projection;
                const double Radius=FMath::Sqrt(FMath::Max(0.,Upper*Upper-Projection*Projection));
                if(Grounded>.001f&&Radius>.01)
                {
                    // The elbow or knee may rotate about the two fixed end
                    // points. Choose the outside of that circle at pad height.
                    // This avoids solving the joint below the floor, or
                    // lifting a planted hand to compensate for the elbow.
                    const FVector Vertical=FloorAxis-D*(FloorAxis|D);
                    const double Incline=Vertical.Size();
                    if(Incline>.02)
                    {
                        const FVector Tangent=Vertical/Incline;
                        FVector Outward=FVector::CrossProduct(D,Tangent);
                        if(Outward.Y*Pole.Y<0.)Outward=-Outward;
                        const double Elevation=FMath::Clamp((Pad-Height(Center))/(Incline*Radius),-1.,1.);
                        const FVector AtFloor=Tangent*Elevation+Outward*FMath::Sqrt(1.-Elevation*Elevation);
                        Lateral=FMath::Lerp(Lateral,AtFloor,double(Grounded)).GetSafeNormal();
                    }
                }
                const auto Elbow=Center+Lateral*Radius;
                Aim(A,B,From,Elbow);Aim(B,C,Elbow,To);
                if(Roll>0.f)
                {
                    // Roll the sleeve about its own axis. The elbow and wrist
                    // stay at their solved points and the hooked hand keeps its orientation.
                    const auto Axis=(Rest[C].GetLocation()-Rest[B].GetLocation()).GetSafeNormal();
                    const auto Align=FQuat::FindBetweenNormals(Rotation.RotateVector(Axis),(To-Elbow).GetSafeNormal());
                    const auto Want=Align*Rotation*Rest[B].GetRotation();
                    World[B].SetRotation(FQuat::Slerp(World[B].GetRotation(),Want,Roll).GetNormalized());
                }
                World[C]=FTransform((Rotation*Rest[C].GetRotation()).GetNormalized(),To);
            };
            const float BodyPhase=P.Phase+P.SwingLag;
            const float Cycle=BodyPhase*2*PI;
            const float S=FMath::Sin(Cycle),K=FMath::Cos(Cycle);
            const float Resp=P.IdleTime*1.71f+.35f*FMath::Sin(P.IdleTime*.63f);
            const float Breath=FMath::Sin(Resp)*.87f+.13f*FMath::Sin(2*Resp-.63f);
            const float Low=Ease(P.Prone);
            const float Crouch=Ease(P.Crouch)*(1-Low)*(1-P.Slide);
            const float Settle=Bell(P.Prone);
            const float ShoulderLead=Ease((P.Prone-.04f)/.76f)-Low;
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
            const auto StepR=RidgeGait::Sample(BodyPhase,P.Run,P.Pace);
            const auto StepL=RidgeGait::Sample(BodyPhase+.5f,P.Run,P.Pace);
            const float Upright=(1.f-Low)*(1.f-Crouch)*(1.f-Up)*(1.f-P.Seat);
            const float Moving=Upright*Step;
            const float ForwardStride=Moving*Forward;
            const float Drive=Step*(1.f-.37f*P.Focus);
            // The stride counter-rotates hips and shoulders. A turn on the spot does
            // not: the head is already there, the shoulders follow and the hips last.
            // A shouldered rifle keeps the twist it had, the sights depend on it.
            const float Gait=Drive*Forward*FMath::Lerp(-4.5f*CounterBeat,StepR.PelvisYaw,Upright);
            const float Planted=P.Pivot*.68f,Loose=1.f-P.Carry;
            const float Cross=FMath::Lerp(-1.66f*Gait,
                ForwardStride*(StepR.ShoulderYaw-StepR.PelvisYaw)*(1.f-.58f*P.Carry-.2f*P.Focus),Upright);
            const float Twist=Gait+Planted+.3f*P.Stand;
            // Back-pedalling keeps the chest over the toes. Only acceleration,
            // not the entire upper-body bend, changes sign with travel.
            const float Driving=FMath::Max(Forward,0.f);
            // Only a free, grounded 06 shifts his shoulder line with the step.
            // Hands on gear, carrying, use and sight constraints retain control.
            const float FreeStride=bFieldKit?Moving*Loose*(1.f-P.Interact)*(1.f-P.Guard)*(1.f-P.Emit)*
                (1.f-P.Aid.Blend)*(1.f-P.Blade)*(1.f-P.TowGrip)*(1.f-P.PressHold)*(1.f-P.Sling):0.f;
            const float Walking=FreeStride*(1.f-P.Run)*Driving;
            const float LeadLook=FMath::Clamp(-P.Pivot*.40f+P.SideLoad*3.6f,-8.5f,8.5f)*
                FreeStride*(1.f-Ease(FMath::Abs(P.LookYaw)*.032f));
            // Counterbalance the pack even as it slows the stride. Keep
            // the walking, climbing and sighted poses independent of it.
            const float Burden=FMath::SmoothStep(.39f,.88f,P.GearLoad)*Run*Driving*
                (1.f-P.Focus)*(1.f-Up)*(1.f-P.Seat);
            // Sprint from the ankles and hips. A pack and a carried object
            // shift the centre of mass rearward at the same foot speed.
            // Keep both hand targets in their existing shoulder frame.
            const float Cruise=bFieldKit?Run*Driving*(1.f-Up)*(1.f-P.Seat)*(1.f-P.Focus)*
                (1.f-P.Interact)*(1.f-P.Aid.Blend)*(1.f-P.TowGrip):0.f;
            const float RollThrough=FMath::Cos(2.f*Cycle-2.f*PI*P.Support-.78f);
            const float PitchIn=Cruise*(3.3f+2.27f*P.Carry+1.39f*P.Pace+1.42f*P.GearLoad+
                .63f*RollThrough+1.4f*P.ForwardLoad);
            const float Shuffle=Moving*FMath::Abs(P.Right);
            const float Tilt=(Step*4.3f+Run*5.8f+Fast*5.f+Moving*3.9f*(1.f-.76f*P.Carry)+Moving*StepR.ChestPitch)*Driving
                +Moving*(1.f-Driving)*(7.f+2.4f*P.Run)+P.Impulse*5.2f*Forward+P.ForwardLoad*2.7f+8.f*Burden;
            // A walking hip rises over the straight support leg and sinks between steps, less so while aiming.
            // Only a run compresses in the middle of its stance. The crouched walk keeps its own line.
            const float Rise=(1.f-P.Run)*(1.f-Crouch);
            const float SupportLoad=FMath::Lerp(2.45f,6.3f,P.Run)+1.8f*P.Pace;
            const float Dip=Step*FMath::Lerp(4.7f+.9f*Rise+(1.7f-Rise*(3.f-1.3f*P.Focus))*LandingWeight,
                SupportLoad-StepR.Height*(.84f-.28f*P.Focus),Upright)+Shuffle*4.4f;
            const float Roll=Step*FMath::Lerp(-Push*2.7f,.59f*StepR.HipBank,Upright)+P.Right*Step*2;
            const float Sway=Step*FMath::Lerp(2.75f*Push,StepR.Sway+.58f*Push,Upright);
            FVector Hip(-9*Crouch-16*P.Slide-33*Low-(1.3f+2.1f*(1.f-Upright))*Step+P.Impulse*1.4+5*Settle,
                Reach*38+P.Lean*14.1+Sway+P.Right*Step+3.8*Settle+1.9*P.Turn,
                99.2f-Dip-43*Crouch-79*Low-53*P.Slide-14*P.Landing-10*P.Airborne-(13.2f-11.f*Crouch)*FMath::Abs(Reach));
            const float Flinch=(1.f-P.Faint)*(1.f-Up)*(1.f-.72f*Low)*(1.f-.9f*P.Slide);
            const auto Reaction=P.ImpactTurn.Offset.GetClampedToMaxSize(14.)*Flinch;
            const bool React=!Reaction.IsNearlyZero();
            Hip.Z-=FMath::Clamp(P.ImpactLoad.Offset.X,0.,6.5)*Flinch*(1.f-Low);
            // Feet stay planted while the weight passes from one hip to the
            // other. Breathing, the eyes and the hands run on different beats.
            const float Busy=P.Occupied()+Up;
            const float Quiet=Ease(1.f-1.8f*(Busy+FMath::Abs(P.Pivot)/40.f));
            const float Relax=bFieldKit?Quiet*(1.f-.66f*P.Carry):0.f;
            const float RestBlend=Relax*(1.f-P.Carry);
            // Nobody stands evenly on both feet. Rest on one leg, change over now
            // and then, and keep the slow sway on top of it.
            const float Long=FMath::Fmod(P.IdleTime,38.7f);
            const float Rested=1.f-2.f*(Ease((Long-3.1f)/1.6f)-Ease((Long-21.3f)/1.9f));
            // Turning on the spot does not shift the weight back, lift the arms or take the hands off the rig.
            const float ShortReady=P.Ready*P.SideDraw;
            const float Calm=bFieldKit?Ease(1.f-1.8f*(Busy+P.Handling()-ShortReady)):0.f;
            const float Stood=Calm*FMath::Max(Loose,P.Ready),Hang=Calm*Loose*Loose*(1.f-ShortReady);
            // At rest the ribcage settles a little ahead of the belt, with
            // the chin tucked. Keep the carrier and work poses on their marks.
            const float AtEase=P.bRig||P.bAtCounter?0.f:Hang*(1.f-Ease(P.SideDraw+P.Blade));
            // With a chest rig on, empty hands come up to its straps for a while. Whatever
            // interrupts that, they let go over a third of a second, not in one frame.
            const float Passed=FMath::Clamp(P.IdleTime-RigClock,0.f,.1f);RigClock=P.IdleTime;
            for(int I=0;I<2;++I)
            {
                const float Wanted=Hang*P.RigHold(I==0);
                RigHeld[I]=FMath::Clamp(Wanted,RigHeld[I]-Passed/.36f,RigHeld[I]+Passed/.9f);
            }
            const float Shift=2.1f*Stood*Rested+Relax*(1.66f*FMath::Sin(.81f*P.IdleTime)+.71f*FMath::Sin(.37f*P.IdleTime-1.56f));
            const float Drift=Relax*FMath::Sin(1.16f*P.IdleTime-.67f);
            const float Survey=Relax*RestLook(P.IdleTime,false);
            Hip+=FVector(-.41f*RestBlend+.38f*Drift-.65f*AtEase,Shift,1.12f*Quiet+.14f*Breath*Relax-.1f*FMath::Abs(Shift));
            Hip=FMath::Lerp(Hip,Wall.Hip,Up);
            Hip=FMath::Lerp(Hip,FVector(-14.,0.,18.6),P.Seat);
            Hip.Y+=P.FatigueLean*(3.+1.9*Push);
            Hip.Z-=P.FatigueLean*(1.4+2.5*FMath::Max(0.f,Push));
            // Give the forearms space by straightening the crouched trunk.
            // The hips stay low and the planted feet keep their targets.
            // Reach down from the hips while keeping the feet planted.
            // The seated shelf and floor require different amounts of flexion.
            // The operator shifts weight over the feet, then bends from the
            // hips for the outer part of the desk. Never stretch the arm bones.
            const float Scan=P.bReader?P.DeskReach:0.f;
            const float OverDesk=P.bReader?Scan:P.bWatchReach?P.DeskReach*FMath::SmoothStep(41.f,69.f,float(P.DeskPalm.Size2D())):0.f;
            const float FarReach=OverDesk*FMath::SmoothStep(62.f,81.f,float(P.DeskPalm.Size2D()));
            Hip+=P.DeskPalm.GetSafeNormal2D()*(8.f*OverDesk+4.f*FarReach);
            Hip.Z-=4.2f*Scan;
            const float DipToShelf=P.bShelfReach?Crouch*P.DeskReach*(1.f-FMath::SmoothStep(69.f,83.f,float(P.DeskPalm.Z))):0.f;
            const float Deep=DipToShelf*(1.f-FMath::SmoothStep(12.f,51.f,float(P.DeskPalm.Z)));
            Hip+=FVector(3.5f*DipToShelf,0.,-4.f*DipToShelf-8.5f*Deep);
            const float CrouchBend=FMath::Lerp(Crouch*(1.f-.65f*P.Crowded),1.52f,DipToShelf)+.6f*Deep;
            const float FaceWall=P.CoverYaw*P.Crowded*(1.f-Low);
            const FQuat Pelvic=Turn(8*P.Seat-13*OverDesk-6*FarReach-13*CrouchBend-75*Low-33*ShoulderLead-4*P.Slide-.43f*BendUp-.69f*PitchIn-Tilt*.18f-Moving*2.1f*(1.f-P.Carry)*Driving,Twist+Up*Wall.Twist+Shift*1.42f,Roll-Shift*.72f+Settle*5+P.Turn*2);
            // Move the body along the line between nosings. The rear leg
            // needs extra reach on ascent and the front leg on descent.
            const double Steps=P.Stairs.Weight();
            if(Steps>0.)
            {
                const double Line=P.Stairs.Nose(P.Stairs.Along);
                const double Support=Line+81.+P.Stairs.Down.X*1.75+LandingWeight+3.*(1.-P.Stride);
                Hip.Z=FMath::Lerp(Hip.Z,FMath::Min(Hip.Z,Support),Steps*(1.-Low));
                Hip.Z-=4.*Low*Steps;
            }
            // Lower the hips if a rigid two-segment leg would otherwise shorten its step.
            // Use this rig's actual bind lengths so the boot remains on the ground.
            if((Low<.1f||Steps>0.)&&P.Airborne<.12f&&P.Slide<.1f&&Up<.12f)
            {
                for(int I=0;I<2;++I)
                {
                    const int A=Joints.Side[I].Thigh,B=Joints.Side[I].Shin,C=Joints.Side[I].Foot;
                    if(A<0||B<0||C<0)return true;
                    const FVector Offset=Pelvic.RotateVector(Rest[A].GetLocation()-Rest[Pelvis].GetLocation());
                    const double Leg=FVector::Dist(Rest[A].GetLocation(),Rest[B].GetLocation())+
                        FVector::Dist(Rest[B].GetLocation(),Rest[C].GetLocation())-.42;
                    const double Span=FVector::DistSquared2D(Hip+Offset,P.Ankle[I]);
                    const double Roof=P.Ankle[I].Z+FMath::Sqrt(FMath::Max(0.,Leg*Leg-Span))-Offset.Z;
                    const double Excess=Hip.Z-FMath::Max(Roof,P.Stairs.Active()?57.:77.);
                    const double Soft=3.-2.57*Quiet;
                    if(Excess>-Soft)Hip.Z-=Excess>Soft?Excess:FMath::Square(Excess+Soft)/(4.*Soft);
                }
            }
            const float Reclined=FMath::Max(Low,Ease(P.Slide))*(1.f-Up)*(1.f-P.Seat);
            Hip=FMath::Lerp(Hip,P.OnTread(Hip),Reclined);
            const auto ClearWall=P.Stairs.Inset*(Steps*Ease(P.Prone/.37f));
            Hip+=ClearWall;
            const auto FloorTurn=FQuat::Slerp(FQuat::Identity,P.TreadTilt,Reclined);
            // Push off the trailing boot, then settle on the leading hip.
            // Use the actual motion phase so the pose is neutral on both ends.
            const float Bank=P.Dodge*Reclined;
            Hip+=FloorTurn.RotateVector(FVector(0,3.8*Bank,3.2*FMath::Abs(Bank)));
            World[Pelvis]=FTransform(FloorTurn*Turn(0,0,12.f*Bank)*Pelvic*Rest[Pelvis].GetRotation(),Hip);
            const float Mount=P.ShoulderMount();
            const float Weld=Mount*Ease(P.Focus);
            const float Handed=P.GripSide();
            // Offer the support shoulder to the fore-end. Keep the hip and
            // boots planted as the upper body settles forward into the sights.
            const float LeadShoulder=(13.f*Mount+8.f*Weld)*(1.f-.52f*Low);
            const float FollowPitch=P.TorsoPitch(Low,Crouch)*Weld;
            const float Bend=FollowPitch*.77f-7.5f*Weld*(1.f-Low-Crouch);
            Carry(Spine,Turn(1.85f*Relax*Breath-8*OverDesk-6*P.Seat-14*CrouchBend-10*P.LowerLook*(1-Low)*(1.f-P.Crowded)-.49f*Tilt-.31f*PitchIn-5*Low-18*ShoulderLead+8*P.Slide-.35f*BendUp,.46f*Cross-Planted*(.77f-.43f*Loose)+.2f*P.Stand-.66f*Up*Wall.Twist+.34f*FaceWall,23.5f*P.Lean+3*Reach-Roll*.6f-3*Step*P.Right+3.4f*P.SideLoad));
            if(AtEase>0.f)
                World[Spine].SetRotation((Turn(-2.9f*AtEase)*World[Spine].GetRotation()).GetNormalized());
            const float Exchange=P.ReloadWeight();
            if(P.bAtCounter)
                World[Spine].SetRotation((Turn(-17.f+.56f*Breath)*World[Spine].GetRotation()).GetNormalized());
            if(Mount>0.f)
                World[Spine].SetRotation((Turn(.58f*Bend,Handed*LeadShoulder*.42f,-4.5f*Handed*Weld)*World[Spine].GetRotation()).GetNormalized());
            if(React)
                World[Spine].SetRotation((Turn(.54*Reaction.X,.54*Reaction.Y,.54*Reaction.Z)*World[Spine].GetRotation()).GetNormalized());
            // The rib cage catches the body as weight reaches the heel.
            // Keep this above the pelvis, independent of planted foot IK.
            const float Catch=Walking*(2.42f+.74f*FMath::Sin(2.f*Cycle-.62f))+FreeStride*P.ForwardLoad*1.26f;
            Carry(Chest,Turn(-8*CrouchBend-2.8f*Exchange-.33f*Tilt+Breath*1.1f-.22f*BendUp-Catch,.54f*Cross-Planted*(.89f-.47f*Loose)+.2f*P.Stand-.63f*Up*Wall.Twist+P.WorkYaw*.35f-1.66f*Shift+.22f*Survey+.4f*FaceWall+
                P.GripSide()*(P.Single*13.f+P.Cast*16.f-6.f*Exchange)-P.Turn*5,14.2f*P.Lean+Reach*3+Roll*.33f+1.78f*Shift));
            if(Mount>0.f)
                World[Chest].SetRotation((Turn(.42f*Bend,Handed*LeadShoulder*.58f,-2.f*Handed*Weld)*World[Chest].GetRotation()).GetNormalized());
            if(React)
                World[Chest].SetRotation((Turn(.46*Reaction.X,.46*Reaction.Y,.46*Reaction.Z)*World[Chest].GetRotation()).GetNormalized());
            Carry(Neck,Turn(-21*P.Faint+14*Crouch+.51f*Tilt+.49f*PitchIn+25*Low-13*P.Slide+BendUp*.51f-5.f*Weld,P.LookYaw*.23f+.32f*Survey-Handed*LeadShoulder+.38f*LeadLook,-6.f*P.Lean-.63f*Shift-Handed*9.f*Weld));
            const FVector HeadBase=Base(Head).GetLocation();
            World[Head]=FTransform(Turn(P.LookPitch*.7f-10*Low-7.5f*Exchange+Breath*.5f-.34f*BendUp-.14f*Tilt+1.3f*Drift-.17f*FMath::Abs(Survey)-3.f*AtEase-1.95f*Walking-.23f*Catch-.25f*PitchIn,P.LookYaw*.86f+LeadLook+P.Pivot*(.16f-.21f*Loose)+.8f*P.Stand+Survey+1.21f*Drift,5*P.Lean+S*Step+.37f*Shift)*Rest[Head].GetRotation(),HeadBase);
            const float Flutter=FMath::Sin(Cycle*2-.73f)*Step;
            if(Weld>0.f)
                World[Head].SetRotation((Turn(-6.f*Weld+FollowPitch*.19f,Handed*9.f*Weld,Handed*19.f*Weld)*World[Head].GetRotation()).GetNormalized());
            const FPatrolMount MountFrame(P,World[Neck].GetLocation(),HeadBase,bFieldKit);
            if(MountFrame.Blend>0.f)
            {
                World[Head].SetLocation(MountFrame.Head);
                World[Head].SetRotation(FQuat::Slerp(World[Head].GetRotation(),
                    MountFrame.Rotation*Rest[Head].GetRotation(),MountFrame.Blend));
            }
            if(React)
            {
                const float Nod=FMath::Clamp(P.ImpactLoad.Offset.Y,-2.,10.)*Flinch;
                World[Head].SetRotation((Turn(.72*Reaction.X-Nod,.6*Reaction.Y,.6*Reaction.Z)*World[Head].GetRotation()).GetNormalized());
            }
            const FQuat Torso=World[Chest].GetRotation()*Rest[Chest].GetRotation().Inverse();
            const int PackBone=Joints.Pack;
            Carry(PackBone,Turn(2.2f*Flutter-.63f*RollThrough*Cruise,1.4f*S*Run,1.19f*K*Cruise));
            if(bFieldKit&&P.bPack&&PackBone>=0)
            {
                // Gravity settles the load toward the waist when prone.
                // In a high crouched sight picture the helmet skirt also
                // needs clearance at the nape as the shoulders roll forward.
                const double Tip=Crouch*FMath::SmoothStep(4.f,37.f,P.WorkPitch);
                // The bedroll sits above the small packs. Let the load settle
                // farther down the spine as the elbows lift the prone torso.
                // It must not bob independently each time the head turns.
                const double RollSettle=P.PackTier==3?Low*FMath::SmoothStep(8.f,39.f,P.WorkPitch):0.;
                const double Drop=(P.PackTier==1?6.:8.6)*Low+4.6*Tip+2.4*RollSettle+
                    (P.PackTier<3?1.7*Low:0.);
                World[PackBone].AddToTranslation(Torso.RotateVector(FVector(-(P.PackTier<3?1.45:1.)*Low-1.4*Tip-1.6*RollSettle,0.,-Drop)));
            }
            Carry(Joints.Crest,Turn(-Step*K));
            Carry(Joints.Tail_01,Turn(3*Breath+3.4f*Flutter-9*Run-8*Fast-10*P.Airborne-4*Low-.44f*BendUp,5*S*Step+4*P.Lean));
            Carry(Joints.Tail_02,Turn(2*Breath+5.7f*Step*FMath::Sin(Cycle*2-1.54f)-10*Crouch-15*P.Airborne-38*Low,6*Step*FMath::Sin(Cycle-.85f)));
            Carry(Joints.Tail_03,Turn(3*Breath+7.8f*Step*FMath::Sin(Cycle*2-2.47f)-18*Low,6*Step*FMath::Sin(Cycle-1.42f)+4*P.Lean+P.Impulse*3));
            // Evaluate both clavicles before either wrist chooses a target.
            // The field jacket needs room at the armpit. A planted forearm
            // (prone, sliding or climbing) already has its own constraints.
            const float ArmClearance=bFieldKit?(1.f-Up)*(1.f-P.Slide)*(1.f-Low):0.f;
            for(int Side:{-1,1})
            {
                const int Clavicle=Joints.Side[Side<0?0:1].Clavicle;
                if(Clavicle<0)return true;
                const float Swing=-Side*CounterBeat*Forward;
                // The supporting shoulder follows the fore-end. Prone, or looking
                // up, the arm alone is too short and the palm left the handguard.
                const float Stretch=P.bSightFrame?P.Carry*(1.f-P.MainContact(Side))*(1.f-Exchange)*
                    (1.f-Ease(FMath::Max(P.Single,P.Cast)))*FMath::Max(Low*FMath::SmoothStep(-25.f,10.f,P.WorkPitch),
                        FMath::SmoothStep(8.f,44.f,P.WorkPitch)):0.f;
                Carry(Clavicle,Turn(3.5f*Step*Swing+Relax*Breath*1.35f,Side*1.5f*P.Carry*(1-Run)-2.7f*Run*CounterBeat+.54f*Shift-Side*24.f*Stretch,Side*3.6f*AtEase));
                auto& Joint=World[Clavicle];
                const float Main=P.MainContact(Side);
                if(FreeStride>.001f)
                {
                    // The shoulder blade rides the ribs before the elbow
                    // reaches its extreme. Keep the support shoulder planted.
                    const float ArcArm=FMath::Clamp((Side<0?StepL:StepR).Arm/15.f,-1.f,1.f);
                    const float AdvanceArm=Driving*FreeStride*(1.f-.40f*P.Run);
                    const float BreathLift=.25f*Breath+.36f*ArcArm*ArcArm;
                    const FVector SlideAlong(.79*ArcArm+.56,-Side*.53*ArcArm,BreathLift-.36+.13*Side);
                    Joint.SetLocation(Joint.GetLocation()+Torso.RotateVector(SlideAlong)*AdvanceArm);
                }
                if(ArmClearance>0.f)
                {
                    // Reach around the lapel. On a peek move the leading
                    // shoulder forward instead of exposing more of the arm.
                    const float LapelReach=(1.f-Main)*P.Carry*float(!P.bSightFrame);
                    const float Tucked=FMath::Max(0.f,Side*P.Lean);
                    const double Spread=3.*(1.f-Mount)+Mount*(Main*.65+(1.f-Main)*(.30+P.LowerLook*1.12)+Bell(P.SwitchHands)*.8);
                    // A raised support arm rolls the scapula up and around
                    // the ribs. Let the clavicle travel with that reach; yaw
                    // alone pulls the sleeve into the collar at high pitch.
                    const float Lift=Stretch*Mount*(1.f-Crouch);
                    const FVector ShiftArm(6.*LapelReach+4.*Tucked*Main+.7*Lift,
                        Side*((1.f-Tucked)*Spread-1.2*Tucked*Main+2.1*Lift),.65*Lift-LapelReach);
                    Joint.SetLocation(Joint.GetLocation()+Torso.RotateVector(ShiftArm)*ArmClearance);
                }
                if(Mount>0.f)
                {
                    const float LookUp=FMath::SmoothStep(3.f,33.f,P.WorkPitch);
                    FVector Seat(2.8+1.36*LookUp*(1.f-Low),0,1.6-2.4*LookUp*Low);
                    if(bFieldKit)
                    {
                        // The neck has already reached its limit at -46 degrees.
                        // Follow the actual pitch to roll the shoulder forward
                        // without crossing the stock as the view dips further.
                        const float TuckIn=Crouch*FMath::SmoothStep(13.f,39.f,FMath::Abs(P.PackPitch))*(1.f-Bell(P.SwitchHands));
                        const float SeatDrop=FMath::SmoothStep(12.f,70.f,-P.PackPitch)*Crouch;
                        const float Inside=TuckIn*(2.65f-2.95f*FMath::SmoothStep(28.f,64.f,-P.PackPitch))+
                            Low*FMath::SmoothStep(-26.f,-11.f,P.PackPitch);
                        Seat+=FVector(3.*SeatDrop+1.03*Low+.56*Low*FMath::SmoothStep(2.f,17.f,-P.WorkPitch),Side*(P.StockClearance(Low,Crouch)-Inside),1.22*SeatDrop);
                    }
                    Joint.SetLocation(Joint.GetLocation()+FVector((1-Main)*2.9,Side*2.2,1.2)*Mount+(Seat*Weld+MountFrame.Shoulder)*Main);
                    Joint.SetRotation((Turn(0,-Side*11.f*(1-Main)*Mount,-Side*23.f*Main*Weld)*Joint.GetRotation()).GetNormalized());
                }
            }
            // Pair() clamps each wrist on its own. When two hands share one prop and
            // only one of them is cut short, the thumb leaves the round and the prop
            // slides in the palm. Bring the shared origin into both arms first.
            FVector ArmRoot[2];
            double ArmSpan[2];
            FVector WeaponPalms[2];
            for(int I=0;I<2;++I)
            {
                const int A=Joints.Side[I].Arm,B=Joints.Side[I].Forearm,C=Joints.Side[I].Hand;
                if(A<0||B<0||C<0)return true;
                ArmRoot[I]=Base(A).GetLocation();
                ArmSpan[I]=FVector::Dist(Rest[A].GetLocation(),Rest[B].GetLocation())+
                    FVector::Dist(Rest[B].GetLocation(),Rest[C].GetLocation())-.5;
                // Keep a small bend for absorbing contact on the downhill knee.
                // Both palms move with the same rifle, even on the long runout.
                ArmSpan[I]-=Ease(P.Slide)*(1.4+2.8*P.Kneel);
                const int GripSide=I?1:-1;
                WeaponPalms[I]=P.GripTarget(GripSide);
                if(GripSide*P.HandSide<0&&P.HandContact()>0.f)
                {
                    const float Touch=P.HandContact();
                    WeaponPalms[I]=FMath::Lerp(WeaponPalms[I],P.MagazineMotion().TransformPosition(P.MagazinePalm()),Touch)+
                        FVector(0,-P.HandSide*3.2,-3.4)*double(4*Touch*(1-Touch));
                }
                if(GripSide*P.HandSide<0&&P.BoltPhase>=0.f)
                {
                    const float PullWeight=P.BoltReach();
                    const auto Around=FVector(1.4,-P.HandSide*4.9,P.BoltPhase<.4f?1.2:2.7);
                    WeaponPalms[I]=FMath::Lerp(WeaponPalms[I],P.BoltPalm(),PullWeight)+Around*(4.f*PullWeight*(1.f-PullWeight));
                }
            }
            const auto WithinArms=[&](FVector Shared,const FVector& Left,const FVector& Right)
            {
                // Working hand first, so a left-handed solve mirrors a right-handed one.
                bool Moved=false;
                for(int N=0;N<24;++N)
                {
                    const int I=(N&1)^(P.HandSide>0?1:0);
                    const FVector Line=Shared+(I?Right:Left)-ArmRoot[I];
                    if(Line.SizeSquared()>ArmSpan[I]*ArmSpan[I])
                    {
                        Shared-=Line*(1.-ArmSpan[I]/Line.Size());
                        Moved=true;
                    }
                    if(N&1)
                    {
                        if(!Moved)break;
                        Moved=false;
                    }
                }
                return Shared;
            };
            FVector PressBase=FVector::ZeroVector;
            if(P.PressHand>0.f||P.PressHold>0.f)
            {
                const auto Facing=P.PackingFacing();
                const auto EyeAt=MountFrame.Eye;
                const auto HeadFrame=P.PackingFrame();
                // Keep the sightline open. The support arm yields a little to
                // each stroke, then resets its grip when the other hand leaves.
                // Retract about a point on the upper magazine. Scaling the
                // vector to its base would sweep the feed across the reticle
                // as the elbows fold, even though the round is not moving.
                const FVector PivotAt=HeadFrame.RotateVector(FVector(0,0,5.4));
                const FVector Origin=EyeAt-PivotAt;
                const FVector Ahead=PivotAt+HeadFrame.RotateVector(FVector(
                    41.8-2.4*Crouch-3.*Low+.56*P.BatchShift-.45*P.Pressure(),
                    -P.HandSide*(4.75+.64*P.BatchShift+1.54*P.ReturnPocket),
                    -18.25+1.35*Low+.25*Breath-.48*P.Pressure()-.93*P.ReturnPocket));
                const FVector Working=Facing.RotateVector(P.FeedPoint())-P.WorkingTurn().RotateVector(P.ThumbPad());
                const FVector Holding=Facing.RotateVector(P.SupportOffset());
                const FVector Wrists[2]={P.HandSide>0?Holding:Working,P.HandSide>0?Working:Holding};
                // First along the line of sight, so the work keeps its place on
                // screen, then whatever sideways remainder the arms still need.
                double Near=1.;
                for(int I=0;I<2;++I)
                {
                    const FVector From=Origin+Wrists[I]-ArmRoot[I];
                    const double Square=Ahead|Ahead,Half=From|Ahead;
                    const double Root=Half*Half-Square*((From|From)-ArmSpan[I]*ArmSpan[I]);
                    Near=FMath::Min(Near,Root>0.?(FMath::Sqrt(Root)-Half)/Square:0.);
                }
                // Pull both hands in together before a prone, downward stroke
                // reaches the floor. Keep the lip and thumb at full scale.
                if(Ahead.Z<-.01)Near=FMath::Min(Near,(Origin.Z-8.)/-Ahead.Z);
                PressBase=WithinArms(Origin+Ahead*FMath::Max(.42,Near),Wrists[0],Wrists[1]);
            }
            // Evaluate the treated side first so either hand can use the
            // actual supported joint, including a cross-body reach.
            const int CareLeg=P.Aid.Blend>0.f?P.Aid.LegSide():0;
            const float FootFree=CareLeg?1.f-Ease(P.Stride*2.f+P.Airborne+Up+P.Seat+P.Prone+P.Slide):0.f;
            const float Offer=FootFree*P.Aid.Blend*(FMath::SmoothStep(.22f,.48f,P.Aid.Phase)-FMath::SmoothStep(.69f,.91f,P.Aid.Phase));
            for(int Order:{-1,1})
            {
                const int Side=(CareLeg?CareLeg>0:P.Aid.Blend>0.f&&P.Aid.Side<0.f)?-Order:Order;
                const bool L=Side<0;
                const int Thigh=Joints.Side[L?0:1].Thigh,Shin=Joints.Side[L?0:1].Shin,Foot=Joints.Side[L?0:1].Foot;
                const int Clav=Joints.Side[L?0:1].Clavicle,Arm=Joints.Side[L?0:1].Arm,Elbow=Joints.Side[L?0:1].Forearm,Hand=Joints.Side[L?0:1].Hand;
                if(Thigh<0||Shin<0||Foot<0||Clav<0||Arm<0||Elbow<0||Hand<0)return true;
                Carry(Joints.Side[L?0:1].Temple,Turn(2*S*Step+8*Low,2*K*Step));
                // Carry the fitted sclera with the head. A rotating patch pierced
                // the lids in diagonal gaze, particularly during the closing blink.
                Carry(Joints.Side[L?0:1].Eye,FQuat::Identity);
                const int I=L?0:1;
                const float Phase=FMath::Frac(P.Phase+(L?.5f:0.f));
                // One hand pulls as the other recovers; the opposite knee
                // folds out to the side. Derive the pull from distance so a
                // braced palm stays still during its part of the crawl.
                const float Crawl=Ease(Step*1.78f);
                const float Return=FMath::Clamp((Phase-.368f)/.632f,0.f,1.f);
                const float PalmDraw=54.f*(.184f-Phase+Ease(Return))*Crawl;
                const float Lift=Bell(Return)*Crawl;
                const float KneeDrive=FMath::Frac(Phase+.54f);
                const float PushLeg=FMath::Max(0.f,float(-Side*Bank));
                const float GatherLeg=FMath::Max(PushLeg,Ease(.5f+.5f*FMath::Cos(2*PI*KneeDrive))*Crawl);
                FVector Ankle=P.Ankle[I];
                const float Flight=FMath::Clamp((P.Arc+1)*.5f,0.f,1.f);
                // A hop, not a tuck jump: the legs trail and gather only a little.
                const FVector AirStep(L?-5.f+5.f*Flight:-12.f,Side*11.7f,6.62f+(L?3:2)+Flight*(L?3:6));
                Ankle=FMath::Lerp(Ankle,AirStep,P.Airborne);
                // Slide one knee out behind the pelvis while the other leg
                // still supports the body. From standing, bring the hips
                // down before the forward foot leaves its starting point.
                const float HighDrop=1.f-Ease(P.Crouch);
                const float PlantUntil=(L?.19f:.12f)+HighDrop*(L?.12f:.04f);
                const float Trail=Ease((P.Prone-PlantUntil)/((L?.96f:.86f+.09f*HighDrop)-PlantUntil));
                // On ascent shorten the rear reach so the cuff can clear the
                // edge without straightening the leg through the lower tread.
                const double TreadDraw=Steps*(5.+10.*FMath::Max(0.,-P.Stairs.Down.X));
                Ankle=FMath::Lerp(Ankle,P.OnTread(FVector(-121.+TreadDraw+17.*GatherLeg,Side*(25.+6.*GatherLeg)-6.*Bank,18.+3.1*GatherLeg))+ClearWall,Trail);
                Ankle=FMath::Lerp(Ankle,Wall.Ankle[I],Up);
                Ankle=FMath::Lerp(Ankle,FVector(L?56.:48.,Side*19.,7.),P.Seat);
                auto Pole=FMath::Lerp(FVector(1,Side*FMath::Lerp(.16f+.075f*Crouch-.07f*Run+.2f*P.Airborne,Wall.Knee[I],Up),.1),FVector(.1,Side*1.2,-.65),Ease(Trail));
                // Open the knee on the mounted side as the fore-end sweeps
                // down past it. The foot stays planted, including during H.
                // The legs see the final gun angle, including the extra
                // upper-body bend beyond the neck's independent travel.
                const float OpenKnee=Crouch*Weld*P.MainContact(Side)*FMath::SmoothStep(24.f,56.f,-Live.PackPitch);
                const float Stagger=Crouch*(1.f-P.Stride)*(1.f-Low);
                const float Front=FMath::SmoothStep(-14.f,9.f,float(Ankle.X));
                Pole.Y+=Side*(.10f*Stagger+(.48f+.42f*Front)*OpenKnee);
                if(P.LeadBoot!=I)Pole=FMath::Lerp(Pole,FVector(.68,Side*.26,-1),P.Slide);
                if(CareLeg==Side&&Offer>0.f)
                {
                    // Keep the supporting boot planted. Moving or going prone
                    // smoothly hands the other foot back to locomotion.
                    const FVector HipAt=World[Thigh].GetLocation();
                    Ankle=FMath::Lerp(Ankle,HipAt+FVector(24.,Side*6.,-35.),Offer);
                    Pole=FMath::Lerp(Pole,FVector(.78,Side*.25,1.),Offer);
                }
                const float Toe=FMath::Lerp(P.FootPitch[I]-P.Airborne*(L?9:25),Wall.Pitch[I],Up);
                Pole=FMath::Lerp(Pole,FVector(.24,Side*.42,1.),P.Seat);
                // Resting weight shifts belong to the pelvis. Applying
                // them to the shoe twisted a planted tread on every stop.
                const auto Level=P.TreadTilt*Turn(Toe+P.Seat*28,P.FootYaw[I]+Side*(4.5f+4*Crouch-3*Run));
                if(P.Stairs.Active()&&Trail<.001f&&P.Airborne<.05f)
                    Ankle.Z=FMath::Max(Ankle.Z,RidgeGait::StairSole(P.Stairs,Ankle,Level,P.BallPitch[I],L));
                // Drop onto the rear knee while the other foot still has a
                // purchase, then hand the weight over to both knees and palms.
                const float KneeDown=Ease((P.Prone-(L?.44f:.195f)-HighDrop*(L?.05f:.19f))/(L?.255f:.17f));
                const float KneeFloor=FMath::Max(KneeDown,P.LeadBoot==I?0.f:Ease(P.Slide))*(1.f-Up)*(1.f-P.Seat);
                // More of the cupped knee shell faces the ground when
                // upright on one knee than when both knees lie outwards.
                Pair(Thigh,Shin,Foot,Ankle,Pole,Level,0.f,KneeFloor,7.8+1.81*P.Slide);
                const float FoldFoot=Ease((P.Prone-.025f)/.345f)*(1.f-Up)*(1.f-P.Seat);
                if(FoldFoot>.001f)
                {
                    // A prone boot unwinds with the tibia. Its long axis
                    // turns out as the leg settles. Rotate the shin by the
                    // same axial component so the tongue meets the cuff.
                    const float RollOut=Ease((P.Prone-.15f)/.65f);
                    const FVector Facing=FMath::Lerp(FVector(1.,Side*.16,-.14),
                        FVector(-.33,Side*.97,-.28-.14*GatherLeg),RollOut);
                    const double Gather=Height(Ankle);
                    // The front of the cup carries a kneel. The side of
                    // the knee takes over as the thigh rolls out flat.
                    const double Landing=9.46-1.00*Ease((P.Prone-.318f)/.241f)+.37*Ease((P.Prone-.65f)/.16f)
                        -1.03*Ease((P.Prone-.88f)/.12f)+HighDrop*1.25*(1.-Ease((P.Prone-.68f)/.24f))
                        -.84*Bell((P.Prone-.54f)/.34f)*Bell(P.Crouch);
                    const float ToeBend=RidgeArticulation::ToeHinge(P,I);
                    for(int Pass=0;Pass<3;++Pass)
                    {
                        const FVector Axis=(World[Shin].GetLocation()-World[Foot].GetLocation()).GetSafeNormal();
                        const auto Across=FRotationMatrix::MakeFromZX(Axis,P.TreadTilt.RotateVector(Facing)).ToQuat()*Turn(-9.f*RollOut);
                        const auto Aligned=FQuat::FindBetweenNormals(Level.GetUpVector(),Axis)*Level;
                        const auto Unfurl=FQuat::Slerp(Aligned,Across,double(RollOut));
                        const auto Boot=FQuat::Slerp(Level,Unfurl,double(FoldFoot)).GetNormalized();
                        const double Support=RidgeGait::BootSupport(P.TreadTilt.Inverse()*Boot,ToeBend,L)+.09*HighDrop*(1.-Ease((P.Prone-.87f)/.13f));
                        const double Raise=(L?4.:7.)*KneeDown*Bell(Trail)+1.7*GatherLeg*Ease((P.Prone-.62f)/.32f);
                        const double Target=FMath::Lerp(FMath::Max(Gather,Support),Support+Raise,
                            double(Ease(P.Prone/.17f)));
                        // Moving laterally against an inclined normal on
                        // each pass can knock the sole across a vertical riser.
                        Ankle+=FMath::Lerp(FloorAxis,FVector::UpVector,Steps)*(Target-Height(Ankle));
                        if(P.Stairs.Active())
                        {
                            const auto RefAxis=(Rest[Shin].GetLocation()-Rest[Foot].GetLocation()).GetSafeNormal();
                            const auto AlignedShin=FQuat::FindBetweenNormals(Boot.RotateVector(RefAxis),Axis)*Boot;
                            const auto ShinTurn=FQuat::Slerp(World[Shin].GetRotation()*Rest[Shin].GetRotation().Inverse(),
                                AlignedShin,.76f*FoldFoot);
                            const double StepHeight=RidgeGait::StairSole(P.Stairs,Ankle,Boot,ToeBend,L,&ShinTurn);
                            // Transfer weight one foot at a time. An imaginary
                            // ramp can be a full riser above the actual tread.
                            const double Swing=L?Bell((P.Prone-.54f)/.42f):Bell((P.Prone-.17f)/.36f);
                            // The trailing cuff clears the uphill lip before
                            // the toe takes the load from the forward leg.
                            const double CuffLift=L?0.:.8*FMath::Max(0.,-P.Stairs.Down.X)*Bell((Trail-.68f)/.28f);
                            Ankle.Z=FMath::Lerp(Ankle.Z,StepHeight+Raise*Swing*.33+CuffLift,
                                FMath::Max(Steps,double(Ease(Trail))));
                        }
                        const double KneeLift=Steps*2.7*Bell(Trail);
                        Pair(Thigh,Shin,Foot,Ankle,Pole,Boot,0.f,KneeFloor,Landing+KneeLift);
                    }
                    const FQuat Sole=World[Foot].GetRotation()*Rest[Foot].GetRotation().Inverse();
                    const auto RestAxis=(Rest[Shin].GetLocation()-Rest[Foot].GetLocation()).GetSafeNormal();
                    const auto Axis=(World[Shin].GetLocation()-World[Foot].GetLocation()).GetSafeNormal();
                    const FQuat Calf=FQuat::FindBetweenNormals(Sole.RotateVector(RestAxis),Axis)*Sole;
                    World[Shin].SetRotation(FQuat::Slerp(World[Shin].GetRotation(),Calf*Rest[Shin].GetRotation(),.76f*FoldFoot).GetNormalized());
                }
                const float Swing=-Side*CounterBeat*Forward;
                const FVector Shoulder=Base(Arm).GetLocation();
                // A free forearm balances the forward lean. Keep its travel
                // relative to the shoulder, independent of the sight socket.
                const float CounterReach=FMath::Clamp(-P.LookPitch/40.f,-.65f,1.f);
                const float Holding=(P.bField?0.f:P.Carry)*(Side*P.HandSide>0?1.f:0.f)*(1-Up)*(1-Run)*(1-P.Airborne);
                const float Beat=-Side*FMath::Cos(Cycle+.18f)*Forward;
                FVector Offset(5+Step*Swing*17,
                    Side*(9.1+.75*Breath+3*Crouch)-P.Right*Step*4,
                    -45+Step*(3+4*Swing*Swing)+5*Crouch);
                Offset+=RestBlend*FVector(2.3+.85*Breath+Side*1.1*Drift,Side*(1.3+.48*Drift),1.4+.56*Breath);
                // An idle arm hangs nearly straight beside the thigh, each on its own beat.
                Offset+=Hang*FVector(-3.1,Side*2.1,-3.7+Side*.5*Drift);
                // Let the forearm fall slightly forward, fingers alongside
                // the front of the thigh, without the raised-weapon flare.
                Offset+=AtEase*FVector(4.5-.28*Side*Shift,-Side*2.9,1.05);
                const float Trailing=AtEase*FMath::Clamp(P.Pivot,-24.f,24.f);
                Offset.X+=Side*(.71*Shift-.23*Trailing);
                const float Ahead=.5f+.5f*Swing;
                const float Curl=Ahead*Ahead;
                const FVector Pump(11+Swing*(20+4.8f*Fast)+4.7f*Ahead,Side*(9.f-9.f*Curl+Fast-1.8f*Beat),
                    -33+19.f*Curl+4.f*Beat+4*Fast);
                FVector Palm=Shoulder+FMath::Lerp(Offset,Pump,Run);
                // Retarget upper and lower arm directions separately. The elbow
                // follows the captured swing, then yields to an active hand task.
                const auto& PoseSample=L?StepL:StepR;
                const float ReachArm=Moving*(1.f-P.Carry)*(1.f-P.Interact)*(1.f-P.Guard)*(1.f-P.Emit)*
                    (1.f-P.Aid.Blend)*(1.f-P.Blade)*(1.f-P.TowGrip);
                const auto Link=[&](float Pitch,float Across,double Span)
                {
                    const float R=FMath::DegreesToRadians(Pitch);
                    const double ArcLength=FMath::Sqrt(FMath::Max(0.,Span*Span-Across*Across));
                    return FVector(ArcLength*FMath::Sin(R),Side*Across,-ArcLength*FMath::Cos(R));
                };
                const float SweepArm=PoseSample.Arm*Forward*(1.f-.19f*Burden)-P.Right*Side*CounterBeat*8.f+.85f*P.Impulse;
                const float FoldArm=FMath::Lerp(17.f+P.Run*57.f,PoseSample.Forearm,.88f);
                const float BraceAngle=28.f+P.Run*32.f+SweepArm*.64f+3.3f*Push*Side;
                // On 06 the bent forearm used to cancel the entire backswing.
                // Rotate both segments together about the shoulder on the
                // trailing half of a walk, preserving elbow flex and wrist lag.
                const float BackSwing=9.5f*Driving*(1.f-P.Run)*FMath::SmoothStep(-6.f,10.f,-PoseSample.Arm);
                // The elbow rounds the holster at mid swing. Once it
                // clears the thigh the wrist arcs in towards the buckle.
                const float Diagonal=FMath::SmoothStep(-8.f,13.f,PoseSample.Arm);
                const float CurveIn=Walking*(P.bRig?1.85f:3.66f)*Diagonal;
                const float WristLag=Walking*Side*FMath::Sin(Cycle+.12f);
                const float ForwardArm=FMath::Lerp(BraceAngle,FoldArm,Driving)-BackSwing
                    +1.7f*WristLag-1.54f*Walking*(1.f-Diagonal)+FreeStride*P.ForwardLoad*2.6f;
                // The reference already captures upper-arm extension.
                // Keep wrist clearance at the elbow, not a second full backswing.
                const FVector Humerus=Link(SweepArm-.45f*BackSwing,5.2f+.58f*PoseSample.ElbowWide+3.4f*Shuffle,
                    FVector::Dist(Rest[Arm].GetLocation(),Rest[Elbow].GetLocation()));
                const FVector Ulna=Link(ForwardArm,.88f*PoseSample.WristWide-1.7f*P.Run-CurveIn+.47f*WristLag,
                    FVector::Dist(Rest[Elbow].GetLocation(),Rest[Hand].GetLocation()));
                Palm=FMath::Lerp(Palm,Shoulder+Humerus+Ulna,ReachArm);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(22+Swing*11*Step,Side*11,-24),Crouch);
                // Off the ground the arms balance, they do not pump: up a little with the
                // push, open on the way down, ready for the landing. Not a mirror image.
                const float Fall=P.Airborne>0.f?P.AirDrop/P.Airborne:0.f;
                Palm=FMath::Lerp(Palm,Shoulder+FMath::Lerp(FVector(L?9:5,Side*(L?16:18),L?-34:-35),
                    FVector(L?4:8,Side*(L?20:18),L?-32:-30),Fall),Ease(P.Airborne));
                const float Rigged=Ease(RigHeld[I]);
                const float Belt=bFieldKit?RestHand(P,L):0.f;
                // Arc around the thigh on the way up. The elbow stays out
                // while the palm settles back against the belt line.
                const auto HipRest=Hip+Pelvic.RotateVector(FVector(12.9,Side*16.7,4.3));
                Palm=FMath::Lerp(Palm,HipRest,Belt)+FVector(6.,Side*3.6,0.)*(4.f*Belt*(1.f-Belt));
                // Seat the curled fingers on the exposed webbing above the pouch lids.
                // The same upper strap runs over all three vest and carrier sizes.
                Palm=FMath::Lerp(Palm,World[Chest].GetLocation()+Torso.RotateVector(FVector(25.99,Side*11.01,2.964))+
                    FVector(3.,Side*15.,0.)*double(4.f*Rigged*(1.f-Rigged)),Rigged);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(21+Swing*Step*15,Side*6,-26+Breath),Holding);
                Palm=FMath::Lerp(Palm,Shoulder+FVector(34,Side*5,-13),P.Interact*(L?.35f:1.f));
                const bool Device=Side*P.HandSide>0;
                if(Device)Palm=FMath::Lerp(Palm,Shoulder+FVector(46,Side*3,-6),P.Emit);
                Palm=FMath::Lerp(Palm,Shoulder+(Device?FVector(22,-Side*9,2):FVector(23,-Side*11,-13)),P.Guard);
                const FVector OnGround(34.+Forward*PalmDraw,Side*(22.+4.*Lift)+P.Right*PalmDraw,5.9+7.*Lift);
                Palm=FMath::Lerp(Palm,P.OnTread(OnGround),Low);
                Palm=FMath::Lerp(Palm,P.OnTread(FVector(49+Side*4,Side*23,8+3*Side)),Settle);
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
                    const float Travel=P.RunHold*(1-P.Airborne)*(1-P.Slide)*(1-Crouch)*(1-Low)*(1-Focused)*(1-Exchange);
                    const float Along=32+Focused*4-7.8f*Travel-3*P.Interact-7*Handoff-2.55f*P.Emit;
                    // Roll the outside wrist in behind the cheek before the head
                    // clears the corner. The support hand, weapon, and muzzle follow
                    // the same pivot. Keep the settled irons exactly on their axis.
                    const float Fold=FMath::SmoothStep(.04f,.78f,P.Lean*P.GripSide())*
                        (1.f-Exchange)*(1.f-P.Single)*(1.f-Handoff);
                    const float Across=(11-7.8f*Focused+4.3f*Travel)*(1-Handoff)-6.7f*Fold*(1.f-Focused);
                    const FVector Origin=World[Chest].GetLocation()+FVector(0,5.2*Reach+6*P.Lean,16.5f-10*Low-4.6*P.Slide);
                    auto Pivot=Origin+Axis.RotateVector(FVector(Along,P.GripSide()*Across,-.25f+
                        5.2f*Focused+Breath*.46f-2.f*P.Guard-2.9f*Travel+K*Step*.63f));
                    // Low ready: the grip by the lower ribs, the butt in front of the shoulder.
                    Pivot=FMath::Lerp(Pivot,World[Chest].GetLocation()+(World[Chest].GetRotation()*Rest[Chest].GetRotation().Inverse()).
                        RotateVector(FVector(26.,P.GripSide()*15.5,-12.5+.4*Breath)),P.Ready*(1.f-Focused));
                    // Resolve both hands in the same stabilised view frame as the player.
                    // Keep the spine and shoulders in the world, including while low.
                    if(P.bSightFrame)
                    {
                        const float ADS=Focused*(1-P.Single);
                        const auto Eye=MountFrame.Eye;
                        const float CycleBob=Step*(1-ADS)*(.68f+Travel);
                        const float RaiseArc=4*ADS*(1-ADS);
                        const float SideOffset=FMath::Lerp(FRidgePose::HandSideGap+(1-ADS)*(10.f+3.f*Travel+1.1f*S*Step-10.4f*Fold)-
                            1.55f*RaiseArc,15.1f,Exchange)*(1-Handoff);
                        // RaiseArc on a shallow curved path and settle before the camera reaches full zoom.
                        const float Drop=FMath::Lerp(FMath::Lerp(19.05f+1.6f*Travel,FRidgePose::DisplayHeight-FRidgePose::HandRise,ADS)
                            -.96f*RaiseArc,17.9f+.85f*P.CarryWeight(),Exchange)+
                            P.Crowded*7.8f+P.Cast*12.f+P.Interact*3.3f+2.8f*Handoff;
                        float ForwardReach=FMath::Lerp(FMath::Lerp(24.2f,FRidgePose::ViewReach,ADS)+1.45f*RaiseArc-
                            6*Travel,23.5f-1.1f*P.CarryWeight(),Exchange)-5*Handoff-2*P.Emit-7*P.Crowded;
                        const float ChinDown=FMath::SmoothStep(0.f,35.f,-P.WorkPitch);
                        // Move along the sight axis. These distances fit the
                        // chest in each stance without moving the aim point.
                        const float TakeUp=1.52f*FMath::SmoothStep(7.f,33.f,P.WorkPitch)*(1.f-Low);
                        const float Folded=(5.53f*Crouch+13.07f*Low)*(1.f-.74f*ChinDown);
                        // Let the pad settle against the shoulder along
                        // the sight axis as the torso folds or rises.
                        const float LowReach=FMath::SmoothStep(8.f,46.f,-P.PackPitch);
                        const float UpReach=FMath::SmoothStep(4.f,20.f,P.PackPitch)*(1.f-FMath::SmoothStep(20.f,42.f,P.PackPitch));
                        const float Sky=FMath::SmoothStep(25.f,43.f,P.WorkPitch);
                        const float SeatReach=(1.f-Low-Crouch)*(.25f+1.15f*ChinDown-.34f*Sky)+
                            Crouch*(2.25f*LowReach-.36f*UpReach-.2f)-Low*(.78f*ChinDown+.26f+.21f*Sky);
                        ForwardReach+=Mount*ADS*(1.94f+.5f*ChinDown-Folded-TakeUp+SeatReach);
                        const FVector RayStart=Eye+Axis.RotateVector(FVector(
                            0,P.GripSide()*SideOffset,-Drop+Breath*.2f*(1-ADS)+K*CycleBob));
                        if(Exchange<1.f&&P.DrawWeight()<.01f)
                        {
                            // The camera, both wrists and the rendered model must
                            // share one frame. Shorten reach along the viewing line
                            // before IK, including while prone and on the left.
                            const auto Anchor=RayStart+Axis.RotateVector(P.HandOffset());
                            double MaxReach=ForwardReach;
                            for(int SideId:{-1,1})
                            {
                                // The hand that lets go stops holding the rifle back as it
                                // leaves, not all at once, or the rifle jumps forward.
                                const float Leaving=SideId*P.HandSide<0?Ease(FMath::Max3(P.Single,P.Cast,P.Interact)):0.f;
                                const int ArmIndex=SideId<0?0:1;
                                const double Radius=ArmSpan[ArmIndex];
                                const auto Local=Axis.UnrotateVector(ArmRoot[ArmIndex]-Anchor)-P.GripTarget(SideId);
                                const double Span=Radius*Radius-Local.Y*Local.Y-Local.Z*Local.Z;
                                // Near full stretch the limit is steep. Round it off while the
                                // hands change sides, so the rifle does not snap back.
                                const double Room=FMath::Max(0.,Span),Bound=Local.X+Room/FMath::Sqrt(Room+625.*Handoff*Handoff+.001);
                                MaxReach=FMath::Min(MaxReach,FMath::Lerp(FMath::Min(double(ForwardReach),Bound),double(ForwardReach),double(Leaving)));
                            }
                            ForwardReach=FMath::Lerp(ForwardReach,FMath::Max(4.f,float(MaxReach)),1.f-Exchange);
                        }
                        const auto ViewPose=RayStart+Axis.GetAxisX()*ForwardReach;
                        // The chest tilts back on the planted knee. A hand
                        // pointing with the gaze must still clear the eye,
                        // even with the stock no longer on the shoulder.
                        Pivot=FMath::Lerp(Pivot,ViewPose,1.f-Ease(P.Slide)*(1.f-Ease(P.Single)));
                        if(Exchange>0.f)
                        {
                            const auto View=FRotator(P.WorkPitch,P.WorkYaw,0).Quaternion();
                            // Keep the support sleeve below the sightline. Prone
                            // needs less drop for the same motion above the ground.
                            const float Pull=P.BoltReach();
                            const float Below=FMath::Lerp(13.6f-2.9f*Low,19.9f-3.5f*Low,Pull);
                            const auto Target=Eye+View.RotateVector(FVector(36.+2.8*Pull,P.HandSide*(8.1+.3*Pull),-Below))
                                -Axis.RotateVector(P.HandOffset());
                            Pivot=FMath::Lerp(Pivot,Target,Exchange*(1.f-P.Crowded)*(1.f-Ease(P.Slide)));
                        }
                        // Fold both hands around the same pivot in front of the
                        // vest. Rotating around the camera would drive the rear
                        // of the prop into the neck as the barrel swings in.
                        if(P.Crowded>0.f)
                        {
                            // Pass outside the vest on the same path in both
                            // directions. The tilted magazine occupies the
                            // deepest part of the arc just beyond the middle.
                            const float SideGrip=P.GripSide();
                            const float Outside=1.f-FMath::SmoothStep(.69f,.99f,SideGrip);
                            const float Around=FMath::SmoothStep(-.66f,.19f,SideGrip)*(1.f-FMath::SmoothStep(.79f,1.f,SideGrip));
                            const float PullIn=FMath::SmoothStep(-.09f,.57f,SideGrip)*Outside;
                            const float PushOut=FMath::SmoothStep(-.75f,-.35f,SideGrip)*(1.f-FMath::SmoothStep(-.3f,.30f,SideGrip));
                            // When the wall is on the right, slide along it as
                            // the left palm opens past the side of the ribs.
                            // Moving towards the wall here would trap the barrel.
                            const float RibRoom=4.f*FMath::SmoothStep(8.f,35.f,P.CoverYaw)*FMath::SmoothStep(.28f,.62f,SideGrip);
                            // During a partial fold, keep the butt outside the
                            // vest while the other hand reaches the handguard.
                            const float Room=Handoff*(1.f-P.Crowded)*(1.f+.65f*(1.f-P.Crowded));
                            // A taller item on a seat brings the sight line across the
                            // rail mid-fold. Dip the resting forearms before it crosses,
                            // then relax the extra bend once the stock is fully tucked.
                            const float CrossView=FMath::SmoothStep(.34f,.63f,P.Crowded)*
                                (1.f-FMath::SmoothStep(.76f,1.f,P.Crowded));
                            const float ShelfClearance=(6.5f*FMath::SmoothStep(.46f,.98f,P.Crowded)+
                                8.f*CrossView)*Crouch*ChinDown*(1.f-Handoff)*(1.f-Ease(P.Focus));
                            const FVector Tuck=FRotator(0,P.CoverYaw,0).RotateVector(
                                FVector(19.+8.*Low+7.8*PushOut-14.*PullIn+31.*Room,16.*SideGrip+10.*P.Lean+(21.+RibRoom)*Around,
                                    World[Chest].GetLocation().Z+9.+Breath*.4-10.*Handoff-ShelfClearance));
                            Pivot=FMath::Lerp(Pivot,Tuck,P.Crowded);
                        }
                        const float Inspect=LowInspection(P);
                        if(Inspect>0.f)
                        {
                            const auto FoldAt=Eye+P.TreadTilt.RotateVector(
                                FVector(11.-7.*P.Crowded,(24.-6.*P.Crowded)*P.GripSide(),-18.5));
                            Pivot=FMath::Lerp(Pivot,FoldAt-Axis.RotateVector(P.HandOffset()),Inspect);
                        }
                    }
                    // Carry the stock beside the moving shoulder instead of
                    // swinging it around the stabilised view. Release it
                    // smoothly as either hand takes up another task.
                    const float Cradle=FMath::Max(Ease(Travel)*(1.f-Ease(P.Slide)),P.KneeCarry)*(1.f-P.Crowded)*(1.f-Handoff)*
                        (1.f-Ease(P.Handling()+P.Interact+P.Guard))*(1.f-Exchange);
                    if(Cradle>0.f)
                    {
                        const FVector Socket=ArmRoot[P.HandSide>0?1:0]+
                            FVector(6.+1.6*CounterBeat*P.GripSide()*(1.-.3*Burden),P.GripSide()*4.,-5.+.9*Flutter);
                        const FVector Pad(-30.,0.,8.);
                        Pivot=FMath::Lerp(Pivot,Socket-Axis.RotateVector(Pad+P.HandOffset()),Cradle);
                    }
                    // The reach above stays on the line of sight. Whatever the two
                    // arms still lack is taken up here, until the other hand lets go
                    // on purpose. Never while aiming, so the irons keep their axis.
                    const float TwoHands=(P.bSightFrame?1.f-Focused:1.f)*(1.f-FMath::SmoothStep(0.f,.2f,
                        FMath::Max3(P.Single,P.Cast,P.Interact)));
                    const float GripWeight=FMath::Max(TwoHands,FMath::SmoothStep(0.f,.08f,Exchange));
                    if(GripWeight>0.f)
                    {
                        const auto LeftReach=Axis.RotateVector(P.HandOffset()+WeaponPalms[0]);
                        const auto RightReach=Axis.RotateVector(P.HandOffset()+WeaponPalms[1]);
                        Pivot=FMath::Lerp(Pivot,WithinArms(Pivot,LeftReach,RightReach),GripWeight);
                    }
                    const auto Handle=Pivot+Axis.RotateVector(P.HandOffset());
                    const auto Passing=Handle+Axis.RotateVector(WeaponPalms[I]);
                    const auto ReachTo=Shoulder+FVector(38,Side*6,-17);
                    auto CarryAt=Device?Passing:FMath::Lerp(Passing,ReachTo,P.Interact*.92f);
                    if(!Device)
                    {
                        // Let go around the hip, not through it. Crouched, rest
                        // the hand outside the raised thigh.
                        const float Release=Ease(P.Single);
                        // The free arm counters the turn/shot and never follows the barrel.
                        // Keep it outside the raised knee in a crouch and planted out front prone.
                        const float Balance=FMath::Clamp(Side*float(P.LinkRotation.Yaw)/62.f,-1.f,1.f);
                        const float Gather=P.AirRise+.65f*P.Landing;
                        const auto Free=Shoulder+FVector(5+Swing*Step*14+5*Balance+3*P.Emit+1.8f*Breath+7*CounterReach+6*Gather,
                            Side*(13+14*Crouch+4*FMath::Abs(Balance)+4*P.Emit+2*CounterReach+3*Gather),
                            -47+9*Run+16*Crouch+4*P.Emit-1.4f*Breath+4*CounterReach+9*Gather);
                        CarryAt=FMath::Lerp(CarryAt,FMath::Lerp(Free,Hip+FVector(74,Side*24,1),Low),Release)+
                            FVector(0,Side*18.f*(1-Low),0)*(4.f*Release*(1.f-Release));
                        CarryAt=FMath::Lerp(CarryAt,Shoulder+FVector(43,Side*27,13),P.Cast);
                    }
                    Palm=FMath::Lerp(Palm,CarryAt,Present*(1-.74f*Settle*float(!Device)));
                }
                const float Point=Device?Wall.Point:0.f;
                const float Grip=Wall.Grip[I]*Up*(1.f-Point);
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
                auto Wrist=Turn(9+Drift*3+Holding*39+Low*64+Run*(42+21*Beat)-Side*.27f*Trailing,Side*(5-Run*(14+Beat*8)),Side*(5+Run*6));
                Wrist=FQuat::Slerp(Wrist,Pelvic*Turn(23,-Side*34,Side*17),Belt);
                Wrist=FQuat::Slerp(Wrist,Turn(.79f*ForwardArm-2.f+Drift+4.1f*WristLag,Side*(3.f-14.f*P.Run-2.8f*CurveIn),Side*(4.f+9.f*P.Run+3.5f*WristLag)),ReachArm);
                // The hand clears the thigh before it turns over.
                Wrist=FQuat::Slerp(Wrist,Torso*Turn(16.59f,Side*108.93f,Side*217.226f),Ease((Rigged-.3f)/.7f));
                if(Present>0)
                {
                    const FQuat Main=Turn(75,-Side,.2f*Side);
                    const auto BraceWrist=P.bFrontGrip?Turn(81,Side*3,Side*2):Turn(3,Side*20,Side*100);
                    const FQuat Other=FQuat::Slerp(BraceWrist,
                        P.MagazineMotion().GetRotation()*Turn(86,-Side*2,-Side*2),P.HandContact());
                    const auto Hook=Turn(56.f+P.BoltClasp()*14.f,-Side*4.f,Side*11.f);
                    const auto GripRotation=FQuat::Slerp(FQuat::Slerp(Other,Hook,P.BoltReach()),Main,P.MainContact(Side));
                    Wrist=FQuat::Slerp(Wrist,P.LinkRotation.Quaternion()*GripRotation,
                        Present*(Device?1.f:1.f-Ease(FMath::Max(P.Single,P.Cast))));
                    if(!Device&&P.Single>0.f)
                    {
                        const auto LooseWrist=Turn(17.f+7.f*Swing*Step+5.f*Breath+13.f*P.Emit+10.f*Crouch+8.f*CounterReach,
                            -Side*(9.f-4.f*Breath-4.f*CounterReach),Side*(14.f+6.f*Swing*Step+9.f*P.Emit+7.f*P.AirRise));
                        Wrist=FQuat::Slerp(Wrist,FQuat::Slerp(LooseWrist,Turn(76,-Side*12,Side*75),Low),Present*Ease(P.Single));
                    }
                }
                if(P.bAtCounter)
                {
                    // The resting hand supports the body. Its partner shifts
                    // along the mat as the armourer looks up at the visitor.
                    const float Wipe=FMath::Sin(P.IdleTime*1.27f);
                    const float ForwardCm=L?37.f:38.f+1.8f*Wipe;
                    Palm=FVector(ForwardCm,Side*(L?23:15+3*Wipe),L?99.6f:99.8f+.2f*Breath);
                    Wrist=Turn(0,-Side*(L?14:22+4*Wipe),-Side*83.f)*Turn(86,Side*4);
                }
                if(P.Reaching()>0.f&&(!P.bReader||!L))
                {
                    // Leave the load low in the carrying hand. Only the free hand
                    // reaches the knob or moves over the receipt, in body space.
                    const bool Work=Present>.1f?!Device:!L;
                    const auto LowHand=Shoulder+FVector(22,Side*11,-39);
                    const auto To=Work?P.DeskPalm:LowHand;
                    // After the webbing is let go the hand goes back as fast as the glove opens.
                    Palm=FMath::Lerp(Palm,To,P.Reaching());
                    const FQuat PoseAt=P.bReader&&Work?Turn(0,0,-77)*Turn(78,-3,-18):Work?Turn(85,Side*-4,Side*(-18+P.DeskTurn)):Turn(27,Side*12,-Side*16);
                    Wrist=FQuat::Slerp(Wrist,PoseAt,P.Reaching());
                }
                if(!Device&&P.PocketReach()>.0f)
                {
                    const FQuat ChestTurn=World[Chest].GetRotation()*Rest[Chest].GetRotation().Inverse();
                    const auto Slot=P.PocketPose(P.ReloadPhase)*FTransform(ChestTurn,World[Chest].GetLocation());
                    const auto Hold=Slot.TransformPosition(P.MagazinePalm());
                    Palm=FMath::Lerp(Palm,Hold,P.PocketReach());
                    Wrist=FQuat::Slerp(Wrist,Slot.GetRotation()*Turn(86,-Side*2,-Side*2),P.PocketReach());
                }
                if(Device&&P.Sling>0.f)
                {
                    const auto Resting=P.SlingMount();
                    const FVector AtSide=World[Chest].GetLocation()+Resting.TransformPosition(P.GripTarget(Side));
                    Palm=FMath::Lerp(Palm,AtSide,P.Sling);
                    Wrist=FQuat::Slerp(Wrist,Resting.GetRotation()*Turn(75,-Side,.2f*Side),P.Sling);
                }
                const float HandWork=Device?P.PressHand:P.PressHold;
                if(HandWork>0.f)
                {
                    const auto Q=P.PackingFacing();
                    const FQuat TurnHand=Device?P.WorkingTurn():Q*Turn(88,0,0);
                    const FVector To=Device?PressBase+Q.RotateVector(P.FeedPoint())-TurnHand.RotateVector(P.ThumbPad()):
                        PressBase+Q.RotateVector(P.SupportOffset());
                    Palm=FMath::Lerp(Palm,To,HandWork);
                    Wrist=FQuat::Slerp(Wrist,TurnHand,HandWork);
                }
                if(Device&&P.ReturnPocket>0.f)
                {
                    const auto ChestTurn=World[Chest].GetRotation()*Rest[Chest].GetRotation().Inverse();
                    const auto Target=World[Chest].GetLocation()+ChestTurn.RotateVector(P.AmmoReach);
                    const float FetchArc=P.ReturnPocket*(1.f-P.ReturnPocket)*4.f;
                    Palm=FMath::Lerp(Palm,Target,P.ReturnPocket)+FVector(5.,Side*5.3,1.8)*FetchArc;
                    Wrist=FQuat::Slerp(Wrist,ChestTurn*Turn(17.f,-Side*79.f,-Side*44.f),P.ReturnPocket);
                }
                if(P.Fetch>0.f)
                {
                    // Both IK targets are expressed in the same prop frame.
                    // Cocking happens outside the sightline. At release the
                    // wrist leads, the supporting hand has already let go.
                    const float H=P.HandSide;
                    const float ArcOut=P.PitchOut*(1.f-P.PitchOut)*4.f;
                    const auto View=FRotator(.82f*FMath::Clamp(P.WorkPitch,-46.f,39.f),.88f*P.WorkYaw,0).Quaternion();
                    // For the far wrist fold across the chest, then lead through
                    // the open side with the back of the same glove.
                    const float Backhand=FMath::SmoothStep(.24f,.92f,-H*(P.Lean+P.Reach));
                    const auto Draw=FMath::Lerp(
                        FMath::Lerp(FVector(10,H*31,-1),FVector(19,H*32,-39),P.Underarm),
                        FVector(25,H*17.,-10.-20.*P.Underarm),Backhand);
                    const auto RestAt=FVector(35.7, H*(12.4-5.9*P.Pinch), -11.8+3.6*P.Pinch+.68*Breath-.82*P.Stride);
                    const auto End=FMath::Lerp(FVector(51.,H*(8.-6.*P.OpenPalm),-3.-17.*P.Underarm),
                        FVector(37.,-H*(11.+7.*P.OpenPalm),-6.-17.*P.Underarm),Backhand);
                    const auto HandPath=FMath::Lerp(FMath::Lerp(RestAt,Draw,P.Wind),End,P.PitchOut);
                    const auto Bow=FVector(3.+8.*Backhand,(4.-10.*Backhand)*H,9.-15.*P.Underarm);
                    const auto Centre=MountFrame.Eye+View.RotateVector(HandPath+Bow*ArcOut);
                    const float RollCast=Backhand*P.Wind;
                    const auto Shell=View*FRotator(-9+P.Wind*19-36*P.PitchOut,
                        H*(-39-28*P.Wind+41*P.PitchOut-RollCast*(18+24*P.PitchOut)),
                        H*(-16+14*P.Pinch+23*P.Wind-13*P.PitchOut+RollCast*(48-67*P.PitchOut))).Quaternion();
                    const auto Grasp=Shell*P.CastWrist();
                    const auto MainAt=Centre+Shell.RotateVector(P.CastPalm());
                    const auto PinAt=Centre+Shell.RotateVector(P.TabLocation());
                    // Rotate from the approach into the pull about the hooked finger.
                    const auto Hook=View*Turn(43+(38+11*P.TabDraw)*P.Pinch,
                        -Side*(13.f+(7.f-6.f*P.TabDraw)*P.Pinch),Side*(35.f-24.f*P.Pinch));
                    // Place the hooked index pad, not the palm, on the moving ring.
                    const auto OtherAt=FMath::Lerp(MountFrame.Eye+FVector(24.,Side*19.,-33.+6.*Low),
                        PinAt-Hook.RotateVector(FVector(3.36,-Side*4.65,-11.7)),P.Pinch);
                    Palm=FMath::Lerp(Palm,Device?MainAt:OtherAt,P.Fetch);
                    Wrist=FQuat::Slerp(Wrist,Device?Grasp:Hook,P.Fetch);
                }
                if(P.SideDraw>0.f)
                {
                    // Reach the real socket before lifting. The mesh moves from the
                    // belt to this hand at .18, while it is still seated.
                    const float GripReach=FMath::SmoothStep(0.f,.18f,P.SideDraw);
                    const float LiftGun=FMath::SmoothStep(.18f,1.f,P.SideDraw);
                    const float DrawArc=4.f*LiftGun*(1.f-LiftGun);
                    const float SwapMag=FMath::SmoothStep(0.f,.27f,P.PistolReload)*(1.f-FMath::SmoothStep(.74f,1.f,P.PistolReload));
                    const float BraceAim=Ease(P.Focus)*(1.f-SwapMag);
                    const float Resting=1.f-BraceAim;
                    const auto View=FRotator(P.PackPitch,P.WorkYaw,0).Quaternion();
                    const float H=1.f-2.f*Ease(P.PistolLeft);
                    const float Passing=Bell(P.PistolLeft);
                    const auto GripOffset=RidgeShortHold::WristOffset(Side,P.PistolLeft);
                    auto AimAxis=View*Turn(-12.f*Resting-18.f*Run+6.f*P.Emit+21.f*SwapMag-6.f*Passing,
                        -H*(4.f*Resting+19.f*SwapMag),H*(5.f*Resting+29.f*SwapMag));
                    // Both wrists and the pistol turn together. Leave aiming,
                    // magazine contact and the handoff on their authored axes.
                    const float Absorb=Resting*(1.f-SwapMag)*(1.f-Passing)*LiftGun;
                    AimAxis=AimAxis*Turn(Absorb*(-4.f*P.AirRise+2.4f*P.AirDrop-5.f*P.Landing-4.f*P.Kneel),
                        0.f,H*Absorb*(2.8f*P.AirRise-2.f*P.Landing+4.3f*P.Kneel));
                    // Free arms swing in opposition. Once both gloves wrap the
                    // pistol they follow the firing hand's single stride beat.
                    const float GripBeat=-H*CounterBeat*Forward*Step;
                    auto Held=MountFrame.Eye+View.RotateVector(FVector(
                        (P.Pistol==1?43.48:44.4)-2.5*Resting-6.*Run-3.8*SwapMag-2.2*P.Emit-4.2*Passing,
                        H*(12.*Resting-6.*SwapMag+GripBeat),
                        -6.95-8.3*Resting-7.*Run+10.6*SwapMag+.62*Breath*Resting+1.3*GripBeat-3.2*Passing));
                    if(ShortReady>0.f)
                    {
                        // Bring both wrists down as a pair. The hands keep
                        // the fitted grip while the belt and shoulders sway.
                        Held=World[Pelvis].GetLocation()+Torso.RotateVector(FVector(39.,2.6*H,-3.+.45*Breath));
                        AimAxis=Torso*Turn(-48.f+.95f*Breath,-3.f*H,2.5f*H);
                    }
                    else if(P.Slide>0.f)
                    {
                        // Lower the two-handed grip together as the shoulders
                        // fall behind the knee. Avoid stretching either elbow.
                        const auto PalmAt=[&](int Index)
                        {
                            const int Sign=Index?1:-1;
                            const auto Rel=RidgeShortHold::WristOffset(Sign,P.PistolLeft);
                            const auto Bind=FRidgePose::SideGrip(Sign);
                            const auto Rotation=AimAxis*Rel.GetRotation()*Bind.GetRotation().Inverse();
                            return AimAxis.RotateVector(Rel.GetLocation())-
                                Rotation.RotateVector(Bind.GetLocation()-Rest[Joints.Side[Index].Hand].GetLocation());
                        };
                        const float Joined=Absorb*(1.f-Ease(P.Single))*Ease(P.Slide);
                        Held=FMath::Lerp(Held,WithinArms(Held,PalmAt(0),PalmAt(1)),Joined);
                    }
                    if(Device)
                    {
                        const FTransform Seat=FRidgePose::HipSeat().GetRelativeTransform(Rest[Pelvis])*World[Pelvis];
                        const auto Sculpt=FRidgePose::SideGrip(Side);
                        const auto Axis=FQuat::Slerp(Seat.GetRotation(),AimAxis*GripOffset.GetRotation(),LiftGun);
                        const auto Rotate=Axis*Sculpt.GetRotation().Inverse();
                        const auto Centre=FMath::Lerp(Seat.GetLocation(),Held+AimAxis.RotateVector(GripOffset.GetLocation()),LiftGun)+FVector(4.,Side*6.,10.)*DrawArc;
                        Palm=FMath::Lerp(Palm,Centre-Rotate.RotateVector(Sculpt.GetLocation()-Rest[Hand].GetLocation()),GripReach);
                        Wrist=FQuat::Slerp(Wrist,Rotate,GripReach);
                    }
                    else
                    {
                        // A relaxed support hand wraps the other glove. During
                        // a transfer the wrist follows the actual chest slot.
                        const float T=P.PistolReload;
                        const bool Empty=P.ExchangeOld<0;
                        const float Open=RidgeShortHold::Close(T);
                        const float StowToPick=FMath::SmoothStep(.35f,.445f,T);
                        const float CarryToRig=FMath::SmoothStep(Empty?.04f:.19f,Empty?.29f:.35f,T)
                            *(1.f-FMath::SmoothStep(.45f,.606f,T));
                        const float Out=FMath::SmoothStep(.105f,.20f,T)*(1.f-FMath::SmoothStep(.59f,.69f,T));
                        const auto Rib=World[Chest].GetRotation()*Rest[Chest].GetRotation().Inverse();
                        const auto RigAt=World[Chest].GetLocation()+Rib.RotateVector(
                            FMath::Lerp(P.KeepPoint,P.TakePoint,Empty?1.f:StowToPick)+FVector(3.,0.,3.));
                        const auto RigAxis=Rib*Turn(7.f,-Side*43.f,Side*9.f);
                        const auto Outer=Held+AimAxis.RotateVector(GripOffset.GetLocation());
                        const auto Down=Held+AimAxis.RotateVector(FVector(-2.1*Out,0.,-1.75-9.4*Out));
                        const auto HoldAt=FMath::Lerp(FMath::Lerp(Outer,Down,Open),RigAt,CarryToRig);
                        const auto Grasp=FQuat::Slerp(AimAxis*GripOffset.GetRotation(),AimAxis,Open);
                        const auto HoldAxis=FQuat::Slerp(Grasp,RigAxis,CarryToRig);
                        // While the magazine is in this hand (Open 1) the hand takes MagazineShift, so the magazine still meets
                        // the well and the pouch where it did before the new MagazineGrip (SL-SIDEHOLD-42).
                        const auto MagShift=RidgeShortHold::MagazineShift(Side);
                        const auto Centre=HoldAt+Open*HoldAxis.RotateVector(MagShift.GetLocation());
                        const auto Axis=FQuat::Slerp(HoldAxis,HoldAxis*MagShift.GetRotation(),Open);
                        const auto Sculpt=FRidgePose::SideGrip(Side);
                        const auto Rotate=Axis*Sculpt.GetRotation().Inverse();
                        const float LooseArm=Ease(P.Single)*(1.f-SwapMag);
                        const auto Support=Centre-Rotate.RotateVector(Sculpt.GetLocation()-Rest[Hand].GetLocation());
                        Palm=FMath::Lerp(Palm,FMath::Lerp(Support,RigAt,LooseArm),LiftGun);
                        Wrist=FQuat::Slerp(Wrist,FQuat::Slerp(Rotate,Rib*Turn(54.f,Side*32.f,Side*14.f),LooseArm),LiftGun);
                    }
                }
                if(P.Blade>0.f)
                {
                    const float Pull=Ease(P.Blade);
                    const float Wind=FMath::SmoothStep(0.f,.23f,P.BladeSwing)*(1.f-FMath::SmoothStep(.23f,.39f,P.BladeSwing));
                    const float BladeReach=FMath::SmoothStep(.19f,.42f,P.BladeSwing)*(1.f-FMath::SmoothStep(.42f,.86f,P.BladeSwing));
                    const float Across=FMath::SmoothStep(.28f,.55f,P.BladeSwing)*(1.f-FMath::SmoothStep(.58f,1.f,P.BladeSwing));
                    if(Device)
                    {
                        const auto View=FRotator(P.PackPitch,P.WorkYaw,0).Quaternion();
                        const auto Axis=View*Turn(33.f+7.f*Wind-39.f*Across,-Side*(40.f-29.f*Wind+26.f*Across),Side*(-109.f+42.f*Across));
                        const auto Sculpt=FRidgePose::KnifeGrip(Side);
                        const auto Rotate=Axis*Sculpt.GetRotation().Inverse();
                        auto Centre=MountFrame.Eye+View.RotateVector(FVector(
                            34.-5.*Wind+17.*BladeReach-4.*Run,Side*(18.+6.*Wind-21.*Across+3.*Run),
                            -11.+.62*Breath+1.3*Swing*Step+2.*Wind+8.*BladeReach-5.*Across-5.*Run));
                        Centre.Z=FMath::Max(Centre.Z,9.);
                        const auto BladeOffset=Sculpt.GetLocation()-Rest[Hand].GetLocation();
                        Palm=FMath::Lerp(Palm,Centre-Rotate.RotateVector(BladeOffset),Pull);
                        Wrist=FQuat::Slerp(Wrist,Rotate,Pull);
                    }
                    else
                    {
                        Palm=FMath::Lerp(Palm,Shoulder+FVector(28.-8.*BladeReach,Side*(6.+9.*BladeReach),-24.+5.*Low+4.*Breath+5.*Run),Pull);
                        Wrist=FQuat::Slerp(Wrist,Turn(65.f,-Side*32.f,-Side*8.f),Pull);
                    }
                }
                if(P.Aid.Blend>0.f)
                {
                    const auto View=FRotator(FMath::Clamp(P.PackPitch,-49.f,50.f),P.WorkYaw,0).Quaternion();
                    const bool AppliesRemedy=Side*P.Aid.Side>0;
                    P.Aid.Solve(AppliesRemedy,MountFrame.Eye,View,Breath,Palm,Wrist);
                    if(CareLeg)
                    {
                        const auto& Leg=Joints.Side[CareLeg<0?0:1];
                        P.Aid.TreatLeg(AppliesRemedy,FootFree,World[Leg.Thigh].GetLocation(),
                            World[Leg.Shin].GetLocation(),World[Leg.Foot].GetLocation(),Palm,Wrist);
                    }
                    else if(AppliesRemedy)
                    {
                        const int OtherElbow=Joints.Side[L?1:0].Forearm;
                        const int OtherHand=Joints.Side[L?1:0].Hand;
                        P.Aid.TreatArm(View,World[OtherElbow].GetLocation(),World[OtherHand].GetLocation(),Palm,Wrist);
                    }
                }
                const auto Flat=Turn(0,0,-Side*81)*Turn(87,Side*4);
                // Tuck the elbow on the exposed side as the operator slices a corner.
                const float Tuck=Ease(FMath::Max(0.f,Side*P.Lean))*(1.f-Low)*Present;
                // Looking down, or pulled back from a wall, the elbows clear the ribs.
                const float Splay=P.bSightFrame?(.8f*FMath::Max(P.LowerLook*(1.f-Low),P.Crowded)+.4f*Exchange)*Present:0.f;
                const auto ElbowPole=FMath::Lerp(FVector(-1,Side*(.22f+.7f*Low-.11f*Run+.48f*Present+Splay-.7f*Rigged-(Device?1.75f:.92f)*Tuck),-.74f-.39f*Present-.26f*Tuck),FVector(-1,Side*.94f,.23f),Up);
                const float Uncurl=Grip+(bFieldKit?.59f*Arc:0.f);
                const float Rack=Device?0.f:P.BoltReach()*Present;
                const auto WorkingPole=FMath::Lerp(ElbowPole,FVector(-1.,Side*1.2f,-1.08f),Rack);
                // Steer the elbow in chest space. Keep the same wrist target
                // and bring the elbows back in as the running swing takes over.
                const float SplayBias=.27f+.9f*(1.f-Mount)*(1.f-Present*float(Device))+
                    .85f*FMath::Abs(P.Lean)*float(Device)+.83f*float(!P.bSightFrame&&!Device)*P.Carry;
                const FVector FinalPole=WorkingPole+Torso.RotateVector(FVector(0,Side,0))*(ArmClearance*SplayBias*(1.f-.87f*Run)*(1.f-.76f*AtEase)+.5f*Belt);
                const auto NaturalPole=Humerus.GetSafeNormal()-Ulna.GetSafeNormal();
                const float SupportPalm=Ease((P.Prone-.43f)/.43f)*(1.f-Present)*(1.f-Up)*
                    (1.f-Ease(P.Interact+P.TowGrip+P.Guard+P.Emit+P.Reaching()+P.Blade+P.SideDraw+P.Aid.Blend+P.DeskReach));
                Wrist=FQuat::Slerp(Wrist,P.TreadTilt*Turn(0,-Side*(9+7*Lift),-Side*82)*Turn(87-5*Lift,Side*4),SupportPalm);
                auto PoleHint=FMath::Lerp(FinalPole,NaturalPole*1.8+FVector(-.08,Side*.09,0.),ReachArm);
                const float ArmOffer=Side*P.Aid.Side<0.f?P.Aid.PresentArm():0.f;
                if(ArmOffer>0.f)
                {
                    const FRotator View(FMath::Clamp(P.PackPitch,-49.f,50.f),P.WorkYaw,0);
                    PoleHint=FMath::Lerp(PoleHint,View.RotateVector(FVector(.8,Side*1.08,-.52)),ArmOffer);
                }
                auto PalmPose=FQuat::Slerp(Wrist,Flat,Uncurl);
                if(Point>0.f)
                {
                    // The arm solver runs in ledge space. The held mesh uses the
                    // character frame, so remove the alignment before solving.
                    const auto Axis=Turn(0,-Wall.Align)*P.LinkRotation.Quaternion();
                    const auto ReachTo=Axis.RotateVector(FVector(47.,Side*6.,1.));
                    // Raise the grip before reaching out. Reserve the depth of
                    // the seated magazine and spend the remaining reach in XY.
                    const double OverLip=Wall.Lip.Z+26.-Shoulder.Z;
                    auto LedgeReach=FMath::Lerp(Palm-Shoulder,ReachTo,Point)+FVector(0.,Side*8.,7.)*(4*Point*(1-Point));
                    LedgeReach.Z=FMath::Lerp(LedgeReach.Z,FMath::Max(LedgeReach.Z,OverLip),Ease(Point/.35f));
                    const double Radius=FMath::Sqrt(FMath::Max(0.,FMath::Square(ArmSpan[I])-FMath::Square(LedgeReach.Z)));
                    Palm=Shoulder+LedgeReach.GetClampedToMaxSize2D(Radius);
                    PalmPose=FQuat::Slerp(PalmPose,Axis*Turn(75,-Side,.2f*Side),Point);
                    PoleHint=FMath::Lerp(PoleHint,FVector(-.55,Side*.74,-1.),Point);
                }
                if(Steps>0.&&SupportPalm>.001f)
                {
                    const double HandRest=Steps*SupportPalm;
                    Palm+=ClearWall*HandRest;
                    const double Along=P.Stairs.U(Palm);
                    const double Face=P.Stairs.Depth*FMath::FloorToDouble(Along/P.Stairs.Depth);
                    const double Margin=FMath::Clamp(P.Stairs.Down.X,-1.,1.)*7.;
                    Palm+=P.Stairs.Down*(FMath::Clamp(Along-Face,12.-Margin,P.Stairs.Depth-12.-Margin)-(Along-Face))*HandRest;
                    Palm.Z=FMath::Lerp(Palm.Z,P.Stairs.Level(Along)+5.9+7.*Lift,HandRest);
                    PalmPose=FQuat::Slerp(PalmPose,P.TreadTilt.Inverse()*PalmPose,HandRest);
                }
                Pair(Arm,Elbow,Hand,Palm,PoleHint,PalmPose,Rack*.8f,SupportPalm*(1.f-.57f*Lift));
            }
            if(FMath::Abs(Wall.Align)>.001f)
            {
                const FTransform Facing(Turn(0,Wall.Align));
                for(auto& Bone:World)Bone*=Facing;
            }
            if(P.Recline>=0.f)SolveBerth(P,Ref,Rest,World,Joints,Pair);
            RidgeArticulation::Solve(P,Ref,Joints,Rest,World);
            for(FCompactPoseBoneIndex Index:Pose.ForEachBoneIndex())
            {
                const int I=Bones.MakeMeshPoseIndex(Index).GetInt(),Parent=Ref.GetParentIndex(I);
                FTransform Local=Parent<0?World[I]:World[I].GetRelativeTransform(World[Parent]);
                if(Elevation&&(I==Spine||I==Chest))
                    FPatrolElevation::Apply(Local,World[Parent].GetRotation(),I==Spine?Elevation->Spine:Elevation->Chest);
                Local.NormalizeRotation();
                if((I==Head&&P.bFirst)||(I==PackBone&&bFieldKit&&!P.bPack))Local.SetScale3D(FVector(.0001f));
                Pose[Index]=Local;
            }
            return true;
        }
    };
}
const FRidgePose& USilverMotion::EvaluatedPose()const{return GetProxyOnGameThread<FSilverProxy>().Live;}
#if WITH_EDITOR && !UE_BUILD_SHIPPING
bool USilverMotion::ReportSolveCost()const
{
    auto Samples=GetProxyOnGameThread<FSilverProxy>().SolveUs;
    constexpr int Warmup=30;
    if(Samples.Num()<Warmup+60)return false;
    Samples.RemoveAt(0,Warmup,EAllowShrinking::No);
    Samples.Sort();
    const int N=Samples.Num();
    UE_LOG(LogTemp,Display,TEXT("RIDGE_POSE_CPU count=%d p50_us=%.3f p95_us=%.3f p99_us=%.3f"),
        N,Samples[N/2],Samples[(N-1)*95/100],Samples[(N-1)*99/100]);
    return Samples[0]>0&&FMath::IsFinite(Samples.Last());
}
#endif
FAnimInstanceProxy* USilverMotion::CreateAnimInstanceProxy(){return new FSilverProxy(this);}
void USilverMotion::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy){delete static_cast<FSilverProxy*>(Proxy);}

void FRidgePose::PoseGloves(USkeletalMeshComponent* Body)const
{
    FRidgeGripWeights Both;
    GloveWeights(Both);
    Both.Apply(Body);
}

void FRidgePose::GloveWeights(FRidgeGripWeights& Both)const
{
    const float Holding=bField?Ease(Carry)*(1.f-Ease(Up)):0.f;
    const float LeftHand=MainContact(-1),RightHand=MainContact(1);
    const float Gather=HandContact();
    const float SupportGrip=Holding*(1.f-Ease(FMath::Max(Single,Cast)))*(1.f-.94f*Reaching())*(1.f-.68f*Interact);
    const float Taking=SupportGrip*Gather*(1.f-FreeFingers())*(1.f-BoltReach());
    const float Rest=SupportGrip*((1.f-Gather)*(1.f-BoltReach())+BoltClasp()*.13f);
    // Release a little pressure on lift, brace on contact and re-wrap the
    // support fingers. The mag/packing contacts own the hand during a reload.
    const float Travel=FMath::Clamp(AirRise*.81f+AirDrop*.49f+Landing*.94f+Kneel,0.f,1.f)*
        (1.f-ReloadWeight())*(1.f-FMath::Max(PressHand,PressHold))*(1.f-DrawWeight());
    const float Brace=FMath::Clamp(AirDrop+Landing+Kneel,0.f,1.f)*Travel;
    const float Relaxed=(1.f-Holding)*(1.f-Ease(Up))*(1.f-Slide)*(1.f-Prone)*(1.f-Reaching())*(1.f-Travel);
    // In the air the fingers follow the jump: open with the push, gather for the landing.
    const float IdleCurl=(1.f-Holding)*(1.f-Ease(Up))*Travel*(.42f+.7f*AirDrop+.25f*Landing+.08f*FMath::Sin(IdleTime*7.3f))+Relaxed*
        (.54f+.13f*FMath::Sin(IdleTime*1.66f)+.17f*Stride+.08f*FMath::Sin(Phase*2*PI)*Stride);
    auto Shape=[&](float Main,bool Right)
    {
        float* Weights=Both.Hand[Right?1:0];
        const float Other=1.f-Main;
        const float Work=FMath::Lerp(PressHold,FMath::Max(PressHand,ReturnPocket),Main);
        const float Web=TowGrip*(Carry>.1f?Other:float(Right));
        // A rounded object needs an opposing thumb and a wrapped index.
        // Leave the off-hand free to hook the ring independently.
        const float Curl=Other*.19f*(1.f-Pinch);
        // Fingers close round the strap while the hand rests on the rig.
        const float Strap=Relaxed*FMath::SmoothStep(0.f,1.f,1.f-1.8f*(Occupied()+Handling()))*(1.f-Carry)*(1.f-Carry)*RigHold(!Right);
        const float BladeGrip=FMath::SmoothStep(0.f,.49f,Blade);
        const bool AidHand=Right==(Aid.Side>0);
        const float Pin=Aid.Blend>0.f&&!AidHand?Aid.Pinch():0.f;
        // Close around the prop before it becomes visible, then keep the
        // hold through stow. The other hand is still free to reach the cap.
        const float HoldBlend=AidHand?FMath::SmoothStep(0.f,.45f,Aid.Blend):Aid.Blend;
        const float Normal=(1.f-BladeGrip)*(1.f-HoldBlend);
        // Once the support hand leaves, the firing hand bears the weight.
        // Keep a small squeeze response instead of opening both grips.
        const float Give=FMath::Lerp(.22f,.074f,Ease(Single));
        const float Seated=FMath::Max(Holding,Ledge.Point)*Main*(1.f-Work)*(1.f-Give*Travel);
        const float Lope=Relaxed*Stride*(1.f-Work)*(1.f-Cast)*(1.f-Interact)*(1.f-Guard)*(1.f-Emit)*
            (1.f-BladeGrip)*(1.f-TowGrip)*(1.f-Aid.Blend)*(1.f-Crouch);
        const float Flex=Lope*(.096f+.094f*Run+.057f*(Right?1.f:-1.f)*FMath::Sin(Phase*2.f*PI-.66f));
        const float EaseGrip=FMath::Lerp(IdleCurl*(.27f+.12f*Main)+Flex,.39f+.045f*FMath::Sin(2.4f*IdleTime),RestHand(*this,!Right));
        // Fingers close before the object clears the pouch. The arms
        // keep their longer reach curve and the pull hand remains free.
        const float GraspItem=CastTop>0.f&&Main>.5f?FMath::SmoothStep(.04f,.42f,Fetch):Fetch;
        const float CurlHand=FMath::Lerp(FMath::Max3(FMath::Max(Web*.93f,Other*BoltClasp()*.94f),.65f*Strap,Seated+EaseGrip),Curl*.88f,GraspItem);
        const float Open=FMath::SmoothStep(0.f,.21f,Main);
        const float Wrap=Rest*Other*(1.f-Work)*(1.f-.38f*Travel)*(1.f-Open);
        Weights[FRidgeGripWeights::Fore]=bFrontGrip?Normal*Wrap*(1.f-GraspItem):0.f;
        const float Floating=Other*Holding*Ease(Single)*(1.f-GraspItem)*(1.f-Work)*(1.f-Cast);
        const float Gathered=Floating*(.39f+.065f*FMath::Sin(2.35f*IdleTime)+.035f*FMath::Sin(Phase*2*PI)*Stride+
            .16f*FMath::Clamp(Emit,0.f,1.f)+.06f*Crouch)*(1.f-.7f*Prone);
        const float FieldCurl=FMath::Lerp(FMath::Max(CurlHand,Gathered),Other*(.28f+.08f*FMath::Sin(IdleTime*2.f)),BladeGrip);
        Weights[FRidgeGripWeights::Grip]=FMath::Lerp(FieldCurl,AidHand?0.f:.32f*(1.f-Pin),HoldBlend);
        Weights[FRidgeGripWeights::Clasp]=BladeGrip*Main;
        // The web, palm and index follow only the hand on the rifle.
        // The curved middle pose keeps the finger long as the pad folds in.
        const float Wield=Normal*Seated*(1.f-GraspItem);
        const float Fold=Ease(IndexFlex);
        Weights[FRidgeGripWeights::Wield]=Wield;
        Weights[FRidgeGripWeights::IndexOut]=Wield*(1.f-Fold);
        Weights[FRidgeGripWeights::IndexArc]=Wield*4.f*Fold*(1.f-Fold);
        Weights[FRidgeGripWeights::Cup]=Normal*FMath::Lerp((bFrontGrip?0.f:Wrap)+IdleCurl*(.18f+.19f*Other),.31f*Curl,GraspItem);
        const float Push=(1.f-ReturnPocket)*ThumbDrive();
        Weights[FRidgeGripWeights::Gather]=Normal*(Work*Main*(1.f-Push)+Travel*(.10f*Main+.18f*Other))*(1.f-GraspItem);
        Weights[FRidgeGripWeights::ThumbPress]=Normal*Work*Main*Push+Aid.Blend*Pin*.56f;
        Weights[FRidgeGripWeights::Cradle]=Normal*Other*(FMath::Lerp(Taking,1.f,Work)+Brace*.16f)*(1.f-GraspItem);
        Weights[FRidgeGripWeights::Enclose]=Normal*Main*GraspItem*(1.f-OpenPalm)+
            (AidHand&&Aid.Blend>0.f?HoldBlend*Aid.Closure:0.f);
        Weights[FRidgeGripWeights::Hook]=Normal*Other*Fetch*Pinch+Aid.Blend*Pin;
        if(SideDraw>0.f)
        {
            // Blend the same profile through both the finger skeleton and glove morphs.
            float Wielding[FRidgeGripWeights::Count]{},Bracing[FRidgeGripWeights::Count]{};
            const float SideWrap=RidgeShortHold::Wrap(Right?1.f:-1.f,PistolLeft);
            if(SideWrap>0.f)
            {
                float* Target=Wielding;
                const float SideFold=.35f+.25f*FMath::Clamp(Emit+Focus*.58f,0.f,1.f);
                Target[FRidgeGripWeights::Grip]=.91f;
                Target[FRidgeGripWeights::Wield]=1.f;
                Target[FRidgeGripWeights::Cup]=.02f;
                Target[FRidgeGripWeights::IndexOut]=1.f-SideFold;
                Target[FRidgeGripWeights::IndexArc]=4.f*SideFold*(1.f-SideFold);
                Target[FRidgeGripWeights::Clasp]=.02f*FMath::Clamp(Emit,0.f,1.f);
            }
            if(SideWrap<1.f)
            {
                float* Target=Bracing;
                const float Transfer=RidgeShortHold::Close(PistolReload);
                const float Release=FMath::SmoothStep(.305f,.37f,PistolReload)*(1.f-FMath::SmoothStep(.403f,.457f,PistolReload));
                const float Relax=FMath::Max(Single,Release);
                Target[FRidgeGripWeights::Grip]=.62f+.2f*Transfer-.39f*Relax;
                Target[FRidgeGripWeights::Wield]=.9f-.54f*Relax;
                Target[FRidgeGripWeights::Cup]=.1f+.07f*Transfer;
                Target[FRidgeGripWeights::IndexOut]=.38f+.41f*Relax;
                Target[FRidgeGripWeights::IndexArc]=.87f-.35f*Relax;
                // The support glove beside the main hand and around the short magazine (SL-SIDEHOLD-42). The change fades
                // with Relax, so the loose hand (Single, Release) keeps the shape it has today.
                const float HoldFade=1.f-Relax;
                Target[FRidgeGripWeights::Grip]+=(-.37f+.1f*Transfer)*HoldFade;
                Target[FRidgeGripWeights::Cup]+=(-.15f*Transfer)*HoldFade;
                Target[FRidgeGripWeights::Cradle]+=(.05f*Transfer)*HoldFade;
                Target[FRidgeGripWeights::Clasp]+=(.05f*Transfer)*HoldFade;
                Target[FRidgeGripWeights::Fore]+=(.2f)*HoldFade;
                Target[FRidgeGripWeights::Wield]+=(.1f-.1f*Transfer)*HoldFade;
                Target[FRidgeGripWeights::IndexOut]+=(-.15f)*HoldFade;
            }
            const float Grasp=FMath::SmoothStep(0.f,FMath::Lerp(.76f,.18f,SideWrap),SideDraw);
            const float Uncurl=4.f*SideWrap*(1.f-SideWrap);
            const float Regrip=PistolReload>=0.f?0.f:Travel*(1.f-Uncurl)*(1.f-Focus)*(1.f-Single);
            for(int I=0;I<FRidgeGripWeights::Count;++I)
            {
                float Target=FMath::Lerp(Bracing[I],Wielding[I],SideWrap);
                if(I==FRidgeGripWeights::Grip)Target*=1.f-.23f*Uncurl;
                if(I==FRidgeGripWeights::Grip)Target-=Regrip*(.14f-.05f*SideWrap);
                if(I==FRidgeGripWeights::Gather)Target+=Regrip*.05f;
                if(I==FRidgeGripWeights::IndexOut)Target=FMath::Lerp(Target,.97f,Uncurl);
                Weights[I]=FMath::Lerp(Weights[I],Target,Grasp);
            }
        }
    };
    Shape(LeftHand,false);
    Shape(RightHand,true);
    if(Recline>=0.f)
    {
        // Separate the planted palm from the ordinary idle finger curl. The
        // other hand remains loose against the abdomen while the body rolls.
        const float Open=FMath::SmoothStep(.07f,.29f,Recline);
        for(float& W:Both.Hand[1])W*=1.f-Open;
        Both.Hand[1][FRidgeGripWeights::Grip]+=.032f*Open;
    }
}

void FRidgePose::PoseFace(USkeletalMeshComponent* Body)const
{
    // The eyes finish a glance before the head turns. Keep the gaze fixed
    // during sight alignment, regardless of the ambient idle cycle.
    const float Quiet=(1-Stride)*(1-Up)*(1-Airborne)*(1-Prone)*(1-Ease((FMath::Abs(LookYaw)+FMath::Abs(LookPitch))*.055f));
    const float Shift=Quiet*RestLook(IdleTime,true);
    const float Alert=1.f-Ease(FMath::Max(Focus,Faint));
    Body->SetMorphTarget(TEXT("Glance"),Alert*FMath::Clamp(Shift-.0119f*LookYaw+.0072f*Pivot,-1.f,1.f));
    Body->SetMorphTarget(TEXT("Strain"),.8f*Ease(FMath::Max3(Stride*Run,Ledge.Weight,TowGrip)+.5f*Landing)*(1.f-Faint));
}

void ARidgeCharacter::UpdatePose(float Dt)
{
    PoseFrame=GFrameCounter;
    const bool Patient=Clinical->Operational()&&!bFitting&&!bFieldRunner;
    const auto& Medical=Clinical->Drive;
    const bool Armed=Patient&&!bMannequin&&Medical.Slot>=0;
    if(bMannequin&&IsValid(Mirrored)&&!Mirrored->bMannequin&&
        (!Patient||(!Medical.bCollapsed&&!Clinical->Exam.bCarried&&!Clinical->Exam.bSeated&&Clinical->Exam.Dazzle<=0.)))
    {
        Pose=Mirrored->Pose;Pose.bFirst=false;
        GetMesh()->SetRelativeLocation(FVector(0,0,-GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-2));
        return;
    }
    auto& P=Pose;
    if(!P.ImpactTurn.Rate.IsZero()||!P.ImpactTurn.Offset.IsZero())P.ImpactTurn.Tick(Dt,10.,20.);
    if(!P.ImpactLoad.Rate.IsZero()||!P.ImpactLoad.Offset.IsZero())P.ImpactLoad.Tick(Dt,12.,14.);
    P.Seat=Patient?FMath::FInterpConstantTo(P.Seat,float(Clinical->Exam.Seat),Dt,3.6f):0.f;
    P.Faint=Change(P.Faint,Patient&&Medical.bCollapsed?1:0,Dt,.45f);
    P.FatigueLean=Change(P.FatigueLean,Patient&&Medical.bLimp?1:0,Dt,.34f);
    const FVector Feet=FootPoint(),Delta=Feet-PrevFeet;PrevFeet=Feet;
    const float D=Delta.Size2D();
    const float Speed=GetVelocity().Size2D();
    const bool Ground=GetCharacterMovement()->IsMovingOnGround();
    const bool bStep=Ground&&!Transit.IsBusy()&&D>0.01f&&D<60.f&&Speed>5;
    const auto Move=GetActorTransform().InverseTransformVectorNoScale(GetVelocity().GetSafeNormal2D());
    P.Stride=FMath::FInterpTo(P.Stride,bStep?FMath::Clamp(Speed/108.f,.3f,1.f):0.f,Dt,14.f);
    const float LastForward=P.Forward,LastRight=P.Right;
    if(bStep){P.Forward=Move.X;P.Right=Move.Y;}
    // Keep the original knee bend during a low-to-prone transfer.
    if(Stance!=ERidgeStance::Prone)
        P.Crouch=Change(P.Crouch,Stance==ERidgeStance::Low?1:0,Dt,FRidgePose::CrouchSeconds);
    P.Prone=Change(P.Prone,Stance==ERidgeStance::Prone?1:0,Dt,
        Stance==ERidgeStance::Prone?(bQuickDrop?.37f:.87f):.83f);
    P.Lean=FMath::FInterpTo(P.Lean,float(Lean),Dt,bSlow?2.4f:10.f);
    // First move the boot out, follow with the hips. On release return
    // weight to the fixed leg before the free foot settles.
    StepReach=Change(StepReach,Reach,Dt,Reach?.415f:.337f);
    P.Reach=FMath::Sign(StepReach)*Ease(FMath::Abs(StepReach));
    P.Slide=Change(P.Slide,Transit.Kind==ERidgeAction::Slide?1:0,Dt,.19f);
    P.KneeCarry=Transit.Kind==ERidgeAction::Slide?1.f-Ease(P.Slide):0.f;
    const float ShiftSide=Transit.Kind==ERidgeAction::DodgeLeft?-1.f:Transit.Kind==ERidgeAction::DodgeRight?1.f:0.f;
    P.Dodge=ShiftSide?ShiftSide*Bell(TransitAlpha()):0.f;
    P.Airborne=Change(P.Airborne,GetCharacterMovement()->IsFalling()?1:0,Dt,.16f);
    // Extend the legs before touching a low platform. The visual blend follows
    // the walkable surface under the next footfall, not a global jump timer.
    const auto* Movement=Cast<URidgeMotion>(GetCharacterMovement());
    if(Movement&&Movement->IsFalling()&&Movement->Velocity.Z<0)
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
    P.AirRise=P.Airborne*FMath::SmoothStep(-122.f,235.f,float(GetVelocity().Z));
    P.AirDrop=P.Airborne-P.AirRise;
    // The first compression reaches the shoulders on impact. Only a sustained
    // glide needs a second grip adjustment as the weight comes back over the
    // supporting knee. Release gradually when the ramp runs out.
    if(Transit.Kind==ERidgeAction::Slide)
    {
        const float Since=Clock()-Transit.StartTime;
        const float Glide=FMath::SmoothStep(140.f,420.f,Speed);
        const float Catch=Bell((Since-.29f)/.84f)*Glide;
        P.Kneel=P.Slide*(.31f+.64f*Bell(Since/.36f)+.34f*Catch);
    }
    else P.Kneel=FMath::Min(P.Slide,FMath::FInterpTo(P.Kneel,.31f*P.Slide,Dt,15.f));
    const float Yaw=GetActorRotation().Yaw;
    const float TurnDistance=FMath::FindDeltaAngleDegrees(PrevYaw,Yaw); PrevYaw=Yaw;
    TurnOffset=FMath::Clamp(TurnOffset-TurnDistance,-48.f,48.f);
    if(bStep||FMath::Abs(TurnOffset)>21||FMath::Abs(TurnDistance)<.02f)TurnOffset=FMath::FInterpTo(TurnOffset,0.f,Dt,5.f);
    P.Pivot=TurnOffset;
    const float TurnRate=TurnDistance/FMath::Max(.005f,Dt);
    P.Turn=FMath::FInterpTo(P.Turn,bStep?0.f:FMath::Clamp(TurnRate/173.f,-1.f,1.f),Dt,10.f);
    const float PreviousCycle=P.Phase+P.SwingLag;
    UpdateFootwork(Dt,Delta,bStep,Ground,TurnRate);
    P.SwingLag*=FMath::Exp(-9.f*Dt);
    if(bStep&&Stance!=ERidgeStance::Prone&&LastForward*P.Forward+LastRight*P.Right<-.1f)
    {
        // The legs may need to change support immediately; the shoulders
        // finish their existing swing and settle into the new step.
        const float Gap=PreviousCycle-P.Phase;
        P.SwingLag=Gap-FMath::RoundToFloat(Gap);
    }
    if(!Ground||P.Stride<.04f||Stance==ERidgeStance::Prone)P.SwingLag=0.f;
    // Foot targets use the actual travel above. Let the upper body and
    // arm swing pass through neutral on a reversal, independently of input.
    if(bStep&&Stance!=ERidgeStance::Prone)
    {
        const float Follow=1.f-FMath::Exp(-(18.f-5.f*P.GearLoad)*Dt);
        P.Forward=FMath::Lerp(LastForward,P.Forward,Follow);
        P.Right=FMath::Lerp(LastRight,P.Right,Follow);
    }
    // Hands and stock settle together after the feet brake. This lag
    // belongs to the carry pose only, never to the movement input.
    P.GearLoad=FMath::Lerp(P.GearLoad,LoadFraction(),1.f-FMath::Exp(-7.f*Dt));
    // Footwork already ramps up at take-off. A second delay there would
    // leave the stock up by the cheek as the torso pitches forward.
    const float RunningWeight=P.Stride*P.Run;
    P.RunHold=RunningWeight+FMath::Max(0.f,P.RunHold-RunningWeight)*FMath::Exp(-(13.f-4.f*P.GearLoad)*Dt);
    P.IdleTime=GetWorld()->GetTimeSeconds()+IdleOffset;
    if(!bFreeLook&&!bSingleAim)
    {
        const float Damping=FMath::Exp(-11.2f*Dt);
        FreeYaw=FMath::FInterpConstantTo(FreeYaw,FreeYaw*Damping,Dt,315.f);
        FreePitch=FMath::FInterpConstantTo(FreePitch,FreePitch*Damping,Dt,235.f);
        if(FMath::Abs(FreeYaw)<.01f)FreeYaw=0;
        if(FMath::Abs(FreePitch)<.01f)FreePitch=0;
    }
    P.LookPitch=FMath::Clamp(float(GetBaseAimRotation().GetNormalized().Pitch)+FreePitch,-46.f,43.f);
    P.bEyePose=(bFieldRunner||(Armed&&View==ERidgeCamera::Eye))&&IsLocallyControlled()&&IsPlayerControlled();
    P.bSightFrame=P.bEyePose||bFieldRunner;
    P.bRig=bWearingRig;
    P.bFrontGrip=bFrontGrip;
    P.bWideGuard=bWideGuard;
    const float Lead=P.bEyePose?FMath::Clamp(float(FMath::FindDeltaAngleDegrees(double(Yaw),GetControlRotation().Yaw)),-52.f,52.f):0.f;
    P.WorkYaw=Lead;
    P.PackPitch=FMath::Clamp(float(GetBaseAimRotation().GetNormalized().Pitch),-72.f,72.f);
    P.WorkPitch=FMath::Clamp(P.PackPitch,-46.f,43.f);
    P.LookYaw=FMath::Clamp(FreeYaw+Lead,-HeadTurn,HeadTurn);
    P.bFirst=P.Recline<0.f&&IsLocallyControlled()&&View==ERidgeCamera::Eye&&(!P.bEyePose||ActionDistance<27.f);
    // This short, local palm scan owns only the unarmed training pose.
    const float ContactTime=Clock()-LastInteract;
    if(P.bReader){P.bReader=false;P.bWatchReach=false;P.DeskReach=0.f;}
    if(!bFieldRunner&&!bFitting&&LastReader.IsValid())
    {
        const auto* Reader=LastReader.Get();
        const auto Local=Reader->GetActorTransform().InverseTransformPosition(FootPoint());
        const float Facing=FVector::DotProduct(Reader->GetActorForwardVector(),GetActorForwardVector());
        const float Weight=FMath::SmoothStep(.01f,.26f,ContactTime)*(1.f-FMath::SmoothStep(.38f,.71f,ContactTime));
        const bool Clear=!Armed&&!bKnifeOut&&!bSideOut&&P.Carry<.02f&&P.Prone<.02f&&P.Crouch<.02f;
        P.DeskReach=Clear?Weight*FMath::SmoothStep(.64f,.95f,Facing)*
            (1.f-FMath::SmoothStep(101.f,123.f,float(-Local.X)))*FMath::SmoothStep(55.f,72.f,float(-Local.X))*
            (1.f-FMath::SmoothStep(22.f,47.f,float(FMath::Abs(Local.Y)))):0.f;
        P.bReader=P.bWatchReach=P.DeskReach>0.f;
        P.LookPitch=FMath::Lerp(P.LookPitch,-31.f,P.DeskReach*.89f);
        if(P.bWatchReach)
        {
            const FVector Goal=Reader->GetActorTransform().TransformPosition(FVector(-39.,11.,96.98+11.*(1.-Weight)));
            P.DeskPalm=GetActorQuat().UnrotateVector(Goal-FootPoint());
            P.DeskTurn=0.f;
        }
        if(Weight<=0.f&&ContactTime>.38f)LastReader.Reset();
    }
    P.Interact=FMath::Max(P.Reaching(),Bell(ContactTime/.61f));
    P.Guard=FMath::SmoothStep(0.f,.18f,FMath::Min(RushRemaining,2.4f-RushRemaining));
    P.Emit=bFieldRunner?Recoil.Stock:Bell((Clock()-LastFieldSend)/.188f)*FieldMotionScale;
    P.Cast=Bell((Clock()-LastCast)/.68f);
    const URidgePack* B=Pack();
    P.bField=bFieldRunner||bFitting||Armed;
    if(Armed)
    {
        P.ReloadPhase=Medical.Phase;
        if(Medical.bAnxious&&P.ReloadPhase>=0)
        {
            // Retain the same physical magazine path. Slow the reach at the
            // pocket and recover the lost time on the way up.
            const float Pressure=FMath::SmoothStep(.19f,.47f,P.ReloadPhase)-FMath::SmoothStep(.51f,.83f,P.ReloadPhase);
            P.ReloadPhase-=.055f*Pressure;
        }
        P.ExchangeOld=P.ExchangeNew=0;
        P.KeepPoint={11.,-13.,-19.};P.TakePoint={13.,-5.,-18.};
    }
    P.bPack=(bFieldRunner||bFitting)?bWearingPack:GetWorld()->GetMapName().EndsWith(TEXT("Ridge06"));
    // Honour H after the current transfer, without teleporting either hand.
    if(P.PackStyle<0)
    {
        // A loose spare goes straight back to storage. Only a weapon reload must
        // wait for the support hand to follow the magazine back to the rifle.
        const bool Loose=P.ReloadPhase<0.f;
        P.PressHold=Change(P.PressHold,0.f,Dt,Loose?.12f:.26f);
        P.PressHand=Change(P.PressHand,0.f,Dt,Loose?.105f:.23f);
        const bool Stow=UsingSidearm()||bHauling||P.bWatchReach||P.CastTop>0.f||bKnifeOut||P.Blade>0.f||P.Aid.bActive||P.Aid.Blend>0.f;
        P.Sling=Change(P.Sling,Stow&&P.Carry>.5f?1.f:0.f,Dt,.32f);
        P.Blade=Change(P.Blade,bKnifeOut&&!UsingSidearm()&&!P.Aid.bActive&&P.Aid.Blend<=0.f&&(!B||!B->bScanner||P.Sling>.9f)?1.f:0.f,Dt,.24f);
        if(KnifeProp)KnifeProp->SetVisibility(P.Blade>.29f);
        if(P.Pistol)
        {
            // The holster is always on the right. Reach it with that hand
            // before lowering the pistol, even if the player last held it left.
            const float OldLeft=P.PistolLeft;
            const bool Drawn=bSideOut&&(!B||!B->bScanner||P.Sling>.88f);
            const bool WantLeft=Drawn&&P.SideDraw>=1.f&&B&&B->bLeftHand;
            if(P.PistolReload<0.f)
                P.PistolLeft=Change(P.PistolLeft,WantLeft?1.f:0.f,Dt,Drawn?.51f:.38f);
            if(P.PistolLeft==0.f)P.SideDraw=Change(P.SideDraw,Drawn?1.f:0.f,Dt,Drawn?.4f:.31f);
            if(P.SideDraw>0.f)P.HandSide=P.PistolLeft>.5f?-1.f:1.f;
            PlaceSidearm(P.PistolLeft!=OldLeft);
        }
        if(P.CastTop<=0.f)P.Fetch=Change(P.Fetch,0.f,Dt,.23f);
    }
    const bool TakeDose=P.Aid.bActive&&P.Aid.Phase<.85f&&P.Blade<=0.f&&
        (P.Carry<.5f||P.Sling>=.999f)&&!Transit.IsClimb();
    P.Aid.Blend=Change(P.Aid.Blend,TakeDose?1.f:0.f,Dt,TakeDose?.195f:.135f);
    if(AidProp)
    {
        const bool Show=P.Aid.bActive&&P.Aid.Blend>.45f&&AidProp->GetStaticMesh()!=nullptr&&!IsHidden();
        if(Show!=AidProp->IsVisible())AidProp->SetVisibility(Show);
        if(!Show&&AidDetail&&AidDetail->IsVisible())AidDetail->SetVisibility(false);
    }
    const float Chosen=UsingSidearm()||HandlingKnife()||P.ReloadPhase>=0.f||P.DrawPhase>=0.f||P.PackStyle>=0||P.Sling>0?P.HandSide:B&&B->bLeftHand?-1.f:1.f;
    if(P.HandSide!=Chosen&&P.Carry>.4f)P.SwitchHands=1.f-P.SwitchHands;
    P.HandSide=Chosen;
    P.SwitchHands=Change(P.SwitchHands,0,Dt,.39f);
    P.Carry=Change(P.Carry,Armed||(B&&B->bScanner)?1:0,Dt,.26f);
    const bool SteadyAction=bFieldRunner?HasWeaponSupport(bSingleAim):
        !Transit.IsBusy()||(Transit.Kind==ERidgeAction::Slide&&bSingleAim);
    const bool WeaponReady=bSideOut?P.SideDraw>.92f&&!P.PassingPistol()&&P.PistolReload<0.f:P.Sling<=0.f&&B&&B->bScanner;
    const bool Focused=P.PackStyle<0&&WeaponReady&&P.DrawPhase<0.f&&bClose&&P.bField&&SteadyAction&&
        (P.ReloadPhase<0.f||P.ReloadPhase>.91f);
    const bool LedgePoint=CanPointOnLedge();
    P.Single=Change(P.Single,bSingleAim&&(Focused||LedgePoint)?1:0,Dt,.21f);
    const bool Magnified=!UsingSidearm()&&WornCode>=0&&((WornCode>>26)&3)==2;
    const float LiftTime=Speed>300.f?.54f:Magnified?.335f:.275f;
    P.Focus=Armed?Medical.Focus:Change(P.Focus,Focused?1:0,Dt,Focused?LiftTime*FieldRaiseScale*(1.f+.56f*FieldFatigue):P.ReloadPhase>=0?.172f:.215f);
    // Retract the view model on approach to a surface, then ease it forward
    // again. This is pose only. The gameplay origin remains on the held mesh.
    float Retreat=0,Level=-76.f;
    const bool bProne=P.bSightFrame&&P.Prone>.1f&&P.WorkPitch<-10.f;
    if(P.bSightFrame&&P.Carry>.05f&&!Transit.IsClimb())
    {
        const FVector From=FieldEye();
        const auto Look=WeaponHeading();
        const auto Query=FCollisionQueryParams(SCENE_QUERY_STAT(CarriedClearance),false,this);
        FHitResult ContactHit;
        if(bProne&&GetWorld()->SweepSingleByChannel(ContactHit,From,From+Look.Vector()*130.,FQuat::Identity,ECC_Visibility,
             FCollisionShape::MakeSphere(7.0f),Query))
        {
            // Lying down, the view meets the floor long before the rifle does.
            // Lay the rifle along it. Only a wall pushes the rifle back.
            if(ContactHit.ImpactNormal.Z>.7f)
                Level=-FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(
                    (float(From.Z-ContactHit.ImpactPoint.Z)-FMath::Lerp(22.f+6.f*P.Single,7.f,Ease(P.Focus)*(1.f-P.Single))-
                        5.f*Bell(P.SwitchHands))/73.f,.08f,.96f)));
        }
        // Probe the unobstructed carry line below and beside the eye. Probing
        // last frame's already folded prop oscillates in and out of cover.
        const float Aim=Ease(P.Focus)*(1.f-P.Single);
        const float Span=FMath::Lerp(80.f,73.f,Aim);
        const float LeadIn=FMath::Clamp(float(GetVelocity()|Look.Vector())*Dt,0.f,16.f);
        const float SideGap=10.f*(1.f-Aim)*P.GripSide();
        const FVector Start=From+Look.RotateVector(FVector(0,SideGap,FMath::Lerp(-11.f,-6.85f,Aim)));
        const FVector End=From+Look.RotateVector(FVector(Span+LeadIn,SideGap,FMath::Lerp(-16.f,-6.85f,Aim)));
        const bool Blocked=GetWorld()->SweepSingleByChannel(ContactHit,Start,End,FQuat::Identity,ECC_Visibility,
            FCollisionShape::MakeSphere(4.f),Query);
        // A steep glance can hit the top of a seat without ever touching
        // the vertical face. Fold in parallel to the chest, not to the floor.
        if(Blocked&&ContactHit.ImpactNormal.Z>=.7f&&ContactHit.ImpactPoint.Z>Feet.Z+15.&&
            P.Prone<.1f&&Look.Pitch<-18.f)
        {
            Retreat=1.f-FMath::SmoothStep(Span-7.f,Span+LeadIn,float(ContactHit.Distance));
            P.CoverYaw=0.f;
        }
        else if(Blocked&&ContactHit.ImpactNormal.Z<.7f)
        {
            const float Tight=FMath::Clamp((Span+LeadIn-float(ContactHit.Distance))/(Span-21.f),0.f,1.f);
            Retreat=Tight*FMath::Sqrt(3.f-2.f*Tight);
            // At a shallow angle the usual cross-body turn can point
            // straight through the wall. Finish parallel to that face and
            // allow the inside wrist to move with the opposite shoulder.
            const FVector Into=(-ContactHit.ImpactNormal).GetSafeNormal2D();
            const float Relative=FMath::FindDeltaAngleDegrees(float(Look.Yaw),float(Into.Rotation().Yaw));
            // Use the same wall frame throughout the handoff, even when the
            // signed hand weight crosses zero at mid-transfer.
            P.CoverYaw=FMath::Clamp(Relative,-65.f,65.f);
            const float Depth=(ContactHit.ImpactPoint-Feet)|Into;
            // From an oblique approach the fore-end first swings towards
            // the normal. Reserve space for that sweep, on either shoulder.
            const float SwingRoom=7.f*FMath::SmoothStep(0.f,28.f,FMath::Abs(P.CoverYaw));
            Retreat=FMath::Max(Retreat,1.f-FMath::SmoothStep(54.f,96.f,Depth-LeadIn-SwingRoom));
        }
    }
    // Take over from the line of sight, and hand back to it, without a step and
    // alike at any frame rate. Rise quickly enough to keep up with a fall.
    const float Gaze=float(GetBaseAimRotation().GetNormalized().Pitch);
    const float Held=FMath::Max(P.GroundTilt,Gaze),Wanted=FMath::Max(Level,Gaze);
    P.GroundTilt=Level<=Gaze&&P.GroundTilt<=Gaze+.1f?-76.f:
        FMath::Lerp(Held,Wanted,1.f-FMath::Exp(-(Wanted>Held?34.f:14.f)*Dt));
    if(bRangeSafe){Retreat=1.f;P.CoverYaw=0.f;}
    // Let go over about a third of a second: the hand comes back with the glove opening, not in one frame.
    P.TowGrip=Change(P.TowGrip,bHauling?P.DeskReach:0.f,Dt,bHauling?.139f:.32f);
    P.Crowded=Retreat>P.Crowded?Retreat:FMath::FInterpTo(P.Crowded,Retreat,Dt,12.f);
    const float Rest=1.f-Ease(P.Focus);
    const float Exchange=FMath::Max(P.ReloadWeight(),P.BoltReach()*.81f);
    const float Lift=4.f*Rest*(1.f-Rest)*(1.f-Exchange);
    // Let a shot without sights curl the finger briefly. Stay clear of the
    // guard when lowered, blocked by cover, changing hands or reloading.
    const float Clear=(1.f-FMath::SmoothStep(.02f,.12f,P.Crowded))*(1.f-Exchange)*(1.f-Bell(P.SwitchHands));
    const float IndexTarget=FMath::Max(FMath::SmoothStep(.27f,.92f,P.Focus),FMath::SmoothStep(.013f,.052f,P.Emit))*Clear;
    P.IndexFlex=Change(P.IndexFlex,IndexTarget,Dt,IndexTarget>P.IndexFlex?.079f:.134f);
    const float Transfer=P.CarryWeight();
    const float Motion=P.RunHold*(1-P.Crouch)*(1-P.Prone)*(1-Exchange);
    const float ReachAcross=Bell(P.SwitchHands);
    const float HandBreath=FMath::Sin(P.IdleTime*2.05f);
    const auto Pointing=WeaponHeading();
    const float ViewTilt=float(Pointing.Pitch);
    const float WeaponYaw=P.WorkYaw+FMath::FindDeltaAngleDegrees(GetControlRotation().Yaw,Pointing.Yaw);
    P.LowerLook=P.bSightFrame?FMath::SmoothStep(14.f,70.f,-ViewTilt)*P.Carry:0.f;
    const float LinkTilt=FMath::Max(P.GroundTilt,P.bSightFrame?FMath::Lerp(ViewTilt,FMath::Clamp(ViewTilt,-66.f,68.f),Rest):FMath::Clamp(ViewTilt,-66.f,68.f));
    P.LinkRotation=FRotator(LinkTilt+6.1f*Exchange-1.5f*Transfer+1.45f*Lift
        -1.9f*P.BoltTravel()-Rest*(3.6f+17*Motion+1.4f*P.Stride)-15*P.Interact+(bFieldRunner?0.f:P.Emit*(2.4f+3.8f*P.Single))+HandBreath*.25f*Rest-15*P.Guard-18*P.Cast,
        WeaponYaw-P.GripSide()*((23*Motion+13*P.Interact)*Rest+.74f*P.Single+20*Exchange+2.45f*Lift),
        Pointing.Roll-P.GripSide()*((2.f+12*Motion)*Rest+8*P.Single+12*P.Crowded+5*Lift-27.f*Exchange-4.f*Transfer)-6*ReachAcross*P.GripSide()+P.Lean*(FRidgePose::LeanRoll+.8f*Rest));
    if(!P.ImpactTurn.Offset.IsNearlyZero())
    {
        const auto Kick=P.ImpactTurn.Offset.GetClampedToMaxSize(14.)*.36;
        P.LinkRotation+=FRotator(Kick.X,Kick.Y,Kick.Z);
    }
    if(Armed)
    {
        const float Stress=Medical.bAnxious?1.52f*Exchange:0.f;
        const float Tremor=Medical.Sway*.082f;
        P.LinkRotation.Pitch+=Tremor*FMath::Sin(P.IdleTime*2.41f)+Stress*FMath::Sin(P.IdleTime*24.6f);
        P.LinkRotation.Yaw+=Tremor*.69f*FMath::Cos(P.IdleTime*1.72f)+Stress*.74f*FMath::Sin(P.IdleTime*18.1f);
        P.LinkRotation.Roll+=Stress*(2.8f+FMath::Sin(P.IdleTime*36.f));
    }
    // Keep both contacts attached to the same frame during lift, descent and
    // landing. Aimed movement stays small enough to retain the sight picture.
    const float Cushion=(1.f-.80f*P.Focus)*(1.f-Exchange)*(1.f-P.DrawWeight());
    P.LinkRotation.Yaw-=Cushion*P.SideLoad*1.52f;
    P.LinkRotation.Roll-=Cushion*P.SideLoad*2.8f;
    P.LinkRotation.Pitch+=Cushion*(-1.7f*P.ForwardLoad-5.1f*P.AirRise+2.9f*P.AirDrop-5.7f*P.Landing-6.3f*P.Kneel);
    P.LinkRotation.Roll+=Cushion*P.GripSide()*(6.4f*P.AirRise+2.4f*P.AirDrop-3.2f*P.Landing+8.5f*P.Kneel);
    const float Draw=P.DrawWeight();
    P.LinkRotation.Pitch-=Draw*53.f;
    P.LinkRotation.Yaw-=Draw*P.HandSide*31.f;
    P.LinkRotation.Roll+=Draw*P.HandSide*26.f;
    if(P.Crowded>0.f)
    {
        // While passing the grip between hands the two lateral angles
        // cancel. Arc up through the middle instead of swinging forward.
        const double Across=1.-FMath::Square(FMath::Square(double(P.GripSide())));
        const double Port=FMath::Lerp(FMath::Lerp(13.-5.*P.Crouch,1.,double(P.Prone)),84.,Across);
        P.LinkRotation.Pitch=FMath::Lerp(P.LinkRotation.Pitch,Port,P.Crowded);
        P.LinkRotation.Yaw=FMath::Lerp(P.LinkRotation.Yaw,WeaponYaw+P.CoverYaw-80.*P.GripSide(),P.Crowded);
        P.LinkRotation.Roll-=74.*Across*P.Crowded*(1.f-FMath::SmoothStep(.28f,.88f,P.GripSide()));
    }
    const double InspectRoll=LowInspection(P);
    if(InspectRoll>0.)
    {
        const double FloorPitch=P.TreadTilt.RotateVector(FRotator(0,P.LinkRotation.Yaw,0).Vector()).Rotation().Pitch;
        P.LinkRotation.Pitch=FMath::Lerp(P.LinkRotation.Pitch,FMath::Max(P.LinkRotation.Pitch,FloorPitch-7.),InspectRoll);
        P.LinkRotation.Roll=FMath::Lerp(P.LinkRotation.Roll,-77.*P.GripSide(),InspectRoll);
    }
    if(P.KneeCarry>.001f)
    {
        P.LinkRotation=FMath::Lerp(P.LinkRotation,KneeEntry,P.KneeCarry*(1.f-P.Crowded));
    }
    ComputeLedgePose(P);
    if(P.Ledge.Point>0.f)
    {
        const auto& Edge=P.Ledge;
        // Keep the front end above the edge even when looking down on takeoff.
        const float Room=FMath::Max(0.f,float(Edge.Hip.Z-Edge.Lip.Z)+12.f);
        const float Down=FMath::RadiansToDegrees(FMath::Atan2(Room,95.f));
        const FRotator Raised(FMath::Clamp(ViewTilt,-Down,58.f),WeaponYaw,-9.f*P.HandSide);
        P.LinkRotation=FMath::Lerp(P.LinkRotation,Raised,Edge.Point);
    }
    const bool bTraversing=Transit.IsClimb();
    P.Up=Change(P.Up,bTraversing?1:0,Dt,.14f);
    if(bTraversing)
    {
        P.UpAlpha=TransitAlpha();P.bVault=Transit.Kind==ERidgeAction::Vault;
        P.UpHeight=Transit.Lip.Z-Feet.Z;P.LipForward=(Transit.Lip-Feet)|GetActorForwardVector();
    }
    else P.UpAlpha=1;
    if(GetNetMode()!=NM_DedicatedServer&&(IrisSurface||(PatrolMesh&&BodyAsset==PatrolMesh)))
        GetMesh()->SetMorphTarget(TEXT("Blink"),FMath::Max3(P.ShutEyes,P.BlinkWeight(),FMath::Clamp(float(P.ImpactLoad.Offset.Z),0.f,1.f)));
    if(GetNetMode()!=NM_DedicatedServer&&PatrolMesh&&BodyAsset==PatrolMesh)
    {
        P.PoseGloves(GetMesh());
        P.PoseFace(GetMesh());
    }
    if(IrisSurface && GetNetMode()!=NM_DedicatedServer)
    {
        const float T=FMath::Fmod(P.IdleTime,14.6f);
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
    CameraZ=159-56*Ease(P.Crouch)*(1-Ease(P.Prone))-124*Ease(P.Prone)-8*P.Landing-9*FMath::Abs(P.Reach)+(1.05f+.45f*P.Pace)*P.Stride*(-FMath::Cos(P.Phase*4*PI-P.Support*2*PI));
    CameraZ=FMath::Lerp(CameraZ,94.f,Ease(P.Slide));
    CameraZ=FMath::Lerp(CameraZ,float(P.Ledge.Hip.Z)+57.f-P.Ledge.Bend*.4f,P.Ledge.Weight);
    P.EyeLevel=CameraZ-5.4f*FMath::Abs(P.Lean);
}
