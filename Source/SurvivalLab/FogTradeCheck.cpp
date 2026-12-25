#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "FogRoom.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

#if !UE_BUILD_SHIPPING
void FogTradeCheck(ARidgeController& PC)
{
    auto* V=PC.Voyage();
    auto* Run=PC.Fog();
    auto* Ch=PC.Runner();
    auto& S=V->Round;
    const int Phase=PC.Stage;
    const auto Wait=PC.Elapsed;
    auto Advance=[&](){PC.Advance();};
    auto Tap=[&](){PC.Inject(EKeys::F,true);PC.Inject(EKeys::F,false);};
    auto Guard=[&](bool Ok,const FString& Msg)
    {
        PC.Require(Ok,Msg);
        if(!Ok)PC.EndBench();
        return Ok;
    };
    auto Shot=[&](const TCHAR* Stem)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))PC.TakeFrame(Stem);
    };
    const bool Empty=FParse::Param(FCommandLine::Get(),TEXT("NoTradeBag"));
    const bool Watch=FParse::Param(FCommandLine::Get(),TEXT("Timepiece"));
    const auto O=FVector(Watch?9430:8520,-2600,0);
    if(!PC.InFog())
    {
        if(PC.bStartDepot||Wait<.72f||Phase)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank118"))&&PC.Page==EFogPage::Depot&&V->Slot<0&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
            TEXT("isolated East Street check")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=0;
        if(!Empty)
        {
            const int Pack=FogStore::Kind(FogStore::Pack,2);
            V->Ledger.Equipment[Pack-FogStore::Gear]=1;
            V->Selected.Rank[FogStore::Pack]=2;
            if(!Guard(V->FitReady(),TEXT("real pack from clean locker")))return;
        }
        Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    auto& W=Run->Player();
    const int Index=Watch?3:2;
    auto& Door=Run->ShopDoors[Index];
    const int Id=Fog::FirstDrop+FogRoom::Stocked(0)-(Watch?2:4);
    auto Aim=[&](FVector Target){PC.SetControlRotation((O+Target-Ch->FieldEye()).Rotation());};
    auto Place=[&](FVector Feet,FVector Target)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(O+Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        Ch->SetActorRotation(FRotator(0,(Target-Feet).Rotation().Yaw,0));
        Aim(Target);
    };
    auto Clear=[&](FVector From,FVector To)
    {
        const auto Shape=FCollisionShape::MakeCapsule(Ch->GetCapsuleComponent()->GetScaledCapsuleRadius(),90.);
        const auto B=O+FVector(0,0,92);
        FHitResult Hit;
        const bool Free=!PC.GetWorld()->SweepSingleByChannel(Hit,B+From,B+To,FQuat::Identity,ECC_Pawn,Shape,
            FCollisionQueryParams(SCENE_QUERY_STAT(TradeAisle),false,Ch));
        if(!Free)UE_LOG(LogTemp,Display,TEXT("SHOP_AISLE %s %s at %s"),*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),*(Hit.ImpactPoint-O).ToString());
        return Free;
    };
    auto Stock=[&](int N){return Run->Node(N)->Inserts[0]->Bounds.Origin-O;};
    const FVector Street(270,476,0),Entry(270,174,0),Corner(270,-162,0),Shelf(-133,-162,0);
    if(!Phase)
    {
        if(Wait<.65f)return;
        if(!Guard(S.bPractice&&!S.bEnded&&PC.Page==EFogPage::Field&&FogRoom::CheckMap(*Run)&&
            Door.Leaves.Num()==1,TEXT("real shop, panel and live stock on street")))return;
        for(auto& Peer:S.Runners)if(Peer.Id&&Peer.Pilot.IsValid())
        {
            Peer.Pilot->StopRace();Peer.Pilot->SetActorTickEnabled(false);Peer.NextPlan=1.e5f;
        }
        for(int N=Id;N<=Id+1;++N)
        {
            const auto* B=S.Cache(N);
            if(!Guard(B&&B->RoomSlot>=0&&FString(FogRoom::Source(B->RoomSlot))==(Watch?TEXT("钟表修理"):TEXT("东街五金"))&&
                Run->Node(N)&&Run->Node(N)->Inserts.Num()==1&&Run->Node(N)->Inserts[0]->IsVisible()&&
                Stock(N).Equals(N==Id?FVector(-263,310,94):FVector(-133,-248,105),32.),
                TEXT("visible goods match shop and physical shelf")))return;
        }
        if(!Guard(!Clear(Street,Entry)&&!Clear({-263,475,0},{-263,220,0}),TEXT("closed shop and glass stop entry")))return;
        Place({-148,803,0},{25,350,171});Advance();return;
    }
    if(Wait<.35f)return;
    if(Phase==1)
    {
        Shot(TEXT("01-street"));Advance();return;
    }
    if(Phase==2)
    {
        Place({-263,432,0},Stock(Id));Advance();return;
    }
    if(Phase==3){Aim(Stock(Id));Advance();return;}
    if(Phase==4)
    {
        FHitResult Hit;
        if(!Guard(PC.GetWorld()->LineTraceSingleByChannel(Hit,Ch->FieldEye(),O+Stock(Id),ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(TradeGlass),false,Ch))&&
            FMath::IsNearlyEqual(Hit.ImpactPoint.Y-O.Y,387.5,2.)&&Run->Near(W)!=Id,TEXT("glass intercepts a close-range pickup ray")))return;
        V->SampleCount=W.Layout.Num();Tap();Shot(TEXT("02-glass"));Advance();return;
    }
    if(Phase==5)
    {
        if(!Guard(PC.Page==EFogPage::Field&&W.Layout.Num()==V->SampleCount&&Run->Node(Id)->Inserts[0]->IsVisible(),
            TEXT("F through glass leaves display in place")))return;
        Place(Street,{300,353,131});Advance();return;
    }
    if(Phase==6)
    {
        if(!Guard(Run->FacingShopDoor()==Index&&Door.Fraction==0.,TEXT("street targets only its own leaf")))return;
        Tap();Advance();return;
    }
    if(Phase==7)
    {
        if(Wait<1.3f)return;
        if(!Guard(!Door.Moving&&Door.Fraction>=.999&&Run->ShopDoors[Watch?2:3].Fraction==0.,
            FString::Printf(TEXT("F opens one entrance only fraction=%.3f"),Door.Fraction)))return;
        const FVector Route[]={Street,Entry,Corner,Shelf};
        for(int N=1;N<4;++N)
            if(!Guard(Clear(Route[N-1],Route[N])&&Clear(Route[N],Route[N-1]),FString::Printf(TEXT("two-way aisle %d"),N)))return;
        const FVector Side[]={Entry,{142,174,0},{127,207,0},{-263,207,0}};
        for(int N=1;N<4;++N)
            if(!Guard(Clear(Side[N-1],Side[N])&&Clear(Side[N],Side[N-1]),TEXT("two-way path around leaf to display")))return;
        Shot(TEXT("03-door"));Advance();return;
    }
    if(Phase==8){Place({177,174,0},{-92,-25,130});Advance();return;}
    if(Phase==9){Shot(TEXT("04-counter"));Advance();return;}
    if(Phase==10){Place({-137,211,0},{-142,-56,139});Advance();return;}
    if(Phase==11){Shot(TEXT("05-bench"));Advance();return;}
    if(Phase==12){Place({231,-170,0},{-119,-316,125});Advance();return;}
    if(Phase==13){Shot(TEXT("06-back"));Advance();return;}
    if(Phase==14){Place(Shelf,Stock(Id+1));Advance();return;}
    if(Phase==15){Aim(Stock(Id+1));Advance();return;}
    if(Phase==16)
    {
        if(!Guard(!PC.GetWorld()->LineTraceTestByChannel(Ch->FieldEye(),O+Stock(Id+1),ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(TradeReach),false,Ch)),TEXT("cargo yard clears line to upper surface")))return;
        if(!Guard(Run->Near(W)==Id+1&&Run->Prompt().Contains(TEXT("拾取")),TEXT("rear goods reachable from store room")))return;
        Shot(TEXT("07-pickup"));Advance();return;
    }
    if(Phase==17){Tap();Advance();return;}
    if(Phase==18)
    {
        if(Empty)
        {
            if(Guard(!W.bHasPack&&W.Layout.Num()==V->SampleCount&&Run->Node(Id+1)->Inserts.Num()==1&&
                Run->Node(Id+1)->Inserts[0]->IsVisible(),TEXT("without a bag F leaves rear goods on the shelf")))PC.EndBench();
            return;
        }
        if(!Guard(W.bHasPack&&W.Layout.Num()==V->SampleCount+1&&PC.Page==EFogPage::Field&&
            (!Run->Node(Id+1)->Inserts.Num()||!Run->Node(Id+1)->Inserts[0]->IsVisible())&&
            Run->Node(Id)->Inserts[0]->IsVisible(),TEXT("one F takes rear stock only")))return;
        Place(Entry,{270,515,127});Advance();return;
    }
    if(Phase==19){Shot(TEXT("08-return"));Advance();return;}
    if(Guard(Clear(Entry,Street)&&S.Districts.FindChecked(0).ShopTravel[Index]>.999,
        TEXT("clear return to street with persistent opening")))PC.EndBench();
}
#endif
