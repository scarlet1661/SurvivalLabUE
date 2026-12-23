#include "FogCabin.h"
#include "FogCabinStores.h"
#include "FogRecord.h"
#include "FogWorkshop.h"
#include "FogCareer.h"
#include "RidgeController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    constexpr int BookmarkVersion=2;
    bool Supported(int Format){return Format==1||Format==BookmarkVersion;}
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
        case EFogPage::LinePlan:case EFogPage::Watch:case EFogPage::Fabricate:case EFogPage::Workshop:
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
    if(!V||!H||!V->CanEditWatch()||V->Suspended()||!bAboard||Resting()||Reach.Active()||DeckShift>=0||bEntering||bPressed||CarryFrom>=0||
        PC->bFitDrag||PC->bGunDrag||H->Dragging()||V->DeskPack.Goal)return false;
    auto Page=PC->Page;
    Out.Area=V->MapId;
    Out.Grade=V->Level;
    Out.bPersonal=PC->PersonalVitals.IsValid();
    Out.bPlan=true;Out.bPractice=V->bPractice;Out.bLine=V->bTrackLine;
    Out.Kit=V->Kit;Out.Device=V->Module;Out.Contract=V->Contract;
    if(Page==EFogPage::Field)
    {
        if(!SafePanel(Panel))return false;
        Out.Panel=uint8(Panel);
        if(Panel==ECabinPage::Drawer)
        {
            if(!CabinStock::IsStore(Site))return false;
            Out.Site=Site;Out.Row=DrawerTop;Out.Scroll=DepotTop;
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
        Out.bPersonal=false;
    }
    else
    {
        if(!SafePage(Page))return false;
        if(Page!=EFogPage::Depot&&Page!=EFogPage::Settings)Out.Row=PC->Choice;
        if(PC->AtFittingDesk())Out.bOther=PC->bEditOther;
        if(Page==EFogPage::Depot||PC->AtFittingDesk())Out.Index=H->IndexItem;
    }
    Out.Page=uint8(Page);
    if(Page==EFogPage::Warehouse||Page==EFogPage::Loadout)Out.Scroll=PC->ShelfTop;
    if(Page==EFogPage::Settings)Out.KeyGroup=PC->KeyGroup;
    if(Page==EFogPage::Bench)Out.Tier=PC->UpgradeTo;
    if(Page==EFogPage::Fabricate||Page==EFogPage::Workshop||Page==EFogPage::Bench)
    {
        if(Page==EFogPage::Fabricate)
        {
            Out.Group=PC->WorkGroup;
            const auto Orders=PC->WorkOrders();
            if(Orders.IsValidIndex(Out.Row))Out.Order=Orders[Out.Row];
        }
        Out.Material=PC->WorkMaterial;Out.More=PC->WorkMore;Out.Trail=PC->WorkTrail;
    }
    if(Page==EFogPage::Depot||Page==EFogPage::Warehouse||Page==EFogPage::Loadout)Out.Yaw=Angle(PC->FitYaw);
    return true;
}

