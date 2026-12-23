#include "RidgeCharacter.h"
#include "FogRecord.h"
#include "FogBuddy.h"
#include "FogStockModels.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"

namespace
{
    // Keep inventory names qualified across Unreal unity translation units.
    using B=FFogBodyState;
    bool Bottle(int K){return K==FogStore::Water||K==FogStore::CareSpirit;}
    bool Tablet(int K){return K==FogStore::CareRelief||K==FogStore::CareAntibiotic;}
    bool Wrap(int K){return K==FogStore::Patch||K==FogStore::CareGauze||K==FogStore::CareSeal;}
    bool OnArm(int K,int Region)
    {
        return (K==FogStore::CareBrace||K==FogStore::CareFlush||Wrap(K)||K==FogStore::CareTonic)&&(Region==B::ArmL||Region==B::ArmR);
    }
    float Curve(float A,float B0,float T){return FMath::SmoothStep(A,B0,T);}
    FVector Seat(int K)
    {
        if(K==FogStore::Water)return FVector(0,.53,9.59);
        if(K==FogStore::CareSpirit)return FVector(0,0,8.985);
        if(K==FogStore::CareAntibiotic)return FVector(-2.01,-2.48,-2.09);
        return FVector(-.80,-1.52,1.04);
    }
    // Pivots are in the item's own centimetre space at the graspable surface.
    // Flaps, zips, the strap and the lid must not move a hand off that surface.
    struct FRemedyGrip
    {
        FVector Pivot;
        FRotator Turn;
        float Curl;
    };
    FRemedyGrip GripForRemedy(int Kind)
    {
        switch(Kind)
        {
        case FogStore::CareBrace:      return {{-1.07,2.40,-2.33},{8.9,-27.6,-23.3},.50f};
        case FogStore::CareGauze:      return {{ .61,1.01, 3.37},{ 6.,  9., -1.},.86f};
        case FogStore::CareSeal:       return {{-1.63,5.14,1.26},{18., -6., 24.},.53f};
        case FogStore::CareRelief:     return {{-1.34,-.78,-.54},{-21.6,13.9,11.4},.65f};
        case FogStore::CareRation:     return {{-2.06,6.55,2.06},{15., -8.,  2.},.49f};
        case FogStore::CareTobacco:    return {{ .47, .30,2.11},{ 4.,-16., -7.},.91f};
        case FogStore::CareSpirit:     return {{-.06, .85,3.42},{12., 22., -2.},.84f};
        case FogStore::CareAntibiotic: return {{-1.79,2.77,1.73},{ 4.,-17.,-20.},.50f};
        case FogStore::CareTonic:      return {{-.04,1.63,-1.04},{-4., -1.,118.},1.f};
        case FogStore::Water:          return {{-1.47,3.95,6.06},{26.9,2.6,11.7},.53f};
        case FogStore::Patch:          return {{-.13,6.25,4.40},{15.,  6., 25.},.55f};
        case FogStore::CareFlush:      return {{-1.45,1.05,4.03},{13.4,2.7,-3.5},.63f};
        default: checkNoEntry();return {FVector::ZeroVector,FRotator::ZeroRotator,0.f};
        }
    }
    UStaticMesh* RemedyShape(const FString& Name)
    {
        return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),*Name,*Name));
    }
    FQuat BindInverse(const FReferenceSkeleton& Bones,int Joint)
    {
        FQuat Rest=FQuat::Identity;
        for(int I=Joint;I>=0;I=Bones.GetParentIndex(I))Rest=Bones.GetRefBonePose()[I].GetRotation()*Rest;
        return Rest.Inverse();
    }
}

