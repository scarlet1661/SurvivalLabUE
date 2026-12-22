#include "RidgeArticulation.h"
#include "RidgeTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "ReferenceSkeleton.h"

void FRidgeGripWeights::Apply(USkeletalMeshComponent* Body)const
{
    static const FName Targets[2][Count]={
        {TEXT("Grip_L"),TEXT("Cup_L"),TEXT("Gather_L"),TEXT("ThumbPress_L"),TEXT("Cradle_L"),TEXT("Enclose_L"),TEXT("Hook_L"),TEXT("Clasp_L"),TEXT("Fore_L"),TEXT("Wield_L"),TEXT("IndexOut_L"),TEXT("IndexArc_L")},
        {TEXT("Grip_R"),TEXT("Cup_R"),TEXT("Gather_R"),TEXT("ThumbPress_R"),TEXT("Cradle_R"),TEXT("Enclose_R"),TEXT("Hook_R"),TEXT("Clasp_R"),TEXT("Fore_R"),TEXT("Wield_R"),TEXT("IndexOut_R"),TEXT("IndexArc_R")}
    };
    for(int I=0;I<2;++I)
        for(int J=0;J<Count;++J)
            Body->SetMorphTarget(Targets[I][J],Hand[I][J]);
}

namespace RidgeArticulation
{
    static const FName Digits[2][5][3]={
        {
            {TEXT("Little_01_L"),TEXT("Little_02_L"),TEXT("Little_03_L")},
            {TEXT("Ring_01_L"),TEXT("Ring_02_L"),TEXT("Ring_03_L")},
            {TEXT("Middle_01_L"),TEXT("Middle_02_L"),TEXT("Middle_03_L")},
            {TEXT("Index_01_L"),TEXT("Index_02_L"),TEXT("Index_03_L")},
            {TEXT("Thumb_01_L"),TEXT("Thumb_02_L"),TEXT("Thumb_03_L")}
        },
        {
            {TEXT("Little_01_R"),TEXT("Little_02_R"),TEXT("Little_03_R")},
            {TEXT("Ring_01_R"),TEXT("Ring_02_R"),TEXT("Ring_03_R")},
            {TEXT("Middle_01_R"),TEXT("Middle_02_R"),TEXT("Middle_03_R")},
            {TEXT("Index_01_R"),TEXT("Index_02_R"),TEXT("Index_03_R")},
            {TEXT("Thumb_01_R"),TEXT("Thumb_02_R"),TEXT("Thumb_03_R")}
        }
    };
    static const FName Arms[2][6]={
        {TEXT("Arm_L"),TEXT("Forearm_L"),TEXT("Hand_L"),TEXT("UpperTwist_L"),TEXT("LowerTwist_L"),TEXT("Ball_L")},
        {TEXT("Arm_R"),TEXT("Forearm_R"),TEXT("Hand_R"),TEXT("UpperTwist_R"),TEXT("LowerTwist_R"),TEXT("Ball_R")}
    };
    struct FArc { float X,Y,Z; };
    static constexpr FArc Curves[5][FRidgeGripWeights::Count][3]={
        #include "RidgeDigitAngles.inl"
    };