bool AFogCabin::ApplyPage(const FCabinBookmark& Saved)
{
    using namespace FogStore;
    auto* V=PC->Voyage();
    const auto Page=EFogPage(Saved.Page);
    const auto Sub=ECabinPage(Saved.Panel);
    if(!V||!bAboard||Resting()||Reach.Active()||DeckShift>=0||V->bWriteBlocked||V->Suspended()||
        !V->CanEditWatch()||!SafePage(Page)||!SafePanel(Sub)||V->DeskPack.Goal||
        Saved.Area<0||Saved.Area>=Fog::FieldCount||Saved.Grade<0||Saved.Grade>2)return false;
    if(Page!=EFogPage::Field&&Sub!=ECabinPage::Room)return false;
    if(Sub==ECabinPage::Drawer&&!CabinStock::IsStore(Saved.Site))return false;
    if(Saved.bPlan)
    {
        if(Saved.Kit<0||Saved.Kit>2||Saved.Device<INDEX_NONE||Saved.Device>=Fog::Devices||
            Saved.Contract<INDEX_NONE||Saved.Contract>=Fog::Guilds)return false;
        V->MapId=Saved.Area;V->Level=Saved.Grade;V->Contract=Saved.Contract;
        V->bPractice=Saved.bPractice;
        V->Kit=V->Selected.Borrowed()?0:Saved.Kit;
        V->Module=Saved.Device>=0&&!V->Selected.Borrowed()&&(V->bPractice||V->Ledger.Modules[Saved.Device])?
            Saved.Device:INDEX_NONE;
        const int Destination=Fog::LineJob(V->Ledger.LineRuns%3).Field;
        V->bTrackLine=Saved.bLine&&(Destination<0||Destination==V->MapId);
    }

    if(Page==EFogPage::Field)
    {
        if(Sub==ECabinPage::Drawer)Site=Saved.Site;
        else if(Sub==ECabinPage::Window)Site=9;
        else if(Sub==ECabinPage::Berth)Site=1;
        else if(Sub!=ECabinPage::Room)Site=0;
        Show(Sub);
        if(Sub==ECabinPage::Drawer)
        {
            if(!CabinStock::IsShelf(Site))
                DrawerTop=FMath::Clamp(Saved.Row,0,CabinStock::Rows(Site,V->Ledger)-CabinStock::PageRows);
            DepotTop=FMath::Clamp(Saved.Scroll,0,CabinStock::Rows(CabinStock::Depot,V->Ledger)-CabinStock::PageRows);
        }
        if(Saved.bPersonal)PC->OpenPersonal();
        return true;
    }
    PC->ViewPage(Page);
    if(PC->AtFittingDesk())PC->ShelfTop=FMath::Clamp(Saved.Scroll,0,V->Ledger.Capacity()/DepotWidth-ARidgeHUD::ShelfPage);
    // Never simulate clicks to restore a tab. In particular, PickRow on the
    // secondary weapon can swap primaries and write a new ledger revision.
    const int Row=Saved.Row;
    switch(Page)
    {
    case EFogPage::Depot: V->MapId=Saved.Area;V->Level=Saved.Grade;break;
    case EFogPage::Loadout:
        PC->Choice=FMath::IsWithin(Row,0,Slots)||Row==SideSlot?Row:Primary;
        PC->bEditOther=(Saved.bOther||Row==OtherPrimary)&&PC->Choice==Primary&&V->Selected.Rank[OtherPrimary]==0;
        break;
    case EFogPage::Warehouse:
        PC->Choice=V->Ledger.Shelves.IsValidIndex(Row)&&V->LockerItems().Contains(V->Ledger.Shelves[Row])?Row:INDEX_NONE;
        break;
    case EFogPage::Bench:
        PC->Choice=FMath::Clamp(Row,Pack,Slots-1);
        PC->UpgradeTo=(Saved.Tier==2||Saved.Tier==3)?Saved.Tier:(V->BestRank(PC->Choice)>=2?3:2);break;
    case EFogPage::Settings:
        PC->KeyGroup=FMath::IsWithin(Saved.KeyGroup,0,4)?Saved.KeyGroup:INDEX_NONE;
        break;
    case EFogPage::Fabricate:
    {
        PC->WorkGroup=FMath::IsWithin(Saved.Group,0,5)?Saved.Group:0;
        const auto Orders=PC->WorkOrders();
        PC->Choice=FMath::Max(0,Orders.IndexOfByKey(Saved.Order));
        break;
    }
    case EFogPage::Market:
        PC->Choice=FMath::Clamp(Row,0,CounterStart+int(UE_ARRAY_COUNT(CounterGoods))-1);break;
    case EFogPage::Contracts: PC->Choice=FMath::Clamp(Row,0,Fog::Guilds);break;
    case EFogPage::Workshop:
    case EFogPage::Presets: PC->Choice=FMath::Clamp(Row,0,Fog::Devices-1);break;
    default:break;
    }
    if(Page==EFogPage::Fabricate||Page==EFogPage::Workshop||Page==EFogPage::Bench)
    {
        const auto& Ledger=V->Ledger;
        PC->WorkMaterial=INDEX_NONE;PC->WorkMore=0;PC->WorkTrail.Reset();
        int Job=INDEX_NONE;
        if(Page==EFogPage::Fabricate)
        {
            const auto Orders=PC->WorkOrders();
            if(Orders.IsValidIndex(PC->Choice)&&Orders[PC->Choice]==Saved.Order)Job=Saved.Order;
        }
        else Job=Page==EFogPage::Workshop?Device+PC->Choice:Kind(PC->Choice,PC->UpgradeTo);
        const auto Order=FogWorks::Plan(Ledger,Job);
        if(Order.Usable())
        {
            for(int Parent:Saved.Trail)
            {
                if(Parent==Job||PC->WorkTrail.Contains(Parent)||!FogWorks::Plan(Ledger,Parent).Usable())
                {PC->WorkTrail.Reset();break;}
                PC->WorkTrail.Add(Parent);
            }
            auto Match=[&](const auto& Input){return Input.Kind==Saved.Material;};
            if(Order.Inputs.ContainsByPredicate(Match)||FogWorks::Materials(Ledger,Order).ContainsByPredicate(Match))
            {
                PC->WorkMaterial=Saved.Material;
                const auto More=FogWorks::Destinations(Ledger,Saved.Material,Job);
                if(Saved.More%3==0&&More.IsValidIndex(Saved.More))PC->WorkMore=Saved.More;
            }
        }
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
    if(Saved.bPersonal)PC->OpenPersonal();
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
    if(Saved&&Supported(Saved->Format)&&Saved->LedgerKey==V->Ledger.Key()&&ApplyPage(Saved->View))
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
    // A suspended/live session owns its own return. Do not publish a stale
    // debounced page during a level change, including a revision-neutral practice.
    if(PC->Voyage()->Suspended()||!PC->Voyage()->CanEditWatch()){bPagePending=false;return;}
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
    const bool Recipe=FParse::Param(FCommandLine::Get(),TEXT("RidgeBookmarkRecipe"));
    const bool Personal=FParse::Param(FCommandLine::Get(),TEXT("RidgeBookmarkPersonal"));
    const bool Sale=FParse::Param(FCommandLine::Get(),TEXT("RidgeBookmarkSale"));
    const bool Watch=FParse::Param(FCommandLine::Get(),TEXT("RidgeBookmarkWatch"));
    const int Rifle=Kind(Primary,1),Entry=Kind(Rig,1);
    auto ReadView=[&](){return Cast<UFogCabinBookmarkSave>(UGameplayStatics::LoadGameFromSlot(ViewSlot(*V),0));};
    auto Verify=[&]()
    {
        auto* Record=ReadView();
        PC->Require(Record&&Supported(Record->Format)&&Record->LedgerKey==V->Ledger.Key(),TEXT("page is tied to exact ledger"));
        if(Sale&&!Read)
        {
            // This process must still have a live, unconfirmed offer while its
            // durable view has already been reduced to the neutral market.
            PC->Require(PC->Page==EFogPage::SellConfirm&&PC->SaleRevision==1&&PC->SaleRow>=0&&PC->bConsigning&&
                V->Ledger.Revision==1&&Record&&Record->View.Page==uint8(EFogPage::Market)&&
                Record->View.Row==0&&Record->View.Index<0&&Record->View.Socket<0&&!Record->View.bPersonal,
                TEXT("pending offer stays in the writer only; saved page contains no trade"));
            return;
        }
        PC->Require(V->Ledger.Revision==1&&V->Slot>=0&&!V->bWriteBlocked&&!V->Suspended()&&
            !PC->bChangingWorld&&!PC->AwaitingKey.IsValid()&&PC->SaleRevision<0&&!PC->bFitDrag&&!PC->bGunDrag&&
            !H->Dragging()&&!H->ItemMenu.Open(),TEXT("no payment, pending hotkey, trade, drag or inventory commit on resume"));
        if(Read)
        {
            PC->Require(!PC->bSelling&&!PC->bConsigning&&PC->OfferRevision<0&&PC->OfferRow<0&&
                PC->WorkPending<0&&PC->WorkRevision<0&&!PC->bProcessMissing&&PC->ReplyLine<0&&
                !V->Ledger.Expeditions&&!V->Round.bStarted,TEXT("cold read never rearms review, playback, offer or expedition"));
            UE_LOG(LogTemp,Display,TEXT("BOOKMARK_READ format=%d page=%d row=%d rev=%d cash=%d"),
                Record?Record->Format:-1,int(PC->Page),PC->Choice,V->Ledger.Revision,V->Ledger.Credits);
        }
        if(Recipe)
            PC->Require(PC->Page==EFogPage::Fabricate&&PC->WorkGroup==0&&PC->Choice==2&&PC->WorkMaterial==2&&
                PC->WorkTrail==TArray<int32>{Device+Fog::Scope}&&V->Level==2&&V->MapId==1&&V->Kit==1&&
                V->Contract==-1&&V->bPractice&&V->Module==Fog::Scope&&V->Fee()==0,
                TEXT("reopen regulator, ingredient and breadcrumb with the same practice plan"));
        else if(Personal)
            PC->Require(PC->Page==EFogPage::Loadout&&PC->Choice==SideSlot&&PC->PersonalVitals.IsValid()&&
                FMath::IsNearlyEqual(PC->FitYaw,-26.f),TEXT("read-only personal layer over the sidearm selection"));
        else if(Sale)
            PC->Require(PC->Page==EFogPage::Market&&!PC->bSelling&&!PC->bConsigning&&
                PC->SaleItem<0&&PC->SaleRow<0&&PC->Choice==0&&V->Ledger.Count(Rifle)>0,
                TEXT("return from sale prompt to neutral market without confirmation"));
        else if(Watch)
            PC->Require(PC->Page==EFogPage::Watch&&V->MapId==1&&V->Level==1&&V->Kit==2&&!V->bPractice&&V->Fee()==490,
                TEXT("return to watch desk and retain formal plan without charging it"));
        else if(Gun)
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
        if(PC->Stage!=0)
        {
            if(PC->Elapsed<=.34f)return;
            const FString Key=V->Ledger.Key();
            if(Recipe)
            {
                PC->Hotkey(EKeys::Enter);
                PC->Hotkey(EKeys::BackSpace);
                PC->Require(PC->Page==EFogPage::Workshop&&PC->Choice==Fog::Scope&&PC->WorkMaterial==2&&
                    PC->WorkTrail.IsEmpty(),TEXT("return one step from restored recipe without crafting"));
            }
            if(Personal)
            {
                PC->Hotkey(EKeys::Escape);
                PC->Require(!PC->PersonalVitals&&PC->Page==EFogPage::Loadout&&PC->Choice==SideSlot,
                    TEXT("close personal card back to the restored item, no equip"));
            }
            PC->Require(V->Ledger.Key()==Key,TEXT("inspect after restart without changing the ledger"));
            PC->EndBench();return;
        }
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
    PC->ViewPage(EFogPage::Settings);PC->KeyGroup=2;PC->AwaitingKey=EKeys::Z;PC->bRestoreKeys=true;
    PC->Require(RoundTrip()&&PC->Page==EFogPage::Settings&&PC->KeyGroup==2&&!PC->bRestoreKeys&&
        !PC->AwaitingKey.IsValid(),TEXT("key binding prompt never armed on restart"));
    PC->ViewPage(EFogPage::LinePlan);V->MapId=1;V->Level=2;V->Kit=2;
    PC->Require(RoundTrip()&&PC->Page==EFogPage::LinePlan&&V->MapId==1&&V->Level==2&&V->Kit==2&&
        !V->bTrackLine&&!V->Round.bStarted,TEXT("viewing a line plan never accepts it"));
    V->MapId=V->Level=V->Kit=0;
    PC->ViewPage(EFogPage::Warehouse);PC->ShelfTop=49;PC->Choice=INDEX_NONE;
    PC->Require(RoundTrip()&&PC->Page==EFogPage::Warehouse&&PC->ShelfTop==49&&PC->Choice==INDEX_NONE,
        TEXT("keep deep cabinet scroll without selecting the first tile"));
    PC->ViewPage(EFogPage::Market);PC->Choice=CounterRow(CareBrace);PC->SelectOffer(0);
    PC->Require(RoundTrip()&&PC->Choice==CounterRow(CareBrace)&&!PC->bSelling&&PC->OfferRow<0,
        TEXT("retain medical counter without rearming a sale"));
    PC->ViewPage(EFogPage::Watch);PC->WorkPending=FogWatch::Radio;PC->WorkRevision=V->Ledger.Revision;
    PC->Require(RoundTrip()&&PC->Page==EFogPage::Watch&&PC->WorkPending<0&&PC->WorkRevision<0&&PC->ReplyLine<0,
        TEXT("radio confirmation does not resume"));
    PC->OpenOrder(FogWorks::First+4);PC->WorkPending=FogWorks::First+4;PC->WorkRevision=V->Ledger.Revision;
    PC->Require(RoundTrip()&&PC->Page==EFogPage::Fabricate&&PC->WorkGroup==1&&PC->Choice==0&&
        PC->WorkPending<0&&PC->WorkRevision<0,TEXT("restore manufacture sheet but discard all pending input"));
    PC->Hotkey(EKeys::Enter);
    PC->Require(V->Ledger.Key()==Initial,TEXT("enter on restored sheet cannot consume inventory"));
    PC->ViewPage(EFogPage::Bench);PC->Choice=Rig;PC->UpgradeTo=3;
    PC->Require(RoundTrip()&&PC->Page==EFogPage::Bench&&PC->Choice==Rig&&PC->UpgradeTo==3,
        TEXT("keep selected upgrade tier without forging it"));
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
    Bad={};Bad.Page=uint8(EFogPage::Depot);Bad.bPlan=true;Bad.Kit=1;Bad.Area=1;Bad.Device=MAX_int32;
    PC->Require(!ApplyPage(Bad)&&!V->Kit&&!V->MapId,TEXT("bad component id cannot partially apply a plan"));
    Show(ECabinPage::Room);ClearPage();
    PC->ViewPage(EFogPage::Watch);TrackPage(false);
    PC->Require(bPagePending,TEXT("safe view queued before moving away"));
    V->Round.bStarted=true;V->Round.bAway=true;
    FCabinBookmark Active;
    TrackPage(true);
    PC->Require(!CapturePage(Active)&&!ApplyPage(Active)&&!bPagePending&&V->Suspended(),
        TEXT("a suspended expedition owns its progress; flush drops the pending page only"));
    V->Round.bStarted=false;V->Round.bAway=false;
    PC->ViewPage(EFogPage::Field);Show(ECabinPage::Room);
    auto* Neutral=ReadView();
    PC->Require(Neutral&&Neutral->View==FCabinBookmark{},TEXT("leaving cabin clears old page"));
    if(Recipe)
    {
        V->Level=2;V->MapId=1;V->Kit=1;V->Contract=-1;V->bPractice=true;V->Module=Fog::Scope;
        PC->OpenOrder(Device+Fog::Scope);
        PC->WorkMaterial=2;PC->FollowOrder(FogWorks::First+2);
    }
    else if(Personal)
    {
        PC->ViewPage(EFogPage::Loadout);PC->Choice=SideSlot;PC->FitYaw=-26;PC->Hotkey(EKeys::F3);
    }
    else if(Sale)
    {
        PC->ViewPage(EFogPage::Market);
        PC->SelectOffer(V->Ledger.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==Rifle;}));
        PC->ViewPage(EFogPage::SellConfirm);
        PC->SaleRow=PC->OfferRow;PC->SaleItem=Rifle;PC->SaleRevision=V->Ledger.Revision;PC->bConsigning=true;
    }
    else if(Watch)
    {
        V->MapId=1;V->Level=1;V->Kit=2;V->bPractice=false;
        PC->ViewPage(EFogPage::Depot);PC->Hotkey(EKeys::J);
    }
    else if(Gun)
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
