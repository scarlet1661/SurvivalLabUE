#include "FogParty.h"
#include "FogBuddy.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    FString SlipName(ARidgeController& PC)
    {
        return PC.Voyage()->SlotName(0)+TEXT("_LastLanExit");
    }
}

bool FFogSlip::Valid()const
{
    if(Witness<-1||!Trip.IsValid()||(Map!=0&&Map!=1)||(Gate!=Fog::East&&Gate!=Fog::West)||
        Kept.Num()>FogStore::PackSize(1))return false;
    int32 Check=500;
    TSet<int32> Seen;
    for(const auto& Item:Kept)
    {
        if(Item.Origin<0||Item.Origin>=Fog::Relay||Item.Tag<=0||Seen.Contains(Item.Tag)||
           Item.Kind<0||Item.Kind>=FogStore::Owned||Item.Price<0||!Item.State.Valid(Item.Kind)||
           Item.Price!=FogStore::Resale(Item.Kind,Item.State))return false;
        Check+=Item.Price;Seen.Add(Item.Tag);
    }
    return Award==Check;
}

void FFogPouchView::Read(ARidgeController& PC)
{
    const auto Slot=SlipName(PC);
    if(!UGameplayStatics::DoesSaveGameExist(Slot,0))return;
    if(auto* Saved=Cast<UFogLastSortie>(UGameplayStatics::LoadGameFromSlot(Slot,0));Saved&&Saved->Bill.Valid())
    {Last=Saved->Bill;bSaved=true;}
    else PC.Notice(TEXT("联机撤离清单无法读取，个人存档未变"));
}

void UFogBuddy::ReceiveSlip_Implementation(const FFogSlip& Receipt)
{
    auto* Body=Cast<ARidgeCharacter>(GetOwner());
    auto* PC=Body?Cast<ARidgeController>(Body->GetController()):nullptr;
    auto* Room=UFogParty::Get(GetWorld());
    if(!PC||!PC->IsLocalController()||!Room||!Room->Active()||!PC->Voyage())return;
    Room->Brief.Collect(*PC,Receipt);
    Room->Loot.Settle(*PC,Receipt);
}

void FFogPouchView::Settle(ARidgeController& PC,const FFogSlip& Receipt)
{
    if(!Receipt.Valid())
    {
        PC.Notice(TEXT("撤离清单不完整，已保留上次记录"));
        UE_LOG(LogTemp,Warning,TEXT("LAN receipt rejected"));
        return;
    }
    // Read-only proof of the last independent LAN extraction. Never apply
    // a server-provided reward to the solo ledger or increment it on load.
    if(Last.Trip==Receipt.Trip&&bSaved)return;
    bReceipt=true;bBrowse=bBag=false;Line=0;
    Last=Receipt;
    PC.ResetHeld();PC.SetCapture(false);
    auto* Saved=NewObject<UFogLastSortie>();
    Saved->Bill=Last;
    const auto Slot=SlipName(PC);
    const bool OK=UGameplayStatics::SaveGameToSlot(Saved,Slot,0);
    auto* Readback=OK?Cast<UFogLastSortie>(UGameplayStatics::LoadGameFromSlot(Slot,0)):nullptr;
    bSaved=Readback&&Readback->Bill==Last;
    UE_LOG(LogTemp,Display,TEXT("LAN_SLIP map=%d gate=%d pieces=%d value=%d saved=%d"),
        Last.Map,Last.Gate,Last.Kept.Num(),Last.Award,bSaved);
}
