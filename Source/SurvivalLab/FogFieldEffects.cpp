#include "RidgeCharacter.h"
#include "FogRun.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/GameInstance.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
    UProceduralMeshComponent* EffectSurface(ARidgeCharacter* Owner,UMaterialInterface* Material)
    {
        auto* Mesh=NewObject<UProceduralMeshComponent>(Owner,NAME_None,RF_Transient);
        Mesh->SetupAttachment(Owner->GetRootComponent());
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCastShadow(false);
        Mesh->SetHiddenInSceneCapture(true);
        Mesh->SetMaterial(0,Material);
        Mesh->SetVisibility(false);
        Mesh->RegisterComponent();
        return Mesh;
    }

    // A tapered core and off-axis tongues. Vertex alpha dissipates both
    // across each lobe and along its length. All parts start at the prop.
    void FlameGeometry(UProceduralMeshComponent& Mesh)
    {
        TArray<FVector> V;
        TArray<FColor> Color;
        TArray<int32> Indices;
        auto Jet=[&](double Angle,double Length,double Span,double Width,double Twist,double Power)
        {
            const FVector Radial(0.,FMath::Sin(Angle),FMath::Cos(Angle));
            const FVector Cross(0.,Radial.Z,-Radial.Y);
            constexpr double Spread[]={.09,.54,1.,.79,.50,.025};
            constexpr double Heat[]={.67,1.,.78,.37,.13,0.};
            constexpr double Profile[]={0.,.21,1.,.21,0.};
            for(int I=0;I<6;++I)
            {
                const double T=.2*I;
                const auto Center=FVector(Length*T,0.,0.)+Radial*(Span*T*(.67+.33*T))+
                    Cross*(Twist*T*FMath::Sin(4.2*T));
                for(int J=0;J<5;++J)
                {
                    const int K=V.Add(Center+Cross*((J-2)*.5*Width*Spread[I]));
                    const double Lit=Heat[I]*Profile[J];
                    Color.Add(FColor(255,uint8(76.+120.*Lit),uint8(12.+84.*Lit),uint8(202.*Lit*Power)));
                    if(I&&J)Indices.Append({K-6,K-5,K,K-6,K,K-1});
                }
            }
        };
        // Unequal filaments drift around two wider, nearly axial plumes.
        // There is no fixed radial fan in the player's line of sight.
        Jet(.13,24.,1.7,6.3,1.6,.94);
        Jet(1.59,19.,.8,5.1,-.4,1.);
        Jet(-.57,13.,7.2,4.7,1.4,.57);
        Jet(.68,17.,5.5,3.1,-1.4,.59);
        Jet(2.6,10.,6.8,4.6,-1.8,.39);
        Jet(3.53,14.,3.8,3.8,.43,.72);
        Jet(4.62,13.,8.4,2.15,2.26,.41);
        Mesh.CreateMeshSection(0,V,Indices,{},{},Color,{},false);
    }
}

void ARidgeCharacter::PrepareFlame()
{
    if(FlameMesh||!bFieldRunner||(!LinkProp&&!SideFrame)||GetNetMode()==NM_DedicatedServer)return;
    auto* Surface=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_MuzzleBloom.M_MuzzleBloom"));
    if(!ensure(Surface))return;
    // Begin compiling the local optic while equipping, before it enters view.
    if(IsLocallyControlled()&&!SightMaterial)
    {
        auto* Glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_VisorGlass.M_VisorGlass"));
        if(ensure(Glass))SightMaterial=UMaterialInstanceDynamic::Create(Glass,this);
    }
    FlameMaterial=UMaterialInstanceDynamic::Create(Surface,this);
    FlameMesh=EffectSurface(this,FlameMaterial);
    FlameGeometry(*FlameMesh);
    auto* Mist=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_FieldMist.M_FieldMist"));
    if(ensure(Mist))
    {
        WakeMesh=EffectSurface(this,Surface);
        WakeMesh->SetMaterial(1,Mist);
        WakeMesh->SetAbsolute(true,true,true);
    }
    PrepareActionParts();
    FlameLight=NewObject<UPointLightComponent>(this,NAME_None,RF_Transient);
    FlameLight->SetupAttachment(GetRootComponent());
    FlameLight->SetMobility(EComponentMobility::Movable);
    FlameLight->SetCastShadows(false);
    FlameLight->SetAttenuationRadius(154.f);
    FlameLight->SetLightColor(FLinearColor(1.f,.45f,.158f));
    FlameLight->SetVisibility(false);
    FlameLight->RegisterComponent();
}

void ARidgeCharacter::FlashShot(int32 Tip,int32 Family,float Interval)
{
    auto* Active=bSideOut?SideFrame.Get():LinkProp.Get();
    if(!Active)return;
    if(!FlameMesh)PrepareFlame();
    if(!FlameMesh)return;
    const float Phase=Recoil.Cycle*2.39996f+Recoil.Burst*.73f;
    const float Locale=Tip==1?.43f:Tip==2?.64f:1.f;
    FlameStrength=(bSideOut?.65f:1.f)*Locale*(.91f+.18f*FMath::Cos(Phase*1.37f));
    FlameFrame=GFrameCounter;
    CycleAction(Family,Interval,Phase);
    const float Width=FMath::Sqrt(FlameStrength);
    FlameMesh->SetWorldTransform(FTransform(Active->GetComponentQuat()*FQuat(FVector::ForwardVector,Phase),
        SignalPoint(),FVector(FlameStrength,Width,Width)));
    FlameLight->SetWorldLocation(SignalPoint()+Active->GetForwardVector()*4.);
    FlameMesh->SetVisibility(true);
    FlameLight->SetVisibility(true);
    UpdateFlame();
}

