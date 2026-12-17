#include "FogRecord.h"
#include "RidgeCharacter.h"
#include "Components/SkeletalMeshComponent.h"

int32 FFogRunner::SafetyMargin()const
{
    // Only used for AI travel decisions. No pooled protection is spent on hit.
    using namespace FogStore;
    const auto& Jacket=Worn.Details[Vest];
    return FMath::Min(55,CarrierLeft()/2+Worn.Shell(Helmet)/4+(Jacket.Front.Left()+Jacket.Back.Left())/5);
}

namespace FogStore
{
    const TCHAR* ZoneName(EFogZone Zone)
    {
        switch(Zone)
        {
        case EFogZone::Head:return TEXT("头部");
        case EFogZone::Front:return TEXT("前胸");
        case EFogZone::Back:return TEXT("后背");
        case EFogZone::Side:return TEXT("侧身");
        default:return TEXT("四肢");
        }
    }

    // The movement capsule encloses a changing pose. Classify the contact
    // against the current head and spine in the image plane of the game trace.
    EFogZone Region(const ARidgeCharacter* Body,FVector At,FVector Motion,int32* Site)
    {
        if(!Body||!Body->GetMesh()||Motion.IsNearlyZero())return EFogZone::Side;
        const auto* Bones=Body->GetMesh();
        const auto Ray=Motion.GetSafeNormal();
        auto Offset=[&](const TCHAR* Bone)
        {
            return FVector::VectorPlaneProject(Bones->GetSocketLocation(Bone)-At,Ray);
        };
        const auto Head=Offset(TEXT("Head"));
        const auto Chest=Offset(TEXT("Chest"));
        const auto Hip=Offset(TEXT("Pelvis"));
        const auto Spine=FMath::ClosestPointOnSegment(FVector::ZeroVector,Chest,Hip);
        using B=FFogBodyState;
        if(Head.SizeSquared()<225.&&Head.SizeSquared()<Spine.SizeSquared())
        {
            if(Site)*Site=B::Head;
            return EFogZone::Head;
        }
        if(Spine.SizeSquared()>576.)
        {
            if(Site)
            {
                double Nearest=DBL_MAX;
                auto Test=[&](int Id,FVector A,FVector Z)
                {
                    const double D=FMath::ClosestPointOnSegment(FVector::ZeroVector,A,Z).SizeSquared();
                    if(D<Nearest){Nearest=D;*Site=Id;}
                };
                for(int I=0;I<2;++I)
                {
                    const auto Elbow=Offset(I?TEXT("Forearm_R"):TEXT("Forearm_L"));
                    Test(B::ArmL+I,Offset(I?TEXT("Arm_R"):TEXT("Arm_L")),Elbow);
                    Test(B::ArmL+I,Elbow,Offset(I?TEXT("Hand_R"):TEXT("Hand_L")));
                    const auto Knee=Offset(I?TEXT("Shin_R"):TEXT("Shin_L"));
                    Test(B::ThighL+I,Offset(I?TEXT("Thigh_R"):TEXT("Thigh_L")),Knee);
                    Test(B::ShinL+I,Knee,Offset(I?TEXT("Foot_R"):TEXT("Foot_L")));
                }
            }
            return EFogZone::Limb;
        }
        if(Site)*Site=Hip.SizeSquared()<Chest.SizeSquared()?B::Abdomen:B::Thorax;
        const auto Facing=-FVector::DotProduct(Ray,Body->GetActorForwardVector());
        return Facing>.5?EFogZone::Front:Facing<-.5?EFogZone::Back:EFogZone::Side;
    }

    FFogImpact Impact(FFogEquipment& Outfit,EFogZone Zone,int32 Type,int32 Rank)
    {
        const auto& AmmoRow=Series(Type);
        const float Power=Balance(Rank?Rank:1,{}).Power*.01f;
        const int Damage=FMath::RoundToInt(AmmoRow.Damage*Power*(Zone==EFogZone::Head?1.35f:Zone==EFogZone::Limb?.80f:1.f));
        return Absorb(Outfit,Zone,Damage,AmmoRow.Penetration);
    }

    FFogImpact Absorb(FFogEquipment& Outfit,EFogZone Zone,int Damage,int Penetration)
    {
        FFogImpact Out;
        Out.Damage=Damage;
        if(Zone==EFogZone::Limb)return Out;
        // Discrete game ratings, independent durability pools. A spent piece
        // never reduces damage. Wear is paid only by layers actually touched.
        auto Layer=[&](int K,int& Wear,bool Fabric)
        {
            const int Max=Endurance(K),Left=Max-Wear;
            if(Left<=0||Out.Damage<=0)return;
            const int Guard=Effective(K,Wear);
            const float Condition=.35f+.65f*float(Left)/Max;
            const float Limit=Fabric?.30f:.90f;
            const float Factor=FMath::Clamp(.55f+.22f*(Guard-Penetration),.08f,Limit)*Condition;
            const int Stop=FMath::Min(Left,FMath::RoundToInt(Out.Damage*Factor));
            if(!Out.Stopped)Out.bThrough=Penetration>Guard||Left<=Stop;
            Wear+=FMath::Min(Left,FMath::Max(1,FMath::RoundToInt((Fabric?.23f:.37f)*Out.Damage)+Penetration));
            Out.Stopped+=Stop;
            Out.Damage-=Stop;
        };
        if(Zone==EFogZone::Head)
        {
            if(Outfit.Rank[Helmet]>0)Layer(Kind(Helmet,Outfit.Rank[Helmet]),Outfit.Details[Helmet].Wear,false);
            return Out;
        }
        if(Outfit.Rank[Vest]<=0)return Out;
        auto& Carrier=Outfit.Details[Vest];
        if(Zone==EFogZone::Front&&Carrier.Front.Rank)Layer(PlateKind(Carrier.Front.Rank),Carrier.Front.Wear,false);
        if(Zone==EFogZone::Back&&Carrier.Back.Rank)Layer(PlateKind(Carrier.Back.Rank),Carrier.Back.Wear,false);
        Layer(Kind(Vest,Outfit.Rank[Vest]),Carrier.Wear,true);
        return Out;
    }
}