    void FJoints::Bind(const FReferenceSkeleton& Ref)
    {
        auto Bone=[&](FName Name){return Ref.FindBoneIndex(Name);};
        Pelvis=Bone(TEXT("Pelvis"));Spine=Bone(TEXT("Spine"));Chest=Bone(TEXT("Chest"));
        Neck=Bone(TEXT("Neck"));Head=Bone(TEXT("Head"));Pack=Bone(TEXT("Pack"));
        Crest=Bone(TEXT("Crest"));Tail_01=Bone(TEXT("Tail_01"));
        Tail_02=Bone(TEXT("Tail_02"));Tail_03=Bone(TEXT("Tail_03"));
        for(int I=0;I<2;++I)
        {
            auto& S=Side[I];
            S.Clavicle=Bone(I?TEXT("Clavicle_R"):TEXT("Clavicle_L"));
            S.Arm=Bone(Arms[I][0]);S.Forearm=Bone(Arms[I][1]);S.Hand=Bone(Arms[I][2]);
            S.Twist[0]=Bone(Arms[I][3]);S.Twist[1]=Bone(Arms[I][4]);S.Ball=Bone(Arms[I][5]);
            S.Thigh=Bone(I?TEXT("Thigh_R"):TEXT("Thigh_L"));
            S.Shin=Bone(I?TEXT("Shin_R"):TEXT("Shin_L"));
            S.Foot=Bone(I?TEXT("Foot_R"):TEXT("Foot_L"));
            S.Temple=Bone(I?TEXT("Temple_R"):TEXT("Temple_L"));
            S.Eye=Bone(I?TEXT("Eye_R"):TEXT("Eye_L"));
            S.Cap=Bone(I?TEXT("Patella_R"):TEXT("Patella_L"));
            for(int D=0;D<5;++D)for(int J=0;J<3;++J)S.Finger[D][J]=Bone(Digits[I][D][J]);
        }
    }

    bool HasPatrolJoints(const FReferenceSkeleton& Ref)
    {
        for(int I=0;I<2;++I)
        {
            auto ChildOf=[&](FName Child,FName Parent)
            {
                const int B=Ref.FindBoneIndex(Child);
                return B>0 && Ref.GetBoneName(Ref.GetParentIndex(B))==Parent;
            };
            const auto& A=Arms[I];
            if(!ChildOf(A[3],A[0]) || !ChildOf(A[4],A[1]) || !ChildOf(A[5],I?TEXT("Foot_R"):TEXT("Foot_L")))return false;
            if(!ChildOf(I?TEXT("Patella_R"):TEXT("Patella_L"),I?TEXT("Shin_R"):TEXT("Shin_L")))return false;
            for(const auto& Finger:Digits[I])
                if(!ChildOf(Finger[0],A[2]) || !ChildOf(Finger[1],Finger[0]) || !ChildOf(Finger[2],Finger[1]))return false;
        }
        return true;
    }

    float ToeHinge(const FRidgePose& P,int I)
    {
        if(P.Recline>=0.f)return 0.f;
        const float Resting=(1.f-P.Slide)*(1.f-P.Airborne)*(1.f-P.Up);
        // Stay on the ball of the forward foot while the other knee lands.
        // Release the hinge again as the boot turns onto its outer edge.
        const float Tall=1.f-FMath::SmoothStep(0.f,1.f,P.Crouch);
        const float Plant=FMath::SmoothStep(.056f,.27f,P.Prone)*
            (1.f-FMath::SmoothStep(.28f+.13f*Tall,.52f+.09f*Tall,P.Prone));
        // Keep the loaded bending angle until the ankle solver takes over.
        const float Release=P.Prone*FMath::SmoothStep(.035f,.115f,P.Prone);
        return Resting*FMath::Max(P.BallPitch[I]*(1.f-Release),Plant*(I?26.f:33.f+9.f*Tall));
    }