void ARidgeCharacter::UpdateFlame()
{
    if(!FlameMesh||!FlameMesh->IsVisible())return;
    const float Age=GFrameCounter==FlameFrame?0.f:FMath::Max(0.f,Clock()-LastFieldSend);
    auto* Active=bSideOut?SideFrame.Get():LinkProp.Get();
    if(Age>=.042f||!bFieldRunner||!Active||!Active->IsVisible()||IsHidden())
    {
        FlameMesh->SetVisibility(false);
        FlameLight->SetVisibility(false);
        return;
    }
    const float Fade=FlameStrength*(1.f-FMath::SmoothStep(.013f,.042f,Age));
    FlameMaterial->SetScalarParameterValue(TEXT("Gain"),Fade*5.8f);
    FlameLight->SetIntensity(Fade*6750.f);
}

void ARidgeCharacter::UpdateGlass(const FVector& Eye)
{
    const int Lens=WornCode>=0?((WornCode>>26)&3):0;
    if(UsingSidearm()||(Lens!=1&&Lens!=2)||!bFieldRunner||!IsLocallyControlled()||!LinkProp||
       !LinkProp->IsVisible()||bFitting||IsHidden()||ActionDistance>.01f)
    {
        if(SightGlass)SightGlass->SetVisibility(false);
        return;
    }
    if(!SightGlass)
    {
        if(!SightMaterial)
        {
            auto* Surface=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_VisorGlass.M_VisorGlass"));
            if(!ensure(Surface))return;
            SightMaterial=UMaterialInstanceDynamic::Create(Surface,this);
        }
        SightGlass=EffectSurface(this,SightMaterial);
        SightGlass->CreateMeshSection(0,{{0,-1,1},{0,1,1},{0,1,-1},{0,-1,-1}},
            {0,1,2,0,2,3},{},{{0,0},{1,0},{1,1},{0,1}},{},{},false);
    }
    // Match the opening in Tools/field_optics.py after draw_fitted().
    // In sight-local centimetres, +X is forward and +Z is up.
    const bool Far=Lens==2;
    const double X=Far?-2.93:-1.49;
    const double Width=Far?2.38:2.145;
    const double Height=Far?2.38:1.865;
    const FTransform& Mount=LinkProp->GetComponentTransform();
    const auto LocalEye=Mount.InverseTransformPosition(Eye);
    const auto Sightline=Mount.InverseTransformVectorNoScale(FieldFocus()-Eye).GetSafeNormal();
    if(LocalEye.X>=X-.5||Sightline.X<=.1)
    {
        SightGlass->SetVisibility(false);
        return;
    }
    // Intersect the actual zeroed sightline with the glass. Eye translation
    // moves the emitter across the window and out behind the rim.
    const auto Target=LocalEye+Sightline*((X-LocalEye.X)/Sightline.X);
    const double Y=Target.Y/Width;
    const double Z=(14.85-Target.Z)/Height;
    // Same circular scope / rounded reflex aperture as M_VisorGlass. A
    // diagonal eye displacement leaves the lens before its bounding box.
    const double OffAxis=Far?FMath::Sqrt(Y*Y+Z*Z):
        FMath::Pow(FMath::Pow(FMath::Abs(Y),3.36)+FMath::Pow(FMath::Abs(Z),3.36),1./3.36);
    const float Brightness=(1.f-FMath::SmoothStep(.84f,1.f,float(OffAxis)))*
        FMath::SmoothStep(.08f,.68f,Pose.Focus)*(1.f-Pose.Single);
    SightMaterial->SetVectorParameterValue(TEXT("Aim"),FLinearColor(Y,Z,Far?1.f:0.f,0.f));
    SightMaterial->SetVectorParameterValue(TEXT("EyeBox"),
        FLinearColor(FMath::Clamp(-LocalEye.Y/Width*.65,-2.,2.),FMath::Clamp((LocalEye.Z-14.85)/Height*.65,-2.,2.),Brightness,0.f));
    // Draw the coating in the lens' local sky direction. Use the actual
    // fill, including dark rooms and weather, rather than a constant glint.
    const auto* Session=GetGameInstance();
    const auto* Voyage=Session?Session->GetSubsystem<UFogVoyage>():nullptr;
    const auto* Run=Voyage?Voyage->ActiveRun.Get():nullptr;
    const auto* Ambient=Run&&Run->GetWorld()==GetWorld()?Run->Fill.Get():nullptr;
    const float Energy=Ambient?FMath::Clamp(.06f+Ambient->Intensity, .06f,1.f):.55f;
    const FVector Up=Mount.InverseTransformVectorNoScale(FVector::UpVector);
    SightMaterial->SetVectorParameterValue(TEXT("Coating"),FLinearColor(float(Up.Y),float(Up.X),Energy));
    SightGlass->SetWorldTransform(FTransform(FQuat::Identity,FVector(X,0.,14.85),FVector(1.,Width,Height))*Mount);
    SightGlass->SetVisibility(true);
}