void ARidgeCharacter::BeginFieldAid(int32 Kind,int32 Site)
{
    auto& A=Pose.Aid;
    A.Item=Kind;A.Site=Site;A.Phase=0.f;A.Blend=0.f;A.bActive=true;
    // A wound on the equipment hand must be treated with the other hand.
    A.Side=OnArm(Kind,Site)?(Site==B::ArmL?1.f:-1.f):Pose.HandSide;
    const int Leg=A.LegSide();
    if(Leg)A.Side=(Kind==FogStore::Patch||Kind==FogStore::CareSeal)?-Leg:Leg;
    auto* Body=GetMesh();
    if(AidProp){AidProp->SetVisibility(false);AidProp->SetStaticMesh(nullptr);}
    if(AidDetail){AidDetail->SetVisibility(false);AidDetail->SetStaticMesh(nullptr);}
    if(!Body||!Body->GetSkinnedAsset())return;
    const FName Hand=A.Side>0?TEXT("Hand_R"):TEXT("Hand_L");
    const auto& Ref=Body->GetSkinnedAsset()->GetRefSkeleton();
    const int Joint=Ref.FindBoneIndex(Hand);
    const int Model=FogStore::Product(Kind).Model;
    if(!ensure(Joint>=0&&Model>=0&&Model<int(UE_ARRAY_COUNT(Dispatch::Names))))return;
    const FString Name=Dispatch::Names[Model];
    auto* Shape=RemedyShape(Name);
    if(!ensure(Shape))return;
    auto Attach=[&](TObjectPtr<UStaticMeshComponent>& Prop,FName Bone)
    {
        if(Prop)return Prop->AttachToComponent(Body,FAttachmentTransformRules::KeepRelativeTransform,Bone);
        Prop=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Prop->SetMobility(EComponentMobility::Movable);
        Prop->SetVisibility(false);
        Prop->SetCanEverAffectNavigation(false);
        Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Prop->SetGenerateOverlapEvents(false);
        Prop->SetHiddenInSceneCapture(true);
        Prop->SetupAttachment(Body,Bone);
        Prop->RegisterComponent();
        return true;
    };
    if(!ensure(FogStore::IsCare(Kind))||!Attach(AidProp,Hand))return;
    auto Grip=GripForRemedy(Kind);
    Grip.Pivot.Y*=A.Side;
    Grip.Turn.Yaw*=A.Side;
    Grip.Turn.Roll*=A.Side;
    const FQuat Fit=Grip.Turn.Quaternion();
    A.WristFrame=Fit*FRotator(80.,-A.Side,.2*A.Side).Quaternion();
    A.GripToPalm=Fit.RotateVector(FVector(-7.7,A.Side*4.16,-.4));
    A.Closure=Grip.Curl;
    const FQuat Frame=BindInverse(Ref,Joint)*A.WristFrame.Inverse();
    if(Bottle(Kind)||Tablet(Kind))
    {
        const FName Free=A.Side>0?TEXT("Hand_L"):TEXT("Hand_R");
        const int Other=Ref.FindBoneIndex(Free);
        auto* Open=RemedyShape(Name+TEXT("Open"));
        auto* Part=RemedyShape(Name+TEXT("Part"));
        if(!ensure(Other>=0&&Open&&Part)||!Attach(AidDetail,Free))return;
        Shape=Open;
        AidDetail->SetStaticMesh(Part);
        AidSeat=Seat(Kind);
        A.PartFromGrip=AidSeat-Grip.Pivot;
        const FQuat Pad=BindInverse(Ref,Other);
        AidInFingers=FTransform(Pad*FRotator(-81.,0.,0.).Quaternion(),Pad.RotateVector(A.FingerPad()));
    }
    AidProp->SetStaticMesh(Shape);
    AidProp->SetRelativeTransform(FTransform(Frame,Frame.RotateVector(-A.GripToPalm-Grip.Pivot)));
}

void ARidgeCharacter::RefreshAidDetail()
{
    const auto& A=Pose.Aid;
    const bool Lid=Bottle(A.Item);
    const bool Show=A.bActive&&AidProp&&AidProp->IsVisible()&&AidDetail->GetStaticMesh()&&(Lid||A.Phase<.66f);
    if(!Show)
    {
        if(AidDetail->IsVisible())AidDetail->SetVisibility(false);
        return;
    }
    // Recompute the closed position from this frame's two bones. Keep the
    // detached part on the animated fingers even when looking up or down.
    const auto* Body=GetMesh();
    const auto Base=AidProp->GetRelativeTransform()*Body->GetSocketTransform(AidProp->GetAttachSocketName());
    const auto Free=Body->GetSocketTransform(AidDetail->GetAttachSocketName());
    const float T=A.Phase;
    const float Twist=Lid?Curve(.26f,.345f,T)-Curve(.77f,.83f,T):0.f;
    const FTransform Seated(FQuat(FVector::UpVector,Twist*1.65f*A.Side),AidSeat+FVector(0,0,Twist*.69f));
    const float Loose=Curve(.305f,.377f,T)-(Lid?Curve(.74f,.80f,T):0.f);
    FTransform Part;
    Part.Blend((Seated*Base).GetRelativeTransform(Free),AidInFingers,Loose);
    AidDetail->SetRelativeTransform(Part);
    if(!AidDetail->IsVisible())AidDetail->SetVisibility(true);
}

