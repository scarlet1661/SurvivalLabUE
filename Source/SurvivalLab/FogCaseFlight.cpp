#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "FogRun.h"
#include "FogSun.h"
#include "Engine/GameInstance.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"

namespace
{
    UStaticMeshComponent* MovingProp(ARidgeCharacter* Ch,USceneComponent* Parent)
    {
        auto* Part=NewObject<UStaticMeshComponent>(Ch,NAME_None,RF_Transient);
        Part->SetupAttachment(Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->SetHiddenInSceneCapture(true);
        Part->SetVisibility(false);
        Part->RegisterComponent();
        return Part;
    }
}

void ARidgeCharacter::PrepareActionParts()
{
    if(SlideProp||!LinkProp)return;
    auto* Slide=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_FieldSlide.SM_FieldSlide"));
    if(!ensure(Slide))return;
    SlideProp=MovingProp(this,LinkProp);
    SlideProp->SetStaticMesh(Slide);
    SlideProp->SetRelativeLocation(FRidgePose::SlideAt(0.f));
    SlideProp->SetVisibility(LinkProp->IsVisible());
    for(const auto* Name:{TEXT("SpentStandard"),TEXT("SpentFrost"),TEXT("SpentClay")})
    {
        auto* Shape=LoadObject<UStaticMesh>(nullptr,
            *FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Name,Name));
        if(!ensure(Shape))return;
        SpentModels.Add(Shape);
    }
}

void ARidgeCharacter::CycleAction(int32 Family,float Interval,float Seed)
{
    auto* Active=bSideOut?SideFrame.Get():LinkProp.Get();
    if(!Active||(!bSideOut&&!SlideProp)||!SpentModels.IsValidIndex(Family))return;
    const auto& Mount=Active->GetComponentTransform();
    SlideSeconds=FMath::Clamp(Interval*.88f,.052f,.089f);
    // Keep the ejection window on the same side of the model after a shoulder switch.
    const FVector Port=Mount.TransformPosition(bSideOut?FVector(-2,1.6,4.8):FRidgePose::CasePort());
    const int Slots=IsLocallyControlled()?20:7;
    LastEjected=(LastEjected+1)%Slots;
    if(LastEjected==SpentCases.Num())
    {
        auto* Piece=MovingProp(this,GetRootComponent());
        Piece->SetAbsolute(true,true,true);
        SpentCases.Add(Piece);
        Flights.AddDefaulted();
    }
    auto* Piece=SpentCases[LastEjected].Get();
    Piece->SetStaticMesh(SpentModels[Family]);
    if(ActionFill)Piece->SetLightingChannels(true,false,true);
    Piece->SetWorldLocationAndRotation(Port,Mount.GetRotation());
    Piece->SetWorldScale3D(FVector(.86));
    Piece->SetVisibility(false);
    auto& Flight=Flights[LastEjected];
    Flight.Age=0.f;
    Flight.Release=SlideSeconds*.225f;
    Flight.Bounces=0;
    Flight.Speed=Mount.TransformVectorNoScale(FVector(123.+41.*FMath::Sin(Seed),235.+29.*FMath::Cos(Seed),
        125.+26.*FMath::Sin(Seed*1.14f)))+GetVelocity();
    Flight.Spin=FVector(13.,-20.+7.*FMath::Sin(Seed),27.+5.*FMath::Cos(Seed));
    auto& Puff=Wakes[Ejections%UE_ARRAY_COUNT(Wakes)];
    ++Ejections;
    Puff.Tip=SignalPoint();
    Puff.Port=Port;
    if(WakeMesh)WakeMesh->SetWorldLocation(Puff.Tip);
    Puff.Aim=Mount.GetRotation();
    Puff.Start=Clock();
    Puff.Power=FlameStrength;
    Puff.Seed=Seed;
    UpdateWake();
}

