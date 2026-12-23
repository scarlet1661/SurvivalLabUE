#include "FogReach.h"
#include "FogCabin.h"
#include "FogVisit.h"
#include "FogCamp.h"
#include "FogRecord.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace FogReach
{
    const FVector Flats(0,21800,840);
    struct FBoundsRow { FVector Pos,Half; float Yaw; };
    const FBoundsRow Walls[]={
#include "FogReachLayout.inl"
    };

    void Move(ARidgeController& PC,FVector To,float Yaw)
    {
        auto* Ch=PC.Runner();
        auto* Motion=Ch->GetCharacterMovement();
        Motion->StopMovementImmediately();
        Ch->SetActorLocationAndRotation(To+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2),
            FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        Motion->SetMovementMode(MOVE_Walking);
        PC.SetControlRotation(FRotator(-5,Yaw,0));
        Ch->ResetCamera();
    }

    void Menu(ARidgeController& PC,bool Open)
    {
        PC.SetMenu(Open);
        if(Open)PC.Runner()->GetCharacterMovement()->StopMovementImmediately();
        else PC.SetCapture(true);
    }
}

bool FFogReach::Build(AActor& Anchor,FVector Offset)
{
    if(Active())return false;
    auto Place=[&](const TCHAR* Label,FVector Point)
    {
        const FString Ref=FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),Label,Label);
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Ref);
        if(!Mesh)return false;
        auto* Piece=NewObject<UStaticMeshComponent>(&Anchor);
        Piece->SetStaticMesh(Mesh);
        Piece->SetupAttachment(Anchor.GetRootComponent());
        Piece->SetRelativeLocation(Offset+Point);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        Piece->RegisterComponent();
        Parts.Add(Piece);
        return true;
    };
    if(!Place(TEXT("Reaches"),FVector::ZeroVector)||
       !Place(TEXT("CabinTank06"),{3552,-2655,32})||
       !Place(TEXT("ReachPump"),{2560,-1200,0})||!Place(TEXT("ReachPump"),{4200,-1200,0}))
    {Clear();return false;}
    for(const auto& Wall:FogReach::Walls)
    {
        const bool Shared=Anchor.GetNetMode()!=NM_Standalone;
        auto* Hit=NewObject<UBoxComponent>(&Anchor,Shared?FName(TEXT("FlatsWall"),Parts.Num()+1):NAME_None);
        if(Shared)Hit->SetNetAddressable();
        Hit->SetMobility(Anchor.GetRootComponent()->Mobility);
        Hit->SetupAttachment(Anchor.GetRootComponent());
        Hit->InitBoxExtent(Wall.Half);
        Hit->SetCollisionProfileName(TEXT("BlockAll"));
        Hit->SetGenerateOverlapEvents(false);
        Hit->SetCanEverAffectNavigation(false);
        Hit->SetRelativeLocationAndRotation(Offset+Wall.Pos,FRotator(0,Wall.Yaw,0));
        Hit->RegisterComponent();
        Parts.Add(Hit);
    }
    return true;
}

FVector FFogReach::Local(const AFogCabin& Cabin)const
{
    return Cabin.PC->Runner()->FootPoint()-Cabin.GetActorLocation()-FogReach::Flats;
}

int FFogReach::Here(const AFogCabin& Cabin)const
{
    return FogReach::Locate(Local(Cabin));
}

FVector FFogReach::CenterWorld(const AFogCabin& Cabin,int Id)const
{
    return Cabin.GetActorLocation()+FogReach::Flats+FogReach::Center(Id);
}

void FFogReach::Visit(AFogCabin& Cabin)
{
    auto& PC=*Cabin.PC;
    auto* V=PC.Voyage();
    if(!V||V->Suspended()||!Cabin.Inside()||Cabin.DeckShift>=0||!Cabin.Shore.Active()||Active())
    {Cabin.Tell(TEXT("请先结束暂存行动"));return;}
    if(!Build(Cabin,FogReach::Flats)){Cabin.Tell(TEXT("荒地场景未能加载"));return;}
    Cabin.Show(ECabinPage::Room);
    Cabin.HallFocus=Cabin.CounterFocus=Cabin.CloseLook=0;
    bValid=Book.Read(FogReach::Area(*V));
    const int Id=bValid?Book.Mine(FogReach::Member(PC)):INDEX_NONE;
    const auto& Camp=V->Ledger.Camp;
    const bool Home=Id>=0&&Camp.Home(FogReach::Member(PC),Id);
    if(Home&&!Site.Build(Cabin,FogReach::Flats+FogReach::Center(Id),Camp.Built))
    {Clear();Cabin.Tell(TEXT("营地设施未能载入，原物资仍保留"));return;}
    const FVector To=Id<0?Cabin.GetActorLocation()+FogReach::Flats:CenterWorld(Cabin,Id)-FVector(480,0,0);
    FogReach::Move(PC,To,Id<0?-13:0);
    Cabin.Tell(Id<0?FString(TEXT("沿公路看旧站，绕过高坎去干河床")):FString(TEXT("回到地块   "))+FogReach::Name(Id));
}

