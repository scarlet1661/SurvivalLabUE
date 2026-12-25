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
void FogPumpProbe(ARidgeController& PC)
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
    const bool Second=FParse::Param(FCommandLine::Get(),TEXT("PumpSpare"));
    const FVector O(3480,Second?1340:-1330,0);
    if(!PC.InFog())
    {
        if(PC.bStartDepot||Wait<.72f||Phase)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank119"))&&PC.Page==EFogPage::Depot&&V->Slot<0&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
            TEXT("isolated waterworks rehearsal")))return;
        using namespace FogStore;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=1;
        for(int I=0;I<Slots;++I)
        {
            const int K=Kind(I,2);
            V->Ledger.Equipment[K-Gear]=1;V->Selected.Rank[I]=2;
        }
        V->Selected.Pouches={RifleFull,RifleFull,Box};
        if(!Guard(V->FitReady(),TEXT("full equipment valid on departure")))return;
        Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    auto& W=Run->Player();
    const int Id=Fog::FirstDrop+FogRoom::Stocked(1)-(Second?1:2);
    const auto Here=Ch->FootPoint()-O;
    auto* Move=Ch->GetCharacterMovement();
    auto Look=[&](FVector Aim){PC.SetControlRotation((O+Aim-Ch->FieldEye()).Rotation());};
    auto Place=[&](FVector Feet,FVector Aim)
    {
        Move->StopMovementImmediately();
        Ch->SetActorLocation(O+Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;Look(Aim);
    };
    auto Reach=[&](FVector Target,bool AlongY=false)
    {
        const double Delta=AlongY?Target.Y-Here.Y:Target.X-Here.X;
        if(Wait>25.f||FMath::Abs(AlongY?Here.X-Target.X:Here.Y-Target.Y)>46||Here.Z< -9.)
        {
            PC.Inject(EKeys::W,false);
            Guard(false,FString::Printf(TEXT("check obstruction stage %d at %s goal %s"),Phase,*Here.ToString(),*Target.ToString()));
            return false;
        }
        if(FMath::Abs(Delta)<18.)
        {
            PC.Inject(EKeys::W,false);
            return Guard(FMath::Abs(Here.Z-Target.Z)<5.&&Move->IsMovingOnGround(),
                FString::Printf(TEXT("standing at stop %d foot %s"),Phase,*Here.ToString()));
        }
        // Turn before pushing off. With a full load the body follows the eyes with a lag.
        const auto Approach=AlongY?FVector(Target.X-Here.X,FMath::Clamp(Delta,-192.,192.),0.):
            FVector(FMath::Clamp(Delta,-192.,192.),Target.Y-Here.Y,0.);
        PC.SetControlRotation({-5.,Approach.Rotation().Yaw,0.});
        if(Wait<.85f)return false;
        if(!PC.Held.Contains(EKeys::W))PC.Inject(EKeys::W,true);
        if(Here.Z>211.&&FMath::Abs(Here.X)<673.)++V->SampleCount;
        return false;
    };
    if(!Phase)
    {
        if(Wait<.7f)return;
        for(auto& P:S.Runners)if(P.Id&&P.Pilot.IsValid())
        {
            P.Pilot->StopRace();P.Pilot->SetActorTickEnabled(false);P.NextPlan=1.e5f;
        }
        if(!Guard(S.bPractice&&!S.bEnded&&S.MapId==1&&FogRoom::CheckMap(*Run)&&S.Cache(Id)&&
            Run->Node(Id)->Inserts.Num()==1,TEXT("both halls with physical shelf stock")))return;
        W.Worn.Details[FogStore::Vest].Front.Rank=2;
        W.Worn.Details[FogStore::Vest].Back.Rank=2;
        Run->UpdateCapacity(W);
        for(int K:{FogStore::Plates+2,FogStore::Parts+2,0})
            for(int I=0;I<9&&W.WornMass()+Ch->Pack()->Kg()<25.&&Run->FitsExtra(W,K);++I)
            {
                if(K==0)W.Cargo.Add(K);else W.Spares.Add(K);
                Run->ApplyCargo(W);
            }
        const float Load=W.WornMass()+Ch->Pack()->Kg();
        if(!Guard(Load>=24.f,FString::Printf(TEXT("station load %.2f kg with both plates"),Load)))return;
        V->SampleCount=0;
        Place({-1290,0,0},{-652,0,286});Advance();return;
    }
    if(Phase==1)
    {
        if(Wait<.65f)return;
        Shot(TEXT("01-bank"));Advance();return;
    }
    if(Phase==2){if(Reach({-491,0,224}))Advance();return;}
    if(Phase==3)
    {
        Look({-484,208,334});
        if(Wait<.52f)return;
        Shot(TEXT("02-meter"));Advance();return;
    }
    if(Phase==4)
    {
        if(Wait<.27f)return;
        Look({-73,0,363});
        if(Wait<.74f)return;
        Shot(TEXT("03-platform"));Advance();return;
    }
    if(Phase==5)
    {
        if(Wait<.25f)return;
        if(Reach({Second?52.:-96.,0,224}))Advance();
        return;
    }
    if(Phase==6)
    {
        const auto Target=Run->Node(Id)->Inserts[0]->Bounds.Origin;
        Look(Target-O);
        if(Wait<.65f)return;
        Shot(TEXT("04-log"));
        if(!Guard(Run->Near(W)==Id&&Run->Prompt().Contains(TEXT("拾取")),FString::Printf(TEXT("real exposed supplies at %s near=%d"),
            *Here.ToString(),Run->Near(W))))return;
        V->Expected=W.Layout.Num();
        Advance();return;
    }
    if(Phase==7){if(Wait<.28f)return;Tap();Advance();return;}
    if(Phase==8)
    {
        if(Wait<.57f)return;
        if(!Guard(W.Layout.Num()==V->Expected+1&&PC.Page==EFogPage::Field&&
            (!Run->Node(Id)->Inserts.Num()||!Run->Node(Id)->Inserts[0]->IsVisible()),TEXT("one part moved to pack only once")))return;
        Advance();return;
    }
    if(Phase==9){if(Reach({322,0,224}))Advance();return;}
    if(Phase==10)
    {
        Look({401,-233,305});if(Wait<.55f)return;
        Shot(TEXT("05-hoist"));Advance();return;
    }
    if(Phase==11){if(Wait<.3f)return;if(Reach({1250,0,0}))Advance();return;}
    if(Phase==12)
    {
        if(!Guard(V->SampleCount>55,TEXT("walked the upper maintenance deck outward")))return;
        V->SampleCount=0;Advance();return;
    }
    if(Phase==13){if(Wait<.3f)return;if(Reach({-1250,0,0}))Advance();return;}
    if(Phase==14)
    {
        if(Wait<.4f)return;
        if(!Guard(V->SampleCount>55,TEXT("walked up from east and down west with no jump, vault or teleport")))return;
        Place({-177,-487,0},{0,0,205});Advance();return;
    }
    if(Phase==15){if(Wait<.52f)return;Shot(TEXT("06-lower"));Advance();return;}
    if(Phase==16){if(Wait<.27f)return;if(Reach({-177,451,0},true))Advance();return;}
    if(Phase==17)
    {
        if(Wait<.51f)return;
        Place({-1272,Second?314.:-314.,0},{-648,Second?623.:-623.,336});Advance();return;
    }
    if(Wait<.65f)return;
    Shot(TEXT("07-intake"));
    if(Guard(Ch->Stance==ERidgeStance::Standing&&W.bHasPack&&W.Worn.Rank[FogStore::Vest]==2,
        TEXT("standing and equipment intact")))PC.EndBench();
}
#endif
