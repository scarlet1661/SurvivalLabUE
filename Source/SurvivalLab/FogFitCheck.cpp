#include "RidgeController.h"
#include "FogRun.h"
#include "RidgeCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::InspectBench()
{
    using namespace FogStore;
    auto* V=Voyage();
    auto* Run=Fog();
    auto* Ch=Runner();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    auto Check=[&](bool Ok,const TCHAR* Label)
    {
        Require(Ok,Label);if(!Ok)EndBench();return Ok;
    };
    if(!Check(bTesting&&V&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Stores_"))&&Ch&&Run&&
        Run->bReady&&!V->Round.bEnded&&V->Ledger.Revision==V->Expected+1&&!UGameplayStatics::IsGamePaused(this)&&
        V->Round.Elapsed>V->CheckClock,TEXT("field fitting advances the raid without depot transactions")))return;
    V->CheckClock=V->Round.Elapsed;
    auto& Me=Run->Player();
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    auto Press=[&](FKey Key)
    {
        if(!Render)return FogKey(Key);
        if(!H)return false;
        for(const auto& B:H->Buttons)if(B.Key==Key&&!B.bNav)
        {
            const auto P=B.P+B.Size*.5;
            return H->DispatchClick(P.X*H->Scale+H->Left,P.Y*H->Scale+H->Top);
        }
        return false;
    };
    auto Linked=[&]()
    {
        if(!Render)return true;
        if(!H||!H->Stand||!H->StandItem||!H->FitSurface||H->FitCode!=Me.Worn.Appearance()||
           H->Stand->GetSkeletalMeshAsset()!=Ch->GetMesh()->GetSkeletalMeshAsset()||
           H->Stand->GetCollisionEnabled()!=ECollisionEnabled::NoCollision||
           H->Stand->GetSocketTransform(TEXT("Head")).GetScale3D().GetMin()<.001||
           !Ch->LinkProp||Ch->LinkProp->GetStaticMesh()!=H->StandItem->GetStaticMesh()||
           H->StandLayers.Num()!=Slots+2||Ch->Wearables.Num()!=Slots)return false;
        for(int J=Slots;J<Slots+2;++J)
        {
            const auto* Layer=H->StandLayers[J].Get();
            const auto* Source=J==Slots?Ch->HipBelt.Get():Ch->HipShell.Get();
            if((Layer!=nullptr)!=(Me.Worn.Rank[SideSlot]!=0))return false;
            if(Layer&&(!Source||Layer->GetSkeletalMeshAsset()!=Source->GetSkeletalMeshAsset()||
                Layer->GetCollisionEnabled()!=ECollisionEnabled::NoCollision))return false;
        }
        for(int J=1;J<Slots;++J)
        {
            const auto* Layer=H->StandLayers[J].Get();
            const auto* Worn=Ch->Wearables[J].Get();
            if((Layer!=nullptr)!=(Me.Worn.Rank[J]!=0)||(Worn!=nullptr)!=(Layer!=nullptr))return false;
            if(Layer&&(Layer->GetSkeletalMeshAsset()!=Worn->GetSkeletalMeshAsset()||
               Layer->GetCollisionEnabled()!=ECollisionEnabled::NoCollision))return false;
        }
        return true;
    };
    switch(Stage)
    {
    case 81:
        if(!Check(Page==EFogPage::Inventory&&Press(EKeys::E)&&Page==EFogPage::Loadout,
                  TEXT("inspect character through inventory body control")))return;
        PickRow(Vest);Advance();return;
    case 82:
        if(!Check(Linked()&&Me.Worn.Wardrobe()==255&&Me.CarrierLeft()>0&&Me.CarrierLeft()<75,
                  TEXT("display reproduces all live gear, including the damaged vest")))return;
        if(Render)TakeFrame(TEXT("kit-10-body"));
        Advance();return;
    case 83:
        PickRow(Helmet);
        if(!Check(Press(EKeys::Enter)&&Me.Worn.Rank[Helmet]==0&&Me.Spares.Contains(Kind(Helmet,3)),
                  TEXT("actual bag receives inspected helmet")))return;
        Advance();return;
    case 84:
        if(!Check(Linked()&&BestOutfit(Helmet)==3&&OutfitCount(Kind(Helmet,3))==1,
                  TEXT("both body and inspection remove the same head layer")))return;
        if(Render)TakeFrame(TEXT("kit-10-spare"));
        Advance();return;
    case 85:
        if(!Check(Press(EKeys::Two)&&CompareTier==2&&Me.Worn.Rank[Helmet]==0&&
                  Press(EKeys::Three)&&!CompareTier&&Me.Worn.Rank[Helmet]==3&&Me.Spares.Num()==1,
                  TEXT("only a carried variant can be worn inside the map")))return;
        PickRow(Safe);Advance();return;
    case 86:
        if(!Check(Linked()&&FitYaw==180.f&&Press(EKeys::Enter)&&Me.Worn.Rank[Safe]==3&&Me.SafeCount()==1,
                  TEXT("rear case stays locked with contents intact")))return;
        if(Render)TakeFrame(TEXT("kit-10-rear"));
        Advance();return;
    case 87:
        if(!Check(Press(EKeys::E)&&Page==EFogPage::Inventory&&Me.Worn.Wardrobe()==255,
                  TEXT("leave the diagram in inventory without resuming early")))return;
        BenchTaps.Add(EKeys::Tab);Advance(8);return;
    default:Check(false,TEXT("unrecognized in-field fitting stage"));
    }
}
#endif
