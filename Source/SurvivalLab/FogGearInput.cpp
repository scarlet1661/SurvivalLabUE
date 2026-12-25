#include "RidgeController.h"
#include "FogFitNote.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"
#include "FogCareer.h"
#include "Camera/PlayerCameraManager.h"
#include "FogRun.h"
#include "Algo/Count.h"

void ARidgeController::SyncFitting()
{
    auto* V=Voyage();
    if(V&&Runner()&&!InFog()&&Page!=EFogPage::Field&&!V->Suspended())
        Runner()->DressOutfit(V->Selected,true);
}
// Both panes live in one paused scene. Changing the input focus must not
// reset the preview, recapture player input, or swap either primary.
void ARidgeController::FocusFitting(bool Stock)
{
    const auto Target=Stock?EFogPage::Warehouse:EFogPage::Loadout;
    if(!AtFittingDesk()||Page==Target)return;
    Page=Target;
    bInspectFit=bEditOther=false;
    BagPick=ReservePick=INDEX_NONE;
    Choice=0;CompareTier=0;
    if(Stock)RestoreShelf(ShelfTop,ARidgeHUD::ShelfPage,true);
    if(auto* HUD=Cast<ARidgeHUD>(GetHUD()))HUD->BoardPage=Page;
}
void ARidgeController::PickRow(int32 I)
{
    if(Page==EFogPage::Service)
    {
        if(I>=0&&I<3){SelectService(ServicePage,I);ServiceNote.Reset();}
        return;
    }
    if(Page==EFogPage::Market){Voyage()->Cart.Clear();OfferRow=OfferRevision=INDEX_NONE;bSelling=bConsigning=false;}
    if(Page==EFogPage::Workshop&&Choice!=I){WorkMaterial=INDEX_NONE;WorkMore=0;}
    if(Page==EFogPage::Bench&&I==FogStore::Primary)I=FogStore::Pack;
    if(Page==EFogPage::Fabricate)
    {
        if(!WorkOrders().IsValidIndex(I))return;
        WorkMaterial=INDEX_NONE;WorkMore=0;WorkTrail.Reset();
        CancelReview();
        Voyage()->Report.Reset();
    }
    bEditOther=false;
    if(Page==EFogPage::Loadout&&I==FogStore::OtherPrimary)
    {
        if(auto* Run=Fog())
        {
            if(!Run->Player().Worn.Rank[FogStore::OtherPrimary])bEditOther=true;
            else if(!Run->SelectPrimary(true))return;
        }
        else if(auto* V=Voyage();V&&!V->Suspended())
        {
            if(V->Selected.Rank[FogStore::OtherPrimary])
            {
                auto Fit=V->Selected;Fit.FlipPrimaries();
                if(!V->SetFit(Fit))return;
                SyncFitting();
            }
            else bEditOther=true;
        }
        I=FogStore::Primary;
    }
    CompareTier=0;Choice=I;BagPick=ReservePick=WearPick=SearchPick=INDEX_NONE;VaultPick={};bItemInfo=false;
    if(Page==EFogPage::Loadout)
    {
        if(InFog())MessageEnd=0;
        // Keep manual angles when a slot is visible. Reveal the opposite side on selection.
        const bool Behind=I==FogStore::Pack||I==FogStore::Safe;
        const float Angle=FRotator::NormalizeAxis(FitYaw+19.f);
        if((Behind&&FMath::Abs(Angle)<117.f)||(!Behind&&FMath::Abs(Angle)>70.f))
        {
            FitYaw=Behind?180.f:0.f;
        }
        if(!HasFitDetail())bInspectFit=false;
        if(bInspectFit&&PlayerCameraManager)PlayerCameraManager->UpdateCamera(0);
    }
    if(!InFog())
    {
        auto* V=Voyage();
        if(!V)return;
        V->Report.Reset();
        if(Page==EFogPage::Warehouse)
            ShelfMark=V->Ledger.Shelves.IsValidIndex(I)?V->Ledger.Shelves[I]:FFogTile{};
        if(Page==EFogPage::Bench)UpgradeTo=V->BestRank(I)>=2?3:2;
    }
}
// In a raid the base ledger is read-only. Only bag contents can supply replacements.
int32 ARidgeController::OutfitCount(int32 K)const
{
    if(auto* Run=Fog())return Algo::Count(Run->Player().Spares,K);
    return InFog()?0:Voyage()->Ledger.Count(K);
}
int32 ARidgeController::BestOutfit(int32 I)const
{
    for(int T=FogStore::Levels(I);T>0;--T)if(OutfitCount(FogStore::Kind(I,T))>0)return T;
    return 0;
}

