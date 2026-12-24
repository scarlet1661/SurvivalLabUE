#include "FogCabin.h"
#include "FogRecord.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

// A separate non-combat map inside the same persistent level. Inactive
// geometry is removed, not a second copy of the player's raid inventory.
namespace ServiceDeck
{
    struct FStation { FVector Point,Facing,Origin,Half;const TCHAR* Action; };
    static const FStation Jobs[]={
        {{-492,-361,107},{0,1,0},{-457,-416,94},{119,61,94},TEXT("打开排水阀")},
        {{787,-131,107},{-1,0,0},{842,-96,94},{61,119,94},TEXT("引水开泵")},
        {{393,383,107},{0,-1,0},{358,438,94},{119,61,94},TEXT("切换回流")},
        {{-921,532,91},{0,-1,0},{-921,582,110},{72,45,110},TEXT("返回舱内")}
    };
    static const FVector Offset(0,-1000,525);
    inline constexpr float Duration=1.65f;
    inline constexpr int Pay=190;
}

void AFogCabin::ClearDeck()
{
    WheelAudio(false);
    for(int I=DeckParts.Num()-1;I>=0;--I)
        if(IsValid(DeckParts[I]))DeckParts[I]->DestroyComponent();
    DeckParts.Reset();
    for(auto& Lamp:DeckLamps)if(IsValid(Lamp))Lamp->DestroyComponent();
    DeckLamps.Reset();
    Wheels.Reset();Needles.Reset();Witness.Reset();
    Valve=INDEX_NONE;Stroke=0.f;
    DeckShift=INDEX_NONE;
}

