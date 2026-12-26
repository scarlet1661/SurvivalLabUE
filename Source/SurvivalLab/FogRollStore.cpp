#include "FogRun.h"
#include "FogDoorway.h"
#include "RidgeSession.h"
#include "RidgeCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Engine/Level.h"

void AFogRun::FStoreGate::Apply(double Height)
{
    Gap=Height;
    // The end bar never disappears. Slats feed into the closed 41 cm hood,
    // rather than scaling vertically or protruding through the roof.
    Edge->SetWorldLocation(Origin+FVector(0,0,Gap));
    for(int I=0;I<Slats.Num();++I)
    {
        const double Bottom=5.+I*12.+Gap;
        Slats[I]->SetVisibility(Bottom<240.,true);
        if(Bottom<240.)Slats[I]->SetWorldLocation(Origin+FVector(0,0,Bottom));
    }
    Curtain->SetBoxExtent({89.,4.7,(240.-Gap)*.5},false);
    Curtain->SetWorldLocation(Origin+FVector(0,0,(240.+Gap)*.5));
}

bool AFogRun::MountStore(ULevel& Chunk,double Shift)
{
    auto& Gate=SouthCurtain;
    const FVector Shed(9870.+Shift,1790.,0.);
    AStaticMeshActor* Host=nullptr;
    for(auto& Item:Chunk.Actors)
    {
        auto* A=Cast<AStaticMeshActor>(Item.Get());
        if(!A||!A->GetActorLocation().Equals(Shed,1.))continue;
        const UStaticMesh* Part=A->GetStaticMeshComponent()->GetStaticMesh();
        if(Part&&Part->GetFName()==TEXT("SM_RepairShed")){Host=A;break;}
    }
    if(!Host)return false;
    if(Gate.Curtain.IsValid()&&Gate.Curtain->GetOwner()==Host)return true;
    auto* Frame=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_RollStore.SM_RollStore"));
    auto* Lip=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_RollEdge.SM_RollEdge"));
    auto* Plate=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_RollSlat.SM_RollSlat"));
    if(!Frame||!Lip||!Plate)return false;
    Gate=FStoreGate{};
    Gate.Origin=Shed+FVector(-205.,-293.8,0.);
    // Own all pieces in the streamed level, including their collision. Returning
    // from the opposite freight entrance rebuilds from the same visit record.
    Host->SetActorEnableCollision(true);
    auto Mesh=[&](UStaticMesh* Shape)
    {
        auto* C=NewObject<UStaticMeshComponent>(Host,NAME_None,RF_Transient);
        C->SetMobility(EComponentMobility::Movable);
        C->SetStaticMesh(Shape);
        C->SetGenerateOverlapEvents(false);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->SetWorldLocation(Gate.Origin);
        C->RegisterComponent();
        return C;
    };
    auto Box=[&](FVector Pos,FVector Half)
    {
        auto* C=NewObject<UBoxComponent>(Host,NAME_None,RF_Transient);
        C->SetMobility(EComponentMobility::Movable);
        C->SetWorldLocation(Gate.Origin+Pos);
        C->SetBoxExtent(Half,false);
        C->SetCanEverAffectNavigation(false);
        C->SetGenerateOverlapEvents(false);
        C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        C->RegisterComponent();
        return C;
    };
    // The apron belongs to this streamed shed. It shares the original sill
    // coordinates and never adds a second interactive door or collision plane.
    bool Dress=true;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeYardWalk"))&&
       (FParse::Param(FCommandLine::Get(),TEXT("RidgeYardBare"))||
        FParse::Param(FCommandLine::Get(),TEXT("RidgeYardFab"))))Dress=false;