void ARidgeController::BeginFitDrag(FVector2D At,int32 Pin)
{
    FitGrab=At;
    FitGrabYaw=FitYaw;
    PendingPin=Pin;
    bFitDrag=true;
    bFitMoved=false;
}

void ARidgeController::MoveFitDrag(FVector2D At,bool Release)
{
    if(!bFitDrag||(Page!=EFogPage::Depot&&Page!=EFogPage::Loadout&&Page!=EFogPage::Warehouse&&!LiveKit()))return;
    const FVector2D Delta=At-FitGrab;
    // Wait for a real drag before consuming a pressed body pin. Keep the
    // original grab angle across the rear seam and when reversing direction.
    bFitMoved|=Delta.SizeSquared()>=16.;
    if(bFitMoved)FitYaw=FRotator::NormalizeAxis(FitGrabYaw+float(Delta.X)*.625f);
    if(Release)
    {
        bFitDrag=false;
        if(!bFitMoved&&PendingPin!=INDEX_NONE)
        {
            if(Page==EFogPage::Health&&PendingPin>=FFogBodyState::Count)
            {
                const int Wear=PendingPin-FFogBodyState::Count;
                if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty()&&(Wear==FogStore::Helmet||Wear==FogStore::Vest))
                {
                    const int Rank=Run->Player().Worn.Rank[Wear];
                    if(Rank>0)
                    {
                        MarkCare(Wear==FogStore::Helmet?FFogBodyState::Head:FFogBodyState::Thorax);
                        OpenService(FogStore::Kind(Wear,Rank));
                    }
                }
            }
            else if(Page==EFogPage::Health)MarkCare(PendingPin);
            else if(Page==EFogPage::Inventory&&FMath::IsWithin(PendingPin,0,FogStore::WearSlots))
            {
                if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty())
                {
                    const int Tier=Run->Player().Worn.Rank[PendingPin];
                    PickRow(Tier>0?FogStore::Kind(PendingPin,Tier):INDEX_NONE);
                    WearPick=PendingPin;MessageEnd=0;
                }
            }
            else PickRow(PendingPin);
        }
    }
}

bool ARidgeController::HasFitDetail()const
{
    if(Page!=EFogPage::Loadout||!FMath::IsWithin(Choice,0,FogStore::Slots)||bEditOther)return false;
    // The head itself is inspectable in the field, even without a helmet.
    if(InFog()&&Choice>=FogStore::Helmet&&Choice<=FogStore::Mask)return true;
    const auto* Ch=Runner();
    return Ch&&Ch->WornMask>0&&(Ch->WornMask&(1<<Choice));
}

bool ARidgeController::InspectOutfit(FKey K)
{
    if(Page==EFogPage::Loadout&&K==EKeys::Y){PickRow(bEditOther?FogStore::Primary:FogStore::OtherPrimary);return true;}
    if(K==EKeys::MouseScrollUp||K==EKeys::MouseScrollDown)
    {
        // A mouse wheel pulse during an orbit must never change the lens.
        if(bFitDrag)return true;
        if(const auto* HUD=Cast<ARidgeHUD>(GetHUD());HUD)
            for(const auto& Hit:HUD->Buttons)if(Hit.Key==EKeys::F12&&HUD->Over(Hit.P.X,Hit.P.Y,Hit.Size.X,Hit.Size.Y))
            {bInspectFit=K==EKeys::MouseScrollUp&&HasFitDetail();return true;}
    }
    if(K==EKeys::Home||K==EKeys::C)
    {
        if(K==EKeys::Home){bFitDrag=false;FitYaw=0;bInspectFit=false;}
        else if(!bFitDrag)bInspectFit=!bInspectFit&&HasFitDetail();
        if(!InFog())
        {
            Voyage()->Report.Reset();
            if(PlayerCameraManager)PlayerCameraManager->UpdateCamera(0);
        }
        return true;
    }
    return false;
}