FVector FRidgeAidPose::FingerPad()const
{
    // Both the reach and the loose part use the same pinch point on the glove.
    FVector Pad(3.36,4.65,-11.7);
    if(Item==FogStore::Water)Pad+=FVector(1.25,1.,.25);
    else if(Item==FogStore::CareSpirit)Pad+=FVector(2.,0.,1.75);
    else if(Item==FogStore::CareRelief)Pad+=FVector(.75,0.,3.);
    else if(Item==FogStore::CareAntibiotic)Pad+=FVector(1.,0.,3.);
    Pad.Y*=Side;
    return Pad;
}

float FRidgeAidPose::Pinch()const
{
    const float T=FMath::Max(0.f,Phase);
    if(Bottle(Item)||Tablet(Item))
        return Curve(.187f,.284f,T)-(Bottle(Item)?Curve(.805f,.886f,T):Curve(.645f,.736f,T));
    const float Open=Curve(.20f,.31f,T)-Curve(.41f,.5f,T);
    if(Tablet(Item)||Item==FogStore::CareTobacco||Item==FogStore::CareRation)
        return FMath::Max(Open,Curve(.35f,.46f,T)-Curve(.68f,.78f,T));
    if(Item==FogStore::CareBrace)return FMath::Max(Open,Curve(.55f,.62f,T)-Curve(.71f,.80f,T));
    return Open;
}

float FRidgeAidPose::PresentArm()const
{
    if(!OnArm(Item,Site))return 0.f;
    return Blend*(Curve(.29f,.52f,Phase)-Curve(.72f,.88f,Phase));
}

int FRidgeAidPose::LegSide()const
{
    if(!Wrap(Item)&&Item!=FogStore::CareFlush&&Item!=FogStore::CareBrace)return 0;
    if(Site==B::ShinL||Site==B::ThighL)return -1;
    if(Site==B::ShinR||Site==B::ThighR)return 1;
    return 0;
}

void FRidgeAidPose::TreatLeg(bool Holding,float Ready,FVector Hip,FVector Knee,FVector Ankle,FVector& Palm,FQuat& Wrist)const
{
    const bool FromKit=Item==FogStore::Patch||Item==FogStore::CareSeal;
    if(Holding==FromKit)return;
    const float Press=(Curve(.34f,.54f,Phase)-Curve(.67f,.82f,Phase))*Blend*Ready;
    if(Press<=0.f)return;
    const bool Shin=Site==B::ShinL||Site==B::ShinR;
    const float Hand=Holding?Side:-Side;
    const FVector Axis=(Shin?Knee-Ankle:Knee-Hip).GetSafeNormal();
    const FVector Surface=FVector::VectorPlaneProject(Shin?FVector(1.,0.,.4):FVector(0.,0.,1.),Axis).GetSafeNormal();
    const FVector Centre=Shin?FMath::Lerp(Knee,Ankle,.16):FMath::Lerp(Hip,Knee,.68);
    // Keep the opened pouch in the other hand. The working glove
    // compresses the dressing against the leg below the line of sight.
    if(FromKit)
    {
        const FVector Target=Shin?Knee+FVector(-5.,Hand*11.92,2.7):
            Centre+Surface*11.19+FVector(-5.,Hand*3.,3.);
        const FQuat Down=Shin?FRotator(12.,Hand*10.,-Hand*2.8).Quaternion():
            FRotator(0.,-Hand*18.,-Hand*81.).Quaternion()*FRotator(87.,Hand*4.,0.).Quaternion();
        Palm=FMath::Lerp(Palm,Target,Press);
        Wrist=FQuat::Slerp(Wrist,Down,Press);
        return;
    }
    const bool Wash=Item==FogStore::CareFlush,Brace=Item==FogStore::CareBrace;
    const FQuat Frame=Wash?FRotationMatrix::MakeFromZX(-Surface,Axis).ToQuat():
        FRotationMatrix::MakeFromZX(Axis,-Surface).ToQuat();
    FVector Pivot=GripForRemedy(Item).Pivot;
    Pivot.Y*=Side;
    const FVector Dose=Centre+Surface*((Shin?7.6:9.)+(Wash?12.:Brace?2.3:3.4));
    Palm=FMath::Lerp(Palm,Dose+Frame.RotateVector(Pivot+GripToPalm),Press);
    Wrist=FQuat::Slerp(Wrist,Frame*WristFrame,Press);
}

