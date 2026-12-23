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
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

#if !UE_BUILD_SHIPPING
#if WITH_EDITOR
#include "Engine/SkeletalMesh.h"
#include "RidgeArticulation.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "RidgeGloveCheck.h"
#include "RidgePropShell.h"

namespace
{
    bool SleeveContact(USkeletalMeshComponent* Body,UStaticMeshComponent* Prop,bool Right,FString& Report,
        int OtherItem=INDEX_NONE)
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
        double Gap[]={50.,50.},Depth=0.,SurfaceGap=50.;
        for(int J=0;J<Skin.Num();++J)
        {
            const auto& V=Rest.VertexPosition(J);
            if(V.Z<94.7f||V.Z>111.5f||(Right?V.Y:-V.Y)<16.f)continue;
            const FVector X=Local.TransformPosition(FVector(Skin[J]));
            Depth=FMath::Max(Depth,Shell.Inset(X));
            if(OtherItem>=0&&Shell.Bounds.ComputeSquaredDistanceToPoint(X)<SurfaceGap*SurfaceGap)
                SurfaceGap=Shell.Nearest(Shell.Faces,X,SurfaceGap);
            if(FMath::Abs(X.Z)<2.)continue;
            double& D=Gap[X.Z>0.];
            if(Shell.Bounds.ComputeSquaredDistanceToPoint(X)<D*D)D=Shell.Nearest(Shell.Faces,X,D);
        }
        const double Axis=FMath::Abs((A-B).GetSafeNormal().Z);
        Report=FString::Printf(TEXT("elbow=%s wrist=%s ends=%.3f,%.3f depth=%.3f axis=%.3f"),
            *A.ToCompactString(),*B.ToCompactString(),Gap[0],Gap[1],Depth,Axis);
        if(OtherItem>=0)
        {
            Report+=FString::Printf(TEXT(" gap=%.3f"),SurfaceGap);
            const bool Pour=OtherItem==FogStore::CareFlush;
            return Depth<.45&&(Pour?SurfaceGap>1.&&SurfaceGap<3.:SurfaceGap<.45);
        }
        // Both ends must be seated. The splint remains parallel to the
        // forearm, allowing the small compression of a gathered sleeve.
        return Gap[0]<.24&&Gap[1]<.24&&Depth<.45&&Axis>.985&&A.Z< -9.&&B.Z>9.;
    }

    // Resolve the nearest point on the actual trouser mesh on the target
    // side. A wrist close to the bone alone can still miss the surface.
    bool LegDressing(USkeletalMeshComponent* Body,bool LeftHand,bool LeftLeg,double& Gap,double& Depth)
    {
        TArray<FVector3f> Skin;
        TArray<int8> Parts;
        if(!RidgeTest::GloveSurface(Body,LeftHand,Skin,Parts,true))return false;
        const auto& Data=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        const auto& Rest=Data.StaticVertexBuffers.PositionVertexBuffer;
        TArray<uint32> Tri;
        Data.MultiSizeIndexContainer.GetIndexBuffer(Tri);
        FBox Hand(ForceInit);
        for(int I=0;I<Parts.Num();++I)if(Parts[I]>=0&&Parts[I]<6)Hand+=FVector(Skin[I]);
        Hand=Hand.ExpandBy(12.);
        RidgeTest::FPropShell Trouser;
        for(int I=0;I+2<Tri.Num();I+=3)
        {
            const int J=Tri[I];
            if(Parts[J]!=-2||(Rest.VertexPosition(J).Y<0)!=LeftLeg)continue;
            const FVector X(Skin[J]),Y(Skin[Tri[I+1]]),Z(Skin[Tri[I+2]]);
            const FBox Box=FBox(ForceInit)+X+Y+Z;
            if(Hand.Intersect(Box))
            {
                Trouser.Faces.Add({X,Y-X,Z-X,Box});
                Trouser.Bounds+=Box;
            }
        }
        if(!Trouser.Faces.Num())return false;
        Depth=0.;
        for(int I=0;I<Parts.Num();++I)if(Parts[I]>=0&&Parts[I]<6)
        {
            const FVector Point(Skin[I]);
            Gap=Trouser.Nearest(Trouser.Faces,Point,Gap);
            Depth=FMath::Max(Depth,Trouser.Inset(Point));
        }
        return true;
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
        TArray<int8> Parts;
        if(!RidgeTest::GloveSurface(Body,Left,Skin,Parts))return false;
        const auto& Data=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        const auto Local=Body->GetComponentTransform().GetRelativeTransform(Prop->GetComponentTransform());
        const RidgeTest::FPropShell Shell(Prop);
        if(Shell.Faces.IsEmpty())return false;
        TBitArray<> Hand;
        if(Eye)Hand.Init(false,Skin.Num());
        double Gap[]={20.,20.,20.,20.,20.,20.};
        double Depth=0.;
        FVector Deepest=FVector::ZeroVector;
        int Part=INDEX_NONE;
        int Seen=0;
        for(int J=0;J<Skin.Num();++J)
        {
            const int Digit=Parts[J];
            if(Digit<0||Digit>=6)continue;
            if(Eye)Hand[J]=true;
            const FVector X=Local.TransformPosition(FVector(Skin[J]));
            Seen|=1<<Digit;
            if(Shell.Bounds.ComputeSquaredDistanceToPoint(X)<Gap[Digit]*Gap[Digit])
                Gap[Digit]=Shell.Nearest(Shell.Faces,X,Gap[Digit]);
            const double D=Shell.Inset(X);
            if(D>Depth){Depth=D;Part=Digit;Deepest=X;}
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

    // Probe the actual support glove, including thumb and finger seams,
    // against the installed front sleeve (or the bare handguard).
    bool SupportContact(ARidgeCharacter* Ch,int Guard,bool Left,FString& Detail,bool Changing=false)
    {
        auto* Body=Ch->GetMesh();
        TArray<FVector3f> Skin;
        TArray<int8> Parts;
        if(!RidgeTest::GloveSurface(Body,Left,Skin,Parts))return false;
        auto* Prop=Ch->LinkProp.Get();
        if(Guard)
        {
            const auto Name=Guard==2?TEXT("SM_WheelGuard"):TEXT("SM_GullGuard");
            const auto* Found=Ch->HeldLayers.FindByPredicate([&](const auto& Layer){
                return Layer&&Layer->IsVisible()&&Layer->GetStaticMesh()&&Layer->GetStaticMesh()->GetName()==Name;
            });
            if(!Found)return false;
            Prop=Found->Get();
        }
        if(!Prop||!Prop->IsVisible())return false;
        auto Frame=Prop->GetComponentTransform();
        RidgeTest::FPropShell Shell(Prop,NAME_None,Frame.GetScale3D());
        if(Shell.Faces.IsEmpty())return false;
        Frame.SetScale3D(FVector::OneVector);
        const auto Local=Body->GetComponentTransform().GetRelativeTransform(Frame);
        const FBox Region(FVector(10,-10,-9),FVector(33,10,15));
        Shell.Faces.RemoveAll([&](const auto& Face){return !Face.Box.Intersect(Region);});
        if(Shell.Faces.IsEmpty())return false;
        int Seen=0;
        double Gap[]={4.,4.,4.,4.,4.,4.};
        double Inset=0.;
        FVector Deep{};
        for(int I=0;I<Parts.Num();++I)
        {
            const int Part=Parts[I];
            if(Part<0||Part>5)continue;
            Seen|=1<<Part;
            const FVector Point=Local.TransformPosition(FVector(Skin[I]));
            Gap[Part]=Shell.Nearest(Shell.Faces,Point,Gap[Part]);
            const double Depth=Shell.Inset(Point);
            if(Depth>Inset){Deep=Point;Inset=Depth;}
        }
        Detail=FString::Printf(TEXT("guard %d %s palm %.2f thumb %.2f fingers %.2f %.2f %.2f %.2f depth %.2f deepest %s"),
            Guard,Left?TEXT("L"):TEXT("R"),Gap[0],Gap[1],Gap[2],Gap[3],Gap[4],Gap[5],Inset,*Deep.ToCompactString());
        int Touch=0;
        for(int I=2;I<=5;++I)Touch+=Gap[I]<.3;
        return Seen==63&&Inset<.4&&(Changing||(Gap[0]<.3&&Gap[1]<.3&&Touch>=2));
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
        // Sweep the visible grip and the off-camera contact, then verify
        // interruption, retry, timing, ownership and effects in the live round.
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
        if(Trial>=Standard+4)
        {
            // Follow the same objects through the actual injury clock, once
            // interrupted by a hit and once to completion with the same stock.
            const int I=Trial-Standard-4;
            if(I>=EndCare-FirstCare){EndBench();return;}
            const int K=Items[I],Site=Sites[I];
            const auto& Aid=P.Aid;
            auto& C=W.Condition;
            auto& S=C.Sim.S;
            auto Gone=[&](){return !Aid.bActive&&Aid.Blend<.01f&&P.Sling<.01f&&
                !Ch->AidProp->IsVisible()&&(!Ch->AidDetail||!Ch->AidDetail->IsVisible())&&!S.Job.Active()&&W.DressingItem<0;};
            if(Step==0||Step==2)
            {
                if(Elapsed<.57f)return;
                if(!Check(Gone(),FString::Printf(TEXT("aid %d both hands clear after %s"),I,Step?TEXT("hit"):TEXT("stow"))))return;
                if(!Step)
                {
                    if(!I){SetControlRotation(FRotator::ZeroRotator);Ch->Pack()->bLeftHand=false;}
                    if(!W.AvailableCare(K)&&!Check(W.ChangeBagPiece(K,1),TEXT("supply practice kit")))return;
                    Run->ApplyCargo(W);
                    C.Bind(*C.Sim.Rules,451+I,Run->R().Limit,false,0.);
                    S.Water=Ch->Vitals->Status.Hydration=50.;S.Food=45.;S.Fear=55.;
                    if(K==CareBrace||K==CareSeal||K==CareFlush||K==CareAntibiotic)C.Hit(Site,34,true);
                    if(K==Patch||K==CareGauze||K==CareRelief)C.Hit(Site,13,true);
                    if(K==CareAntibiotic)
                    {
                        if(!Check(!S.Parts[Site].Wounds.IsEmpty(),TEXT("wound exists before swelling")))return;
                        S.Parts[Site].Wounds[0].bSwollen=true;
                    }
                    C.Project();W.Link=S.HP;
                    ProbeOrigin.X=W.AvailableCare(K);
                }
                if(!Check(Run->BeginCare(0,Site,K)&&Aid.bActive&&Aid.Item==K&&Aid.Site==Site&&S.Job.Active()&&
                    W.Activity==EFogActivity::Mend&&W.AvailableCare(K)==ProbeOrigin.X&&
                    (!Step||W.DressingCell==ProbeOrigin.Y),FString::Printf(TEXT("aid %d starts on requested site, same cell step=%d"),I,Step)))return;
                ProbeOrigin.Y=W.DressingCell;
                KitMin=1.f;KitPeak=0.f;Advance();return;
            }
            if(Step==1)
            {
                if(Aid.Phase<.47f&&W.Activity==EFogActivity::Mend)return;
                if(!Check(Aid.bActive&&Ch->AidProp->IsVisible()&&P.Sling>.99f,TEXT("interrupt while held")))return;
                Run->Tag(0,1,EFogZone::Limb,0,1,0,Site==B::ArmR?B::ArmL:B::ArmR);
                if(!Check(W.Activity==EFogActivity::None&&!S.Job.Active()&&!Aid.bActive&&
                    W.AvailableCare(K)==ProbeOrigin.X&&W.DressingItem<0,
                    FString::Printf(TEXT("aid %d real hit cancels without consuming"),I)))return;
                Advance();return;
            }
            if(W.Activity==EFogActivity::Mend)
            {
                if(Aid.Phase>=.32f&&Aid.Phase<=.695f)
                {
                    int X=0,Y=0;GetViewportSize(X,Y);
                    FVector2D Screen;
                    if(!Ch->AidProp->IsVisible()||!ProjectWorldLocationToScreen(Ch->AidProp->Bounds.Origin,Screen)||X<=0||Y<=0||
                       Screen.X<0||Screen.X>X||W.AvailableCare(K)!=ProbeOrigin.X)
                    {Check(false,TEXT("dose must remain held with no early debit"));return;}
                    KitMin=FMath::Min(KitMin,float(Screen.Y/Y));KitPeak=FMath::Max(KitPeak,float(Screen.Y/Y));
                    if(!bObserved&&Aid.Phase>=.58f)
                    {
                        TakeFrame(FString::Printf(TEXT("use-%02d"),I));
                        bObserved=true;
                    }
                }
                return;
            }
            if(Aid.Blend>.01f||P.Sling>.01f)return;
            const auto& Hurt=C.Injuries[Site];
            const bool Treated=K==CareBrace?!Hurt.Breaks:K==CareGauze||K==CareSeal||K==Patch?Hurt.Bleed==0:
                K==CareRelief?S.Painkiller>0:K==CareRation?S.Food>=85:K==CareTobacco?S.Cigarette>0:
                K==CareSpirit?S.Alcohol>0:K==CareAntibiotic?!Hurt.Swelling:K==CareTonic?S.Booster>0:
                K==FogStore::Water?S.Water>=90:K==CareFlush&&!S.Parts[Site].Wounds.IsEmpty()&&S.Parts[Site].Wounds[0].bProtected;
            if(!Check(Treated&&bObserved&&Gone()&&W.AvailableCare(K)==ProbeOrigin.X-1&&KitMin>.55f&&KitPeak<.935f,
                FString::Printf(TEXT("aid %d retry completes once, effect=%d held y=%.3f..%.3f"),I,Treated,KitMin,KitPeak)))return;
            Advance();return;
        }
        // Brace and gauze already exercise both arms. Switch shoulders and
        // treat the opposite arm for the injector and the wash bottle.
        const bool Extra=Trial>=Standard;
        const bool Mirror=Trial>=Count&&!Extra;
        const int N=Extra?(Trial%2?12:0):Mirror?Trial-Count+2:Trial;
        const int Pitch=Extra?(Trial<Standard+2?-38:38):0;
        const int Kind=Items[N],Region=Mirror&&N==8?B::ArmL:Mirror&&N==11?B::ArmR:
            Mirror&&N==2?B::ShinR:Mirror&&N==10?B::ThighL:Sites[N];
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
            const bool LeftUse=N==2?Mirror:N==10?!Mirror:Mirror?N!=8:Region==B::ArmR;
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
#if WITH_EDITOR
            if(Step==2&&(N==1||N==13||N==8||N==11))
            {
                FString Sleeve;
                const bool Fit=SleeveContact(Body,Ch->AidProp,LeftUse,Sleeve,Kind);
                if(!Check(Fit,FString::Printf(TEXT("aid sleeve placement %d %s"),Trial,*Sleeve)))return;
            }
            if(Step==2&&(N==2||N==10))
            {
                const FVector Joint=At(!LeftUse?TEXT("Shin_L"):TEXT("Shin_R"));
                const auto Wrist=At(LeftUse?TEXT("Hand_R"):TEXT("Hand_L"));
                double Gap=100.,Depth=0.;
                const bool Read=LegDressing(Body,!LeftUse,!LeftUse,Gap,Depth);
                if(!Check(Read&&Gap<.65&&Depth<.45,FString::Printf(
                    TEXT("aid leg contact %d gap=%.3f depth=%.3f wrist off knee %s"),Trial,Gap,Depth,*(Wrist-Joint).ToCompactString())))return;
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
        float Release=Elapsed;
        if(Trial<12||Trial==14||Trial==22)
        {
            if(Elapsed<.13f)
            {
                if(!bObserved)
                {
                    auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
                    if(!Check(Lens!=nullptr,TEXT("observer for treatment")))return;
                    Lens->GetCameraComponent()->bConstrainAspectRatio=false;
                    Lens->GetCameraComponent()->SetFieldOfView(45);
                    Ch->View=ERidgeCamera::Follow;
                    const FVector Aim=Ch->FootPoint()+FVector(16.,0.,N==2||N==10?111.:144.);
                    const FVector Eye=Aim+FVector(123.,N==2||N==10?(Ch->Pose.Aid.Side>0?-83.:83.):75.,35.);
                    Lens->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
                    SetViewTarget(Lens);
                    bObserved=true;
                }
                return;
            }
            if(bObserved)
            {
                TakeFrame(FString::Printf(TEXT("outside-%02d"),Trial));
                bObserved=false;
                return;
            }
            if(auto* Lens=Cast<ACameraActor>(GetViewTarget()))
            {
                Ch->View=ERidgeCamera::Eye;
                SetViewTarget(Ch);
                Lens->Destroy();
            }
            Release=FMath::Max(0.f,Elapsed-.18f);
        }
        Aid.Phase=FMath::Lerp(.62f,1.f,FMath::Min(1.f,Release/.65f));
        if(Aid.Phase>.795f&&Aid.Phase<.844f)
        {
            if((N==3||N==7)&&!Check(!Ch->AidDetail->IsVisible(),TEXT("no tablet left after swallowing")))return;
            if((N==6||N==9)&&!Check(Ch->AidDetail->IsVisible()&&FVector::Distance(Ch->AidProp->GetComponentTransform().TransformPosition(Ch->AidSeat),
                Ch->AidDetail->GetComponentLocation())<2.5,TEXT("cap returned before stowing")))return;
        }
        if(Release<.66f)return;
        Aid.bActive=false;
        Advance();return;
    }
#if WITH_EDITOR
    if(Stage>=1&&Stage<=13)
    {
        FString Why;
        if(!RidgeTest::GloveSeparation(Body,Why))
        {
            Check(false,FString::Printf(TEXT("stage %d hand %.2f pitch %.2f low %.2f prone %.2f %s"),
                Stage,P.GripSide(),F.Rotator().Pitch,P.Crouch,P.Prone,*Why));return;
        }
        ++SamplePatches;
    }
#endif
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
#if WITH_EDITOR
        if(!Check(SamplePatches>50,FString::Printf(TEXT("moving glove surfaces clear torso and legs over %d samples"),SamplePatches)))return;
        SamplePatches=0;
        Inject(EKeys::RightMouseButton,false);
        Subtest=0;Advance();break;
    case 16:
        // The basin's starter crate is centered at (-4170,0). Walk a clear
        // lane alongside it, with the normal collision and gait checks active.
        if(Subtest==0&&Run->R().MapId==1)SetControlRotation(FRotator(0,-14.,0));
        W.Worn.Details[0].Guard=Subtest/2;
        Ch->DressOutfit(W.Worn,false,W.OtherMagazine);
        Inject(EKeys::W,true);
        if(Subtest%2)Inject(EKeys::RightMouseButton,true);
        Advance();break;
    case 17:
    {
        if(Elapsed<.58f)return;
        const int Guard=Subtest/2;
        UE_LOG(LogTemp,Display,TEXT("HAND_LANE index=%d map=%d p=%s speed=%.1f clearance=%.3f focus=%.3f left=%d grip=%d"),
            Subtest,Run->R().MapId,*Ch->GetActorLocation().ToCompactString(),Ch->GetVelocity().Size2D(),
            double(P.Crowded),double(P.Focus),int(IsLeft),int(P.bFrontGrip));
        if(!Check(Ch->GetVelocity().Size2D()>15.&&P.Crowded<.02f&&IsLeft==(Subtest%2==0)&&
           (P.Focus>.95f)==bool(Subtest%2)&&P.bFrontGrip==(Guard==2),TEXT("walking with matching support and shoulder")))return;
        FString Probe=TEXT("missing guard surface");
        const bool Fit=SupportContact(Ch,Guard,!IsLeft,Probe);
        Require(Fit,Probe);
        TakeFrame(FString::Printf(TEXT("support-%d"),Subtest));
        Inject(EKeys::RightMouseButton,false);
        Tap(EKeys::H);Advance();break;
    }
    case 18:
        if(P.SwitchHands>0.f)
        {
            // Follow the outgoing support until it releases, then the
            // incoming hand. Loss of contact is expected in mid-air.
            const bool TrackLeft=P.SwitchHands>.5f?IsLeft:!IsLeft;
            FString Path;
            const bool Clear=SupportContact(Ch,Subtest/2,TrackLeft,Path,true);
            if(!Clear)Require(false,FString::Printf(TEXT("switch %.3f %s"),P.SwitchHands,*Path));
            ++SamplePatches;
            if(!bObserved&&P.SwitchHands<.5f)
            {
                TakeFrame(FString::Printf(TEXT("support-swap-%d"),Subtest));
                bObserved=true;
            }
            return;
        }
        if(Elapsed<.65f)return;
        Inject(EKeys::W,false);
        if(!Check(bObserved&&IsLeft==bool(Subtest%2),TEXT("moving transfer to opposite shoulder completes")))return;
        if(++Subtest<6){Advance(16);break;}
        Require(Fails==0&&SamplePatches>=24,FString::Printf(TEXT("both moving shoulders verified with three front profiles over %d frames"),SamplePatches));
#endif
        EndBench();break;
    }
}
#endif