bool ARidgeController::FieldOutfitKey(FKey K)
{
    using namespace FogStore;
    if(K==EKeys::Escape||K==EKeys::E||K==EKeys::Tab)
    {
        bFitDrag=false;ViewPage(EFogPage::Inventory);return true;
    }
    if(InspectOutfit(K))return true;
    const bool Up=K==EKeys::Left||K==EKeys::Up||K==EKeys::MouseScrollUp;
    if(Up||K==EKeys::Right||K==EKeys::Down||K==EKeys::MouseScrollDown)
    {
        const int Next=((Choice==SideSlot?Slots:Choice)+Slots+1+(Up?-1:1))%(Slots+1);
        PickRow(Next==Slots?SideSlot:Next);return true;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady||(Choice!=SideSlot&&!FMath::IsWithin(Choice,0,Slots)))return true;
    const int Mount=bEditOther&&Choice==Primary?OtherPrimary:Choice;
    const int Current=Run->Player().Worn.Rank[Mount];
    const bool Confirm=K==EKeys::Enter;
    const int Tier=K==EKeys::One?1:K==EKeys::Two?2:K==EKeys::Three?3:K==EKeys::Four?4:K==EKeys::Five?5:0;
    if(Tier>Levels(Choice)||(!Tier&&!Confirm))return true;
    if(Confirm&&CompareTier){CompareTier=0;MessageEnd=0;return true;}
    if(Confirm&&Current)
    {
        if(Current<0)Notice(TEXT("借用件只能用同类装备替换。"));
        else Run->ChangeWear(Kind(Choice,Current),INDEX_NONE,true,INDEX_NONE,nullptr,false,nullptr,Mount);
        return true;
    }
    const int Want=Tier?Tier:BestOutfit(Choice);
    if(Current&&Want==Current){CompareTier=0;Notice(TEXT("已穿戴此款。"));return true;}
    if(!Want||!OutfitCount(Kind(Choice,Want)))
    {
        CompareTier=Want;
        Notice(FogFitNote::Reject(FogStore::Name(Mount),Want>0?TEXT("背包缺")+Label(Kind(Choice,Want)):TEXT("背包无备件")));return true;
    }
    CompareTier=0;
    if(Run->ChangeWear(Kind(Choice,Want),INDEX_NONE,false,INDEX_NONE,nullptr,false,nullptr,Mount))bEditOther=false;
    return true;
}

