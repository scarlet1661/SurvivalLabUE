#include "FogCabin.h"
#include "FogCabinStores.h"
#include "FogRecord.h"
#include "RidgeController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    constexpr int BookmarkVersion=1;
    FString ViewSlot(const UFogVoyage& V){return V.SlotName(0)+TEXT("_View");}

    bool SafePanel(ECabinPage Panel)
    {
        switch(Panel)
        {
        case ECabinPage::Room:case ECabinPage::Passage:case ECabinPage::Deck:
        case ECabinPage::Smith:case ECabinPage::Mess:case ECabinPage::Window:
        case ECabinPage::Berth:case ECabinPage::Drawer:return true;
        default:return false;
        }
    }
    bool SafePage(EFogPage Page)
    {
        switch(Page)
        {
        case EFogPage::Field:case EFogPage::Depot:case EFogPage::Warehouse:
        case EFogPage::Loadout:case EFogPage::Market:case EFogPage::Bench:
        case EFogPage::Settings:case EFogPage::Contracts:case EFogPage::Presets:
            return true;
        default:return false;
        }
    }
    int Angle(float Value){return FMath::IsFinite(Value)?FMath::RoundToInt(FRotator::NormalizeAxis(Value)):0;}
}

bool AFogCabin::CapturePage(FCabinBookmark& Out)const
{
    const auto* V=PC->Voyage();
    const auto* H=Cast<ARidgeHUD>(PC->GetHUD());
    if(!V||!H||!bAboard||Resting()||DeckShift>=0||bEntering||bPressed||
        PC->bFitDrag||PC->bGunDrag||H->Dragging()||V->DeskPack.Goal)return false;
    auto Page=PC->Page;
    Out.Area=V->MapId;
    Out.Grade=V->Level;
    if(Page==EFogPage::Field)
    {
        if(!SafePanel(Panel))return false;
        Out.Panel=uint8(Panel);
        if(Panel==ECabinPage::Drawer)
        {
            if(!CabinStock::IsStore(Site))return false;
            Out.Site=Site;Out.Row=DrawerTop;
        }
        return true;
    }
    if(Page==EFogPage::Service)
    {
        // Reopen from a verified item via its ordinary parent page. Never
        // replay the key that fits, sells or discards the selected object.
        Page=PC->ServiceReturn;
        if(Page!=EFogPage::Loadout&&Page!=EFogPage::Warehouse&&
           Page!=EFogPage::Bench&&Page!=EFogPage::Depot)return false;
        Out.Row=PC->ServiceRow;
        if(PC->GunOpen())
        {
            if(PC->GunTarget.Revision!=V->Ledger.Revision)return false;
            if(PC->GunTarget.Mount==INDEX_NONE)
            {
                Out.Row=V->Ledger.Shelves.IndexOfByKey(PC->GunTarget.Piece);
                if(Out.Row==INDEX_NONE)return false;
            }
            Out.RifleMount=PC->GunTarget.Mount;Out.Socket=PC->GunSocket;
            Out.Spin=Angle(PC->GunYaw);Out.Tilt=Angle(PC->GunTilt);
        }
        else
        {
            Out.Section=PC->ServicePage;Out.Pick=PC->ServicePick;
            Out.Mount=PC->ServiceMount;Out.bSight=PC->bSightPage;
            Out.bRear=PC->bRearPlate;Out.bOther=PC->bOtherService;
        }
    }
    else if(Page==EFogPage::SellConfirm)
    {
        Page=EFogPage::Market; // fresh, neutral catalogue, no reserved offer
    }
    else
    {
        if(!SafePage(Page))return false;
        if(Page!=EFogPage::Depot&&Page!=EFogPage::Settings)Out.Row=PC->Choice;
        if(PC->AtFittingDesk())Out.bOther=PC->bEditOther;
        if(Page==EFogPage::Depot||PC->AtFittingDesk())Out.Index=H->IndexItem;
    }
    Out.Page=uint8(Page);
    if(Page==EFogPage::Depot||Page==EFogPage::Warehouse||Page==EFogPage::Loadout)Out.Yaw=Angle(PC->FitYaw);
    return true;
}