#endif
    if(Dress)
    {
        auto* Porch=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_ParcelPorch.SM_ParcelPorch"));
        if(!Porch)return false;
        auto* Cover=Mesh(Porch);
        Cover->ComponentTags.Add(TEXT("ParcelCanopy"));
        auto* Cargo=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_ParcelLoads.SM_ParcelLoads"));
        if(!Cargo)return false;
        Mesh(Cargo)->ComponentTags.Add(TEXT("ParcelFreight"));
        // In cm from the shutter. Tools/Freight/north.py reads these same lots.
        struct FLot { double X,Y,W,D,H; };
        constexpr FLot Loads[]={
            {288, -89, 120, 80, 131},
            {427, -89, 120, 80, 87},
            {288, 95, 120, 80, 104},
            {427, 95, 120, 80, 72},
        };
        // The path grid collects ARidgeBarrier actors. A plain box would
        // stop players while still directing a runner through the load.
        FActorSpawnParameters Params;
        Params.OverrideLevel=&Chunk;
        Params.bDeferConstruction=true;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        for(const FLot& Lot:Loads)
        {
            const FTransform Pose(Gate.Origin+FVector(Lot.X,Lot.Y,Lot.H*.5));
            auto* Stack=Chunk.GetWorld()->SpawnActor<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Pose,Params);
            if(!Stack)return false;
            Stack->HalfSize=FVector(Lot.W,Lot.D,Lot.H)*.5;
            Stack->FinishSpawning(Pose);
            Stack->Shape->CanCharacterStepUpOn=ECB_No;
            Stack->Shape->ComponentTags.Add(TEXT("ParcelLot"));
        }
        auto Lamp=[&](FVector At, FVector Aim,float Reach,float Angle,float Cd)
        {
            auto* C=NewObject<USpotLightComponent>(Host,NAME_None,RF_Transient);
            C->SetMobility(EComponentMobility::Movable);
            C->SetWorldLocationAndRotation(Gate.Origin+At,Aim.Rotation());
            C->SetCastShadows(false);
            C->SetIntensityUnits(ELightUnits::Candelas);
            C->SetIntensity(Cd);
            C->SetSourceRadius(6.f);
            C->SetSourceLength(35.f);
            C->SetInnerConeAngle(Angle*.5f);
            C->SetOuterConeAngle(Angle);
            C->SetAttenuationRadius(Reach);
            C->SetLightColor(FLinearColor(1.f,.79f,.56f));
            C->SetMaxDrawDistance(3600.f);
            C->SetMaxDistanceFadeRange(800.f);
            C->RegisterComponent();
        };
        Lamp({0,-108,310},{0,.04,-1},372.f,53.f,16.f);
        Lamp({0,43,288},{0,.76,-1},447.f,46.f,36.f);
        // The inner end of the strip shines across the strapped loads
        // towards the picking side of the counter. No global exposure lift.
        Lamp({44,43,288},{.85,.60,-.74},576.f,35.f,52.f);
    }
    Mesh(Frame);
    for(double D:{-1.,1.})
    {
        Box({91.*D,0,120},{4.,7.,120});
        Gate.Buttons.Add(Box({118.,18.*D,125},{11,5,26}));
    }
    Gate.Curtain=Box({0,0,237.5},{89.,4.7,2.5});
    Gate.Curtain->ComponentTags.Add(FogDoorway::Panel);
    Gate.Edge=Mesh(Lip);
    for(int I=0;I<20;++I)Gate.Slats.Add(Mesh(Plate));
    Gate.Apply(R().Districts.FindOrAdd(0).ParcelShutter);
    Gate.Rising=Gate.Gap<235.;
    return OpenStreetShops(Chunk,Shift);
}

int AFogRun::FacingGateControl() const
{
    const auto* Ch=Player().Body.Get();
    if(!Ch||SharedRound)return -1;
    const auto Eye=Ch->FieldEye();
    const bool AtStore=SouthCurtain.Curtain.IsValid()&&FVector::DistSquared(Eye,SouthCurtain.Origin)<FMath::Square(450.);
    const bool AtLab=R().MapId==Fog::Lab&&LabDoors[0]&&R().LabTravel<1.f&&
        FVector::DistSquared(Eye,LabDoors[0]->GetActorLocation())<FMath::Square(550.);
    if(!AtStore&&!AtLab)return -1;
    FHitResult Hit;
    if(!GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Ch->AimHeading().Vector()*185.,ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(GateSwitch),false,Ch)))return -1;
    if(AtLab&&(Hit.GetActor()==LabDoors[0]||Hit.GetActor()==LabDoors[1]))return 1;
    if(AtStore&&(Hit.GetComponent()==SouthCurtain.Curtain.Get()||
        SouthCurtain.Buttons.ContainsByPredicate([&](const auto& C){return C.Get()==Hit.GetComponent();})))return 0;
    return -1;
}

FString AFogRun::GateControlText(int Control)const
{
    if(Control)return R().bLabAdmit?TEXT("06 号门正在滑开"):TEXT("06 未核验   F   标记门禁台");
    if(SouthCurtain.Moving)return TEXT("F   停止卷闸");
    if(SouthCurtain.Gap>0.&&SouthCurtain.Gap<235.)
        return FString::Printf(TEXT("F   继续%s   ·   净高 %d cm"),SouthCurtain.Rising?TEXT("升闸"):TEXT("降闸"),FMath::FloorToInt32(SouthCurtain.Gap));
    return SouthCurtain.Rising?TEXT("F   升闸"):TEXT("F   降闸");
}

void AFogRun::GateControlKey(int Control)
{
    if(Control)
    {
        if(!R().bLabAdmit){Track(0,Fog::AccessDesk,true);Notify(0,TEXT("先搜索 06 门禁台"));}
        return;
    }
    SouthCurtain.Moving=!SouthCurtain.Moving;
    if(!SouthCurtain.Moving)Notify(0,GateControlText(0));
    Player().Body->Cue(TEXT("button"),.17f);
}

void AFogRun::TickStore(float Dt)
{
    auto& Gate=SouthCurtain;
    if(!Gate.Moving||!Gate.Curtain.IsValid()||!Gate.Curtain->IsRegistered())return;
    const double Next=FMath::Clamp(Gate.Gap+(Gate.Rising?1.:-1.)*Dt*106.,0.,235.);
    if(!Gate.Rising)
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RollEdge),false,Gate.Curtain->GetOwner());
        const double Bottom=FMath::Max(1.,Next-2.);
        if(GetWorld()->OverlapBlockingTestByChannel(Gate.Origin+FVector(0,0,(Bottom+Gate.Gap)*.5+3.),
            FQuat::Identity,ECC_Pawn,FCollisionShape::MakeBox(FVector(89,7,(Gate.Gap-Bottom)*.5+3.)),Query))
        {
            Gate.Rising=true;
            Notify(0,TEXT("下方受阻，正在升闸"));
            return;
        }
    }
    Gate.Apply(Next);
    R().Districts.FindChecked(0).ParcelShutter=Next;
    if(Next==0.||Next==235.)
    {
        Gate.Moving=false;
        Gate.Rising=Next==0.;
    }
}