    void Solve(const FRidgePose& P,const FReferenceSkeleton& Ref,const FJoints& Joints,TArrayView<const FTransform> Rest,TArrayView<FTransform> World)
    {
        // This is the mesh's own reference order. Older optional characters
        // share a USkeleton but deliberately do not carry these skin joints.
        if(Joints.Side[0].Ball==INDEX_NONE)return;
        FRidgeGripWeights Glove;
        P.GloveWeights(Glove);
        auto Delta=[&](int I){return (World[I].GetRotation()*Rest[I].GetRotation().Inverse()).GetNormalized();};
        auto Articulate=[&](int Bone,const FQuat& Motion)
        {
            const int Parent=Ref.GetParentIndex(Bone);
            const FTransform Joint=Ref.GetRefBonePose()[Bone]*World[Parent];
            World[Bone]=FTransform((Delta(Parent)*Motion*Rest[Bone].GetRotation()).GetNormalized(),Joint.GetLocation());
        };
        const float Free=P.bAtCounter||P.Recline>=0.f?0.f:1.f-FMath::SmoothStep(0.f,.82f,
            P.Carry+P.Blade+P.Handling()+P.Interact+P.Guard+P.Emit+P.DeskReach+P.Up+P.Prone+P.Faint);
        for(int I=0;I<2;++I)
        {
            const auto& A=Joints.Side[I];
            const int Ball=A.Ball;
            if(Ball>0)Articulate(Ball,FRotator(ToeHinge(P,I),0.,0.).Quaternion());
            // A rigid plate carried between upper and lower straps must not
            // shear like cloth or face the floor just because the shin does.
            const int Cap=A.Cap;
            if(Cap>0&&Ball>0)
            {
                const int Lower=Ref.GetParentIndex(Cap),Upper=Ref.GetParentIndex(Lower);
                const int Ankle=Ref.GetParentIndex(Ball);
                const FVector Centre=World[Lower].GetLocation();
                const FVector Above=(World[Upper].GetLocation()-Centre).GetSafeNormal();
                const FVector Below=(Centre-World[Ankle].GetLocation()).GetSafeNormal();
                const auto Axis=(Above+Below).GetSafeNormal();
                const auto Front=Below-Above;
                const auto Neutral=Delta(Lower);
                const float Flex=FMath::SmoothStep(.11f,.64f,float(Front.Length()));
                FQuat Cover=Neutral;
                if(Flex>.001f&&!Axis.IsNearlyZero())
                {
                    const FQuat Bent=FRotationMatrix::MakeFromZX(Axis,Front).ToQuat();
                    Cover=FQuat::Slerp(Neutral,Bent,double(Flex));
                }
                World[Cap]=FTransform((Cover*Rest[Cap].GetRotation()).GetNormalized(),Centre);
            }
            // Transfer only axial roll to the cloth. Wrist flexion must not
            // bend the sleeve a second time. Each twist pivots on its own shaft.
            for(int J=0;J<2;++J)
            {
                const int Root=J?A.Forearm:A.Arm,End=J?A.Hand:A.Forearm,Roll=A.Twist[J];
                if(Root<0 || End<0 || Roll<0)continue;
                const FVector Axis=(Rest[End].GetLocation()-Rest[Root].GetLocation()).GetSafeNormal();
                const FQuat Relative=Delta(Root).Inverse()*Delta(End);
                // The signed twist is ambiguous at a half-turn. Fade its
                // influence near that branch so crossing it cannot flip a cuff.
                const double Raw=Relative.GetTwistAngle(Axis);
                const double Angle=FMath::Clamp(Raw,-1.45,1.45)*(1.-FMath::SmoothStep(2.22,UE_DOUBLE_PI,FMath::Abs(Raw)));
                Articulate(Roll,FQuat(Axis,Angle*(J?.67:.32)));
            }
            const FVector3f Mirror=I?FVector3f(-1.f,1.f,-1.f):FVector3f(1.f);
            const float Loose=Free*(1.f-P.RigHold(I==0)*(1.f-P.Stride));
            for(int D=0;D<5;++D)
            {
                FVector3f Bend[3]={FVector3f::ZeroVector,FVector3f::ZeroVector,FVector3f::ZeroVector};
                for(int K=0;K<FRidgeGripWeights::Count;++K)
                {
                    const float V=Glove.Hand[I][K];
                    if(V==0.f)continue;
                    for(int J=0;J<3;++J)
                    {
                        const auto& Arc=Curves[D][K][J];
                        Bend[J]+=V*FVector3f(Arc.X,Arc.Y,Arc.Z);
                    }
                }
                // Each finger lets go in sequence as the next piece
                // leaves the palm. Keep the authored thumb pad in contact.
                if(D<4&&P.PressHand>0.f&&((P.HandSide>0.f)==(I==1)))
                {
                    const float Delay=.052f*D;
                    const float Open=FMath::SmoothStep(.05f+Delay,.35f+Delay,P.PressBeat)
                        -FMath::SmoothStep(.46f+Delay,.81f+Delay,P.PressBeat);
                    const float Curl=FMath::DegreesToRadians(P.PressHand*(
                        -Open*(2.5f+2.1f*D+.9f*(3-P.InPalm))
                        +(P.Pressure()*(3.3f-.65f*D))-P.Unclasp*(7.8f+D)));
                    Bend[0].X+=.55f*Curl;
                    Bend[1].X+=Curl;
                    Bend[2].X+=.58f*Curl;
                }
                if(Loose>.001f)
                {
                    // A relaxed glove trails the elbow. The small fingers gather
                    // first and the index opens sooner. Never add sway to an
                    // authored object contact, trigger or thumb stroke.
                    const float Lag=.15f*D;
                    const float Phase=P.Phase*(2.f*PI)+I*PI-.35f-Lag;
                    const float Breath=FMath::Sin(1.7f*P.IdleTime+I*1.2f+Lag);
                    const float Drift=FMath::Sin(.79f*P.IdleTime-I*1.4f-Lag);
                    const float Step=P.Stride*(1.f-P.Airborne);
                    const float Pressure=1.9f*Breath+1.2f*Drift+
                        Step*(4.5f*FMath::Sin(Phase)+1.7f*FMath::Sin(Phase*2.f)+P.Run*5.f)+
                        P.AirDrop*6.f-P.AirRise*7.f+P.Landing*9.f+P.Kneel*5.f+P.Impulse*3.f;
                    const float Flex=FMath::DegreesToRadians(Pressure*Loose);
                    if(D==4)
                    {
                        Bend[0].Y-=.41f*Flex;
                        Bend[1].X+=.55f*Flex;
                        Bend[2].X+=.29f*Flex;
                    }
                    else
                    {
                        const float Gather=Flex*(1.f-.11f*D);
                        Bend[0].X+=.57f*Gather;
                        Bend[0].Y+=(D-1.5f)*.13f*Flex;
                        Bend[1].X+=Gather;
                        Bend[2].X+=.52f*Gather;
                    }
                }
                for(int J=0;J<3;++J)
                {
                    const int Joint=A.Finger[D][J];
                    if(Joint==INDEX_NONE)continue;
                    Articulate(Joint,FQuat::MakeFromRotationVector(FVector(Bend[J]*Mirror)));
                    // Open the web in the plane of the receiver before the
                    // hand passes the flared foot of the vertical grip.
                    if(J==0&&P.bFrontGrip&&P.SwitchHands>0.f&&(D==3||D==4))
                    {
                        const float Main=P.MainContact(I?1:-1);
                        const float SpreadAlpha=FMath::SmoothStep(.045f,.14f,Main)*(1.f-FMath::SmoothStep(.16f,.34f,Main));
                        const float Angle=FMath::DegreesToRadians((D==4?-6.f:5.f)*SpreadAlpha*(I?1.f:-1.f));
                        const auto Up=P.LinkRotation.RotateVector(FVector::UpVector);
                        World[Joint].SetRotation((FQuat(Up,Angle)*World[Joint].GetRotation()).GetNormalized());
                    }
                    // The sleeve's ribs widen both sides of the handguard.
                    // Open at the knuckles, preserving all fingertip curls.
                    if(J==0&&P.bWideGuard&&P.Carry>0.f)
                    {
                        constexpr float Spread[]={-10.f,-9.f,-9.f,-12.f,13.f}; // little to thumb
                        const float Wrap=Glove.Hand[I][FRidgeGripWeights::Cup]*(1.f-P.SideDraw)*P.Carry*
                            (1.f-P.MainContact(I?1:-1))*(1.f-P.HandContact());
                        const float Angle=FMath::DegreesToRadians(Spread[D]*Wrap*(I?-1.f:1.f));
                        World[Joint].SetRotation((FQuat(P.LinkRotation.Vector(),Angle)*World[Joint].GetRotation()).GetNormalized());
                    }
                }
            }
        }
    }
}
