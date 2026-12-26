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
void FogTigerWork(ARidgeController& PC)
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
    const int Site=FParse::Param(FCommandLine::Get(),TEXT("TigerShed"))?1:(FParse::Param(FCommandLine::Get(),TEXT("TigerLane"))?2:0);
    const int Id=Site==1?17:Site?28:2;
    const int Bay=Site==1?6:Site?7:4;
    const bool Carry=FParse::Param(FCommandLine::Get(),TEXT("TigerCarry"));
    static FVector Hauled;
    const FVector Staged=Site==1?FVector(6146,1432,0):Site?FVector(612,-1384,0):FVector(-1041,1465,0);
    if(!PC.InFog())
    {
        if(PC.bStartDepot||Wait<.6f||Phase)return;
        if(V->Phase==1)
        {
            if(!Guard(V->Suspended()&&V->Round.MapId==Fog::Tiger,TEXT("same street parked")))return;
            V->Phase=2;PC.ViewPage(EFogPage::Depot);PC.Hotkey(EKeys::Enter);return;
        }
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank120"))&&PC.Page==EFogPage::Depot&&V->Slot<0&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
            TEXT("isolated Tiger arrival")))return;
        auto Seed=V->Ledger;Seed.Cabin.Issued=Seed.Expeditions;
        if(!Guard(V->Commit(Seed),TEXT("fresh balance")))return;
        V->bPractice=false;V->Kit=1;V->Contract=-1;V->Module=-1;V->Level=0;V->MapId=Fog::Tiger;
        if(!Guard(V->Choose(FogStore::Pack,1),TEXT("equip a stored backpack before searching away from spawn")))return;
        const bool Night=FParse::Param(FCommandLine::Get(),TEXT("TigerNight"));
        const auto Shift=Night?EFogShift::Night:EFogShift::Day;
        for(int I=0;I<2&&V->Shift!=Shift;++I)V->CycleShift();
        if(!Guard(V->Shift==Shift&&FMath::IsNearlyEqual(V->CoastHour(),Night?22.f:9.f,.05f),
            FString::Printf(TEXT("departure clock %.2f"),V->CoastHour())))return;
        Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady||S.Runners.IsEmpty())return;
    auto& W=Run->Player();
    auto& Gate=Run->ShopDoors[Bay];
    const auto Here=Ch->FootPoint();
    auto Look=[&](FVector Aim){PC.SetControlRotation((Aim-Ch->FieldEye()).Rotation());};
    if(!Phase)
    {
        if(Wait<.65f)return;
        if(!Guard(S.MapId==Fog::Tiger&&S.Caches.Num()==35&&Run->Points.Num()==37&&
            S.Cache(Id)&&Run->Node(Id)->CaseWall.IsValid()&&Gate.Leaves.Num()==(Bay==6?1:2),TEXT("correct room, cases and paired leaves")))return;
        if(V->Phase==2||V->Phase==4)
        {
            if(!Guard(S.Cache(Id)->bSearched&&Gate.Fraction>=.999&&W.Cargo.Num()==V->SampleCount&&S.Cache(Id)->Contents.IsEmpty()&&
                S.Cache(Id)->bRelocated&&Run->Spot(Id).Equals(Carry?Hauled:Staged,1.)&&
                Run->Spot(Id).Equals(S.Cache(Id)->Position,1.),TEXT("return keeps door, number of supplies and physical position")))return;
            if(Carry&&V->Phase==2){V->Phase=3;PC.Advance(0);return;}
            PC.EndBench();return;
        }
        for(auto& P:S.Runners)if(P.Id&&P.Pilot.IsValid())
        {P.Pilot->StopRace();P.Pilot->SetActorTickEnabled(false);P.NextPlan=1.e5f;}
        if(!Guard(Run->ShopDoors[Site==1?6:7].Fraction<.001&&Run->ShopDoors[4].Fraction>.999&&Run->ShopDoors[5].Fraction>.999,
            TEXT("closed unloading and alley doors, open reception and sorting")))return;
        Ch->GetCharacterMovement()->StopMovementImmediately();
        const FVector Start=Site==1?FVector(5655,963,92):Site?FVector(-664,-430,92):FVector(-1800,-410,92);
        Ch->SetActorLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;Advance();return;
    }
    auto Reach=[&](double X,double Y)
    {
        const FVector Delta=FVector(X,Y,0)-Here;
        if(Wait>8||FMath::Abs(Here.Z)>4)
        {
            PC.Forward=0.;Guard(false,FString::Printf(TEXT("blocked at step %d xyz %s after %.2f"),Phase,*Here.ToString(),Wait));return;
        }
        if(Delta.Size2D()<16)
        {
            PC.Forward=0.;Advance();return;
        }
        PC.SetControlRotation({-5.,Delta.Rotation().Yaw,0.});
        PC.Forward=Wait<.42?0:FMath::Clamp(Delta.Size2D()/145.,.16,1.);
    };
    auto View=[&](FVector P,const TCHAR* Name)
    {
        Look(P);if(Wait<.66)return;
        Shot(Name);Advance();
    };
    if(Phase<=5)
    {
        if(!Site)
        {
            if(Phase==1)Reach(-1800,680);
            if(Phase==2)Reach(-810,699);
            if(Phase==3)
            {
                if(Wait>=.66&&!Guard(!PC.GetWorld()->LineTraceTestByChannel({-810,710,160},{-810,1480,160},ECC_Visibility,
                    FCollisionQueryParams(SCENE_QUERY_STAT(Station),false,Ch)),TEXT("counter sight reaches the sorting room")))return;
                View({-810,1110,165},TEXT("01-window"));
            }
            if(Phase==4)Reach(-1265,750);
            if(Phase==5)View({-1265,1120,184},TEXT("02-door"));
        }
        else if(Site==1)
        {
            if(Phase==1)View({5655,1280,172},TEXT("01-sorting"));
            if(Phase==2)Reach(5655,1390);
            if(Phase==3)View({5920,1300,123},TEXT("02-rack"));
            if(Phase==4)Reach(5850,1452);
            if(Phase==5)Reach(5947,1452);
        }
        else
        {
            if(Phase==1)Reach(52,-441);
            if(Phase==2)View({52,-750,172},TEXT("01-customs"));
            if(Phase==3)Reach(52,-605);
            if(Phase==4)PC.Advance(12);
        }
        return;
    }
    if(Phase==6){if(!Site)Reach(-1265,1250);else if(Site==2)Reach(52,-1360);else Advance();return;}
    if(Phase==7){if(!Site)Reach(-975,1274);else if(Site==2)Reach(335,-1360);else Advance();return;}
    if(Phase==8){if(!Site)Reach(-975,1331);else if(Site==2)Reach(555,-1360);else Advance();return;}
    if(Phase==9)
    {
        Look(Run->Spot(Id)+FVector(0,0,45));if(Wait<.62f)return;
        if(!Guard(Run->Near(W)==Id,FString::Printf(TEXT("indoor stock at %s target=%d near=%d"),*Here.ToString(),Id,Run->Near(W))))return;
        Shot(TEXT("03-cargo"));Advance();return;
    }
    if(Phase==10){if(Wait>.25f){Tap();Advance();}return;}
    if(Phase==11)
    {
        if(!S.Cache(Id)->bSearched&&Wait<12.f)return;
        if(!Guard(S.Cache(Id)->bSearched&&PC.Page==EFogPage::Transfer&&S.Cache(Id)->Contents.Num()+S.Cache(Id)->Extras.Num()>0,
            TEXT("completed ordinary search in open transfer page")))return;
        if(!Guard(PC.PackCaseForBench()&&S.Cache(Id)->Contents.IsEmpty(),TEXT("take the contents from the assigned case")))return;
        V->SampleCount=W.Cargo.Num();
        if(Carry){Hauled=Run->Spot(Id);PC.Advance(31);return;}
        {
            auto* P=Run->Node(Id);
            if(!Guard(P->MoveCase(*S.Cache(Id),Staged,P->GetActorQuat()),TEXT("stage empty shell and collision together before resume")))return;
        }
        PC.Advance(Site==1?20:Site?22:24);return;
    }
    if(Phase==31)
    {
        const auto* P=Run->Node(Id);
        Look(P->GetActorTransform().TransformPosition(FVector(-34,0,30)*(P->ShellHalf()/AFogPoint::CaseHalf())));
        if(Wait>.6f){PC.Inject(EKeys::V,true);Advance();}
        return;
    }
    if(Phase==32)
    {
        if(Wait<.55f)return;
        if(!Guard(Run->Hauling(),TEXT("hold V on the emptied indoor case")))return;
        PC.Inject(EKeys::S,true);Advance();return;
    }
    if(Phase==33)
    {
        if(Wait<1.6f&&FVector::Dist2D(Hauled,Run->Spot(Id))<35.)return;
        PC.Inject(EKeys::S,false);PC.Inject(EKeys::V,false);Advance();return;
    }
    if(Phase==34)
    {
        // Observe the release after the input frame has been consumed.
        const double Moved=FVector::Dist2D(Hauled,Run->Spot(Id));
        if(!Guard(!Run->Hauling()&&!Run->Node(Id)->bTowed&&S.Cache(Id)->ClaimedBy<0&&S.Cache(Id)->bRelocated&&Moved>20.,
            FString::Printf(TEXT("pulled empty case %d by %.1f cm"),Id,Moved)))return;
        Hauled=Run->Spot(Id);PC.Advance(Site==1?20:Site?22:24);return;
    }
    if(Phase==12)
    {
        auto* Panel=Gate.Leaves[0].Panel.Get();Look(Panel->GetComponentLocation());
        if(Wait<.62)return;
        if(!Guard(Run->FacingShopDoor()==Bay&&Run->Prompt().Contains(TEXT("开门")),FString::Printf(
            TEXT("station gate %d at %s target %d %s"),Bay,*Here.ToString(),Run->FacingShopDoor(),*Run->Prompt())))return;
        Shot(TEXT("04-shut"));Advance();return;
    }
    if(Phase==13){if(Wait>.25f){Tap();Advance();}return;}
    if(Phase==14)
    {
        if(Wait<1.34)return;
        if(!Guard(Gate.Fraction>.999&&!Gate.Moving,FString::Printf(TEXT("full outward swing %.3f"),Gate.Fraction)))return;
        View(Site==1?FVector(6350,1645,125):FVector(52,-1560,139),TEXT("05-open"));return;
    }
    if(Phase==15){if(Site==1)Reach(6528,1645);else PC.Advance(6);return;}
    if(Phase==16){Reach(6610,580);return;}
    if(Phase==17){Reach(6580,138);return;}
    if(Phase==18){PC.Advance(30);return;}
    if(Phase==20){Reach(5940,1645);return;}
    if(Phase==21){Reach(6097,1645);return;}
    if(Phase==22){if(Site==1)PC.Advance(12);else Reach(52,-1332);return;}
    if(Phase==23){Reach(52,-2300);return;}
    if(Phase==24){if(!Site)Reach(-803,1320);else View({52,-1800,165},TEXT("06-alley"));return;}
    if(Phase==25){if(!Site)Reach(-803,1450);else Reach(-681,-2300);return;}
    if(Phase==26){if(!Site)Reach(-444,1450);else Reach(-681,-1320);return;}
    if(Phase==27){if(!Site)View({-756,1450,154},TEXT("06-side"));else Reach(-681,-79);return;}
    if(Phase==28){if(!Site)Reach(-499,397);else PC.Advance(30);return;}
    if(Phase==29){Reach(-510,103);return;}
    if(Phase==30)
    {
        if(Wait<.55f)return;
        if(!Guard(PC.Page==EFogPage::Field&&FMath::Abs(Here.Y)<310&&Ch->Stance==ERidgeStance::Standing&&
            !S.bEnded,TEXT("continuous walk returns to main street via the other entrance")))return;
        V->Phase=1;PC.Hotkey(EKeys::F6);Advance();return;
    }
}
#endif