// Simulate cool skylight reflected from the foreground into the near
// hand. Restrict both ends to the local view. The transient bolt highlight
// keeps its own envelope, and a spectated or remote body has no return.
void ARidgeCharacter::UpdateSkyReturn()
{
    const auto* Pilot=Cast<APlayerController>(GetController());
    const bool Near=bFieldRunner&&!IsHidden()&&!bFitting&&View==ERidgeCamera::Eye&&
        Pilot&&Pilot->IsLocalPlayerController()&&Pilot->GetViewTarget()==this;
    const auto* Session=Near?GetGameInstance():nullptr;
    const auto* Voyage=Session?Session->GetSubsystem<UFogVoyage>():nullptr;
    const auto* Run=Voyage?Voyage->ActiveRun.Get():nullptr;
    float Strength=0.f;
    FLinearColor Tint(.52f,.714f,1.f);
    if(Run&&Run->GetWorld()==GetWorld()&&Run->SolarHour>=0.f)
    {
        const FFogSun Sky(Run->SolarHour);
        // The back of the near sight receives the sky behind the player
        // after the hard key disappears into the horizon. The level fill
        // still supplies the day exposure. Do not change target lighting.
        const float Night=1.f-FMath::SmoothStep(.055f,.69f,Sky.Day);
        Strength=FMath::Lerp(.56f*Sky.Dusk,1.f,Night);
        Tint=FMath::Lerp(Tint,FLinearColor(.77f,.78f,.83f),Sky.Dusk);
    }
    if(Strength<=0.f)
    {
        if(SkyReturn&&SkyReturn->IsVisible())SkyReturn->SetVisibility(false);
        return;
    }
    if(!SkyReturn)
    {
        SkyReturn=NewObject<UPointLightComponent>(this,NAME_None,RF_Transient);
        SkyReturn->SetupAttachment(GetRootComponent());
        SkyReturn->SetMobility(EComponentMobility::Movable);
        SkyReturn->SetLightingChannels(false,false,true);
        SkyReturn->SetCastShadows(false);
        SkyReturn->SetAffectReflection(false);
        SkyReturn->SetAffectGlobalIllumination(false);
        SkyReturn->SetAffectTranslucentLighting(false);
        SkyReturn->SetVolumetricScatteringIntensity(0.f);
        SkyReturn->SetUseInverseSquaredFalloff(false);
        SkyReturn->SetLightFalloffExponent(2.f);
        SkyReturn->SetAttenuationRadius(124.f);
        SkyReturn->SetSourceRadius(16.f);
        SkyReturn->SetSoftSourceRadius(24.f);
        SkyReturn->SetSpecularScale(.66f);
        SkyReturn->SetIntensity(0.f);
        SkyReturn->RegisterComponent();
    }
    // Newly fitted or drawn parts can be created after the initial draw.
    // Avoid re-registering a component whose channels are already correct.
    auto Reflect=[](UPrimitiveComponent* Piece)
    {
        if(Piece&&Piece->IsVisible()&&!Piece->LightingChannels.bChannel2)
            Piece->SetLightingChannels(true,false,true);
    };
    Reflect(GetMesh());
    Reflect(SideFrame);Reflect(SideSlide);Reflect(SideBase);
    Reflect(LinkProp);Reflect(SlideProp);Reflect(MagazineProp);
    Reflect(HandMagazine);Reflect(LooseUnit);Reflect(KnifeProp);
    Reflect(AidProp);Reflect(AidDetail);
    for(auto& Item:HeldLayers)Reflect(Item);
    for(auto& Item:PalmUnits)Reflect(Item);
    const auto Rotation=Pilot->GetControlRotation();
    const auto Cradle=GetMesh()->GetSocketLocation(TEXT("Head"));
    // The short arm sits farther from the eye. Carry the same bounce
    // forward through the draw so the glove does not fall to black.
    const float Draw=FMath::SmoothStep(.18f,1.f,Pose.SideDraw);
    const auto Offset=Rotation.RotateVector(FVector(-10.+22.*Draw,-(25.+6.*Draw)*Pose.GripSide(),19.+2.*Draw));
    SkyReturn->SetWorldLocation(Cradle+Offset);
    SkyReturn->SetLightColor(Tint);
    SkyReturn->SetIntensity((1.21f+.57f*Draw)*Strength);
    if(!SkyReturn->IsVisible())SkyReturn->SetVisibility(true);
}