bool AFogCabin::ApplyPage(const FCabinBookmark& Saved)
{
    using namespace FogStore;
    auto* V=PC->Voyage();
    const auto Page=EFogPage(Saved.Page);
    const auto Sub=ECabinPage(Saved.Panel);
    if(!V||!bAboard||Resting()||DeckShift>=0||V->bWriteBlocked||V->Suspended()||
        !V->CanEditWatch()||!SafePage(Page)||!SafePanel(Sub)||V->DeskPack.Goal||
        Saved.Area<0||Saved.Area>1||Saved.Grade<0||Saved.Grade>2)return false;

    if(Page==EFogPage::Field)
    {
        if(Sub==ECabinPage::Drawer)
        {
            if(!CabinStock::IsStore(Saved.Site))return false;
            Site=Saved.Site;
        }
        else if(Sub==ECabinPage::Window)Site=9;
        else if(Sub==ECabinPage::Berth)Site=1;
        else if(Sub!=ECabinPage::Room)Site=0;
        Show(Sub);
        if(Sub==ECabinPage::Drawer&&!CabinStock::IsShelf(Site))
            DrawerTop=FMath::Clamp(Saved.Row,0,CabinStock::Rows(Site,V->Ledger)-CabinStock::PageRows);
        return true;
    }
    if(Sub!=ECabinPage::Room)return false;
    PC->ViewPage(Page);
    // Never simulate clicks to restore a tab. In particular, PickRow on the
    // secondary weapon can swap primaries and write a new ledger revision.
    const int Row=Saved.Row;
    switch(Page)
    {
    case EFogPage::Depot: V->MapId=Saved.Area;V->Level=Saved.Grade;break;
    case EFogPage::Loadout:
        PC->Choice=FMath::IsWithin(Row,0,Slots)?Row:Primary;
        PC->bEditOther=(Saved.bOther||Row==OtherPrimary)&&PC->Choice==Primary&&V->Selected.Rank[OtherPrimary]==0;
        break;
    case EFogPage::Warehouse:
        if(V->Ledger.Shelves.IsValidIndex(Row)&&V->LockerItems().Contains(V->Ledger.Shelves[Row]))PC->Choice=Row;
        break;
    case EFogPage::Bench:
        PC->Choice=FMath::Clamp(Row,Pack,Slots-1);
        PC->UpgradeTo=V->BestRank(PC->Choice)>=2?3:2;break;
    case EFogPage::Market:
        PC->Choice=FMath::Clamp(Row,0,CounterStart+int(UE_ARRAY_COUNT(CounterGoods))-1);break;
    case EFogPage::Contracts: PC->Choice=FMath::Clamp(Row,0,Fog::Guilds);break;
    case EFogPage::Presets: PC->Choice=FMath::Clamp(Row,0,Fog::Devices-1);break;
    default:break;
    }
    PC->FitYaw=float(FMath::Clamp(Saved.Yaw,-180,180));
    if(Saved.Socket>=0&&Saved.Socket<FFogGunTarget::Count&&PC->AtFittingDesk())
    {
        // InspectRifle also checks reservations, mount eligibility and whether
        // the item is still available. The fallback stays at the fitting desk.
        if((Saved.RifleMount==INDEX_NONE||Saved.RifleMount==Primary||Saved.RifleMount==OtherPrimary)&&
            PC->OpenRifle(Row,Saved.RifleMount))
        {
            PC->GunList(Saved.Socket);
            PC->GunYaw=float(FMath::Clamp(Saved.Spin,-180,180));
            PC->GunTilt=float(FMath::Clamp(Saved.Tilt,-74,74));
        }
    }
    else if(Saved.Section>=0&&Saved.Section<=3&&Saved.Mount>=0&&Saved.Mount<Mounts&&
        (PC->AtFittingDesk()||Page==EFogPage::Bench||Page==EFogPage::Depot))
    {
        PC->OpenService();
        if(PC->Page==EFogPage::Service)
        {
            PC->bSightPage=Saved.bSight&&Saved.Section==2;
            PC->ServiceMount=Saved.Mount;
            PC->bRearPlate=Saved.bRear;
            PC->bOtherService=Saved.bOther;
            PC->SelectService(Saved.Section,FMath::Clamp(Saved.Pick,0,2));
        }
    }
    else if(Saved.Index>=0&&Saved.Index<Kinds)
        if(auto* H=Cast<ARidgeHUD>(PC->GetHUD()))H->OpenIndex(PC,Saved.Index);
    return true;
}