bool ARidgeController::OutfitKey(FKey K)
{
    using namespace FogStore;
    auto* V=Voyage();
    const bool Store=Page==EFogPage::Warehouse,Plan=Page==EFogPage::Loadout;
    const bool Shop=Page==EFogPage::Market,Work=Page==EFogPage::Bench;
    if(!V||V->Suspended())return false;
    const bool Home=Page==EFogPage::Depot;
    const bool Here=Store||Plan||Shop||Work;
    if(!Home&&!Here&&Page!=EFogPage::Workshop&&Page!=EFogPage::Presets)return false;
    if(Plan&&V->Selected.Packed.IsValidIndex(BagPick)&&(K==EKeys::Delete||K==EKeys::Enter))
    {
        const auto Item=V->Selected.Packed[BagPick];
        bool Done=false;
        if(K==EKeys::Delete)
        {
            auto Fit=V->Selected;Fit.Packed.RemoveAt(BagPick);
            Done=V->SetFit(MoveTemp(Fit));
            if(Done)V->Report=TEXT("已卸回储物柜。");
        }
        else if(IsWearable(Item.Kind))
        {
            int Mount=SlotOf(Item.Kind);
            if(Mount==Primary&&V->Selected.Rank[Primary]&&!V->Selected.Rank[OtherPrimary])Mount=OtherPrimary;
            Done=V->WearPacked(BagPick,Mount);
        }
        else if(PocketItem(Item.Kind))Done=V->MovePacked(BagPick,INDEX_NONE,false,true);
        else V->Report=TEXT("该物品不能直接穿戴。");
        if(Done){BagPick=INDEX_NONE;SyncFitting();if(auto* Ch=Runner())Ch->ItemCue(Item.Kind,true);}
        return true;
    }
    if((Plan&&Choice==Primary&&K==EKeys::K)||(Work&&K==EKeys::Y))
    {
        OpenService(Kind(Primary,1));
        return true;
    }
    if(K==EKeys::E||K==EKeys::B||K==EKeys::K)
    {
        const EFogPage Target=K==EKeys::E?EFogPage::Loadout:K==EKeys::B?EFogPage::Market:EFogPage::Bench;
        int Row=(Plan||Shop||Work)?FMath::Clamp(Choice,0,Slots-1):0;
        if(Store&&V->Ledger.Shelves.IsValidIndex(Choice))
        {
            int Id=V->Ledger.Shelves[Choice].Kind;
            if(IsGear(Id)||(IsSidearm(Id)&&Target==EFogPage::Loadout))Row=SlotOf(Id);
            if(Target==EFogPage::Market&&IsCare(Id))Row=CounterRow(Id);
            if(Target==EFogPage::Market&&(IsMag(Id)||IsBox(Id)))Row=IsMag(Id)?Slots:Slots+1;
        }
        const int Compared=Plan?CompareTier:0;
        V->Report.Reset();ViewPage(Page==Target?EFogPage::Depot:Target);
        PickRow(Row);
        if(Page==EFogPage::Market&&Row==Primary&&Compared>0)CompareTier=Compared;
        if(Page==EFogPage::Bench&&Compared>=2)UpgradeTo=Compared;
        return true;
    }
    if(!Here)return false;
    if(K==EKeys::Escape||K==EKeys::Tab||K==EKeys::R)
    {
        V->Report.Reset();
        if(K==EKeys::Tab&&!Store){OpenLocker();return true;}
        ViewPage(K==EKeys::R?EFogPage::Presets:EFogPage::Depot);
        if(Page==EFogPage::Presets)Choice=FMath::Max(0,V->Module);
        return true;
    }
    if((Plan||Store)&&ShelfKey(K,ShelfTop,ARidgeHUD::ShelfPage,false))return true;
    if((Plan||Store)&&InspectOutfit(K))return true;
    const bool Up=K==EKeys::Up||K==EKeys::MouseScrollUp,Down=K==EKeys::Down||K==EKeys::MouseScrollDown;
    const bool Left=K==EKeys::Left,Right=K==EKeys::Right;
    const auto& Shelf=V->Ledger.Shelves;
    if(Shop)
    {
        const int Id=CounterProduct(Choice);
        if(K==EKeys::J){PickRow(IsCare(Id)?0:CounterStart);return true;}
        if(IsCare(Id))
        {
            const int LocalRow=Choice-CounterStart;
            bool Did=false;
            if(Up||Down||Left||Right)PickRow(CounterStart+(LocalRow+12+(Left?-4:Right?4:Up?-1:1))%12);
            else if(K==EKeys::Enter)
            {
                if(!ShopCost(Id))V->Report=TEXT("仅可从行动中带出。");
                else Did=V->Cart.Purchase(*V,Id);
            }
            else if(K==EKeys::V)
            {
                if(V->Selected.Borrowed())V->Report=TEXT("救济装备不可混用。");
                else Did=V->AddSupply(Id);
            }
            else if(K==EKeys::X)Did=V->Fabricate(FogWorks::MedicalJob(Id),V->Ledger.Revision);
            else return false;
            if(Did&&Runner()){SyncFitting();Runner()->ItemCue(Id,true);}
            return true;
        }
    }
    int N=Store?Shelf.Num()+int(V->Ledger.Waiting()>0):Shop?CounterStart:Slots;
    if(Up||Down||(!Work&&(Left||Right)))
    {
        if(Work)
        {
            constexpr int32 Wearables=Slots-Pack;
            PickRow(Pack+(Choice-Pack+Wearables+(Up?-1:1))%Wearables);
        }
        else if(Plan)
        {
            const int Next=((Choice==SideSlot?Slots:Choice)+Slots+1+((Up||Left)?-1:1))%(Slots+1);
            PickRow(Next==Slots?SideSlot:Next);
        }
        else if(Store&&N>0)
        {
            const auto List=V->LockerItems();
            int Row=Choice<0&&!(Up||Left)?N-1:FMath::Max(Choice,0);
            for(int I=0;I<N;++I)
            {
                Row=(Row+N+((Up||Left)?-1:1))%N;
                if(Row==Shelf.Num()||(ShelfMatches(Shelf[Row].Kind)&&List.Contains(Shelf[Row])))
                {
                    if(Shelf.IsValidIndex(Row))
                    {
                        const auto& T=Shelf[Row];
                        const int First=T.Cell/DepotWidth;
                        ShelfTop=FMath::Clamp(ShelfTop,First+Shape(T.Kind,T.bTurned).Y-ARidgeHUD::ShelfPage,First);
                    }
                    PickRow(Row);return true;
                }
            }
            Choice=INDEX_NONE;
        }
        else if(N>0)PickRow((Choice+N+((Up||Left)?-1:1)*(Shop&&(Left||Right)?5:1))%N);
        return true;
    }
    const bool Confirm=K==EKeys::Enter;
    const int Previous=V->Selected.Appearance();
    bool Changed=false;
    if(Store)
    {
        const bool Overflow=Choice==Shelf.Num()&&V->Ledger.Waiting();
        const bool OnShelf=Shelf.IsValidIndex(Choice)&&V->LockerItems().Contains(Shelf[Choice]);
        const int Id=OnShelf?Shelf[Choice].Kind:Overflow?V->Ledger.OverflowKind():INDEX_NONE;
        if(K==EKeys::U)Changed=V->Upgrade(false);
        if(K==EKeys::I)Changed=V->Upgrade(true);
        if(K==EKeys::F||Confirm)
        {
            if(IsWearable(Id))
            {
                const int Pick=Shelf.IsValidIndex(Choice)?Choice:INDEX_NONE;
                const int Slot=SlotOf(Id);
                const int Target=Slot==Primary&&V->Selected.Rank[Primary]>0&&!V->Selected.Rank[OtherPrimary]?OtherPrimary:Slot;
                Changed=V->Choose(Target,GradeOf(Id),Pick);
            }
            else if(PocketItem(Id))Changed=V->AddSupply(Id,Shelf.IsValidIndex(Choice)?Choice:INDEX_NONE);
            else if(Id>=Device&&Id<Gear&&V->Selected.Borrowed())V->Report=TEXT("救济装不能搭配个人组件。");
            else if(Id>=Device&&Id<Gear){V->Module=V->Module==Id-Device?-1:Id-Device;Changed=true;}
        }
        if(Changed){Choice=INDEX_NONE;ShelfMark={};}
    }
    else if(Plan)
    {
        if((Choice!=SideSlot&&!FMath::IsWithin(Choice,0,Slots)))return true;
        if(K==EKeys::X||K==EKeys::N||K==EKeys::F){CompareTier=0;bEditOther=false;}
        if(K==EKeys::X)Changed=V->ChooseSet();
        if(K==EKeys::F)Changed=V->Borrow();
        if(K==EKeys::N){Changed=V->SetFit({});if(Changed)V->Report=TEXT("已卸回储物柜。");}
        if(Confirm||K==EKeys::One||K==EKeys::Two||K==EKeys::Three||K==EKeys::Four||K==EKeys::Five||K==EKeys::Z)
        {
            int Tier=K==EKeys::One?1:K==EKeys::Two?2:K==EKeys::Three?3:K==EKeys::Four?4:K==EKeys::Five?5:0;
            if(Confirm&&CompareTier){CompareTier=0;V->Report.Reset();return true;}
            if(Tier>Levels(Choice))return true;
            if(Tier&&!V->Ledger.Count(Kind(Choice,Tier)))
            {
                // Keep browsing missing stock separate from actual selection and billing.
                CompareTier=Tier;
                V->Report=Choice==SideSlot?TEXT("可在行动区寻找手枪。"):Tier==1||Choice==Primary?TEXT("储物柜暂无此款，按 B 去市场"):TEXT("储物柜暂无此款，按 K 查看升级材料");
                return true;
            }
            CompareTier=0;
            const int Mount=bEditOther&&Choice==Primary?OtherPrimary:Choice;
            if(Confirm&&!V->Selected.Rank[Mount])Tier=FMath::Max(1,V->BestRank(Choice));
            Changed=V->Choose(Mount,Tier);
            if(Changed)bEditOther=false;
        }
        if(K==EKeys::G||K==EKeys::T)
        {
            if(V->Selected.Borrowed()){V->Report=TEXT("救济套装不搭配自有物品。");return true;}
            const bool Loose=K==EKeys::T;
            V->Report=TEXT("库存不足，按 B 去市场");
            const auto Gauge=V->Selected.GunAt(bEditOther?OtherPrimary:Primary)==GaleH?ECalibre::Heavy:ECalibre::Light;
            for(int Fill=Loose?LooseMax:RifleSize;Fill>=int(Loose)&&!Changed;--Fill)
            for(int Shell:{RifleSize,WideSize,12})
            for(int Type=0;Type<Families;++Type)
            {
                if(Changed||Fill>Shell||(Loose&&Shell!=12))continue;
                const int Id=Supply(Type,Fill,Loose,Shell,Gauge);
                if(Id<0)continue;
                const int Reserved=V->Selected.Assigned(Id);
                if(V->Ledger.Count(Id)>Reserved){Changed=V->AddSupply(Id);break;}
            }
        }
        if(K==EKeys::Delete&&V->Selected.Pouches.Num())
        {
            auto& Items=V->Selected.Pouches;
            if(!Items.IsValidIndex(ReservePick)&&Items.Num()>1)
            {V->Report=TEXT("请先选中要取下的快取物品。");return true;}
            auto Fit=V->Selected;Fit.RemovePocket(Items.IsValidIndex(ReservePick)?ReservePick:0);
            Changed=V->SetFit(Fit);
            if(Changed){ReservePick=INDEX_NONE;V->Report.Reset();}
        }
        if(K==EKeys::O)Changed=V->Refill();
    }
    else if(Shop)
    {
        if(Choice==Primary&&(K==EKeys::One||K==EKeys::Two||K==EKeys::Three||K==EKeys::Four||K==EKeys::Five))
        {
            CompareTier=K==EKeys::One?1:K==EKeys::Two?2:K==EKeys::Three?3:K==EKeys::Four?4:5;
            V->Report.Reset();return true;
        }
        if(Confirm&&FMath::IsWithin(Choice,0,N))
            Changed=V->Cart.Purchase(*V,EquipmentOffer(Choice,CompareTier));
    }
    else if(Work)
    {
        if(Choice<Pack||Choice>=Slots)return true;
        if(Left||Right||K==EKeys::Two||K==EKeys::Three)
        {V->Report.Reset();UpgradeTo=K==EKeys::Two?2:K==EKeys::Three?3:5-UpgradeTo;}
        if(Confirm)Changed=V->Forge(Choice,UpgradeTo);
    }
    if(Changed)ReservePick=INDEX_NONE;
    if(Changed&&Runner()){SyncFitting();Runner()->GearCue(Previous);}
    return true;
}