void FFogReach::Clear()
{
    for(auto& Part:Parts)if(Part.IsValid())Part->DestroyComponent();
    Parts.Reset();
    Site.Clear();
    Page=Rev=INDEX_NONE;Column=Row=0;Manifest.Reset();
    Book={};bValid=bMap=false;Poll=0;Selected=INDEX_NONE;
}

void FFogReach::Leave(AFogCabin& Cabin)
{
    Clear();
    FogReach::Move(*Cabin.PC,Cabin.GetActorLocation()+FVector(188,0,0),180);
    Cabin.Show(ECabinPage::Room);
    Cabin.Tell(TEXT("已返回泊灯号"));
}

void FFogReach::Step(AFogCabin& Cabin)
{
    const double Now=Cabin.GetWorld()->GetTimeSeconds();
    if(Now>Cabin.MessageUntil)Cabin.Hint.Reset();
    if(Now>Poll)
    {
        Poll=Now+2.;
        if(auto* V=Cabin.PC->Voyage())bValid=Book.Read(FogReach::Area(*V));
    }
    if(Local(Cabin).Z< -100.){Leave(Cabin);return;}
    if(Page>=0&&Nearby(Cabin)!=Place())
    {
        OpenCamp(Cabin,INDEX_NONE);
        Cabin.Tell(TEXT("已离开操作范围，请重新靠近"));
    }
    if(Site.Active())
    {
        const auto& C=Cabin.PC->Voyage()->Ledger.Camp;
        FFogCamp Preview;
        Preview.Built=C.Built;Preview.LastRelay=C.LastRelay;Preview.Power=C.Power;Preview.Pending=C.Pending;
        Preview.Receive(FDateTime::UtcNow().ToUnixTimestamp());
        Site.Step(Cabin.GetWorld()->GetDeltaSeconds(),Place()==Chest,Preview.Power>0);
    }
}

bool FFogReach::Key(AFogCabin& Cabin,FKey K)
{
    using namespace FogReach;
    auto& PC=*Cabin.PC;
    auto* V=PC.Voyage();
    if(!V)return true;
    if(Page>=0)return CampKey(Cabin,K);
    if(auto* Call=UFogVisit::Get(Cabin.GetWorld());Call&&Call->OfferKey(Cabin,K))return true;
    const int At=Here(Cabin);
    const auto Owner=Member(PC);
    const int Mine=Book.Mine(Owner);
    if(bMap)
    {
        if(K==EKeys::LeftMouseButton)
        {
            if(auto* H=Cast<ARidgeHUD>(PC.GetHUD());H&&PC.PointerDownAt.X>=0)
                H->DispatchClick(PC.PointerDownAt.X,PC.PointerDownAt.Y);
            return true;
        }
        if(K==EKeys::G||K==EKeys::F6){Leave(Cabin);return true;}
        if(K==EKeys::Enter&&Selected>=0)
        {
            if(!bValid||!Owner.IsValid()||V->Suspended()||V->bWriteBlocked||Selected!=At||
               !PC.Runner()->GetCharacterMovement()->IsMovingOnGround())
                Cabin.Tell(TEXT("条件已改变，站稳后重新查看地界"));
            else if(Book.Reserve(Area(*V),At,Owner))
            {
                Cabin.Tell(FString(TEXT("地契已登记    "))+Name(At));
                PC.Runner()->Cue(TEXT("seal"),.3f);
            }
            else
            {
                bValid=Book.Read(Area(*V));
                Cabin.Tell(!bValid||Book.Free(At)?TEXT("登记未确认，请重新查看地契"):TEXT("地块已被登记或相邻，请另选"));
            }
        }
        else if(K!=EKeys::Escape&&K!=EKeys::M&&K!=EKeys::RightMouseButton)return true;
        Selected=INDEX_NONE;bMap=false;Menu(PC,false);
        return true;
    }
    if(K==EKeys::G||K==EKeys::F6){Leave(Cabin);return true;}
    if(K==EKeys::F||K==EKeys::M||K==EKeys::Escape)
    {
        bValid=Book.Read(Area(*V));
        const int Place=Nearby(Cabin);
        if(K==EKeys::F&&Place>=0)
        {OpenCamp(Cabin,Place);return true;}
        Selected=K==EKeys::F&&bValid&&Owner.IsValid()&&Mine<0&&Book.Free(At)&&
            !V->bWriteBlocked&&!V->Suspended()?At:INDEX_NONE;
        bMap=true;Menu(PC,true);
    }
    else if(K==EKeys::LeftMouseButton)PC.SetCapture(true);
    else if(K==EKeys::L)PC.SetCapture(!PC.bCaptured);
    return true;
}