void ARidgeCharacter::AdvanceAction(float Dt)
{
    if(bFieldRunner||SkyReturn)UpdateSkyReturn();
    if(!bFieldRunner&&!SlideProp)return;
    if(!FlameMesh&&bFieldRunner&&LinkProp)PrepareFlame();
    if(!SlideProp)return;
    const bool Live=bFieldRunner&&LinkProp&&!IsHidden();
    const bool Show=Live&&LinkProp->IsVisible();
    if(Show!=SlideProp->IsVisible())SlideProp->SetVisibility(Show);
    if(Show)
    {
        const float T=(Clock()-LastFieldSend)/SlideSeconds;
        const float Auto=Ejections?FMath::SmoothStep(0.f,.33f,T)-FMath::SmoothStep(.43f,1.f,T):0.f;
        SlideProp->SetRelativeLocation(FRidgePose::SlideAt(FMath::Max(Auto,Pose.BoltTravel())));
    }
    // Brief reflected light on the near hand and moving metal. Channel 2 is
    // separate from the level and the inventory's studio lights. Never give
    // a character in the distance an outline, or light the room through cover.
    const float Glint=Ejections?1.f-FMath::SmoothStep(.11f,.23f,Clock()-LastFieldSend):0.f;
    const float HandleReach=Pose.BoltReach();
    const auto* Pilot=Cast<APlayerController>(GetController());
    const bool FirstPerson=Show&&View==ERidgeCamera::Eye&&Pilot&&Pilot->IsLocalPlayerController()&&Pilot->GetViewTarget()==this;
    const float Fill=FirstPerson?FMath::Max(Glint,HandleReach):0.f;
    if(Fill>0.f)
    {
        if(!ActionFill)
        {
            ActionFill=NewObject<UPointLightComponent>(this,NAME_None,RF_Transient);
            ActionFill->SetupAttachment(LinkProp);
            ActionFill->SetMobility(EComponentMobility::Movable);
            ActionFill->SetLightingChannels(false,false,true);
            ActionFill->SetCastShadows(false);
            ActionFill->SetAffectReflection(false);
            ActionFill->SetAffectGlobalIllumination(false);
            ActionFill->SetAffectTranslucentLighting(false);
            ActionFill->SetVolumetricScatteringIntensity(0.f);
            ActionFill->SetUseInverseSquaredFalloff(false);
            ActionFill->SetLightFalloffExponent(2.f);
            ActionFill->SetAttenuationRadius(78.f);
            ActionFill->SetSourceRadius(4.f);
            ActionFill->SetLightColor(FLinearColor(.90f,.94f,1.f));
            ActionFill->RegisterComponent();
            SlideProp->SetLightingChannels(true,false,true);
            LinkProp->SetLightingChannels(true,false,true);
            GetMesh()->SetLightingChannels(true,false,true);
            for(auto& Piece:SpentCases)if(Piece)Piece->SetLightingChannels(true,false,true);
        }
        ActionFill->SetRelativeLocation(FVector(-16.,FMath::Lerp(14.f,-20.f*Pose.HandSide,HandleReach),38.));
        ActionFill->SetIntensity(1.35f*Fill);
        if(!ActionFill->IsVisible())ActionFill->SetVisibility(true);
    }
    else if(ActionFill&&ActionFill->IsVisible())ActionFill->SetVisibility(false);
    if(!Ejections)return;
    UpdateWake();
    if(Dt<=0.f)return;
    const FVector Gravity(0,0,GetWorld()->GetGravityZ());
    for(int I=0;I<Flights.Num();++I)
    {
        auto& F=Flights[I];
        if(F.Age<0.f)continue;
        auto* Piece=SpentCases[I].Get();
        if(I==LastEjected&&FlameFrame==GFrameCounter&&Live)continue;
        const float Start=F.Age;
        F.Age+=Dt;
        if(!Live||F.Age>1.51f)
        {
            F.Age=-1.f;
            Piece->SetVisibility(false);
            continue;
        }
        if(F.Bounces>=3)continue;
        // The rim first clears the moving cover. Integrate the rest of the frame after release.
        float Step=F.Age-FMath::Max(Start,F.Release);
        if(Step<=0.f)continue;
        if(Start<=F.Release)
        {
            if(Show&&I==LastEjected)
            {
                const auto& Mount=LinkProp->GetComponentTransform();
                Piece->SetWorldLocationAndRotation(Mount.TransformPosition(FRidgePose::CasePort()),Mount.GetRotation());
            }
            Piece->SetVisibility(true);
            // Keep the first visible sample close to the port even at 30 Hz.
            Step=FMath::Min(Step,.005f);
        }
        const auto From=Piece->GetComponentLocation();
        FVector To=From+(F.Speed+Gravity*(Step*.5f))*Step;
        F.Speed+=Gravity*Step;
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FogCase),false,this);
        Query.bReturnFaceIndex=true;
        if(GetWorld()->LineTraceSingleByChannel(Hit,From,To,ECC_Visibility,Query))
        {
            if(Hit.bStartPenetrating){Piece->SetVisibility(false);F.Age=-1.f;continue;}
            To=Hit.ImpactPoint+Hit.ImpactNormal*.68;
            const float Knock=-FVector::DotProduct(F.Speed,Hit.ImpactNormal);
            if(Knock>60.f)
            {
                auto* PC=Cast<ARidgeController>(GetWorld()->GetFirstPlayerController());
                if(auto* Run=PC?PC->Fog():nullptr;Run&&Run->CaseSound(Hit,Knock,5*I+F.Bounces))++CaseContacts;
            }
            F.Speed=F.Speed.MirrorByVector(Hit.ImpactNormal)*.42;
            F.Spin*=.47;
            ++F.Bounces;
        }
        auto Q=FQuat(F.Spin.GetSafeNormal(),F.Spin.Size()*Step)*Piece->GetComponentQuat();
        if(F.Bounces>=3)
        {
            if(Hit.ImpactNormal.Z<.5f){Piece->SetVisibility(false);F.Age=-1.f;continue;}
            Q=FRotationMatrix::MakeFromZX(Hit.ImpactNormal,Q.GetAxisX()).ToQuat();
        }
        Piece->SetWorldLocationAndRotation(To,Q);
    }
}

