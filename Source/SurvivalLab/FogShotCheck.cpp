#include "RidgeController.h"
#include "FogRun.h"
#include "FogShotFX.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "ProceduralMeshComponent.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::ShotBench()
{
    auto* Ch=Runner();
    auto* Run=Fog();
    auto* FX=Run->ShotFX.Get();
    auto& Me=Run->Player();
    auto& S=Run->R();
    auto Check=[&](bool Ok,const FString& Name)
    {
        Require(Ok,Name);
        if(!Ok){UE_LOG(LogTemp,Error,TEXT("IMPACT_FAIL stage=%d"),Stage);EndBench();}
        return Ok;
    };
    if(!FX){Check(false,TEXT("impact display created"));return;}
    if(Stage==680)
    {
        if(Elapsed<.76f)return;
        UE_LOG(LogTemp,Display,TEXT("SHOT_SURFACES map=%d count=%d eye=%s muzzle=%s"),
            S.MapId,FX->Surfaces.Num(),*Ch->FieldEye().ToString(),*Ch->SignalPoint().ToString());
        if(!Check(FX->bReady&&FX->Shapes.Num()==20&&FX->Surfaces.Num()>=4&&Me.Charge==30&&
            !DebugField(),TEXT("20 shapes, scene receivers and ordinary play HUD")))return;
        TakeFrame(TEXT("impact-before"));
        SamplePatches=S.Blocks;
        Inject(EKeys::LeftMouseButton,true);Advance();return;
    }
    if(Stage==681)
    {
        if(Me.Charge==30&&Elapsed<.4f)return;
        Inject(EKeys::LeftMouseButton,false);
        if(!Check(Me.Charge==29,TEXT("real trigger consumes one round")))return;
        TakeFrame(TEXT("impact-flight"));
        Advance();return;
    }
    if(Stage==682)
    {
        if(S.Blocks==SamplePatches&&Elapsed<.3f)return;
        UE_LOG(LogTemp,Display,TEXT("SHOT_FX blocks=%d scars=%d pieces=%d dust=%d streaks=%d"),
            S.Blocks,FX->Scars.Num(),FX->Chips.Num(),FX->Puffs.Num(),S.Trails.Num());
        if(!Check(S.Blocks==SamplePatches+1&&S.Trails.Num()&&FX->Glints->IsVisible(),TEXT("world trail on a stopped shot")))return;
        const auto* Light=FX->Glints->GetProcMeshSection(0);
        if(!Check(Light&&Light->ProcVertexBuffer.Num()>=8,TEXT("streak has a rendered section")))return;
        const auto& Path=Light->ProcVertexBuffer;
        FVector2D Start,Peak,End;
        if(!Check(ProjectWorldLocationToScreen(Path[0].Position,Start)&&
            ProjectWorldLocationToScreen((Path[2].Position+Path[3].Position)*.5,Peak)&&
            ProjectWorldLocationToScreen(Path[6].Position,End)&&
            FVector2D::Distance(Start,End)>4.,TEXT("projected streak distinct from point impact")))return;
        UE_LOG(LogTemp,Display,TEXT("SHOT_PROJECTION start=%s peak=%s end=%s"),
            *Start.ToString(),*Peak.ToString(),*End.ToString());
        if(!Check(FX->Scars.Num()==1&&FX->Scars[0]->GetAttachParent()&&FX->Scars[0]->IsVisible()&&
            FX->Scars[0]->GetCollisionEnabled()==ECollisionEnabled::NoCollision,TEXT("first strike fits a rendered surface")))return;
        auto* Scar=FX->Scars[0].Get();
        UE_LOG(LogTemp,Display,TEXT("SHOT_MARK %s at=%s normal=%s"),*Scar->GetStaticMesh()->GetName(),
            *Scar->GetComponentLocation().ToString(),*Scar->GetUpVector().ToString());
        if(!Check(FX->Smoke->IsVisible()&&!FX->Puffs.IsEmpty()&&!FX->Chips.IsEmpty(),TEXT("surface dust and fragments")))return;
        if(!Check(FX->Smoke->GetComponentTransform().Equals(FTransform::Identity)&&
            FX->Glints->GetComponentTransform().Equals(FTransform::Identity),TEXT("transients share the world frame")))return;
        TakeFrame(TEXT("impact-strike"));Advance();return;
    }
    if(Stage==683)
    {
        if(Elapsed<.085f)return;
        TakeFrame(TEXT("impact-dust"));Advance();return;
    }
    if(Stage==684)
    {
        if(Elapsed<.64f)return;
        if(!Check(!FX->Smoke->IsVisible()&&!FX->Glints->IsVisible()&&FX->Chips.IsEmpty()&&FX->Puffs.IsEmpty()&&
            FX->Sparks.IsEmpty()&&FX->Scars[0]->IsVisible(),TEXT("air clears while surface retains the hit")))return;
        TakeFrame(TEXT("impact-settled"));
        Advance();return;
    }
    auto* Case=Run->Node(0);
    if(!Case||!Case->Frame||!Case->Frame->GetStaticMesh()){Check(false,TEXT("supply case exists"));return;}
    if(Stage==685)
    {
        Inject(EKeys::RightMouseButton,true);
        const auto Centre=Case->Frame->GetComponentTransform().TransformPosition(FVector(-32,12,24));
        SetControlRotation((Centre-Ch->FieldEye()).Rotation());
        Advance();return;
    }
    if(Stage==686)
    {
        if(Elapsed<.62f)return;
        UE_LOG(LogTemp,Display,TEXT("SHOT_CASE %s at=%s sight=%s muzzle=%s"),
            *Case->Frame->GetStaticMesh()->GetName(),*Case->Frame->GetComponentLocation().ToString(),
            *Ch->WeaponHeading().ToString(),*Ch->SignalPoint().ToString());
        Inject(EKeys::LeftMouseButton,true);Advance();return;
    }
    if(Stage==687)
    {
        if(FX->Sparks.IsEmpty()&&Elapsed<.355f)return;
        if(!Check(!FX->Sparks.IsEmpty(),TEXT("steel strikes emit sparks")))return;
        TakeFrame(TEXT("impact-steel"));
        Advance();return;
    }
    if(Stage==688)
    {
        if(Me.Charge>24&&Elapsed<.82f)return;
        Inject(EKeys::LeftMouseButton,false);
        if(!Check(Me.Charge==24&&S.Sent==6,TEXT("burst consumes five additional rounds")))return;
        Advance();return;
    }
    if(Stage==689)
    {
        if(Elapsed<.74f)return;
        UStaticMeshComponent* Fitted=nullptr;
        int Mounted=0;
        for(auto& Scar:FX->Scars)
        {
            const auto* Base=Scar->GetAttachParent();
            UE_LOG(LogTemp,Display,TEXT("SHOT_DETAIL %s at=%s normal=%s base=%s"),*Scar->GetStaticMesh()->GetName(),
                *Scar->GetComponentLocation().ToString(),*Scar->GetUpVector().ToString(),*GetNameSafe(Base));
            if(Base!=Case->Frame&&Base!=Case->Lid)continue;
            if(Scar->GetStaticMesh()->GetName().StartsWith(TEXT("SM_HitMetal"))&&Scar->IsVisible())
            {Fitted=Scar.Get();++Mounted;}
        }
        if(!Check(Mounted>=2,TEXT("burst leaves multiple fitted metal impacts on the case")))return;
        const FVector Was=Case->GetActorLocation(),Contact=Fitted->GetComponentLocation(),Offset(56,-90,0);
        Case->SetActorLocation(Was+Offset);
        const bool Follows=Fitted->GetComponentLocation().Equals(Contact+Offset,.01);
        Case->SetActorLocation(Was);
        if(!Check(Follows&&Fitted->GetComponentLocation().Equals(Contact,.01),TEXT("case takes its impacts with it")))return;
        TakeFrame(TEXT("impact-pattern"));Advance();return;
    }
    if(Stage==690)
    {
        Inject(EKeys::RightMouseButton,false);
        const FVector Edge=Case->Frame->GetComponentTransform().TransformPosition(FVector(-32,-19,29));
        SetControlRotation((Edge-Ch->FieldEye()).Rotation());Advance();return;
    }
    if(Stage==691)
    {
        if(Elapsed<.48f)return;
        // Low ready keeps the front post out of this sample. Centre the
        // actual muzzle trajectory on the opposite face of the same case.
        const FVector Edge=Case->Frame->GetComponentTransform().TransformPosition(FVector(-32,-19,29));
        const FVector Muzzle=Ch->SignalPoint();
        const auto Adjust=((Edge-Muzzle).Rotation()-(Ch->FieldFocus()-Muzzle).Rotation()).GetNormalized();
        SetControlRotation(GetControlRotation()+Adjust);Advance();return;
    }
    if(Stage==692)
    {
        if(Elapsed<.36f)return;
        Inject(EKeys::LeftMouseButton,true);Advance();return;
    }
    if(Stage==693)
    {
        if(Me.Charge==24&&Elapsed<.3f)return;
        Inject(EKeys::LeftMouseButton,false);
        if(!Check(Me.Charge==23&&S.Sent==7,TEXT("low ready single shot from the same magazine")))return;
        TakeFrame(TEXT("impact-low"));Advance();return;
    }
    if(Stage==694)
    {
        if(FX->Sparks.IsEmpty()&&Elapsed<.2f)return;
        if(!Check(!FX->Sparks.IsEmpty()&&FX->Glints->IsVisible(),TEXT("metal flash visible beyond the sights")))return;
        TakeFrame(TEXT("impact-flare"));Advance();return;
    }
    if(Stage==695)
    {
        if(Elapsed<.4f)return;
        if(!Check(FX->Scars.Num()>=3&&FX->Sparks.IsEmpty()&&!FX->Glints->IsVisible(),
            TEXT("glints disappear after the last round")))return;
        Advance();return;
    }
    if(Stage==696)
    {
        if(Elapsed<.34f)return;
        const int Seed=S.Random.GetCurrentSeed(),Blocks=S.Blocks;
        auto* Origin=FX->Scars[0].Get();
        FHitResult Ground;
        Ground.ImpactNormal=Origin->GetUpVector();
        Ground.ImpactPoint=Origin->GetComponentLocation()-Ground.ImpactNormal*.025;
        for(int Count=0;Count<85;++Count)FX->Contact(Ground,-Ground.ImpactNormal);
        if(!Check(FX->Scars.Num()==64&&FX->Pieces.Num()==32&&FX->Chips.Num()==32&&FX->Puffs.Num()==36&&
            FX->Sparks.Num()<=32&&S.Random.GetCurrentSeed()==Seed&&Blocks==S.Blocks&&S.Sent==7&&Me.Charge==23,
            TEXT("repeated visual contacts are bounded and isolated from ballistics")))return;
        Advance();return;
    }
    if(Stage==697)
    {
        if(Elapsed<.76f)return;
        bool Clean=FX->Chips.IsEmpty()&&FX->Sparks.IsEmpty()&&FX->Puffs.IsEmpty()&&
            !FX->Smoke->IsVisible()&&!FX->Glints->IsVisible();
        for(auto& Piece:FX->Pieces)Clean&=!Piece->IsVisible()&&Piece->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
        if(!Check(Clean,TEXT("all transient pieces hidden after reuse")))return;
        Subtest=0;Advance();return;
    }
    // Use the map's own floor under a roof and then in a dimmed open lane.
    // No proxy receivers. Check the settled mark only after the cloud clears.
    const bool Dark=Subtest==1;
    if(Dark)
    {
        if(!Run->Sun.IsValid()||!Run->Fill.IsValid()||!Run->Horizon.IsValid()||!Run->Valley.IsValid())
        {Check(false,TEXT("impact low-light fixture"));return;}
        Run->Sun->SetIntensity(.055f);Run->Fill->SetIntensity(.012f);Run->Horizon->SetIntensity(.021f);
        Run->Valley->SetFogInscatteringColor(FLinearColor(.008f,.014f,.026f));
        Run->Valley->SetDirectionalInscatteringColor(FLinearColor(.002f,.004f,.008f));
    }
    const FString Prefix=Dark?TEXT("impact-dark-"):TEXT("impact-hall-");
    if(Stage==698)
    {
        const FVector Stand=Dark?FVector(-4808,-160,99):S.MapId?FVector(-4700,1390,99):FVector(-740,-300,99);
        Ch->SetActorLocationAndRotation(Stand,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(-19,0,0));
        SamplePatches=FX->NextScar;
        ProbeOrigin=FVector(S.Blocks,S.Sent,Me.Charge);
        Advance();return;
    }
    if(Stage==699)
    {
        if(Elapsed<.82f)return;
        if(S.Sent==int(ProbeOrigin.Y))
        {
            if(Elapsed>1.3f){Check(false,TEXT("lighting pass trigger"));return;}
            if(!bObserved){TakeFrame(Prefix+TEXT("before"));Inject(EKeys::LeftMouseButton,true);bObserved=true;}
            return;
        }
        if(bObserved)
        {
            Inject(EKeys::LeftMouseButton,false);
            if(S.Blocks==int(ProbeOrigin.X)&&Elapsed<1.42f)return;
            if(!Check(S.Blocks==int(ProbeOrigin.X)+1&&S.Sent==int(ProbeOrigin.Y)+1&&Me.Charge==int(ProbeOrigin.Z)-1,
                Prefix+TEXT("one shot stopped on the map")))return;
            if(!Check(FX->Glints->IsVisible()&&FX->Smoke->IsVisible(),Prefix+TEXT("active trail and dust")))return;
            if(!Check(FX->NextScar==(SamplePatches+1)%FX->MaxScars,
                FString::Printf(TEXT("%smark %d after %d at %s"),*Prefix,FX->NextScar,SamplePatches,
                    S.Trails.IsEmpty()?TEXT("none"):*S.Trails.Last().To.ToString())))return;
            auto* Mark=FX->Scars[SamplePatches].Get();
            FVector2D Pixel;
            if(!Check(Mark->GetAttachParent()&&Mark->IsVisible()&&ProjectWorldLocationToScreen(Mark->GetComponentLocation(),Pixel),
                Prefix+TEXT("mark mounted and projected")))return;
            UE_LOG(LogTemp,Display,TEXT("SHOT_LIGHT %s map=%d eye=%s at=%s pixel=%s"),
                *Prefix,S.MapId,*Ch->FieldEye().ToString(),*Mark->GetComponentLocation().ToString(),*Pixel.ToString());
            TakeFrame(Prefix+TEXT("strike"));bObserved=false;
            return;
        }
        if(Elapsed<1.78f)return;
        if(!Check(!FX->Smoke->IsVisible()&&!FX->Glints->IsVisible()&&FX->Scars[SamplePatches]->IsVisible(),
            Prefix+TEXT("mark remains after clearing")))return;
        TakeFrame(Prefix+TEXT("settled"));
        if(!Dark){++Subtest;Advance(698);return;}
        Check(true,TEXT("surface strikes verified"));EndBench();return;
    }
}
#endif