bool AFogCabin::BeginShift()
{
    auto* V=PC->Voyage();
    if(!V||!bAboard||DeckShift!=INDEX_NONE||V->bWriteBlocked||V->Suspended())
    {Tell(TEXT("当前不能接班"));return false;}
    auto* Platform=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_ServiceDeck06.SM_ServiceDeck06"));
    auto* Wheel=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_ServiceValve06.SM_ServiceValve06"));
    auto* Dress=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_WatchDeck06.SM_WatchDeck06"));
    auto* Needle=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_ServiceNeedle06.SM_ServiceNeedle06"));
    auto* Signal=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Ridge/Field/SM_ServiceWitness06.SM_ServiceWitness06"));
    if(!Platform||!Wheel||!Dress||!Needle||!Signal){Tell(TEXT("维护甲板资源不完整"));return false;}
    auto Put=[&](UStaticMesh* Model,FVector P,FRotator R)
    {
        auto* Part=NewObject<UStaticMeshComponent>(this);
        Part->SetupAttachment(GetRootComponent());
        Part->SetStaticMesh(Model);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetRelativeLocationAndRotation(P+ServiceDeck::Offset,R);
        Part->RegisterComponent();DeckParts.Add(Part);
        return Part;
    };
    auto Limit=[&](FVector P,FVector H)
    {
        auto* Part=NewObject<UBoxComponent>(this);
        Part->SetupAttachment(GetRootComponent());
        Part->SetRelativeLocation(P+ServiceDeck::Offset);
        Part->InitBoxExtent(H);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionProfileName(TEXT("BlockAll"));
        Part->RegisterComponent();DeckParts.Add(Part);
    };
    Put(Platform,FVector::ZeroVector,FRotator::ZeroRotator);
    Put(Dress,FVector::ZeroVector,FRotator::ZeroRotator);
#if WITH_EDITOR
    FinishEntrySurface(Platform,TEXT("DeckCoat"));
#endif
    // Bitts and the short lines running from them to the rail.
    Limit({-849,-562,27.5},{73,28,27.5});
    Limit({1082,262,27.5},{28,72,27.5});
    Limit({-783,-609,13.5},{15,22,13.5});
    Limit({1123,331,14},{15,12,14});
    // The three weather covers sit directly on the original 188 cm housings.
    Limit({-455,-458,196},{108,10,8});
    Limit({884,-94,196},{10,108,8});
    Limit({356,480,196},{108,10,8});
    Limit({0,0,-18},{1150,640,18});
    Limit({0,603,220},{1158,41,220});
    Limit({0,-637,80},{1158,8,80});
    for(int X:{-1146,1146})Limit({double(X),0,80},{8,637,80});
    Limit({-255,551,45},{149,48,45});
    Limit({127,-548,18},{601,22,18});
    Limit({1014,-316,18},{29,238,18});
    for(int I=0;I<4;++I)
    {
        const auto& J=ServiceDeck::Jobs[I];
        Limit(J.Origin,J.Half);
        if(I<3)
        {
            const auto Face=J.Facing.Rotation();
            const auto Left=FVector::CrossProduct(FVector::UpVector,J.Facing);
            Wheels.Add(Put(Wheel,J.Point,Face));
            for(double U:{1.,70.})
            {
                auto* Hand=Put(Needle,J.Point+(U-35.)*Left-J.Facing*21.55+FVector(0,0,42),Face);
                Hand->SetCastShadow(false);
                Needles.Add(Hand);
            }
            auto* Green=Put(Signal,J.Point-124.*Left-J.Facing*7.69-FVector(0,0,23),Face);
            Green->SetCastShadow(false);
            Witness.Add(Green);
            const bool Done=(V->Ledger.Cabin.Cards&(1<<I))!=0;
            ShowValve(I,Done?1.f:0.f,Done);
        }
    }
    // Match the brass-shaded lights and the four caged lamps in
    // Tools/Cabin/service_deck.py. Lights live only for this shift.
    auto Fit=[this](FVector At,FVector Aim,bool Pump,bool Shadows)
    {
        auto* Lamp=NewObject<USpotLightComponent>(this,NAME_None,RF_Transient);
        Lamp->SetupAttachment(GetRootComponent());
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetRelativeLocationAndRotation(ServiceDeck::Offset+At,Aim.Rotation());
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetIntensity(0.f);
        Lamp->SetVisibility(false);
        Lamp->SetCastShadows(Shadows);
        Lamp->SetSourceRadius(Pump?3.f:6.f);
        Lamp->SetSourceLength(Pump?8.f:32.f);
        Lamp->SetSpecularScale(Pump?.57f:.79f);
        Lamp->SetInnerConeAngle(Pump?43.f:34.f);
        Lamp->SetOuterConeAngle(Pump?77.f:66.f);
        Lamp->SetAttenuationRadius(Pump?246.f:507.f);
        Lamp->SetLightColor(Pump?FLinearColor(1.f,.689f,.373f):FLinearColor(.68f,.866f,1.f));
        Lamp->RegisterComponent();
        DeckLamps.Add(Lamp);
    };
    for(int I=0;I<3;++I)
    {
        const auto& J=ServiceDeck::Jobs[I];
        Fit(J.Point-J.Facing*9.+FVector(0.,0.,54.),J.Facing*.05-FVector::UpVector,true,true);
    }
    for(int I=0;I<3;++I)
    {
        const auto& J=ServiceDeck::Jobs[I];
        const auto Left=FVector::CrossProduct(FVector::UpVector,J.Facing);
        Fit(J.Point-103.*Left+J.Facing*1.5+FVector(0,0,47.),-J.Facing*.44-FVector::UpVector,true,false);
    }
    for(double X:{-920.,-150.,560.,1030.})
        Fit({X,519.,224.},{0.,-.22,-1.},false,X==-920.);
    LightDeck();
    auto* Ch=PC->Runner();
    Ch->GetCharacterMovement()->StopMovementImmediately();
    Ch->SetActorLocationAndRotation(GetActorLocation()+ServiceDeck::Offset+FVector(-907,377,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+1),
        FRotator(0,-32,0),false,nullptr,ETeleportType::TeleportPhysics);
    Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    PC->SetControlRotation(FRotator(-8,-32,0));
    Ch->ResetCamera();
    DeckShift=V->Ledger.Cabin.Shifts;
    Show(ECabinPage::Room);
    Tell(TEXT("检查三处阀门    /    F  操作"));
    return true;
}

int AFogCabin::ValveTarget()const
{
    if(DeckShift<0)return INDEX_NONE;
    const auto Feet=PC->Runner()->FootPoint()-GetActorLocation()-ServiceDeck::Offset;
    const auto Face=PC->GetControlRotation().Vector();
    for(int I=0;I<4;++I)
    {
        const auto& J=ServiceDeck::Jobs[I];
        const auto D=Feet-J.Point;
        if(D.SizeSquared2D()>FMath::Square(161.)||D.Dot(J.Facing)<7.)continue;
        if((FVector(0,0,-157)-D).GetSafeNormal().Dot(Face)>.77)return I;
    }
    return INDEX_NONE;
}