void ARidgeCharacter::UpdateWake()
{
    if(!WakeMesh)return;
    const float Now=Clock();
    bool Any=false;
    for(auto& W:Wakes)
    {
        if(W.Start<0.f)continue;
        if(!bFieldRunner||IsHidden()||Now-W.Start>=.31f)W.Start=-1.f;
        else Any=true;
    }
    if(WakeMesh->IsVisible()!=Any)WakeMesh->SetVisibility(Any);
    if(!Any)return;
    const auto* Cam=UGameplayStatics::GetPlayerCameraManager(this,0);
    const auto CameraFacing=Cam?Cam->GetCameraRotation().Quaternion():GetActorQuat();
    const FVector Base=WakeMesh->GetComponentLocation();
    // Reuse fixed sections. Each shot leaves its own wake in world space.
    for(int Part=0;Part<2;++Part)
    {
        const bool Create=!WakeMesh->GetProcMeshSection(Part);
        TArray<FVector> Points;
        TArray<FVector2D> UV;
        TArray<int32> Indices;
        TArray<FColor> Tints;
        const int Count=Part?3:6;
        Points.Reserve(16*Count);Tints.Reserve(16*Count);
        for(const auto& W:Wakes)
        {
            const float Age=W.Start>=0.f?Now-W.Start:1.f;
            for(int I=0;I<Count;++I)
            {
                const double Angle=W.Seed+I*2.4;
                const FVector Radial(0.,FMath::Sin(Angle),FMath::Cos(Angle));
                FVector At=W.Start<0.f?Base:W.Tip,Across=FVector::ZeroVector,Up=FVector::ZeroVector;
                FColor Tint(0,0,0,0);
                if(Part&&Age<.31f)
                {
                    const float T=Age/.31f;
                    const bool Port=I==2;
                    const double Size=(Port?1.4:2.5)+(Port?5.6:10.4)*T;
                    const auto Step=W.Aim.RotateVector(Port?FVector(1.,5.,1.):
                        FVector(14.+I*21,0.,0.)+Radial*7.);
                    At=(Port?W.Port:W.Tip)+Step*(.073f+T*(2.f-T))+
                        FVector(0.,FMath::Sin(T*3.+Angle)*T*3.,T*(5.+I));
                    const FQuat Turn=CameraFacing*FQuat(FVector::ForwardVector,Angle+.8*T);
                    Across=Turn.GetAxisY()*Size;
                    Up=Turn.GetAxisZ()*Size*.81;
                    const float Opacity=(Port?39.f:58.f)*W.Power*(1.f-T)*(1.f-T);
                    Tint=FColor(176,171,157,uint8(Opacity));
                }
                else if(!Part)
                {
                    const float T=Age/(.055f+.011f*((I*3)%5));
                    if(T<1.f)
                    {
                        const auto Speed=W.Aim.RotateVector(FVector(293.+I*67,0.,0.)+Radial*(56.+I*14));
                        At+=Speed*(W.Power*(Age+.007f))+FVector(0,0,-423.*Age*Age);
                        const FVector Dir=Speed.GetSafeNormal();
                        Up=Dir*(1.6-.86*T)*W.Power;
                        Across=FVector::CrossProduct(CameraFacing.GetAxisX(),Dir).GetSafeNormal()*(.129-.06*T);
                        Tint=FColor(255,163,53,uint8(251.f*W.Power*.87f*(1.f-T)));
                    }
                }
                const int B=Points.Num();
                At-=Base;
                Points.Append({At-Up-Across,At-Up+Across,At+Up+Across,At+Up-Across});
                if(Create)
                {
                    Indices.Append({B,B+1,B+2,B,B+2,B+3});
                    UV.Append({{0,1},{1,1},{1,0},{0,0}});
                }
                auto End=Tint;
                if(!Part)End.A=0;
                Tints.Append({End,End,Tint,Tint});
            }
        }
        if(Create)WakeMesh->CreateMeshSection(Part,Points,Indices,{},UV,Tints,{},false);
        else WakeMesh->UpdateMeshSection(Part,Points,{},UV,Tints,{});
    }
}