void FRidgeAidPose::TreatArm(FQuat View,FVector Elbow,FVector Hand,FVector& Palm,FQuat& Wrist)const
{
    if(!OnArm(Item,Site))return;
    const float Press=(Curve(.365f,.555f,Phase)-Curve(.69f,.86f,Phase))*Blend;
    if(Press<=0.f)return;
    const FVector Axis=(Hand-Elbow).GetSafeNormal();
    const FVector Normal=FVector::VectorPlaneProject(View.RotateVector(FVector(-.15,.08*Side,1.)),Axis).GetSafeNormal();
    if(Normal.IsNearlyZero()||Axis.IsNearlyZero())return;
    if(Item!=FogStore::CareBrace)
    {
        const bool Wash=Item==FogStore::CareFlush,Injector=Item==FogStore::CareTonic;
        FVector Pivot=GripForRemedy(Item).Pivot;
        Pivot.Y*=Side;
        // The dispenser faces the sleeve. The roll travels along it,
        // while a loose container stays clear of the supporting fingers.
        const float Stroke=FMath::Sin(UE_TWO_PI*(Phase-.45f)*3.3f);
        const FVector Spot=Elbow+(Hand-Elbow)*(.56+(Injector?0.:.073*Stroke));
        const FVector Approach=Wash||Injector?FVector::VectorPlaneProject(
            View.RotateVector(FVector(.52,0.,1.)),Axis).GetSafeNormal():Normal;
        const FVector Across=View.RotateVector(FVector(-1.,-Side*.22,0.));
        const FQuat Frame=Injector?FRotationMatrix::MakeFromYX(Approach,Across).ToQuat():
            Wash?FRotationMatrix::MakeFromZX(-Approach,Across).ToQuat():
            FRotationMatrix::MakeFromZX(Axis,-Approach).ToQuat();
        // The two sleeve gathers have different heights. The injector
        // always approaches with the same end, even in the other hand.
        const double Offset=Injector?(Side>0?14.95:14.35):Wash?17.6:Item==FogStore::CareGauze?9.13:Item==FogStore::Patch?10.4:8.;
        const FVector Target=Spot+Approach*Offset+Frame.RotateVector(Pivot+GripToPalm);
        Palm=FMath::Lerp(Palm,Target,Press);
        Wrist=FQuat::Slerp(Wrist,Frame*WristFrame,Press);
        return;
    }
    // Set both straps lengthwise on the presented sleeve, leaving the
    // buckles on the outside. Preserve the grip through the entire turn.
    // The sleeve narrows near the cuff. Flexing the elbow presents
    // the raised gathers; extending it brings the flatter side up.
    const double Reach=View.GetForwardVector().Z;
    const FQuat Frame=FRotationMatrix::MakeFromZX(Axis-Normal*(.104-.03*Reach),-Normal).ToQuat();
    FVector Pivot=GripForRemedy(Item).Pivot;
    Pivot.Y*=Side;
    const FVector Centre=Elbow+(Hand-Elbow)*.52+Normal*(8.26-.42*Reach);
    Palm=FMath::Lerp(Palm,Centre+Frame.RotateVector(Pivot+GripToPalm),Press);
    Wrist=FQuat::Slerp(Wrist,Frame*WristFrame,Press);
}

