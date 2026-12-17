#include "FogCabin.h"
#include "FogRecord.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "Components/BoxComponent.h"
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
    Wheels.Reset();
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
    if(!Platform||!Wheel||!Dress){Tell(TEXT("维护甲板资源不完整"));return false;}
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
            auto Face=J.Facing.Rotation();
            if(V->Ledger.Cabin.Cards&(1<<I))Face.Roll=165;
            Wheels.Add(Put(Wheel,J.Point,Face));
        }
    }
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
        if(K==EKeys::Enter)LeaveDeck();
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

void AFogCabin::DeckStep(float Dt)
{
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
    auto Face=ServiceDeck::Jobs[Id].Facing.Rotation();
    Face.Roll=525.f*FMath::SmoothStep(0.f,1.f,Stroke);
    Wheels[Id]->SetRelativeRotation(Face);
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
        Box(A+20,B+170,346,48,TEXT("Esc    留在甲板"),EKeys::Escape);
        return;
    }
    const float A=43,B=Height-126;
    Panel(A,B,297,81,Opacity(Carbon,.85f));
    Panel(A,B,3,81,Brass);
    Type(TEXT("维护甲板"),A+17,B+22,141,18,Ivory,Heavy);
    Type(TEXT("Esc   回舱"),A+183,B+22,99,14,Paper,Heavy,1);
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