void AFogCabin::ResumePage()
{
    auto* V=PC->Voyage();
    if(!V||V->bWriteBlocked||!V->bLoaded)return;
#if !UE_BUILD_SHIPPING
    if(PC->bTesting&&!FParse::Param(FCommandLine::Get(),TEXT("RidgeBookmark")))return;
#endif
    bTrackPage=true;
    LastPageRevision=V->Ledger.Revision;
    // Only on cold start. In-process travel owns its return, report and wake.
    if(V->bPageRead)return;
    V->bPageRead=true;
    if(V->bWakeInBerth||V->Suspended()||!V->Report.IsEmpty())return;
    const FString Slot=ViewSlot(*V);
    if(!UGameplayStatics::DoesSaveGameExist(Slot,0))return;
    auto* Saved=Cast<UFogCabinBookmarkSave>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(Saved&&Saved->Format==BookmarkVersion&&Saved->LedgerKey==V->Ledger.Key()&&ApplyPage(Saved->View))
        LastPage=Saved->View;
}

void AFogCabin::WritePage()
{
    const auto* V=PC?PC->Voyage():nullptr;
    if(!V||V->bWriteBlocked||PendingRevision!=V->Ledger.Revision||!bPagePending)return;
    auto* Record=NewObject<UFogCabinBookmarkSave>();
    Record->Format=BookmarkVersion;
    Record->View=PendingPage;
    Record->LedgerKey=V->Ledger.Key();
    if(!UGameplayStatics::SaveGameToSlot(Record,ViewSlot(*V),0))
    {
        UE_LOG(LogTemp,Warning,TEXT("Cabin bookmark unavailable. Depot ledger is separate."));
        bTrackPage=false;return;
    }
    LastPage=PendingPage;
    LastPageRevision=PendingRevision;
    bPagePending=false;
}

void AFogCabin::ClearPage()
{
    if(!bTrackPage||!PC||!PC->Voyage())return;
    // A successful departure invalidates the previous menu even in practice.
    PendingPage={};
    PendingRevision=PC->Voyage()->Ledger.Revision;
    bPagePending=true;
    WritePage();
}

void AFogCabin::TrackPage(bool Flush)
{
    if(!bTrackPage||!PC||PC->bChangingWorld||!PC->Voyage())return;
    const int Revision=PC->Voyage()->Ledger.Revision;
    const double Now=GetWorld()->GetRealTimeSeconds();
    FCabinBookmark Current;
    if(CapturePage(Current))
    {
        if(Current==LastPage&&Revision==LastPageRevision){bPagePending=false;return;}
        if(!bPagePending||Current!=PendingPage||Revision!=PendingRevision)
        {
            PendingPage=Current;
            PendingRevision=Revision;
            PageChangedAt=Now;
            bPagePending=true;
        }
    }
    if(bPagePending&&(Flush||Now-PageChangedAt>=.38))WritePage();
}