bool AFogCabin::SettleShift()
{
    auto* V=PC?PC->Voyage():nullptr;
    if(!V||V->Suspended()||DeckShift<0||V->Ledger.Cabin.Shifts!=DeckShift||
        V->Ledger.Cabin.Cards!=7||V->Ledger.Credits>1000000000-ServiceDeck::Pay)return false;
    auto Next=V->Ledger;
    Next.Cabin.Cards=0;
    ++Next.Cabin.Shifts;
    Next.Credits+=ServiceDeck::Pay;
    return V->Commit(MoveTemp(Next));
}

void AFogCabin::LeaveDeck()
{
    if(DeckShift<0)return;
    auto* V=PC->Voyage();
    const bool Ready=V->Ledger.Cabin.Cards==7;
    if(Ready&&!SettleShift()){Tell(TEXT("结算未保存，请重试"));return;}
    ClearDeck();
    auto* Ch=PC->Runner();
    Ch->GetCharacterMovement()->StopMovementImmediately();
    Ch->SetActorLocationAndRotation(GetActorLocation()+FVector(188,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+1),
        FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
    Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    PC->SetControlRotation(FRotator(-4,180,0));
    Ch->ResetCamera();
    Show(ECabinPage::Room);
    Tell(Ready?FString::Printf(TEXT("维护完成     + %d CR"),ServiceDeck::Pay):FString(TEXT("维护进度已保留")));
    Ch->Cue(Ready?TEXT("seal"):TEXT("button"),.3f);
}

bool AFogCabin::DeckKey(FKey K)
{
    if(Panel==ECabinPage::Maintenance)
    {
        if(K==EKeys::Enter||K==EKeys::F4)
        {
            LeaveDeck();
            if(K==EKeys::F4&&DeckShift<0)
            {
                const FString Summary=Hint;
                Go({});
                PC->Voyage()->Report=Summary;
            }
        }
        if(K==EKeys::G||K==EKeys::Escape||K==EKeys::RightMouseButton)Show(ECabinPage::Room);
        return true;
    }
    if(K==EKeys::Escape||K==EKeys::F6)Show(ECabinPage::Maintenance);
    else if(K==EKeys::F&&Valve==INDEX_NONE)
    {
        const int I=ValveTarget();
        if(I==3){LeaveDeck();return true;}
        if(I<0)return true;
        if(PC->Voyage()->Ledger.Cabin.Cards&(1<<I)){Tell(TEXT("已检查"));return true;}
        Valve=I;Stroke=0.f;
        WheelAudio(true);
    }
    else if(K==EKeys::LeftMouseButton)PC->SetCapture(true);
    else if(K==EKeys::L)PC->SetCapture(!PC->bCaptured);
    return true;
}

void AFogCabin::LightDeck()
{
    const float Dark=1.f-FMath::SmoothStep(.04f,.77f,Daylight);
    for(int I=0;I<DeckLamps.Num();++I)
    {
        auto* Lamp=DeckLamps[I].Get();
        const float Cd=(I<3?1.84f:I<6?.49f:19.f)*Dark;
        if(!FMath::IsNearlyEqual(Lamp->Intensity,Cd))Lamp->SetIntensity(Cd);
        if(Lamp->IsVisible()!=(Cd>.001f))Lamp->SetVisibility(Cd>.001f);
    }
}

void AFogCabin::ShowValve(int32 Id,float Phase,bool Checked)
{
    auto Face=ServiceDeck::Jobs[Id].Facing.Rotation();
    Face.Roll=525.f*FMath::SmoothStep(0.f,1.f,Phase);
    Wheels[Id]->SetRelativeRotation(Face);
    // Pressure on either side of the valve. Drain unloads both lines;
    // prime raises the downstream pressure; return equalises the circuit.
    static constexpr float AtRest[][2]={{-41,14},{69,36},{-48,66}};
    static constexpr float Open[][2]={{87,105},{-19,-49},{2,7}};
    for(int K=0;K<2;++K)
    {
        const float Travel=FMath::SmoothStep(.08f+.12f*K,.82f+.18f*K,Phase);
        Face.Roll=FMath::Lerp(AtRest[Id][K],Open[Id][K],Travel);
        Needles[Id*2+K]->SetRelativeRotation(Face);
    }
    // Do not light the witness if the player backs away or a save failed.
    Witness[Id]->SetVisibility(Checked);
}

void AFogCabin::DeckStep(float Dt)
{
    LightDeck();
    if(Valve==INDEX_NONE)return;
    const int Id=Valve;
    auto* V=PC->Voyage();
    const bool Here=ValveTarget()==Id&&Panel==ECabinPage::Room&&DeckShift==V->Ledger.Cabin.Shifts;
    Stroke=Here?FMath::Min(1.f,Stroke+Dt/ServiceDeck::Duration):0.f;
    if(Stroke>=1.f)
    {
        auto Next=V->Ledger;
        Next.Cabin.Cards|=1<<Id;
        if(!V->Commit(MoveTemp(Next))){Tell(V->Report);Stroke=0.f;}
        else
        {
            PlayFitting(TEXT("wheelstop"),.32f);
            Tell(V->Ledger.Cabin.Cards==7?TEXT("检查完毕    /    返回 06 舱领款"):TEXT("已检查"));
        }
    }
    ShowValve(Id,Stroke,(V->Ledger.Cabin.Cards&(1<<Id))!=0);
    if(!Here||Stroke>=1.f){WheelAudio(false);Valve=INDEX_NONE;Stroke=0.f;}
}

void ARidgeHUD::DeckUI(AFogCabin* Space)
{
    using namespace FogStyle;
    const int Cards=Space->PC->Voyage()->Ledger.Cabin.Cards;
    const int At=Space->ValveTarget();
    if(Space->Panel==ECabinPage::Maintenance)
    {
        const float A=(Width-386)*.5f,B=(Height-239)*.5f;
        Plate(A,B,386,239,Carbon,15);
        Type(TEXT("维护甲板"),A+21,B+34,298,26,Ivory,Heavy);
        Type(Cards==7?FString::Printf(TEXT("巡检完成    /    + %d CR"),ServiceDeck::Pay):FString(TEXT("已完成的检查将保留")),A+21,B+81,342,17,Moss,Heavy);
        Box(A+20,B+113,346,48,Cards==7?TEXT("Enter    结算并回舱"):TEXT("Enter    先回舱"),EKeys::Enter,true);
        Box(A+20,B+170,169,48,TEXT("F4  回行动台"),EKeys::F4);
        Box(A+197,B+170,169,48,TEXT("Esc  留在甲板"),EKeys::Escape);
        return;
    }
    const float A=43,B=Height-126;
    Panel(A,B,297,81,Opacity(Carbon,.85f));
    Panel(A,B,3,81,Brass);
    Type(TEXT("维护甲板"),A+17,B+22,141,18,Ivory,Heavy);
    Type(TEXT("Esc   回舱选项"),A+183,B+22,99,14,Paper,Heavy,1);
    const TCHAR* Names[]={TEXT("01  排水"),TEXT("02  水泵"),TEXT("03  回流")};
    for(int I=0;I<3;++I)
    {
        const float C=A+18+I*90;
        const bool Done=(Cards&(1<<I))!=0;
        Type(Names[I],C,B+52,80,15,Done?Moss:At==I?Warm:Paper,Heavy);
        Panel(C,B+69,75,2,Done?Moss:At==I?Warm:Rule);
    }
    if(At>=0)
    {
        const float D=Width*.5f-105,Bot=Height*.62f;
        Plate(D,Bot,210,46,Opacity(Carbon,.91f));
        KeyTag(D+14,Bot+23,25,TEXT("F"),true);
        Type(Cards&(1<<At)?TEXT("已检查"):At==3&&Cards==7?TEXT("结算并回舱"):ServiceDeck::Jobs[At].Action,D+52,Bot+23,150,18,Ivory,Heavy);
        if(Space->Valve>=0)Meter(D,Bot+44,210,3,Space->Stroke,Warm);
    }
    Type(Space->Hint,Width*.5f-250,Height-83,500,16,Ivory,Heavy,.5f);
}
