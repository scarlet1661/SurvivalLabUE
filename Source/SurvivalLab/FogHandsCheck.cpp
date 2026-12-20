#include "RidgeController.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Engine/StaticMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/PlayerCameraManager.h"

#if !UE_BUILD_SHIPPING
#if WITH_EDITOR
#include "Engine/SkeletalMesh.h"
#include "RidgeArticulation.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "RidgePropShell.h"

namespace
{
    bool SleeveContact(USkeletalMeshComponent* Body,UStaticMeshComponent* Prop,bool Right,FString& Report)
    {
        TArray<FVector3f> Skin;
        if(!RidgeArticulation::ReadSurface(Body,Skin))return false;
        const auto& Rest=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0].StaticVertexBuffers.PositionVertexBuffer;
        const auto Local=Body->GetComponentTransform().GetRelativeTransform(Prop->GetComponentTransform());
        const RidgeTest::FPropShell Shell(Prop);
        if(Shell.Faces.IsEmpty()||int(Rest.GetNumVertices())!=Skin.Num())return false;
        const auto& Frame=Prop->GetComponentTransform();
        const FVector A=Frame.InverseTransformPosition(Body->GetSocketLocation(Right?TEXT("Forearm_R"):TEXT("Forearm_L")));
        const FVector B=Frame.InverseTransformPosition(Body->GetSocketLocation(Right?TEXT("Hand_R"):TEXT("Hand_L")));
        double Gap[]={50.,50.},Depth=0.;
        for(int J=0;J<Skin.Num();++J)
        {
            const auto& V=Rest.VertexPosition(J);
            if(V.Z<94.7f||V.Z>111.5f||(Right?V.Y:-V.Y)<16.f)continue;
            const FVector X=Local.TransformPosition(FVector(Skin[J]));
            Depth=FMath::Max(Depth,Shell.Inset(X));
            if(FMath::Abs(X.Z)<2.)continue;
            double& D=Gap[X.Z>0.];
            if(Shell.Bounds.ComputeSquaredDistanceToPoint(X)<D*D)D=Shell.Nearest(Shell.Faces,X,D);
        }
        const double Axis=FMath::Abs((A-B).GetSafeNormal().Z);
        Report=FString::Printf(TEXT("elbow=%s wrist=%s ends=%.3f,%.3f depth=%.3f axis=%.3f"),
            *A.ToCompactString(),*B.ToCompactString(),Gap[0],Gap[1],Depth,Axis);
        // Both ends must be seated. The splint remains parallel to the
        // forearm, allowing the small compression of a gathered sleeve.
        return Gap[0]<.24&&Gap[1]<.24&&Depth<.45&&Axis>.985&&A.Z< -9.&&B.Z>9.;
    }

    // Rasterize just the detached part and its gripping glove into the same
    // eye-space crop. A buried tablet can pass a contact test yet be invisible.
    struct FPartView
    {
        static constexpr int Width=40;
        FVector Eye,Forward,U,V;
        float Part[Width*Width]{},Glove[Width*Width]{};
        explicit FPartView(const FBox& Bounds,FVector AtEye):Eye(AtEye)
        {
            Forward=Bounds.GetCenter()-Eye;
            const double K=.46*Width*Forward.Size()/FMath::Max(.01,Bounds.GetExtent().Size());
            Forward.Normalize();
            Forward.FindBestAxisVectors(U,V);
            U*=K;V*=K;
        }

        FVector Project(FVector X)const
        {
            X-=Eye;
            const double Z=X.Dot(Forward);
            if(Z<=.1)return FVector::ZeroVector;
            return FVector(.5*Width+X.Dot(U)/Z,.5*Width+X.Dot(V)/Z,1./Z);
        }

        void Cover(float* Buffer,FVector A,FVector B,FVector C)const
        {
            A=Project(A);B=Project(B);C=Project(C);
            if(A.Z<=0||B.Z<=0||C.Z<=0)return;
            const int LX=FMath::Max(0,FMath::FloorToInt(FMath::Min3(A.X,B.X,C.X)));
            const int HX=FMath::Min(Width-1,FMath::FloorToInt(FMath::Max3(A.X,B.X,C.X)));
            const int LY=FMath::Max(0,FMath::FloorToInt(FMath::Min3(A.Y,B.Y,C.Y)));
            const int HY=FMath::Min(Width-1,FMath::FloorToInt(FMath::Max3(A.Y,B.Y,C.Y)));
            if(LX>HX||LY>HY)return;
            B-=A;C-=A;
            const double Det=B.X*C.Y-C.X*B.Y;
            if(FMath::Abs(Det)<1.e-8)return;
            for(int Y=LY;Y<=HY;++Y)for(int X=LX;X<=HX;++X)
            {
                const double S=((X+.5-A.X)*C.Y-(Y+.5-A.Y)*C.X)/Det;
                const double T=((Y+.5-A.Y)*B.X-(X+.5-A.X)*B.Y)/Det;
                if(S<0.||T<0.||S+T>1.)continue;
                float& Z=Buffer[Y*Width+X];
                Z=FMath::Max(Z,float(A.Z+B.Z*S+C.Z*T));
            }
        }

        float Visible()const
        {
            int Samples=0,Front=0;
            for(int I=0;I<Width*Width;++I)if(Part[I]>0.f)
            {
                ++Samples;
                if(Part[I]>=Glove[I])++Front;
            }
            return Samples<10?-1.f:float(Front)/Samples;
        }
    };

    bool AidContactPoints(USkeletalMeshComponent* Body,UStaticMeshComponent* Prop,bool Left,FString& Report,bool Pinch=false,
        const FVector* Eye=nullptr)
    {
        TArray<FVector3f> Skin;
        if(!RidgeArticulation::ReadSurface(Body,Skin))return false;
        const auto& Data=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        const auto* Weights=Body->GetSkinWeightBuffer(0);
        const auto Local=Body->GetComponentTransform().GetRelativeTransform(Prop->GetComponentTransform());
        const TCHAR* Prefixes[]={TEXT("Hand_"),TEXT("Thumb_"),TEXT("Index_"),TEXT("Middle_"),TEXT("Ring_"),TEXT("Little_")};
        if(!Weights||!Weights->GetNeedsCPUAccess())return false;
        const RidgeTest::FPropShell Shell(Prop);
        if(Shell.Faces.IsEmpty())return false;
        TBitArray<> Hand;
        if(Eye)Hand.Init(false,Skin.Num());
        double Gap[]={20.,20.,20.,20.,20.,20.};
        double Depth=0.;
        FVector Deepest=FVector::ZeroVector;
        int Part=INDEX_NONE;
        int Seen=0;
        for(const auto& Section:Data.RenderSections)
        {
            TArray<int> Digits;
            for(const auto Bone:Section.BoneMap)
            {
                const auto Name=Body->GetBoneName(Bone).ToString();
                int Digit=INDEX_NONE;
                if(Name.EndsWith(Left?TEXT("_L"):TEXT("_R")))for(int D=0;D<6;++D)
                    if(Name.StartsWith(Prefixes[D])){Digit=D;break;}
                Digits.Add(Digit);
            }
            for(uint32 N=0;N<Section.NumVertices;++N)
            {
                const uint32 J=Section.BaseVertexIndex+N;
                if(!Skin.IsValidIndex(J))return false;
                int Largest=0,Digit=INDEX_NONE;
                for(uint32 K=0;K<Weights->GetMaxBoneInfluences();++K)
                {
                    const int Amount=Weights->GetBoneWeight(J,K);
                    if(Amount<=Largest)continue;
                    Largest=Amount;
                    Digit=Digits[Weights->GetBoneIndex(J,K)];
                }
                if(Digit==INDEX_NONE)continue;
                if(Eye)Hand[J]=true;
                const FVector X=Local.TransformPosition(FVector(Skin[J]));
                Seen|=1<<Digit;
                if(Shell.Bounds.ComputeSquaredDistanceToPoint(X)<Gap[Digit]*Gap[Digit])
                    Gap[Digit]=Shell.Nearest(Shell.Faces,X,Gap[Digit]);
                const double D=Shell.Inset(X);
                if(D>Depth){Depth=D;Part=Digit;Deepest=X;}
            }
        }
        int Fingers=0;
        for(int D=2;D<6;++D)Fingers+=Gap[D]<.30;
        Report=FString::Printf(TEXT("palm=%.3f thumb=%.3f opposing=%d inset=%.3f finger=%.2f,%.2f,%.2f,%.2f"),
            Gap[0],Gap[1],Fingers,Depth,Gap[2],Gap[3],Gap[4],Gap[5]);
        if(Depth>.4)Report+=FString::Printf(TEXT(" buried=%d at %.2f,%.2f,%.2f"),Part,Deepest.X,Deepest.Y,Deepest.Z);
        if(Eye)
        {
            FPartView View(Shell.Bounds,Prop->GetComponentTransform().InverseTransformPosition(*Eye));
            for(const auto& F:Shell.Faces)View.Cover(View.Part,F.A,F.A+F.U,F.A+F.V);
            TArray<uint32> Indices;
            Data.MultiSizeIndexContainer.GetIndexBuffer(Indices);
            if(Indices.Num()<3)return false;
            for(int I=2;I<Indices.Num();I+=3)
            {
                const auto A=Indices[I-2],B=Indices[I-1],C=Indices[I];
                if(!Skin.IsValidIndex(A)||!Skin.IsValidIndex(B)||!Skin.IsValidIndex(C))return false;
                if(!Hand[A]&&!Hand[B]&&!Hand[C])continue;
                View.Cover(View.Glove,Local.TransformPosition(FVector(Skin[A])),
                    Local.TransformPosition(FVector(Skin[B])),Local.TransformPosition(FVector(Skin[C])));
            }
            const float Visible=View.Visible();
            Report+=FString::Printf(TEXT(" visible=%.3f"),Visible);
            if(Visible<.5f)
            {
                FString Pick;
                const auto Tf=Prop->GetComponentTransform();
                for(int Pitch : {-30,-15,0,15,30})for(int Yaw : {-40,-20,0,20,40})
                {
                    const auto Qt=FRotator(Pitch,(Left?-1.:1.)*Yaw,0.).Quaternion();
                    FPartView Temp(Shell.Bounds,Tf.InverseTransformVectorNoScale(Qt.UnrotateVector(*Eye-Tf.GetLocation())));
                    for(const auto& F:Shell.Faces)Temp.Cover(Temp.Part,F.A,F.A+F.U,F.A+F.V);
                    for(int I=2;I<Indices.Num();I+=3)
                    {
                        const auto A=Indices[I-2],B=Indices[I-1],C=Indices[I];
                        if(!Hand[A]&&!Hand[B]&&!Hand[C])continue;
                        Temp.Cover(Temp.Glove,Local.TransformPosition(FVector(Skin[A])),
                            Local.TransformPosition(FVector(Skin[B])),Local.TransformPosition(FVector(Skin[C])));
                    }
                    Pick+=FString::Printf(TEXT(" %d"),FMath::RoundToInt(Temp.Visible()*100));
                }
                UE_LOG(LogTemp,Display,TEXT("AID_PICK%s"),*Pick);
            }
            if(Visible<.5f)return false;
        }
        // A detached cap or tablet has to be supported between two fingertips.
        if(Pinch)return Seen==63&&Gap[1]<.20&&Gap[2]<.30&&Depth<.45;
        // Require opposing fingers, thumb and palm against the actual exterior.
        // Allow a few millimetres of padded glove compression, never a buried digit.
        return Seen==63&&Gap[0]<.30&&Gap[1]<.20&&Fingers>=2&&Depth<.45;
    }
}
#endif
void ARidgeController::HandsBench()
{
    auto* Ch=Runner();
    auto* Run=Fog();
    if(!Ch||!Ch->LinkProp||!Run||!Run->bReady)return;
    auto& W=Run->Player();
    const auto& P=Ch->Pose;
    auto* Body=Ch->GetMesh();
    auto At=[&](FName N){return Body->GetSocketLocation(N);};
    const auto F=Ch->LinkProp->GetComponentTransform();
    auto Left=At(TEXT("Hand_L")),RightHand=At(TEXT("Hand_R"));
    const bool IsLeft=P.HandSide<0;
    const auto A=F.InverseTransformPosition(IsLeft?Left:RightHand);
    const auto B=F.InverseTransformPosition(IsLeft?RightHand:Left);
    auto Check=[&](bool Ok,const FString& Why)
    {
        Require(Ok,Why);
        if(!Ok){UE_LOG(LogTemp,Error,TEXT("HANDS_FAIL stage=%d page=%d"),Stage,int(Page));EndBench();}
        return Ok;
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeAidView")))
    {
        // Isolated pose sweep. KitBench independently tests actual injury,
        // cancellation, time, inventory ownership and consumption.
        using namespace FogStore;
        using B=FFogBodyState;
        if(Stage==0)
        {
            if(Elapsed<.74f)return;
            if(!Check(Run->R().bPractice&&Page==EFogPage::Field&&W.bEquipped,TEXT("isolated aid view")))return;
            SetControlRotation(FRotator::ZeroRotator);MessageEnd=0;Advance();return;
        }
        constexpr int Items[]={CareBrace,CareGauze,CareSeal,CareRelief,CareRation,CareTobacco,CareSpirit,
            CareAntibiotic,CareTonic,FogStore::Water,Patch,CareFlush,CareBrace,CareGauze};
        constexpr int Sites[]={B::ArmR,B::ArmL,B::ShinL,B::Head,B::Abdomen,B::Head,B::Head,
            B::ArmL,B::ArmR,B::Head,B::ThighR,B::ArmL,B::ArmL,B::ArmR};
        constexpr int Count=UE_ARRAY_COUNT(Items);
        static_assert(Count==EndCare-FirstCare+2&&Count==UE_ARRAY_COUNT(Sites));
        const int Trial=(Stage-1)/4,Step=(Stage-1)%4;
        constexpr int Standard=Count*2-4;
        if(Trial>=Standard+4){EndBench();return;}
        // Brace and gauze already exercise both arms. Switch shoulders and
        // treat the opposite arm for the injector and the wash bottle.
        const bool Extra=Trial>=Standard;
        const bool Mirror=Trial>=Count&&!Extra;
        const int N=Extra?(Trial%2?12:0):Mirror?Trial-Count+2:Trial;
        const int Pitch=Extra?(Trial<Standard+2?-38:38):0;
        const int Kind=Items[N],Region=Mirror&&N==8?B::ArmL:Mirror&&N==11?B::ArmR:Sites[N];
        auto& Aid=Ch->Pose.Aid;
        if(Step==0)
        {
            if(Extra)SetControlRotation(FRotator(Pitch,0,0));
            if(Trial==Count)
            {
                Ch->Pack()->bLeftHand=true;
                if(P.HandSide>-.99f||P.SwitchHands>.01f)
                {
                    if(Elapsed>1.5f)Check(false,TEXT("failed to change carry hand for aid"));
                    return;
                }
            }
            if(Elapsed<.47f)return;
            if(!Check(!Aid.bActive&&Aid.Blend<.01f&&(!Ch->AidProp||!Ch->AidProp->IsVisible())&&P.Sling<.01f&&
                (!Ch->AidDetail||!Ch->AidDetail->IsVisible()),
                TEXT("return both hands to the original weapon before lifting another item")))return;
            Ch->BeginFieldAid(Kind,Region);KitPeak=0.f;Advance();return;
        }
        if(Step==1||Step==2)
        {
            const bool LeftUse=Mirror?N!=8:Region==B::ArmR;
#if WITH_EDITOR
            if(Step==1&&!bObserved&&Ch->AidProp&&Ch->AidProp->IsVisible())
            {
                FString Fit;
                const bool OK=AidContactPoints(Body,Ch->AidProp,LeftUse,Fit);
                if(!Check(OK,FString::Printf(TEXT("first visible aid grip %d blend=%.2f %s"),Trial,Aid.Blend,*Fit)))return;
                bObserved=true;
            }
#endif
            const float T=Step==1?.30f:.62f;
            Aid.Phase=FMath::Lerp(Step==1?0.f:.30f,T,FMath::Min(1.f,Elapsed/(Step==1?.85f:.61f)));
            if(Step==2&&Aid.Phase>=.46f&&KitPeak==0.f&&(N==3||N==6||N==7||N==9))
            {
                KitPeak=1.f;
                if(!Check(Ch->AidDetail&&Ch->AidDetail->IsVisible()&&
                    FVector::Distance(Ch->AidProp->GetComponentTransform().TransformPosition(Ch->AidSeat),
                        Ch->AidDetail->GetComponentLocation())>5.,TEXT("lifted free before bringing to mouth")))return;
#if WITH_EDITOR
                FString LiftFit;
                const FVector LiftEye=PlayerCameraManager->GetCameraLocation();
                const bool LiftHeld=AidContactPoints(Body,Ch->AidDetail,!LeftUse,LiftFit,true,&LiftEye);
                if(!Check(LiftHeld,FString::Printf(TEXT("lifted pinch %d %s"),Trial,*LiftFit)))return;
#endif
                TakeFrame(FString::Printf(TEXT("aid-%02d-lift"),Trial));
            }
            if(Elapsed<(Step==1?.96f:.71f))return;
            const auto UseBone=FName(LeftUse?TEXT("Hand_L"):TEXT("Hand_R"));
            if(!Check(Ch->AidProp&&Ch->AidProp->IsVisible()&&Ch->AidProp->GetStaticMesh()&&
                Ch->AidProp->GetAttachSocketName()==UseBone&&Aid.Blend>.99f&&P.Sling>.99f&&Aid.Item==Kind&&
                P.Focus<.05f&&FVector::Distance(At(UseBone),Ch->AidProp->Bounds.Origin)<18.,
                FString::Printf(TEXT("stowed rifle with visible held dose %d stage %d"),N,Step)))return;
#if WITH_EDITOR
            if(Step==1)
            {
                FString Fit;
                const bool OK=AidContactPoints(Body,Ch->AidProp,LeftUse,Fit);
                if(!Check(OK,FString::Printf(TEXT("aid contact trial=%d %s"),Trial,*Fit)))return;
            }
            if(Step==2&&Kind==CareBrace)
            {
                FString Sleeve;
                const bool Measured=SleeveContact(Body,Ch->AidProp,LeftUse,Sleeve);
                if(!Check(FMath::Abs(P.PackPitch-Pitch)<1.,TEXT("presenting the arm in the requested view")))return;
                if(!Check(Measured,FString::Printf(TEXT("splint seat %d %s"),Trial,*Sleeve)))return;
            }
#endif
            const bool BottlePart=N==6||N==9,PillPart=N==3||N==7;
            if(BottlePart||PillPart)
            {
                auto* Detail=Ch->AidDetail.Get();
                if(!Check(Detail&&Detail->IsVisible()&&Detail->GetAttachSocketName()!=UseBone&&Detail->GetStaticMesh(),
                    TEXT("container and removable part on different hands")))return;
#if WITH_EDITOR
                if(Step==2)
                {
                    FString Fit;
                    const bool OK=AidContactPoints(Body,Detail,!LeftUse,Fit,true);
                    if(!Check(OK,FString::Printf(TEXT("pinched part %d %s"),Trial,*Fit)))return;
                }
#endif
                const FVector SeatAt=Ch->AidProp->GetComponentTransform().TransformPosition(Ch->AidSeat);
                const double Gap=FVector::Distance(SeatAt,Detail->GetComponentLocation());
                if(!Check(Step==1?Gap<1.:Gap>9.&&FVector::Distance(At(Detail->GetAttachSocketName()),Detail->GetComponentLocation())<15.,
                    FString::Printf(TEXT("cap or tablet %d stage %d transfer distance %.2f"),N,Step,Gap)))return;
            }
            else if(!Check(!Ch->AidDetail||!Ch->AidDetail->IsVisible(),TEXT("no stray part on other actions")))return;
            if(Step==1)ProbeOrigin=At(UseBone);
            if(Step==2&&!Check(FVector::Distance(ProbeOrigin,At(UseBone))>1.f,TEXT("use differs from opening")))return;
            TakeFrame(FString::Printf(TEXT("aid-%02d-%d"),Trial,Step));
            Advance();return;
        }
        Aid.Phase=FMath::Lerp(.62f,1.f,FMath::Min(1.f,Elapsed/.65f));
        if(Aid.Phase>.795f&&Aid.Phase<.844f)
        {
            if((N==3||N==7)&&!Check(!Ch->AidDetail->IsVisible(),TEXT("no tablet left after swallowing")))return;
            if((N==6||N==9)&&!Check(Ch->AidDetail->IsVisible()&&FVector::Distance(Ch->AidProp->GetComponentTransform().TransformPosition(Ch->AidSeat),
                Ch->AidDetail->GetComponentLocation())<2.5,TEXT("cap returned before stowing")))return;
        }
        if(Elapsed<.66f)return;
        Aid.bActive=false;
        Advance();return;
    }
    auto Next=[&]()
    {
        Advance();KitMin=1000;KitPeak=0;KitHand=F;ProbeOrigin=Left;KitOrigin=RightHand;
    };
    auto Report=[&]()
    {
        const auto Chest=At(TEXT("Chest")),Hip=At(TEXT("Pelvis")),Neck=At(TEXT("Neck"));
        if(Ch->Stance==ERidgeStance::Low)
        {
            const auto Base=Ch->FootPoint();
            UE_LOG(LogTemp,Display,TEXT("LOW_FIT %d knees=%s %s wrists=%s %s guard=%s feet=%s %s"),Stage,
                *(At(TEXT("Shin_L"))-Base).ToCompactString(),*(At(TEXT("Shin_R"))-Base).ToCompactString(),
                *(Left-Base).ToCompactString(),*(RightHand-Base).ToCompactString(),
                *(F.TransformPosition(FVector(23,0,1))-Base).ToCompactString(),
                *(At(TEXT("Foot_L"))-Base).ToCompactString(),*(At(TEXT("Foot_R"))-Base).ToCompactString());
        }
        double Clearance=100,Thigh=100;
        for(const auto& Pt:{Left,RightHand,F.GetLocation(),F.TransformPosition(FVector(11,0,-3)),F.TransformPosition(FVector(23,0,1))})
        {
            Clearance=FMath::Min(Clearance,FMath::PointDistToSegment(Pt,Hip,Neck));
            for(bool L:{true,false})Thigh=FMath::Min(Thigh,FMath::PointDistToSegment(Pt,
                At(L?TEXT("Thigh_L"):TEXT("Thigh_R")),At(L?TEXT("Shin_L"):TEXT("Shin_R"))));
        }
        const auto Head=At(TEXT("Head"));
        const auto To=F.GetLocation()-Chest;
        UE_LOG(LogTemp,Display,TEXT("HAND_FIT %d pitch=%.2f side=%.1f wrists=%s %s gap=%.2f leg=%.2f center=%s eye=%s"),
            Stage,F.Rotator().Pitch,P.HandSide,*A.ToCompactString(),*B.ToCompactString(),Clearance,Thigh,*To.ToCompactString(),
            *(Ch->LastCam-Head).ToCompactString());
        const double Side=IsLeft?-1.:1.;
        // Patrol 06 glove fit in the prop's local frame, measured independently
        // of GripTarget. Bound the total wrist error, including diagonal drift.
        const double MainError=FVector::Dist(A,FVector(-7.9,3.78*Side,-.96));
        // Bare-handguard datum from the side wrap, distinct from the lower vertical-grip wrist.
        const double SupportError=FVector::Dist(B,FVector(15.3,-7.41*Side,1.89));
        if(!Check(!P.bFrontGrip&&MainError<=.8&&SupportError<=.8,
            TEXT("both wrists meet their mirrored grips in weapon space")))return false;
        if(!Check(Clearance>19.&&Thigh>14.,TEXT("hands and fore-end clear chest and bent thighs")))return false;
        TakeFrame(FString::Printf(TEXT("hands-%02d"),Stage));
        return true;
    };
    auto Swap=[&]()
    {
        const float Step=FMath::Max3(FVector::Dist(F.GetLocation(),KitHand.GetLocation()),FVector::Dist(Left,ProbeOrigin),
            FVector::Dist(RightHand,KitOrigin));
        KitPeak=FMath::Max(KitPeak,Step);
        KitMin=FMath::Min(KitMin,float(FVector::Dist(Left,RightHand)));
        KitHand=F;ProbeOrigin=Left;KitOrigin=RightHand;
        if(!bObserved&&P.SwitchHands<.55f&&P.SwitchHands>.3f)
        {
            TakeFrame(FString::Printf(TEXT("hands-%02d-swap"),Stage));bObserved=true;
        }
        if(Elapsed<.58f)return false;
        UE_LOG(LogTemp,Display,TEXT("HAND_SWAP %d closest=%.3f largest=%.3f"),Stage,KitMin,KitPeak);
        if(!Check(KitMin>7.f&&KitPeak<2.f+310.f*GetWorld()->GetDeltaSeconds(),
            TEXT("no instant hand teleport and no wrist collision during H")))return false;
        return Check(P.SwitchHands==0&&Ch->LinkProp->IsVisible()&&bObserved,TEXT("transfer initiates and finishes without hiding either hand"));
    };
    auto View=[&](double Pitch){SetControlRotation(FRotator(Pitch,0,0));};
    auto Tap=[&](FKey Key){Inject(Key,true);Inject(Key,false);};
    switch(Stage)
    {
    case 0:
        if(Elapsed<.74f)return;
        if(!Check(Run->R().bPractice&&Page==EFogPage::Field&&W.bEquipped&&W.Charge==30,TEXT("isolated hand motion fixture")))return;
        View(0);MessageEnd=0;Next();break;
    case 1:
        if(Elapsed<.53f)return;
        if(!Report())return;
        Tap(EKeys::H);Next();break;
    case 2:
        if(!Swap()||!Check(IsLeft,TEXT("H changes to left"))||!Report())return;
        Next();break;
    case 3:
        View(-68);
        if(Elapsed<.45f||!Report())return;
        Inject(EKeys::RightMouseButton,true);Next();break;
    case 4:
        if(Elapsed<.6f||!Report())return;
        Tap(EKeys::LeftShift);Next();break;
    case 5:
        if(Elapsed<.63f||!Report())return;
        if(!Check(P.Crouch>.97f,TEXT("left, low, focused")))return;
        Inject(EKeys::RightMouseButton,false);Next();break;
    case 6:
        if(Elapsed<.58f||!Report())return;
        Tap(EKeys::H);Next();break;
    case 7:
        if(!Swap()||!Check(!IsLeft,TEXT("H changes back on a low pitch"))||!Report())return;
        Inject(EKeys::RightMouseButton,true);Next();break;
    case 8:
        View(-72);
        if(Elapsed<.63f||!Report())return;
        if(!Check(P.Crouch>.97f&&P.Focus>.98f&&!IsLeft,TEXT("right shoulder clears the raised knee at full depression")))return;
        Inject(EKeys::RightMouseButton,false);Next();break;
    case 9:
        if(Elapsed<.55f||!Report())return;
        Tap(EKeys::Z);Next();break;
    case 10:
        View(-20);
        if(Elapsed<1.1f||!Report())return;
        if(!Check(P.Prone>.97f,TEXT("prone hands")))return;
        Tap(EKeys::H);Next();break;
    case 11:
        if(!Swap()||!Report())return;
        View(0);Tap(EKeys::Z);Next();break;
    case 12:
        if(Elapsed<1.2f)return;
        if(Ch->Stance==ERidgeStance::Low){Tap(EKeys::LeftShift);Elapsed=0;return;}
        Inject(EKeys::RightMouseButton,true);Next();break;
    case 13:
        if(Elapsed<.59f||!Report())return;
        Run->Pulse(0);Next();break;
    case 14:
        if(!bObserved&&Elapsed>.048f){TakeFrame(TEXT("hands-12-attack"));bObserved=true;}
        if(Elapsed<.18f)return;
        if(!Check(W.Charge==29,TEXT("single input produces just one presentation event")))return;
        Run->Pulse(0);Next();break;
    case 15:
        if(Elapsed>.195f&&W.Charge>23)
        {
            const int Before=W.Charge;
            Run->Pulse(0);if(W.Charge<Before)Elapsed=0;
            return;
        }
        if(W.Charge>23||Elapsed<.79f)return;
        if(!Report())return;
        if(!Check(W.Charge==23&&Run->R().Sent==7,TEXT("motion does not create extra pulses")))return;
        EndBench();break;
    }
}
#endif