void FRidgeAidPose::Solve(bool Holding,FVector Eye,FQuat View,float Breath,FVector& PalmTarget,FQuat& Wrist)const
{
    const float T=FMath::Max(Phase,0.f),S=Side;
    const float Out=Curve(.13f,.31f,T)-Curve(.79f,.94f,T);
    const float Use=Curve(.33f,.54f,T)-Curve(.73f,.87f,T);
    const float Pin=Pinch(),Press=Curve(.49f,.58f,T)-Curve(.68f,.77f,T);
    const float Cycle=FMath::Clamp((T-.38f)/.40f,0.f,1.f);
    const float Roll=FMath::Sin(UE_TWO_PI*Cycle);
    const float Pull=FMath::Sin(UE_PI*Cycle);
    // Positions in the operator's moving eye frame. The actual wrist, not the
    // camera, carries the mesh. The off hand can leave the object and return.
    FVector Prop(38.,S*8.,Item==FogStore::CareBrace?-15.:-11.3);
    FVector Free(32.,-S*16.,-22.);
    FRotator Angle(-8.,-S*16.,S*6.),Other(69.,S*29.,S*19.);
    if(Bottle(Item))
    {
        const float Tip=Use*(Item==FogStore::CareSpirit?64.f:62.f)+4.f*Press;
        Angle=FRotator(Tip,-S*(9.-6.*Use),S*(6.f+2.f*Roll-7.f*Use));
        // The lip reaches the same place whichever side of the shell we hold.
        const FVector Lip(11.6,S*.9,-4.35);
        Prop=FMath::Lerp(Prop,Lip-Angle.RotateVector(PartFromGrip),Use);
        Prop.Y+=S*.54*Roll;
        Free=FMath::Lerp(Free,FVector(31.,-S*4.,-10.+1.3*Roll),Pin);
        Other=FRotator(34+42*Use,S*(41.f+16*Pin),S*(79.f-53*Use+24*Pin*Roll));
    }
    else if(Tablet(Item)||Item==FogStore::CareTobacco||Item==FogStore::CareRation)
    {
        const float Lift=Curve(.44f,.61f,T)-Curve(.7f,.84f,T);
        const float Tear=Item==FogStore::CareRation?7.f:Item==FogStore::CareTobacco?4.f:1.5f;
        Prop+=FVector(-1.6*Press,S*(2.+4.9*Lift),-.75*Lift+Pin);
        Angle=FRotator(-12.-27.*Pin,-S*(15.-13.*Press),S*(13.+Tear*Roll));
        Free=FMath::Lerp(Free,FVector(32.,-S*(5.+Tear*Pull),-13.+Pin*3.),Curve(.15f,.32f,T));
        Free=FMath::Lerp(Free,FVector(12.,-S*7.,-11.-Tear*.35),Lift);
        Other=FRotator(58.-25.*Lift,S*(35.+20.*Lift),S*(44.+49.*Lift-21.*Pin));
    }
    else
    {
        const bool Brace=Item==FogStore::CareBrace,Wash=Item==FogStore::CareFlush,Stick=Item==FogStore::CareTonic;
        const bool Arm=OnArm(Item,Site)||Stick;
        const float Tight=Item==FogStore::CareSeal?1.32f:Item==FogStore::CareGauze?.85f:1.f;
        Free=FMath::Lerp(Free,FVector(34.,-S*7.,-13.),Pin);
        // Present a forearm across the body for a wrap or splint. On a leg,
        // follow the real side of the wound down out of the sightline.
        const float Toward=Arm?-S:Site==B::ThighL||Site==B::ShinL?-1.f:Site==B::ThighR||Site==B::ShinR?1.f:0.f;
        const float Below=Arm?0.f:Site>=B::ThighL?13.f:Site==B::Head?-4.f:7.f;
        const float Tug=Brace?3.f*Press:Wash?1.4f*Roll:Stick?0.f:Roll*5.f*Tight;
        Free=FMath::Lerp(Free,FVector(40.,Arm?S*2.:Toward*9.-S*9.,-17.-Below+.68*Roll),Use);
        if(Arm)
        {
            const float Height=Wash?-29.f:Stick?-25.5f:-13.5f;
            Free=FMath::Lerp(Free,FVector(Wash||Stick?41.:35.,S*8.,Height+.68*Roll),Use);
        }
        Other=FRotator(69.f-10.f*Pin,S*(33.f+32.f*Use),S*(51.f+24.f*Use+13.f*Roll));
        const FVector Work(Arm?31.+Tug:31.-4.*Press,Toward*9.+S*(Wash?6.:1.7),
            -10.-Below+(Wash?4.:Brace?-.6:Stick?-1.4:3.2*Pull)-1.5*Press);
        const bool Kit=Item==FogStore::Patch||Item==FogStore::CareSeal;
        const FVector Packet(36.-1.3*Press,S*11.+Toward*1.5,-10.7+.82*Roll);
        Prop=FMath::Lerp(Prop,!Arm&&Kit?Packet:Work,Use);
        const float Pitch=Wash?106.f:Stick?55.f:Brace?8.f:26.f*Tight*Roll;
        const float Cant=Brace?68.f:Stick?39.f:Wash?17.f:29.f+24.f*Roll;
        Angle=FRotator(-6.+Pitch*Use,-S*(21.+18.*Pin+12.*Pull),S*(14.+Use*Cant));
    }
    if(Site==UFogBuddy::PartnerCare)
    {
        // Open the packet below the eye, extend towards the other body
        // and brace it with the free hand, instead of wrapping our own arm.
        const float Reach=Curve(.23f,.41f,T)-Curve(.72f,.87f,T);
        Prop=FMath::Lerp(Prop,FVector(58.+4.*Press,S*(10.+Roll*4.),-11.+2.*Pull),Reach);
        Free=FMath::Lerp(Free,FVector(57.,-S*9.,-12.+2.*Roll),Reach);
        Angle=FRotator(12.+16.*Roll,-S*17.,S*(54.+8.*Press));
    }
    const FVector Stowed(24.,S*17.,-37.);
    Prop=FMath::Lerp(Stowed,Prop,Out)+FVector(0.,0.,.48*Breath);
    Free=FMath::Lerp(FVector(26.,-S*24.,-34.),Free,Out);
    const auto Q=View*Angle.Quaternion();
    FVector Target=Eye+(Holding?View.RotateVector(Prop)+Q.RotateVector(GripToPalm):View.RotateVector(Free));
    if(!Holding&&(Bottle(Item)||Tablet(Item)))
    {
        const bool Lid=Bottle(Item);
        const float Reach=Curve(.143f,.28f,T)-(Lid?Curve(.805f,.89f,T):Curve(.68f,.81f,T));
        const float Lift=Curve(.33f,.435f,T)-(Lid?Curve(.68f,.79f,T):0.f);
        const float Sip=Lid?0.f:Curve(.46f,.65f,T);
        const float Turn=Lid?Curve(.26f,.346f,T)-Curve(.76f,.83f,T):0.f;
        auto Hook=FRotator(81.-26.*Sip,S*(20.+34.*Turn+13.*Sip),-S*(11.+8.*Lift)).Quaternion();
        // Roll the pinch into view as the tablet clears the blister. The
        // finger pad remains the pivot and turns back towards the lips.
        if(!Lid)
        {
            const FQuat Present=FRotator(-15.,S*34.,0.).Quaternion();
            Hook=FQuat::Slerp(FQuat::Identity,Present,Lift*(1.f-Sip))*Hook;
        }
        const FVector On=Prop+Angle.RotateVector(PartFromGrip+FVector(0.,0.,.69*Turn));
        FVector To=Lid?FVector(32.,-S*9.,-15.+Roll):FVector(29.,-S*1.8,-9.);
        To=FMath::Lerp(To,FVector(9.,0.,-10.3),Sip);
        const FVector Pad=FMath::Lerp(On,To,Lift)+FVector(0,0,(Lid?4.:1.2)*FMath::Sin(UE_PI*Lift));
        Target=FMath::Lerp(Target,Eye+View.RotateVector(Pad-Hook.RotateVector(FingerPad())),Reach);
        Other=FQuat::Slerp(Other.Quaternion(),Hook,Reach).Rotator();
    }
    Target.Z=FMath::Max(Target.Z,8.);
    PalmTarget=FMath::Lerp(PalmTarget,Target,Blend);
    Wrist=FQuat::Slerp(Wrist,Holding?Q*WristFrame:View*Other.Quaternion(),Blend);
}