#if !UE_BUILD_SHIPPING
void AFogCabin::BookmarkBench()
{
    using namespace FogStore;
    auto* V=PC->Voyage();
    auto* H=Cast<ARidgeHUD>(PC->GetHUD());
    const bool Isolated=PC->bTesting&&V&&H&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&bAboard&&bTrackPage;
    if(!Isolated){PC->Require(false,TEXT("bookmark run must be isolated"));PC->EndBench();return;}
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    const bool Gun=FParse::Param(FCommandLine::Get(),TEXT("RidgeBookmarkGun"));
    const bool Index=FParse::Param(FCommandLine::Get(),TEXT("RidgeBookmarkIndex"));
    const int Rifle=Kind(Primary,1),Entry=Kind(Rig,1);
    auto ReadView=[&](){return Cast<UFogCabinBookmarkSave>(UGameplayStatics::LoadGameFromSlot(ViewSlot(*V),0));};
    auto Verify=[&]()
    {
        auto* Record=ReadView();
        PC->Require(Record&&Record->Format==BookmarkVersion&&Record->LedgerKey==V->Ledger.Key(),TEXT("page is tied to exact ledger"));
        PC->Require(V->Ledger.Revision==1&&V->Slot>=0&&!V->bWriteBlocked&&!V->Suspended()&&
            !PC->bChangingWorld&&!PC->AwaitingKey.IsValid()&&PC->SaleRevision<0&&!PC->bFitDrag&&!PC->bGunDrag&&
            !H->Dragging()&&!H->ItemMenu.Open(),TEXT("no payment, pending hotkey, trade, drag or inventory commit on resume"));
        if(Gun)
        {
            PC->Require(PC->Page==EFogPage::Service&&PC->GunOpen()&&PC->GunTarget.Piece.Kind==Rifle&&
                PC->GunSocket==FFogGunTarget::Glass&&PC->GunYaw==37&&PC->GunTilt==-17&&
                PC->GunChoice==INDEX_NONE&&PC->ServiceReturn==EFogPage::Warehouse,TEXT("return to inspected locker weapon and lens socket"));
        }
        else if(Index)
            PC->Require(PC->Page==EFogPage::Loadout&&PC->Choice==Rig&&H->IndexItem==Entry&&PC->FitYaw==51,
                TEXT("return to equipped slot and item encyclopaedia"));
        else
            PC->Require(PC->Page==EFogPage::Field&&Panel==ECabinPage::Drawer&&Site==CabinStock::Locker&&DrawerTop==65,
                TEXT("return to last 15 rows of physical locker"));
    };
    if(Read)
    {
        if(PC->Stage!=0){if(PC->Elapsed>.34f)PC->EndBench();return;}
        if(PC->Elapsed<.6f)return;
        Verify();
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))PC->TakeFrame(TEXT("resume"));
        PC->Advance();return;
    }
    if(PC->Stage!=0)
    {
        if(PC->Elapsed<.64f)return;
        Verify();PC->EndBench();return;
    }
    const bool Fresh=V->Slot<0&&V->Ledger.Revision==0;
    PC->Require(Fresh,TEXT("fresh ledger before bookmark round trips"));
    if(!Fresh||!V->Commit(V->Ledger)){PC->Require(false,TEXT("prepare single isolated ledger revision"));PC->EndBench();return;}
    const FString Initial=V->Ledger.Key();
    auto RoundTrip=[&]()
    {
        TrackPage(true);
        auto* Record=ReadView();
        if(!Record||Record->LedgerKey!=Initial)return false;
        PC->ViewPage(EFogPage::Field);Show(ECabinPage::Room);
        return ApplyPage(Record->View);
    };
    PC->ViewPage(EFogPage::Settings);PC->AwaitingKey=EKeys::Z;
    PC->Require(RoundTrip()&&PC->Page==EFogPage::Settings&&!PC->AwaitingKey.IsValid(),TEXT("key binding prompt never armed on restart"));
    PC->ViewPage(EFogPage::SellConfirm);PC->SaleRevision=V->Ledger.Revision;
    PC->Require(RoundTrip()&&PC->Page==EFogPage::Market&&PC->SaleRevision<0,TEXT("discard sell confirmation"));
    PC->ViewPage(EFogPage::Loadout);PC->Choice=Vest;PC->OpenService();PC->bRearPlate=true;
    PC->Require(RoundTrip()&&PC->Page==EFogPage::Service&&PC->ServicePage==0&&PC->bRearPlate,TEXT("reopen rear plate inspection without fitting"));
    PC->ViewPage(EFogPage::Field);Show(ECabinPage::Room);
    FCabinBookmark Bad;Bad.Page=uint8(EFogPage::ExitGame);
    PC->Require(!ApplyPage(Bad),TEXT("reject unsafe confirmation"));
    Bad={};Bad.Panel=uint8(ECabinPage::Drawer);Bad.Site=888;
    PC->Require(!ApplyPage(Bad),TEXT("reject invalid cabinet"));
    Bad.Site=CabinStock::Wardrobe;Bad.Row=MAX_int32;
    PC->Require(ApplyPage(Bad)&&DrawerTop==55,TEXT("clamp stale cabinet page"));
    Show(ECabinPage::Room);ClearPage();
    auto* Neutral=ReadView();
    PC->Require(Neutral&&Neutral->View==FCabinBookmark{},TEXT("leaving cabin clears old page"));
    if(Gun)
    {
        PC->ViewPage(EFogPage::Warehouse);
        const int Row=V->Ledger.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==Rifle;});
        PC->Require(Row>=0&&PC->OpenRifle(Row),TEXT("inspect starter rifle"));
        PC->GunList(FFogGunTarget::Glass);PC->GunYaw=37;PC->GunTilt=-17;
    }
    else if(Index)
    {
        PC->ViewPage(EFogPage::Loadout);PC->Choice=Rig;PC->FitYaw=51;
        PC->Require(H->OpenIndex(PC,Entry),TEXT("open physical item entry"));
    }
    else
    {
        OpenLocker();for(int I=0;I<6;++I)PC->Hotkey(EKeys::Down);
    }
    PC->Require(Initial==V->Ledger.Key(),TEXT("UI actions do not change ledger or credits"));
    PC->Advance();
}
#endif
