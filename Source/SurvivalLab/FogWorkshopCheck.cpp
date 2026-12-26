#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogCareer.h"
#include "FogWorkshop.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
// Only the raw goods are seeded. Manufactured, recycled and fitted items must
// survive a fresh process without relying on a menu cache.
void ARidgeController::FabricationBench()
{
    using namespace FogWorks;
    using namespace FogStore;
    auto* V=Voyage();
    auto* WorkHUD=Cast<ARidgeHUD>(GetHUD());
    const auto& L=V->Ledger;
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const int Bag1=Kind(Pack,1),Bag2=Kind(Pack,2);
    auto Check=[&](bool Good,const FString& Why)
    {
        Require(Good,Why);
        if(!Good)
        {
            UE_LOG(LogTemp,Display,TEXT("WORK_FAIL stage=%d page=%d group=%d choice=%d pending=%d rev=%d credits=%d pin=%d report=%s"),
                Stage,int(Page),WorkGroup,Choice,WorkPending,L.Revision,L.Credits,L.Recipe,*V->Report);
            EndBench();
        }
        return Good;
    };
    auto Pic=[&](const TCHAR* Name){if(Render)TakeFrame(Name);};
    auto Tap=[&](FKey K){BenchTaps.Add(K);};
    auto Input=[&](FKey K,int Index=-1)
    {
        if(!Render){if(K==EKeys::F9)PickRow(Index);else Tap(K);return true;}
        if(!WorkHUD)return false;
        for(const auto& Hit:WorkHUD->Buttons)
            if(!Hit.bNav&&Hit.Key==K&&Hit.Index==Index)
            {
                const auto Pos=Hit.P+Hit.Size*.5;
                return WorkHUD->DispatchClick(WorkHUD->Left+Pos.X*WorkHUD->Scale,WorkHUD->Top+Pos.Y*WorkHUD->Scale);
            }
        UE_LOG(LogTemp,Display,TEXT("WORK_MISS key=%s index=%d"),*K.ToString(),Index);
        return false;
    };
    auto Stashed=[&](int K)
    {
        const int I=L.Shelves.IndexOfByPredicate([&](const FFogTile& Tile){return Tile.Kind==K;});
        if(I<0)return false;
        PickRow(I);return true;
    };
    const auto* Cmd=FCommandLine::Get();
    const bool Reopen=FParse::Param(Cmd,TEXT("RidgeFabricationBatchRead"));
    if(Reopen||FParse::Param(Cmd,TEXT("RidgeFabricationBatch")))
    {
        if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_FabricationBatch_"))&&!V->bWriteBlocked,
            TEXT("joint production isolated slot")))return;
        const int Safe2=Kind(Safe,2);
        auto Finished=[&]()
        {
            return L.Count(Safe2)==1&&L.Credits==1185&&L.Recipe==INDEX_NONE&&L.Quantity()==0&&
                L.Parts==TArray<int32>{0,0,0,0}&&L.Placed()&&!L.Waiting();
        };
        if(Reopen)
        {
            if(!Check(Finished()&&L.Revision==2,TEXT("combined order survives relaunch without intermediate items or extra debit")))return;
            EndBench();return;
        }
        switch(Stage)
        {
            case 0:
            {
                if(!Check(L.Revision==0&&V->Slot<0&&L.Credits==1800&&L.Count(Safe2)==0,TEXT("no previous purchase")))return;
                auto Seed=L;
                Seed.Stock={1,1,1,0,0,1,1,0};
                Seed.Parts={0,1,0,0};
                Seed.Recipe=108;
                if(!Check(V->Commit(Seed)&&L.Revision==1,TEXT("one existing clasp plus the exact five raw items")))return;
                FFogLedger Simulated;FString Reason;
                if(!Check(!Preview(*V,Plan(L,108),Simulated,Reason)&&!V->Fabricate(108,1),
                    TEXT("ordinary assembly does not spend raw reserves")))return;
                const auto Combined=Combine(L,Plan(L,108));
                if(!Check(Combined.Cost==615&&Combined.Inputs.Num()==6&&
                    Preview(*V,Combined,Simulated,Reason)&&Simulated.Credits==1185&&Simulated.Count(Safe2)==1&&
                    !L.Count(Safe2)&&L.Count(Clasps)==1&&L.Credits==1800,
                    TEXT("use existing clasp, mill one more plus one regulator, preview only")))return;
                auto* Trial=NewObject<UFogVoyage>(V->GetOuter());
                Trial->bLoaded=true;Trial->Ledger=L;
                auto& Loomed=Trial->Ledger;Loomed.Workshop=Loom;
                const auto PackJob=Combine(Loomed,Plan(Loomed,104));
                if(!Check(PackJob.Inputs.Num()==2&&PackJob.Inputs[0].Kind==0&&PackJob.Inputs[0].Count==1&&
                    PackJob.Cost==115&&Preview(*Trial,PackJob,Simulated,Reason)&&Simulated.Count(Bag2)==1,
                    TEXT("loom quote uses one spool plus held clasp and does not replace other parts")))return;
                const int MedOrder=MedicalJob(CareBrace);
                const auto MedBatch=Combine(Loomed,Plan(Loomed,MedOrder));
                const int Before=Loomed.Count(CareBrace);
                Loomed.Recipe=MedOrder;
                if(!Check(MedBatch.Cost==95&&Preview(*Trial,MedBatch,Simulated,Reason)&&
                    Simulated.Count(CareBrace)==Before+2&&Simulated.Credits==1705&&Simulated.Recipe==INDEX_NONE&&
                    Simulated.Count(0)==0&&Simulated.Count(Clasps)==0&&Simulated.Count(1)==1&&
                    Loomed.Count(Clasps)==1&&Loomed.Count(CareBrace)==Before&&Loomed.Credits==1800,
                    TEXT("a medical batch uses one held clasp and a single discounted spool with no preview debit")))return;
                Tap(EKeys::N);Advance();return;
            }
            case 1:
                if(!Check(Page==EFogPage::Fabricate&&WorkOrders().IsValidIndex(Choice)&&WorkOrders()[Choice]==108&&Input(EKeys::C),
                    TEXT("combine missing parts using the displayed button")))return;
                Advance();return;
            case 2:
                if(!Check(bProcessMissing&&WorkPending==-1&&L.Revision==1&&Input(EKeys::X),
                    TEXT("expanded costs remain optional")))return;
                Advance();return;
            case 3:
                if(!Check(bProcessMissing&&WorkPending==108&&WorkRevision==1,TEXT("combined order has its own confirmation")))return;
                Pic(TEXT("batch-review"));Tap(EKeys::C);Tap(EKeys::Enter);Advance();return;
            case 4:
                if(!Check(!bProcessMissing&&WorkPending==-1&&L.Revision==1&&!L.Count(Safe2)&&L.Count(Clasps)==1,
                    TEXT("switching processing modes invalidates an old confirmation")))return;
                Tap(EKeys::C);Tap(EKeys::X);Tap(EKeys::Enter);Tap(EKeys::Enter);Advance();return;
            case 5:
                if(!Check(Finished()&&L.Revision==2&&!V->Fabricate(108,1,true)&&!V->Fabricate(108,2,true),
                    TEXT("single commit debits inputs and two processing fees once only")))return;
                Pic(TEXT("batch-receipt"));Tap(EKeys::Tab);Advance();return;
            default:
                if(!Check(Page==EFogPage::Warehouse&&Stashed(Safe2)&&Finished(),TEXT("manufactured safe is a real fitted inventory tile")))return;
                EndBench();return;
        }
    }
    if(!V->SlotName(0).StartsWith(TEXT("Test_Fog_Fabrication_"))||V->bWriteBlocked)
    {Check(false,TEXT("fabrication requires an isolated slot"));return;}
    if(FParse::Param(Cmd,TEXT("RidgeLookup")))
    {
#include "FogLookupCheck.inl"
    }
    if(FParse::Param(Cmd,TEXT("RidgeMedStock")))
    {
        if(FParse::Param(Cmd,TEXT("RidgeFabricationRead")))
        {
            const auto* Written=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(V->Slot),0));
            if(!Check(Written&&Written->Format==14&&Written->Stamp==L.Key()&&L.Shelves==Written->Ledger.Shelves&&
                L.Placed()&&!L.Waiting()&&L.Revision==4&&L.Credits==105&&L.Count(Cloth)==0&&
                L.Count(CareBrace)==1&&L.Count(CareRation)==1&&L.Count(CareGauze)==1&&L.Count(CareSeal)==2&&
                V->Selected.Empty(),TEXT("physical clinic goods and reflowed old packages retained after restart")))return;
            EndBench();return;
        }
        switch(Stage)
        {
            case 0:
            {
                if(!Check(!UGameplayStatics::DoesSaveGameExist(V->SlotName(0),0)&&!UGameplayStatics::DoesSaveGameExist(V->SlotName(1),0)&&
                    Page==EFogPage::Depot&&L.Revision==0&&V->Slot<0,TEXT("empty isolated pre-clinic test slots")))return;
                auto* Fixture=NewObject<UFogSave>();
                auto& Old=Fixture->Ledger;
                Old.Credits=300;Old.Revision=1;Old.Parts[0]=1;Old.Arrange();
                Fixture->Format=8;
                Old.Supplies.SetNum(FirstCare-Plates);
                Fixture->Stamp=Old.Key(8);
                if(!Check(UGameplayStatics::SaveGameToSlot(Fixture,V->SlotName(0),0),TEXT("pre-care array fixture")))return;
                V->bLoaded=false;V->Load();
                if(!Check(!V->bWriteBlocked&&V->Slot==0&&L.Revision==1&&L.Credits==300&&L.Count(Cloth)==1&&
                    L.Placed()&&L.Supplies.Num()==Owned-Plates,TEXT("version eight before remedies restored intact")))return;
                Old.Supplies.SetNumZeroed(Water-Plates);Old.Revision++;
                Old.Supplies[CareBrace-Plates]=Old.Supplies[CareRation-Plates]=1;
                Old.Shelves.Emplace(CareBrace,79);Old.Shelves.Emplace(CareRation,78);
                Fixture->Stamp=Old.Key(8);
                if(!Check(UGameplayStatics::SaveGameToSlot(Fixture,V->SlotName(1),0),TEXT("compact one-cell supplies in last row of old warehouse")))return;
                V->bLoaded=false;V->Load();
                if(!Check(!V->bWriteBlocked&&V->Slot==1&&L.Revision==2&&L.Credits==300&&L.Count(Cloth)==1&&L.Placed()&&
                    L.Count(CareBrace)==1&&L.Count(CareRation)==1&&!L.Count(Water)&&L.Supplies.Num()==Owned-Plates,
                    TEXT("old medical items repacked without losing last-row contents")))return;
                int Crafts=0;
                for(int K=FirstCare;K<EndCare;++K)
                {
                    const auto Recipe=Plan(L,MedicalJob(K));
                    if(!Check(CounterProduct(CounterRow(K))==K&&ShopCost(K)==(K==CareTonic?0:Product(K).Cost)&&
                        (!Recipe.Usable()||(Recipe.Output==K&&Recipe.Amount>=2&&Recipe.ValueOut()<=Recipe.ValueIn())),
                        FString::Printf(TEXT("medical catalogue %d actual price and no resale loop"),K)))return;
                    Crafts+=int(Recipe.Usable());
                }
                if(!Check(Crafts==5&&!V->Buy(CareTonic)&&!V->Fabricate(MedicalJob(CareTonic),2)&&!V->Buy(Patch)&&
                    !V->Fabricate(MedicalJob(CareBrace),2)&&L.Revision==2,TEXT("scarce, missing parts, and too expensive orders rejected atomically")))return;
                Tap(EKeys::B);Advance();return;
            }
            case 1:
                if(!Check(Page==EFogPage::Market&&Input(EKeys::J),TEXT("open supply counter from market")))return;
                Advance();return;
            case 2:
                if(!Check(CounterProduct(Choice)==Patch&&Input(EKeys::F9,CounterRow(CareGauze)),TEXT("click on bandage card")))return;
                Advance();return;
            case 3:
                if(!Check(CounterProduct(Choice)==CareGauze&&Input(EKeys::Enter),TEXT("buy selected bandage")))return;
                Advance();return;
            case 4:
                if(!Check(L.Count(CareGauze)==1&&L.Credits==200&&Input(EKeys::V),TEXT("one paid item to ready pocket")))return;
                Advance();return;
            case 5:
                if(!Check(V->Selected.Pouches==TArray<int32>{CareGauze}&&!V->AddSupply(CareGauze)&&
                    Input(EKeys::F9,CounterRow(CareSeal)),TEXT("cannot reserve the same item twice")))return;
                Advance();return;
            case 6:
                if(!Check(CounterProduct(Choice)==CareSeal&&Input(EKeys::X),TEXT("single click craft two pressure wraps")))return;
                Advance();return;
            case 7:
                if(!Check(L.Revision==4&&L.Credits==105&&!L.Count(Cloth)&&L.Count(CareSeal)==2&&L.Count(CareGauze)==1&&
                    L.Placed()&&!L.Waiting(),TEXT("clinic transaction charges once and preserves the reserved item")))return;
                Pic(TEXT("clinic-purchased"));Advance();return;
            case 8:
                if(!Check(!V->Fabricate(MedicalJob(CareSeal),3)&&!V->Fabricate(MedicalJob(CareSeal),4)&&L.Revision==4,
                    TEXT("stale receipt and spent material both rejected")))return;
                Tap(EKeys::Tab);Advance();return;
            case 9:
                if(!Check(Page==EFogPage::Warehouse&&Stashed(CareBrace),TEXT("expanded old brace visible in warehouse")))return;
                Tap(EKeys::B);Advance();return;
            case 10:
                if(!Check(Page==EFogPage::Market&&CounterProduct(Choice)==CareBrace,TEXT("warehouse opens exact supply at counter")))return;
                Pic(TEXT("clinic-brace"));Advance();return;
            default:EndBench();return;
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFabricationRead")))
    {
        if(!Check(L.Placed()&&L.Credits==300&&L.Capacity()==1296&&L.Workshop==3&&L.Recipe==Bag2&&
            L.Quantity()==0&&L.Count(Cloth)==1&&!L.Count(Regulator)&&!L.Count(Optics)&&!L.Count(Clasps)&&
            !L.Count(Bag1)&&!L.Count(Bag2)&&L.Count(Kind(Vest,1))==1,
            TEXT("fresh process restores exact costs, parts, facilities and pin")))return;
        const auto* Data=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(V->Slot),0));
        if(!Check(Data&&Data->Format==14&&Data->Stamp==L.Key()&&Data->Ledger.Shelves==L.Shelves&&
            Plan(L,100).Inputs[0].Count==1&&L.Needed(0)==2&&L.Needed(1)==1,
            TEXT("loom improves cloth only; old upgrade amounts and all coordinates intact")))return;
        EndBench();return;
    }
    switch(Stage)
    {
        case 0:
        {
            if(!Check(Page==EFogPage::Depot&&L.Revision==0&&V->Slot<0&&L.Parts==TArray<int32>{0,0,0,0}&&
                L.Workshop==0&&L.Capacity()==1280&&L.Credits==1800,TEXT("new file starts with no free ship upgrades")))return;
            if(!Check(!V->Fabricate(100,0)&&!V->Fabricate(104,0)&&!V->Fabricate(199,0)&&
                !V->Fabricate(Salvage+Kind(Primary,1),0)&&!V->PinRecipe(111)&&!V->PinRecipe(200+Bag1)&&
                !L.Revision,TEXT("empty, invalid and untracked jobs do not create goods")))return;
            for(int Part=Cloth;Part<=Optics;++Part)
                if(!Check(Area(Part)==(Part%2?2:1)&&Mass(Part)>0&&Resale(Part)>0&&ShopCost(Part)==0&&
                    Model(Part)==43+Part-Cloth&&Plan(L,ComponentJob(Part)).Output==Part,
                    FString::Printf(TEXT("part shape, mass, art and recipe %d"),Part)))return;
            for(int SlotId=1;SlotId<Slots;++SlotId)
            {
                const int Standard=Kind(SlotId,1);
                const auto Recovered=Plan(L,Recycle(Standard));
                constexpr int Returns[]={-1,0,0,0,Clasps,Regulator,Optics,Clasps};
                constexpr int Fees[]={0,20,20,20,0,480,420,0};
                if(!Check(Recovered.Output==Returns[SlotId]&&Recovered.Amount==(SlotId==Safe?2:1)&&
                    Recovered.Cost==Fees[SlotId]&&Recovered.ValueOut()<ShopCost(Standard)+Recovered.Cost,
                    FString::Printf(TEXT("cannot profit buying then dismantling standard slot %d"),SlotId)))return;
            }
            // A pair of shop bags used to yield 780 for just 760 on the spool order.
            auto OrderBook=L;
            OrderBook.Returns=1;
            const auto RecoverBag=Plan(L,Recycle(Bag1));
            if(!Check(Fog::Requested(OrderBook)==0&&Fog::Offer(OrderBook)==780&&
                Fog::Offer(OrderBook)<2*(ShopCost(Bag1)+RecoverBag.Cost),
                TEXT("rotation cannot pay for two purchased bags and labour")))return;
            for(int I=100;I<=108;++I)
            {
                const auto Order=Plan(L,I);
                if(!Check(Order.Usable()&&Order.ValueOut()<=Order.ValueIn()&&
                    (!IsGear(Order.Output)||Plan(L,Recycle(Order.Output)).ValueOut()<=Order.ValueIn()),
                    FString::Printf(TEXT("resale and reprocessing have no money loop %d"),I)))return;
            }
            auto* Scratch=NewObject<UFogVoyage>(V->GetOuter());
            Scratch->bLoaded=true;
            auto& Store=Scratch->Ledger;
            for(int SlotId=Pack;SlotId<Slots;++SlotId)
            {
                for(int Tier=1;Tier<=3;++Tier)
                {
                    const int K=Kind(SlotId,Tier);
                    Store=FFogLedger();
                    Store.Equipment[K-Gear]=1;
                    Store.Arrange();
                    const FJob Cut=Plan(Store,Recycle(K));
                    FFogLedger After;
                    FString Why;
                    const auto StartKey=Store.Key();
                    if(!Check(Preview(*Scratch,Cut,After,Why)&&After.Count(K)==0
                        &&After.Count(Cut.Output)==Cut.Amount&&After.Credits==Store.Credits-Cut.Cost
                        &&After.Placed()&&StartKey==Store.Key(),
                        FString::Printf(TEXT("preview dismantling %d preserves original, debits exact cost"),K)))return;
                    if(Cut.Cost>0)
                    {
                        Store.Credits=Cut.Cost-1;
                        if(!Check(!Preview(*Scratch,Cut,After,Why)&&Why.Contains(TEXT("1 CR"))&&Store.Count(K)==1,
                           TEXT("one credit short blocks destructive recovery")))return;
                    }
                }
            }
            Store=FFogLedger();
            Store.Stock[0]=Store.Capacity()-3;Store.Parts[0]=Store.Parts[1]=1;Store.Arrange();
            const auto Old=Store.Key();
            FFogLedger WouldBe;
            FString Reason;
            if(!Check(Store.Placed()&&!Store.Waiting()&&!Preview(*Scratch,Plan(Store,104),WouldBe,Reason)&&
                Reason.Contains(TEXT("放不下"))&&Store.Key()==Old,TEXT("full warehouse rejects six-cell output that frees only three cells")))return;
            Store.Stock[0]=Store.Capacity()-6;Store.Arrange();
            if(!Check(Preview(*Scratch,Plan(Store,104),WouldBe,Reason)&&WouldBe.Count(Bag2)==1&&WouldBe.Waiting()==0&&
                WouldBe.Placed()&&!Store.Count(Bag2),TEXT("just enough room after packing creates a preview, no debit")))return;
            Store.Stock[0]=2;Store.Credits=0;Store.Arrange();
            if(!Check(!Preview(*Scratch,Plan(Store,100),WouldBe,Reason)&&Reason.Contains(TEXT("35 CR"))&&
                Scratch->Borrow()&&Scratch->Selected.Borrowed()&&!Preview(*Scratch,Plan(Store,Recycle(Bag1)),WouldBe,Reason),
                TEXT("out of money and a borrowed set cannot fund or feed production")))return;
            Store.Credits=2200;Scratch->Round.bStarted=true;
            if(!Check(!Preview(*Scratch,Plan(Store,100),WouldBe,Reason),TEXT("no work orders during a live raid")))return;
            if(!Check(Input(EKeys::N),TEXT("single click on fabrication tile")))return;
            Advance();return;
        }
        case 1:
            if(!Check(Page==EFogPage::Fabricate&&Choice==0&&WorkGroup==0&&WorkOrders().Num()==4,
                TEXT("fabrication opens with four processing choices")))return;
            Pic(TEXT("work-empty"));Tap(EKeys::Two);Tap(EKeys::Z);Advance(610);return;
        case 610:
        {
            const auto PackJob=Plan(L,104);
            const auto Inputs=Materials(L,PackJob);
            auto OwnedCloth=L;OwnedCloth.Parts[Cloth-Parts]=1;
            const auto Partial=Materials(OwnedCloth,PackJob);
            const auto Links=Destinations(L,Cloth,104);
            const auto CareJob=Plan(L,MedicalJob(CareBrace));
            const auto CareBatch=Combine(L,CareJob);
            if(!Check(Inputs.Num()==2&&Inputs[0].Kind==0&&Inputs[0].Nominal==3&&Inputs[0].Used==3&&
                Inputs[0].Feeds==TArray<int>{0,1}&&Inputs[1].Kind==1&&Inputs[1].Used==1&&
                Partial.Num()==2&&Partial[0].Nominal==3&&Partial[0].Used==1&&Partial[1].Used==1,
                TEXT("raw material row merges shared inputs; a stocked part removes only its contribution")))return;
            if(!Check(Links.Contains(105)&&Links.Contains(109)&&Links.Contains(MedicalJob(CareBrace))&&
                !Links.Contains(104)&&Destinations(L,Bag2,104).Contains(Bag2+1)&&
                FogWatch::GoalId(CareJob.Id)&&!FogWatch::GoalId(MedicalJob(CareTonic))&&
                CareBatch.Cost==150&&CareBatch.Inputs.Num()==2&&CareBatch.Inputs[0].Count==3&&
                CareBatch.Inputs[1].Count==1,TEXT("reverse links include upgrades, cabin and medical jobs; only real recipes can be pinned")))return;
            if(!Render){Advance(2);return;}
            V->Expected=L.Revision;
            if(!Check(Input(EKeys::F10,Cloth),TEXT("click the actual cloth component in the recipe")))return;
            Advance();return;
        }
        case 611:
            if(!Check(WorkMaterial==Cloth&&Input(EKeys::F11,ComponentJob(Cloth)),TEXT("open a component recipe from its source strip")))return;
            Advance();return;
        case 612:
            if(!Check(WorkTrail==TArray<int32>{104}&&WorkGroup==0&&Choice==0&&L.Recipe==104,
                TEXT("browsing keeps the tracked product and one breadcrumb")))return;
            Pic(TEXT("chain-raw"));Advance(625);return;
        case 625:
            if(!Check(Input(EKeys::F11,105),TEXT("open the actual downstream rig from the cloth output")))return;
            Advance(621);return;
        case 621:
            if(!Check(WorkGroup==1&&Choice==1&&WorkTrail==TArray<int32>{104,100},
                TEXT("the direct cloth recipe links forward to the rig without discarding the pack path")))return;
            Pic(TEXT("chain-rig"));Advance(626);return;
        case 626:
            if(!Check(Input(EKeys::BackSpace),TEXT("return to the source from a mixed rig recipe")))return;
            Advance(622);return;
        case 622:
            if(!Check(WorkGroup==0&&Choice==0&&WorkTrail==TArray<int32>{104},
                TEXT("reverse navigation returns to the component, not the original pack")))return;
            if(!Check(Input(EKeys::F10,0),TEXT("select a real source row")))return;
            Advance(613);return;
        case 613:
            if(!Check(WorkMaterial==0&&Input(EKeys::F8,3),TEXT("advance to more downstream recipes")))return;
            Advance();return;
        case 614:
            if(!Check(WorkMore==3&&Input(EKeys::F11,FogStore::Device+Fog::Carrier),
                TEXT("page two of spool uses opens the actual carrier device")))return;
            Advance(631);return;
        case 631:
            if(!Check(Page==EFogPage::Workshop&&Choice==Fog::Carrier&&WorkMaterial==0&&WorkMore==0&&
                WorkTrail==TArray<int32>{104,100}&&L.Recipe==104&&L.Revision==V->Expected,
                TEXT("the carry device keeps the clicked spool and the tracked backpack")))return;
            Pic(TEXT("chain-device"));Advance(634);return;
        case 634:
            if(!Check(Input(EKeys::F11,100),TEXT("the device links to its original cloth recipe")))return;
            Advance(632);return;
        case 632:
            if(!Check(Page==EFogPage::Fabricate&&WorkGroup==0&&Choice==0&&WorkMaterial==0&&
                WorkTrail==TArray<int32>{104}&&L.Recipe==104&&L.Revision==V->Expected&&Input(EKeys::F8,3),
                TEXT("following a previous recipe collapses the loop without saving or changing the pin")))return;
            Advance();return;
        case 633:
            if(!Check(WorkMore==3&&Input(EKeys::BackSpace),TEXT("one click back to the original product")))return;
            Advance(615);return;
        case 615:
            if(!Check(WorkGroup==1&&Choice==0&&WorkTrail.IsEmpty()&&WorkMore==0&&Input(EKeys::F11,Bag2+1),
                TEXT("return to exact item then open its actual upgrade")))return;
            Advance(629);return;
        case 629:
            if(!Check(Page==EFogPage::Bench&&Choice==Pack&&UpgradeTo==3&&WorkTrail==TArray<int32>{104}&&Input(EKeys::N),
                TEXT("pack upgrade opens at the right tier and returns using the recipe button")))return;
            Advance(630);return;
        case 630:
            if(!Check(Page==EFogPage::Fabricate&&WorkGroup==1&&Choice==0&&WorkTrail.IsEmpty()&&Input(EKeys::Five),
                TEXT("return to exact item and enter medical catalogue")))return;
            Advance(616);return;
        case 616:
            if(!Check(WorkGroup==4&&WorkOrders().Num()==5&&WorkOrders().Contains(MedicalJob(CareBrace))&&
                Input(EKeys::F9,WorkOrders().IndexOfByKey(MedicalJob(CareBrace))),TEXT("choose brace among five supported medical recipes")))return;
            Advance();return;
        case 617:
            Pic(TEXT("chain-care"));Advance(627);return;
        case 627:
            if(!Check(WorkOrders().IsValidIndex(Choice)&&WorkOrders()[Choice]==MedicalJob(CareBrace)&&
                Input(EKeys::F9,WorkOrders().IndexOfByKey(MedicalJob(CareGauze))),TEXT("choose unprocessed dressing from the medical list")))return;
            Advance(623);return;
        case 623:
            Pic(TEXT("chain-gauze"));Advance(628);return;
        case 628:
            if(!Check(WorkOrders().IsValidIndex(Choice)&&WorkOrders()[Choice]==MedicalJob(CareGauze)&&
                Input(EKeys::F9,WorkOrders().IndexOfByKey(MedicalJob(CareSeal))),TEXT("check pressure wrap card")))return;
            Advance(635);return;
        case 635:
            if(!Check(WorkOrders().IsValidIndex(Choice)&&WorkOrders()[Choice]==MedicalJob(CareSeal)&&
                Input(EKeys::F9,WorkOrders().IndexOfByKey(MedicalJob(CareFlush))),TEXT("check wound cleaner card")))return;
            Advance();return;
        case 636:
            if(!Check(WorkOrders().IsValidIndex(Choice)&&WorkOrders()[Choice]==MedicalJob(CareFlush)&&
                Input(EKeys::F9,WorkOrders().IndexOfByKey(MedicalJob(Patch))),TEXT("check first aid card")))return;
            Advance();return;
        case 637:
            if(!Check(WorkOrders().IsValidIndex(Choice)&&WorkOrders()[Choice]==MedicalJob(Patch)&&
                L.Recipe==104&&L.Revision==V->Expected,TEXT("all medical details preserve tracked pack and stock")))return;
            Pic(TEXT("chain-kit"));Advance();return;
        case 638:
            if(!Check(Input(EKeys::F9,WorkOrders().IndexOfByKey(MedicalJob(CareBrace))),TEXT("return from direct recipe to manufactured brace")))return;
            Advance(624);return;
        case 624:
            if(!Check(WorkOrders().IsValidIndex(Choice)&&WorkOrders()[Choice]==MedicalJob(CareBrace)&&Input(EKeys::C),
                TEXT("read the combined quote on medical ingredients")))return;
            Advance(618);return;
        case 618:
            if(!Check(bProcessMissing&&WorkPending==INDEX_NONE&&Input(EKeys::V)&&V->Expected==L.Revision&&L.Credits==1800,
                TEXT("path browsing does not purchase, pin over an order, or charge the ledger")))return;
            Advance(2);return;
        case 2:
        {
            if(!Check(L.Recipe==104&&L.Needed(0)==3&&L.Needed(1)==1&&L.Needed(Cloth)==1&&L.Needed(Clasps)==1&&
                ShortGoal(L).Contains(TEXT("0/3")),TEXT("component route expands to three spools and a stamp")))return;
            Pic(TEXT("pack-order"));
            auto Batch=L;Batch.Stock={3,2,1,1,1,1,1,1};
            if(!Check(V->Commit(Batch)&&L.LastPart(0)&&!L.LastPart(1),TEXT("reserve exact raw contributors, not surplus")))return;
            Tap(EKeys::Tab);Advance();return;
        }
        case 3:
            if(!Check(Page==EFogPage::Warehouse&&Stashed(0),TEXT("locate spool in restored grid")))return;
            V->Expected=L.Revision;Advance();return;
        case 4:
            Pic(TEXT("work-shelf"));Tap(EKeys::Enter);
            if(!Check(Page==EFogPage::Warehouse&&L.Stock[0]==3&&L.Revision==V->Expected,TEXT("materials cannot be sold from fitting")))return;
            Tap(EKeys::B);Advance(401);return;
        case 401:
            if(!Check(Page==EFogPage::Market&&Input(EKeys::F8,L.Shelves.IndexOfByPredicate([](const auto& T){return T.Kind==0;})),
                TEXT("click the real spool on the seller side of the market")))return;
            V->Report=TEXT("已买入");Tap(EKeys::Enter);Advance(5);return;
        case 5:
            if(!Check(Page==EFogPage::SellConfirm&&SaleItem==0&&L.Revision==V->Expected,TEXT("selling needed spool requires review")))return;
            Pic(TEXT("part-guard"));Advance(450);return;
        case 450:
            Tap(EKeys::ThumbMouseButton);Advance(405);return;
        case 405:
            if(!Check(Page==EFogPage::Market&&bSelling&&L.Shelves.IsValidIndex(OfferRow)&&
                L.Shelves[OfferRow].Kind==0&&V->Report.IsEmpty()&&L.Revision==V->Expected,TEXT("seller highlight restored on mouse back")))return;
            ShelfTop=3;V->Report=TEXT("已买入");Tap(EKeys::Y);Advance(6);return;
        case 6:
            if(!Check(Page==EFogPage::SellConfirm&&SaleItem<0&&L.Stock[0]==3&&L.Revision==V->Expected,
                TEXT("cancel single sale then review bulk sale without losing stock")))return;
            Pic(TEXT("batch-guard"));Advance(460);return;
        case 460:
            if(!Check(Input(EKeys::Escape),TEXT("use the on-screen sale cancel action")))return;
            Advance(406);return;
        case 406:
            if(!Check(Page==EFogPage::Market&&bSelling&&L.Shelves.IsValidIndex(OfferRow)&&
                L.Shelves[OfferRow].Kind==0&&V->Report.IsEmpty()&&ShelfTop==3&&L.Stock[0]==3&&L.Revision==V->Expected,
                TEXT("bulk cancellation preserves stock, scroll and selection")))return;
            ShelfTop=0;Tap(EKeys::N);Tap(EKeys::V);Advance(7);return;
        case 7:
            if(!Check(WorkGroup==1&&WorkOrders()[Choice]==104&&Input(EKeys::F),
                TEXT("use missing part shortcut from pinned order")))return;
            Advance();return;
        case 8:
            if(!Check(WorkGroup==0&&Choice==0&&Input(EKeys::X),TEXT("open spool consumption review")))return;
            Advance();return;
        case 9:
            if(!Check(WorkPending==100&&L.Revision==V->Expected,TEXT("review does not charge")))return;
            Pic(TEXT("cloth-review"));Tap(EKeys::Escape);Tap(EKeys::Enter);Advance();return;
        case 10:
            if(!Check(WorkPending==-1&&L.Count(0)==3&&L.Revision==V->Expected,TEXT("cancelled order ignores stale enter")))return;
            Tap(EKeys::X);Tap(EKeys::Enter);Tap(EKeys::Enter);Advance();return;
        case 11:
            if(!Check(L.Credits==1765&&L.Count(0)==1&&L.Needed(0)==1&&L.Count(Cloth)==1&&L.Revision==V->Expected+1&&
                !V->Fabricate(100,V->Expected),TEXT("single cloth order; nested pin discounts existing cloth and repeated confirm")))return;
            Tap(EKeys::V);Tap(EKeys::G);Tap(EKeys::X);Tap(EKeys::Enter);Tap(EKeys::V);Advance();return;
        case 12:
            if(!Check(WorkGroup==1&&L.Count(Clasps)==1&&!L.Count(0)&&!L.Needed(0)&&L.Count(1)==1&&L.Credits==1710,
                TEXT("clasps have one stamp and one spool as inputs, no double counting")))return;
            Tap(EKeys::X);Advance();return;
        case 13:
            if(!Check(WorkPending==104,TEXT("assembly staged")))return;
            Pic(TEXT("pack-review"));Tap(EKeys::Enter);Tap(EKeys::Enter);Advance();return;
        case 14:
            if(!Check(L.Count(Bag1)==1&&L.Count(Bag2)==1&&L.Recipe==-1&&L.Credits==1630&&
                !L.Count(Clasps)&&!L.Count(Cloth)&&L.Placed()&&V->Choose(Pack,2)&&!V->Fabricate(Recycle(Bag2),L.Revision),
                TEXT("new pack uses only parts and cannot be salvaged while equipped")))return;
            Tap(EKeys::Four);Advance();return;
        case 15:
            if(!Check(WorkGroup==3&&WorkOrders().Num()==5&&Input(EKeys::F9,1),TEXT("single selection in salvage list")))return;
            Advance();return;
        case 16:
            if(!Check(WorkOrders()[Choice]==Recycle(Bag2)&&V->Choose(Pack,0),TEXT("unselect correct recovered tier")))return;
            Tap(EKeys::X);Advance();return;
        case 17:
            Pic(TEXT("recycle-review"));Tap(EKeys::Enter);Tap(EKeys::Enter);Advance();return;
        case 18:
            if(!Check(L.Count(Bag1)==1&&!L.Count(Bag2)&&L.Count(Cloth)==1&&L.Credits==1630&&
                V->Fabricate(102,L.Revision)&&V->Fabricate(103,L.Revision)&&L.Credits==1450&&!L.Count(2)&&!L.Count(3)&&!L.Count(4)&&!L.Count(5),
                TEXT("recovered cloth plus new optics and regulator, all six ingredients conserved")))return;
            Tap(EKeys::Three);Tap(EKeys::Z);Tap(EKeys::X);Advance();return;
        case 19:
            if(!Check(L.Recipe==109&&WorkPending==109&&L.Capacity()==1280,TEXT("ship installation still optional")))return;
            Pic(TEXT("rack-review"));Tap(EKeys::Enter);Tap(EKeys::Enter);Advance();return;
        case 20:
            if(!Check(L.Capacity()==1296&&L.Tier==0&&L.Workshop==1&&!L.Count(Cloth)&&!L.Count(Optics)&&!L.Count(6)&&
                !V->Fabricate(109,L.Revision)&&!V->PinRecipe(109)&&L.Credits==1170&&L.Recipe==-1&&
                V->Fabricate(Recycle(Bag1),L.Revision)&&V->Fabricate(101,L.Revision)&&L.Credits==1095,
                TEXT("rack fitted once; unused standard pack yields one spool")))return;
            Tap(EKeys::Down);Tap(EKeys::X);Advance();return;
        case 21:
            Pic(TEXT("loom-review"));Tap(EKeys::Enter);Advance();return;
        case 22:
            if(!Check(L.Workshop==3&&L.Credits==735&&L.Quantity()==0&&L.Parts==TArray<int32>{0,0,0,0}&&
                !V->Fabricate(110,L.Revision)&&V->Buy(Bag1)&&V->Fabricate(Recycle(Bag1),L.Revision)&&
                V->Fabricate(100,L.Revision)&&L.Credits==300&&L.Count(Cloth)==1&&!L.Count(0),
                TEXT("loom consumes regulator clasps black box once; new cloth uses one spool")))return;
            OpenOrder(Bag2);Tap(EKeys::Z);Advance();return;
        case 23:
            if(!Check(Page==EFogPage::Bench&&Choice==Pack&&L.Recipe==Bag2&&L.Placed()&&!L.Waiting(),
                TEXT("normal upgrade route still pin-able")))return;
            Pic(TEXT("upgrade-pin"));Advance();return;
        default:EndBench();return;
    }
}
#endif
