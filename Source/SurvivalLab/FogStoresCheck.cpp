#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "FogStockModels.h"
#include "FogPointerCheck.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "ImageUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
// Follows the player UI. The explicit material fixture is confined to this
// test profile. Coordinates may be shortened here; LineWalk covers traversal.
void ARidgeController::StoresBench()
{
    using namespace FogStore;
    auto* V=Voyage();
    auto* Ch=Runner();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    if(!V||!Ch||bChangingWorld||Stage==9999||Elapsed<.37f)return;
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeGunDesk"))){RifleBenchCheck();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeStaging"))){StagingBench();return;}
    auto& L=V->Ledger;auto& S=V->Round;
    auto& Q=V->Selected;
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    auto Test=[&](bool OK,const FString& What)
    {
        Require(OK,What);
        if(!OK)
        {
            UE_LOG(LogTemp,Display,TEXT("STORES_STOP phase=%d stage=%d page=%d choice=%d revision=%d load=%d report=%s"),
                   V->Phase,Stage,int(Page),Choice,L.Revision,L.Total(),*V->Report);
            EndBench();
        }
        return OK;
    };
    auto KeyPress=[&](FKey Button){BenchTaps.Add(Button);};
    auto Pic=[&](const TCHAR* Stem){if(Render)TakeFrame(Stem);};
    auto Hit=[&](FKey Key,int32 Index,bool Pin=false)
    {
        if(!Render||!H)return false;
        for(const auto& B:H->Buttons)
        {
            if(B.Key!=Key||B.Index!=Index||B.bNav||(Pin!=(B.Size.X==22&&B.Size.Y==22)))continue;
            const auto Pt=B.P+B.Size*.5;
            if(!H->DispatchClick(Pt.X*H->Scale+H->Left,Pt.Y*H->Scale+H->Top))return false;
            if(Pin)MoveFitDrag(Pt,true);
            return true;
        }
        return false;
    };
    auto CheckShelf=[&]()
    {
        if(!Render)return true;
        TArray<FColor> P;
        if(!H||!H->Rack||!H->RackSurface||H->PendingDisplays.Num()||
           !H->Rack->GameThread_GetRenderTargetResource()->ReadPixels(P))
        {
            UE_LOG(LogTemp,Error,TEXT("Rack not ready phase=%d remaining=%d"),int(V->Phase),H?H->PendingDisplays.Num():-1);
            return false;
        }
        const TCHAR* Expected[]={TEXT("SM_BellShort32"),TEXT("SM_PierShort32")};
        for(int J=0;J<2;++J)
        {
            const int Id=FogStore::Model(FogStore::Sidearms+J);
            if(!H->Samples.IsValidIndex(Id)||!H->Samples[Id])return false;
            const UStaticMesh* Piece=H->Samples[Id]->GetStaticMesh();
            if(!Piece||Piece->GetName()!=Expected[J])return false;
        }
        const int Wd=H->Rack->SizeX,N=Wd/Dispatch::Side;
        if(P.Num()!=Wd*Wd||N<32)return false;
        bool Complete=true;
        for(int I=0;I<UE_ARRAY_COUNT(Dispatch::Names);++I)
        {
            int Edges=0;
            for(int Y=4;Y<N-4;Y+=3)for(int X=4;X<N-4;X+=3)
            {
                const int J=(Y+N*(I/Dispatch::Side))*Wd+X+N*(I%Dispatch::Side);
                Edges+=FMath::Abs(int(P[J].G)-int(P[J-3].G))>12;
            }
            if(Edges<40){UE_LOG(LogTemp,Error,TEXT("Missing shelf %d (%s): %d edges"),I,Dispatch::Names[I],Edges);Complete=false;}
        }
        // A neutral fallback shader can pass the edge check on all 110
        // silhouettes. The printed red stripe on the IC box must survive
        // every level travel, not just the cold start in Display.
        int Red=0;
        for(int Y=N/4;Y<3*N/4;++Y)for(int X=N/4;X<3*N/4;++X)
        {
            const auto& C=P[Y*Wd+6*N+X];
            Red+=int(C.R)>int(C.G)+32&&int(C.R)>int(C.B)+32;
        }
        if(Red<=6)
        {
            UE_LOG(LogTemp,Error,TEXT("Missing colour on shelf after travel, IC stripe has %d samples"),Red);
            Complete=false;
        }
        // Retain a diagnostic readback only for an isolated proof. The
        // render target uses inverse alpha for compositing inside the game.
        FString Group;
        if(FParse::Value(FCommandLine::Get(),TEXT("RidgeProofGroup="),Group)&&!Group.IsEmpty())
        {
            for(TCHAR C:Group)if(!FChar::IsAlnum(C)&&C!='-'&&C!='_')return false;
            const auto Folder=FPaths::ProjectSavedDir()/TEXT("RidgeProof")/Group.Left(48);
            IFileManager::Get().MakeDirectory(*Folder,true);
            for(FColor& C:P)C.A=255;
            TArray64<uint8> Encoded;
            FImageUtils::PNGCompressImageArray(Wd,Wd,TArrayView64<const FColor>(P.GetData(),P.Num()),Encoded);
            const FString Plate=Folder/FString::Printf(TEXT("worktop-atlas-%02d.png"),int(V->Phase));
            if(Encoded.IsEmpty()||!FFileHelper::SaveArrayToFile(Encoded,*Plate))
            {
                UE_LOG(LogTemp,Error,TEXT("Could not write rack evidence %s"),*Plate);
                return false;
            }
        }
        return Complete;
    };
    auto Outfit=[&](const FFogEquipment& GearSet)
    {
        if(Ch->WornCode!=GearSet.Appearance()||Ch->WornMask!=GearSet.Wardrobe()||
           Ch->Wearables.Num()!=Slots||!Ch->LinkProp||Ch->LinkProp->IsVisible()!=(GearSet.Rank[0]!=0))return false;
        for(int I=0;I<Slots;++I)
        {
            const int R=GearSet.Rank[I];
            const FString ModelId=Dispatch::Names[OutfitModel(I,R)];
            if(!I)
            {
                if(R&&Ch->LinkProp->GetStaticMesh()->GetName()!=TEXT("SM_")+ModelId)return false;
                continue;
            }
            auto* Layer=Ch->Wearables[I].Get();
            if(bool(R)!=IsValid(Layer))return false;
            if(!R)continue;
            if(!Layer->IsRegistered()||!Layer->IsVisible()||Layer->GetAttachParent()!=Ch->GetMesh()||
                Layer->LeaderPoseComponent.Get()!=Ch->GetMesh()||Layer->GetSkeletalMeshAsset()->GetName()!=TEXT("SK_")+ModelId)return false;
        }
        return true;
    };
    if(!InFog())
    {
        if(Stage==0&&!Test(V->SlotName(0).StartsWith(TEXT("Test_Fog_Stores_"))&&!V->bWriteBlocked,
                   TEXT("only isolated gear slots are accessible")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeCheckout")))
        {
#include "FogCheckoutCheck.inl"
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeReceipt")))
        {
            const int K=Kind(Helmet,1);
            auto Select=[&](){return Hit(EKeys::F8,L.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==K;}));};
            const int AfterBuy=1800-ShopCost(K),Payout=ConsignValue(K,FFogSpec{});
            switch(Stage)
            {
                case 0:
                    ViewPage(EFogPage::Market);PickRow(Helmet);
                    if(!Test(L.Credits==1800&&!L.Count(K)&&Choice==Helmet,TEXT("new customer starts with no helmet")))return;
                    break;
                case 1: KeyPress(EKeys::Enter);break;
                case 2:
                    if(!Test(L.Count(K)==1&&L.Credits==AfterBuy&&V->Report.Contains(TEXT("已买入"))&&
                        V->Report.Contains(FString::Printf(TEXT("余额 %d CR"),AfterBuy)),TEXT("purchase receipt shows actual post debit balance")))return;
                    Pic(TEXT("receipt-buy"));break;
                case 3:
                    if(!Test(Select()&&bSelling&&V->Report.IsEmpty(),TEXT("select the purchased item to view competing offers")))return;
                    break;
                case 4: Pic(TEXT("receipt-sell"));break;
                case 5:
                    if(!Test(Hit(EKeys::H,-1)&&L.Listings.Num()==1&&L.Credits==AfterBuy&&!L.Count(K)&&
                        V->Report.Contains(FString::Printf(TEXT("待收 %d CR"),Payout)),TEXT("consignment is pending until settlement")))return;
                    V->Expected=L.Revision;break;
                case 6:
                {
                    Pic(TEXT("receipt-listed"));
                    auto Paid=L;
                    if(!Test(Paid.SettleListings()==Payout&&Paid.SettleListings()==0&&Paid.Credits==AfterBuy+Payout&&L.Credits==AfterBuy,
                       TEXT("the shown amount can only be collected once, original listing still pending")))return;
                    break;
                }
                case 7:
                    if(!Test(Hit(EKeys::F11,0)&&L.Count(K)==1&&L.Listings.IsEmpty()&&L.Credits==AfterBuy&&
                        V->Report.Contains(TEXT("已撤回")),TEXT("recalling returns one item and pays nothing")))return;
                    break;
                case 8: Pic(TEXT("receipt-recall"));break;
                case 9:
                    if(!Test(!V->RecallListing(0,V->Expected)&&!V->Report.Contains(TEXT("已撤回"))&&L.Credits==AfterBuy&&
                        L.Revision==V->Expected+1&&Select(),TEXT("a stale recall cannot show success twice")))return;
                    break;
                case 10: KeyPress(EKeys::Enter);break;
                case 11:
                    if(!Test(L.Count(K)==0&&L.Credits==AfterBuy+Resale(K,FFogSpec{})&&
                        V->Report.Contains(TEXT("已回收"))&&V->Report.Contains(FString::Printf(TEXT("余额 %d CR"),L.Credits)),
                        TEXT("immediate sale has the exact balance now")))return;
                    Pic(TEXT("receipt-cash"));break;
                case 12:
                {
                    auto Poor=L;Poor.Credits=1;
                    if(!Test(V->Commit(Poor),TEXT("one credit fixture for refusal")))return;
                    PickRow(Helmet);KeyPress(EKeys::Enter);break;
                }
                case 13:
                    if(!Test(!L.Count(K)&&L.Credits==1&&V->Report.Contains(FString::Printf(TEXT("还缺 %d CR"),ShopCost(K)-1))&&
                        !V->Report.Contains(TEXT("已买入")),TEXT("insufficient funds show real shortage without an old success")))return;
                    Pic(TEXT("receipt-short"));break;
                default: EndBench();return;
            }
            Advance();return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeDeskNumbers")))
        {
#include "FogDeskNumbers.inl"
            return;
        }
        const int MixedKey=Supply(2,4);
        const FFogSpec OrderA=FFogSpec::Magazine(6),OrderB=FFogSpec::Magazine(3);
        auto TwoOrders=[&]()
        {
            return L.Placed()&&L.Count(MixedKey)==2&&L.HasPiece(MixedKey,OrderA)&&L.HasPiece(MixedKey,OrderB)&&
                FindPiece(L.Shelves,MixedKey,OrderA)>=0&&FindPiece(L.Shelves,MixedKey,OrderB)>=0;
        };
        auto MixedLedger=[&]()
        {
            auto Stock=L;
            if(!Test(Stock.Deposit(Supply(1,2))&&Stock.Deposit(Supply(2,2,true))&&Stock.Deposit(MixedKey,OrderB)&&
                !Stock.Deposit(MixedKey,FFogSpec::Magazine(27))&&!Stock.Deposit(Mag,OrderB)&&V->Commit(Stock),
                TEXT("stock one plain shell, two impact rounds and one mixed shell, reject impossible orders")))return;
            if(!Test(V->Refill(2)&&TwoOrders()&&!L.Count(Supply(2,2,true))&&L.Count(RifleFull)==2,
                TEXT("bulk loading adds two impact rounds to penetrators and leaves the other mixed shell untouched")))return;
            const int Index=FindPiece(L.Shelves,MixedKey,OrderA);
            if(!Test(V->AddSupply(MixedKey,Index)&&Q.Pouches.Num()==1&&Q.LayersAt(0)==6&&
                L.Wearing.Pockets.Num()==1&&L.Wearing.Pockets[0].State==OrderA&&FindPiece(L.Shelves,MixedKey,OrderB)>=0,
                TEXT("choose the mixed shell by state and slot rather than the first magazine of equal count")))return;
            const auto SelectedShell=Q.PocketGrid().Tiles[0];
            const int Before=L.Revision;
            if(!Test(V->ChangeAmmo(SelectedShell,true,true)&&Q.Pouches[0]==Mag&&!Q.LayersAt(0)&&
                !V->ChangeAmmo(SelectedShell,true,true)&&L.Revision==Before+1&&L.Count(Supply(1,2,true))==1&&
                L.Count(Supply(2,2,true))==1&&L.Count(MixedKey)==1,
                TEXT("unload mixed contents separately, reject duplicate request and preserve the second shell")))return;
            if(!Test(V->ChangeAmmo(Q.PocketGrid().Tiles[0],true,false,1)&&Q.Pouches[0]==Supply(1,2)&&
                V->ChangeAmmo(Q.PocketGrid().Tiles[0],true,false,2)&&Q.Pouches[0]==MixedKey&&Q.LayersAt(0)==6,
                TEXT("manual choice of two packet types rebuilds the original worn sequence")))return;
            const int Wallet=L.Credits;
            if(!Test(Resale(MixedKey,OrderA)==58&&Resale(MixedKey,OrderB)==46&&
                V->Trade(MixedKey,FindPiece(L.Shelves,MixedKey,OrderB))&&L.Credits==Wallet+46&&
                L.Count(MixedKey)==1&&Q.LayersAt(0)==6&&L.Wearing.Pockets[0].State==OrderA&&
                !V->Trade(MixedKey)&&L.Credits==Wallet+46,
                TEXT("pay for actual rounds, sell the shelf twin only and reject the worn shell")))return;
            auto Restock=L;
            if(!Test(Restock.Deposit(MixedKey,OrderB)&&V->Commit(Restock),
                TEXT("return a second mixed magazine before testing save and sort")))return;
            auto Bare=Q;Bare.RemovePocket(0);
            if(!Test(V->SetFit(Bare)&&V->Sort()&&TwoOrders()&&Q.Pouches.IsEmpty()&&L.Count(RifleFull)==2,
                TEXT("both mixed shells survive stow, sorting and rotated save slots")))return;
            auto Offer=L;
            if(!Test(Offer.Deposit(MixedKey,OrderA)&&V->Commit(Offer)&&
                V->Trade(MixedKey,FindPiece(L.Shelves,MixedKey,OrderA),true)&&TwoOrders()&&
                L.Listings.Num()==1&&L.Listings[0].State==OrderA&&L.Credits==Wallet+46,
                TEXT("third mixed shell listed for later, no immediate credit or replacement of the twins")))return;
            EndBench();
        };
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeStoresRead")))
        {
            if(!Test(V->Slot>=0&&L.Placed()&&L.Expeditions==3&&L.Returns==2&&L.Count(Kind(Safe,3))==1&&
                L.Count(Kind(Primary,3))==0&&L.Count(Kind(Pack,3))==0&&Q.Rank[Headset]==1&&!Q.Rank[Primary]&&!Q.Rank[Pack]&&L.Count(Kind(Headset,1))==1&&L.Count(1)==3&&L.Count(3)==1&&L.Count(RifleFull)==2&&Q.Pouches.IsEmpty(),
                TEXT("another process restores the exact owned set, safe and secured goods after loss and a loan return")))return;
            if(!Test(TwoOrders(),TEXT("new process reads both mixed shells and their original different firing orders")))return;
            if(!Test(L.Listings.Num()==1&&L.Listings[0].Kind==MixedKey&&L.Listings[0].State==OrderA&&
                V->RecallListing(0,L.Revision)&&L.Listings.IsEmpty()&&L.Count(MixedKey)==3&&
                L.Shelves.FilterByPredicate([&](const auto& T){return T.Kind==MixedKey&&T.State==OrderA;}).Num()==2,
                TEXT("cold recovery can recall the exact firing order without modifying the other magazine")))return;
            for(int I:{0,1})
            {
                const auto* File=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(I),0));
                if(!Test(File&&File->Format==14&&File->Ledger.Placed()&&File->Stamp==File->Ledger.Key()&&
                    File->Ledger.Count(Kind(Safe,3))==1,TEXT("both rotated saves contain a valid grid and one vault")))return;
            }
            EndBench();return;
        }
        if(V->Phase==0)
        {
            if(Stage==0)
            {
                FFogGrid Start(16,1280);
                if(!Test(V->Slot<0&&L.Revision==0&&L.Credits==1800&&L.Count(RifleFull)==3&&L.Count(Box)==2&&
                    Q.Empty()&&!V->CanBorrow()&&L.Capacity()==1280&&Start.Restore(L.Shelves)&&Start.Used()==36&&L.Total()==10,
                    TEXT("bare new runner, finite starter supplies and 36/1280 real cells")))return;
                FFogGrid Space(5,14);
                if(!Test(Space.Place({Kind(Primary,1),0})&&Space.Place({Box,4})&&!Space.Insert(Kind(Pack,1))&&
                    !Space.Move(1,3,false)&&!Space.Move(0,1,true)&&Space.Tiles[1].Cell==4&&Space.Used()==9,
                    TEXT("reject overlapping, rotated out of bounds and noncontiguous placements atomically")))return;
                TSet<int32> Looks;
                for(int I=0;I<Slots;++I)for(int G=1;G<=3;++G)Looks.Add(OutfitModel(I,G));
                if(!Test(Looks.Num()==24&&SafeCells(3)==6&&RigCells(2)==8&&PackSize(2)==25,
                    TEXT("24 distinct models and functional equipment tiers")))return;
                KeyPress(EKeys::Tab);Advance();return;
            }
            if(Stage==1)
            {
                const int Index=L.Shelves.IndexOfByPredicate([](const auto& T){return T.Kind==Kind(Primary,1);});
                if(!Test(Page==EFogPage::Warehouse&&Index>=0,TEXT("starter inventory displayed")))return;
                if(Render)
                {
                    if(!Test(H&&H->BoardPage==Page&&H->CellSide>0&&H->Board.Tiles==L.Shelves,TEXT("rendered board and save grid agree")))return;
                    auto Mouse=[&](int Cell){return H->BoardAt+FVector2D((Cell%DepotWidth+.5)*H->CellSide,(Cell/DepotWidth+.5)*H->CellSide);};
                    auto Grab=[&](){return H->BeginDrag(this,Mouse(L.Shelves[Index].Cell));};
                    if(!Test(Grab(),TEXT("begin real inventory drag")))return;
                    H->ReleaseDrag(this,Mouse(79));
                    if(!Test(L.Revision==0&&Grab(),TEXT("bad drop kept original tile and revision")))return;
                    FogKey(EKeys::R);
                    H->ReleaseDrag(this,Mouse(46));
                }
                else
                {
                    FFogGrid Grid(16,1280);auto Next=L;
                    if(!Test(Grid.Restore(L.Shelves)&&Grid.Move(Index,46,true),TEXT("rotate and move in the inventory")))return;
                    Next.Shelves=Grid.Tiles;V->Commit(Next);
                }
                if(!Test(L.Shelves[Index].Cell==46&&L.Shelves[Index].bTurned&&L.Revision==1&&L.Placed(),
                         TEXT("valid rotation is saved exactly once")))return;
                Advance();return;
            }
            if(Stage==2)
            {
                Pic(TEXT("kit-00-grid"));
                if(Render)
                {
                    const auto* VestTile=H->Board.Tiles.FindByPredicate([](const auto& T){return T.Kind==Kind(Vest,1);});
                    const auto* VestSlot=H->Buttons.FindByPredicate([](const auto& B){return B.Key==EKeys::F9&&B.Index==Vest&&!B.bPin;});
                    if(!Test(VestTile&&VestSlot&&H->CellSide==22.5f&&H->QuickSide==22.5f&&H->FitSurface,
                        TEXT("fitting body, quick pockets and locker use one screen and one 16-column cell scale")))return;
                    const auto Start=H->BoardAt+FVector2D(VestTile->Cell%DepotWidth+.5,VestTile->Cell/DepotWidth+.5)*H->CellSide;
                    if(!Test(H->BeginDrag(this,Start),TEXT("grab real armor from locker")))return;
                    H->ReleaseDrag(this,VestSlot->P+VestSlot->Size*.5);
                    if(!Test(Q.Rank[Vest]==1&&L.Count(Kind(Vest,1))==1&&!V->LockerItems().Contains(*VestTile)&&
                        L.Revision==1&&L.Credits==1800&&V->FitReady()&&V->SetFit({}),
                        TEXT("wearing a starter piece hides one reserved tile and neither sells nor buys it")))return;
                    SyncFitting();FocusFitting(true);Choice=0;
                }
                KeyPress(EKeys::B);
                for(int I=0;I<4;++I)KeyPress(EKeys::Down);
                KeyPress(EKeys::Enter);KeyPress(EKeys::Down);KeyPress(EKeys::Enter);KeyPress(EKeys::Down);KeyPress(EKeys::Enter);
                Advance();return;
            }
            if(Stage==3)
            {
                if(!Test(Page==EFogPage::Market&&L.Count(Kind(Helmet,1))==1&&L.Count(Kind(Headset,1))==1&&
                    L.Count(Kind(Mask,1))==1&&L.Credits==720&&L.Revision==4&&!V->Buy(Kind(Safe,1))&&L.Credits==720,
                    TEXT("purchase the three wearables; insufficient funds cannot spend")))return;
                if(!Test(!V->Forge(Pack,2)&&L.Revision==4,TEXT("missing ingredients cannot consume the original bag")))return;
                KeyPress(EKeys::E);KeyPress(EKeys::X);Advance();return;
            }
            if(Stage==4)
            {
                if(!Test(Page==EFogPage::Loadout&&Q.Wardrobe()==255&&Outfit(Q)&&Q.Pouches.Num()==3&&
                    L.Revision==4&&V->FitReady(),TEXT("eight fitted items and three reserves without billing twice")))return;
                if(Render)
                {
                    if(!Test(H&&H->FitSurface&&H->FitLens&&Hit(EKeys::F9,Safe)&&Choice==Safe&&FitYaw==180.f&&
                        Hit(EKeys::F9,Vest,true)&&Choice==Vest&&!bFitDrag&&FitYaw==0&&Hit(EKeys::F9,Mask),
                        TEXT("garment cards reveal the back; projected torso pin beats central drag region")))return;
                    if(!Test(Hit(EKeys::F12,-1)&&bFitDrag,TEXT("background drag starts in character area")))return;
                    Inject(EKeys::LeftMouseButton,false);
                }
                Pic(TEXT("kit-01-light"));PickRow(Vest);KeyPress(EKeys::Three);Advance(50);return;
            }
            if(Stage==50)
            {
                if(!Test(CompareTier==3&&Q.Rank[Vest]==1&&Outfit(Q)&&L.Revision==4,TEXT("preview does not equip or charge")))return;
                Pic(TEXT("kit-compare"));
                KeyPress(EKeys::Enter);Advance();return;
            }
            if(Stage==51)
            {
                if(!Test(!CompareTier&&Q.Rank[Vest]==1,TEXT("leave comparison safely")))return;
                KeyPress(EKeys::Three);KeyPress(EKeys::K);Advance();return;
            }
            if(Stage==52)
            {
                if(!Test(UpgradeTo==3&&Choice==Vest&&Page==EFogPage::Bench,TEXT("matching recipe")))return;
                KeyPress(EKeys::E);Advance(5);return;
            }
            if(Stage==5)
            {
                if(Render)
                {
                    if(!Test(!bFitDrag,TEXT("releasing mouse ends orbit")))return;
                    if(!Test(Hit(EKeys::F12,-1)&&bFitDrag,TEXT("second orbit starts")))return;
                    ResetHeld();
                    if(!Test(!bFitDrag,TEXT("focus loss reset stops drag even outside viewport")))return;
                }
                if(!Test(V->Choose(Vest,0),TEXT("detach vest without losing rig")))return;
                SyncFitting();PickRow(Rig);KeyPress(EKeys::C);
                BeginFitDrag({680,480});MoveFitDrag({608,480},true);Advance();return;
            }
            if(Stage==6)
            {
                if(!Test(bInspectFit&&FitYaw==-45.f&&!bFitDrag&&Outfit(Q)&&!Ch->Wearables[Vest]&&Ch->Wearables[Rig],
                    TEXT("a solo rig has its own harness; orbit and close inspection work")))return;
                Pic(TEXT("kit-02-rig"));KeyPress(EKeys::C);KeyPress(EKeys::Home);Advance();return;
            }
            if(Stage==7||Stage==9)
            {
                const int Tier=Stage==7?2:3;
                if(Tier==2&&!Test(V->Choose(Vest,1),TEXT("refit vest")))return;
                for(int I=0;I<Slots;++I)
                {
                    if(I==Primary)
                    {
                        const auto Old=L.Key();
                        const int Origin=Kind(Primary,Tier-1),ModelId=Kind(Primary,Tier);
                        auto BuySet=L;BuySet.Credits+=ShopCost(ModelId)-Resale(Origin);
                        if(!Test(!V->Forge(I,Tier)&&!V->PinRecipe(ModelId)&&L.Key()==Old&&
                            V->Commit(BuySet)&&V->Choose(I,0)&&V->Trade(Origin)&&V->Buy(ModelId)&&V->Choose(I,Tier)&&
                            L.Count(ModelId)==1&&!L.Count(Origin)&&Q.Rank[I]==Tier&&L.Credits==720&&L.Quantity()==0,
                            TEXT("no whole-item upgrades, real sale, model purchase and independent fit")))return;
                        continue;
                    }
                    const auto& Plan=Pattern(I,Tier);
                    // Just enough raw stock to try this ONE recipe. No gear is granted.
                    auto Batch=L;Batch.Credits+=Plan.Cost;
                    Batch.Stock[Plan.A]+=Plan.Need;++Batch.Stock[Plan.B];
                    if(!Test(V->Commit(Batch)&&V->Forge(I,Tier)&&L.Count(Kind(I,Tier))==1&&
                            L.Count(Kind(I,Tier-1))==0&&L.Quantity()==0&&L.Credits==720&&Q.Rank[I]==Tier&&
                            !V->Forge(I,Tier),FString::Printf(TEXT("consume only owned materials and replace fitted slot %d with tier %d"),I,Tier)))return;
                }
                SyncFitting();PickRow(Tier==2?Pack:Vest);
                if(!Test((FitYaw==180.f)==(Tier==2),TEXT("selecting a rear or front slot turns the figure to show it")))return;
                V->Report.Reset();Advance();return;
            }
            if(Stage==8||Stage==10)
            {
                if(!Test(Outfit(Q)&&L.Placed()&&V->FitReady()&&!L.Waiting(),TEXT("all imported wardrobe layers follow the skeleton")))return;
                Pic(Stage==8?TEXT("kit-03-patrol"):TEXT("kit-04-expedition"));Advance();return;
            }
            if(Stage==11){PickRow(Helmet);KeyPress(EKeys::C);Advance();return;}
            if(Stage==12){Pic(TEXT("kit-05-head"));KeyPress(EKeys::C);BeginFitDrag({680,480});MoveFitDrag({968,480},true);Advance();return;}
            if(Stage==13){Pic(TEXT("kit-06-back"));PickRow(Safe);KeyPress(EKeys::C);Advance();return;}
            if(Stage==14){Pic(TEXT("kit-07-safe"));KeyPress(EKeys::C);KeyPress(EKeys::N);Advance();return;}
            if(Stage==15)
            {
                if(!Test(Outfit(Q)&&Q.Empty()&&L.Count(Kind(Headset,3))==1,TEXT("no worn component after clear, all goods remain")))return;
                KeyPress(EKeys::X);KeyPress(EKeys::E);Advance();return;
            }
            if(Stage==16)
            {
                if(!Test(Page==EFogPage::Depot&&V->FitReady()&&Outfit(Q)&&Q.Wardrobe()==255&&!V->bPractice,
                    TEXT("full formal loadout on live actor")))return;
                V->Phase=1;V->Expected=L.Revision;KeyPress(EKeys::Enter);Advance();return;
            }
        }

        if(V->Phase==2)
        {
            if(Stage==0)
            {
                if(!Test(Page==EFogPage::Field&&V->Suspended()&&L.Revision==V->Expected+1&&!V->Buy(RifleFull),
                    TEXT("suspension cannot buy, rotate or bill a second time")))return;
                KeyPress(EKeys::F6);Advance();return;
            }
            if(Stage==1)
            {
                if(!Test(Page==EFogPage::Depot&&V->Suspended(),TEXT("loadout stays locked until return")))return;
                const auto& Patient=S.Runners[0].Condition.Sim;
                ProbeOrigin={Patient.RealNow,Patient.RevealAt,Patient.S.Inspection};
                KeyPress(EKeys::F3);Advance();return;
            }
            if(Stage==2)
            {
                const auto& Self=S.Runners[0];
                if(!Test(PersonalVitals&&PersonalVitals->Sim.S.Ready()&&PersonalVitals->Sim.S.HP==Self.Condition.Sim.S.HP&&
                    PersonalVitals->Food==Self.Condition.Food&&Self.Worn.Wardrobe()==255&&Ch->WornMask==255&&V->Suspended(),
                    TEXT("F3 suspended player uses the actual expedition patient and worn gear")))return;
                if(PersonalVitals->Obscured()&&Elapsed<3.f)
                {
                    if(!bObserved){Pic(TEXT("personal-exam"));bObserved=true;}
                    return;
                }
                const auto& Patient=Self.Condition.Sim;
                if(!Test(!PersonalVitals->Obscured()&&Patient.RealNow==ProbeOrigin.X&&Patient.RevealAt==ProbeOrigin.Y&&
                    Patient.S.Inspection==ProbeOrigin.Z&&(!Self.Condition.Obscured()||PersonalVitals->Sim.S.Inspection>=.999),
                    TEXT("personal exam finishes on its copy while suspended patient stays frozen")))return;
                Pic(TEXT("personal-away"));KeyPress(EKeys::Escape);Advance();return;
            }
            if(Stage==3)
            {
                if(!Test(!PersonalVitals&&V->Suspended()&&Page==EFogPage::Depot,TEXT("personal view never resumes the locked expedition")))return;
                V->Phase=3;KeyPress(EKeys::Enter);Advance();return;
            }
        }
        if(V->Phase==4)
        {
            if(!Test(L.Count(Kind(Pack,3))==1&&L.Count(RifleFull)==3&&L.Count(RifleFull-1)==1&&
                L.Count(Box)==2&&L.Count(Kind(Safe,3))==1&&L.Count(1)==1&&L.Count(3)==1,
                TEXT("real return stores precise rounds, protected and unsecured items exactly once")))return;
            if(!Test(V->Refill()&&L.Count(RifleFull)==4&&!L.Count(RifleFull-1)&&L.Count(Box-1)==1&&L.Count(Box)==1&&
                !V->Refill()&&L.Placed(),TEXT("refill consumes one round, retry leaves the rest in its original container")))return;
            KeyPress(EKeys::E);KeyPress(EKeys::X);KeyPress(EKeys::E);V->Phase=5;KeyPress(EKeys::Enter);Advance();return;
        }
        if(V->Phase==6)
        {
            if(Stage==0)
            {
                if(!Test(V->CanBorrow()&&L.Count(Kind(Primary,3))==0&&L.Count(Kind(Safe,3))==1&&
                        L.Count(1)==2&&L.Credits<1200,TEXT("failed expedition forfeits worn kit but returns the vault and its contents")))return;
                KeyPress(EKeys::E);KeyPress(EKeys::F);Advance();return;
            }
            if(Stage==1)
            {
                if(!Test(Q.Borrowed()&&V->FitReady()&&Outfit(Q)&&Q.Wardrobe()==3&&V->Fee()==0&&Q.Used()==0,
                         TEXT("a penniless player can select the limited loan once")))return;
                Pic(TEXT("kit-13-loan"));V->SampleCount=L.Credits;V->Phase=7;KeyPress(EKeys::E);KeyPress(EKeys::Enter);Advance();return;
            }
        }
        if(V->Phase==8)
        {
            if(!Test(L.Count(Kind(Headset,1))==1&&!L.Count(Kind(Primary,1))&&!L.Count(Kind(Pack,1))&&L.Count(Kind(Safe,3))==1&&
                L.Count(1)>=3&&L.Expeditions==3&&L.Returns==2&&L.Count(RifleFull)==2&&L.Count(Box-1)==1,
                TEXT("loan returned without saleable copies; only actual loot survives")))return;
            if(!Render){MixedLedger();return;}
            Subtest=0;V->Expected=L.Revision;V->Phase=9;ViewPage(EFogPage::Warehouse);Advance(850);return;
        }
        if(V->Phase==9)
        {
            using namespace FogProbe;
            using Op=EFogItemOp;
            // Slate dispatches release on the next tick, and the ledger commit occurs
        // before that tick's HUD paint. Read the visible board after its paint.
        if(Stage==854&&H&&!V->DeskPack.Goal&&L.Revision==V->Expected+2&&
            H->Board.Tiles!=V->LockerItems()&&Elapsed<1.f)return;
        if(!Test(H&&(Stage>=857||(H->BoardPage==Page&&H->CellSide>0&&H->Board.Tiles==V->LockerItems())),
                TEXT("check personal shelf after a successful return")))return;
            auto Press=[&](FVector2D Where,FKey K)
            {
                const auto A=FVector2D(H->Left,H->Top)+Where*H->Scale;
                return ProbePointer(GetWorld(),A,EProbe::Down,A,K)&&ProbePointer(GetWorld(),A,EProbe::Up,A,K);
            };
            const auto& Menu=H->ItemMenu;
            auto ChooseAction=[&](Op Action)
            {
                const int I=Menu.Lines.IndexOfByPredicate([&](const auto& A){return A.Op==Action;});
                return Menu.Open()&&I>=0&&Press(Menu.At+FVector2D(Menu.Width*.5,Menu.Top()+(I+.5)*Menu.Step),EKeys::LeftMouseButton);
            };
            auto Open=[&](int Cell)
            {
                const auto Pos=FVector2D(Cell%DepotWidth+.5,Cell/DepotWidth+.5);
                return Press(H->BoardAt+Pos*H->CellSide,EKeys::RightMouseButton);
            };
            auto At=[&](int Cell,int K)
            {
                return L.Shelves.ContainsByPredicate([&](const auto& T){return T.Cell==Cell&&T.Kind==K;});
            };
            auto RoundsInStore=[&]()
            {
                int Total=0;
                for(int K=Gear;K<Owned;++K)if(IsMag(K)||IsBox(K))Total+=L.Count(K)*Rounds(K);
                return Total;
            };
            if(Stage==850)
            {
                TArray<int> Cells;
                for(const auto& T:H->Board.Tiles)if(T.Kind==RifleFull)Cells.Add(T.Cell);
                if(!Test(Cells.Num()==2&&Open(Cells[1]),TEXT("right-click the second of two identical stocked magazines")))return;
                V->Sample=FVector(Cells[0],Cells[1],RoundsInStore());
                Advance();return;
            }
            const int First=int(V->Sample.X),Second=int(V->Sample.Y);
            const int TotalRounds=RoundsInStore()+(L.Listings.Num()==1?Rounds(L.Listings[0].Kind):0);
            if(!Test(TotalRounds==int(V->Sample.Z)&&At(First,RifleFull)&&L.Placed(),TEXT("first twin and total ammunition unchanged")))return;
            // Slate dispatches each pointer event on the following input tick.
            if(Stage==851||Stage==853||Stage==855)
            {
                if(!Test(Menu.Open()&&Menu.Place==EFogItemPlace::Locker&&Menu.Tile.Cell==Second&&
                    Menu.Container==L.Revision,TEXT("locker menu tracks the exact cell and revision")))return;
                if(Stage==851)Pic(TEXT("kit-14-locker-menu"));
            if(Stage==853)
            {
                const auto* Source=H->Board.Tiles.FindByPredicate([](const auto& T){return T.Kind==Supply(0,41,true);});
                auto Point=[&](int Cell)
                {
                    return FVector2D(H->Left,H->Top)+(H->BoardAt+
                        FVector2D(Cell%DepotWidth+.5,Cell/DepotWidth+.5)*H->CellSide)*H->Scale;
                };
                if(!Test(Menu.Expanded&&Source&&!Menu.Lines.ContainsByPredicate([](const auto& A){return A.Label.Contains(TEXT("压入"));})&&
                    H->ItemMenuKey(this,EKeys::Escape),TEXT("empty magazine diagram with no direct load action")))return;
                KitMin=GetWorld()->GetRealTimeSeconds();
                const auto From=Point(Source->Cell),To=Point(Second);
                if(!Test(ProbePointer(GetWorld(),From,EProbe::Down,From)&&ProbePointer(GetWorld(),To,EProbe::Move,From)&&
                    ProbePointer(GetWorld(),To,EProbe::Up,From),
                    TEXT("drag the physical ammunition box onto the empty stocked twin")))return;
            }
            else if(!Test(ChooseAction(Stage==851?Op::Strip:Op::MoveQuick),
                TEXT("click a contextual magazine action through the viewport")))return;
            }
            if(Stage==852)
            {
                if(!Test(!Menu.Open()&&L.Revision==V->Expected+1&&At(Second,RifleMag)&&
                    L.Count(RifleFull)==1&&L.Count(Supply(0,41,true))==1&&Open(Second),TEXT("unload exact second shell and persist one transaction")))return;
            }
            if(Stage==854)
            {
                if(!Test(!V->DeskPack.Goal&&!Menu.Open()&&At(Second,RifleFull)&&
                    L.Count(Box-1)==1&&!L.Count(Supply(0,41,true))&&L.Revision==V->Expected+2&&
                    L.Count(RifleFull)==2&&GetWorld()->GetRealTimeSeconds()-KitMin<1.f,
                    TEXT("release fills the selected twin immediately in one ledger transaction")))return;
                Pic(TEXT("kit-desk-live"));
                if(!Test(Open(Second),TEXT("press back into the exact empty shell using stored ammunition")))return;
            }
            if(Stage==856)
            {
                if(!Test(Q.Pouches==TArray<int32>{RifleFull}&&!At(Second,RifleFull)&&
                    L.Wearing.Pockets.Num()==1&&L.Revision==V->Expected+3,
                    TEXT("second twin is worn once, only first twin remains in the locker")))return;
                KeyPress(EKeys::E);
            }
            if(Stage==857)
            {
                bool Opened=false;
                for(const auto& B:H->Buttons)if(B.Key==EKeys::F7&&B.Index==0)
                {Opened=Press(B.P+B.Size*.5,EKeys::RightMouseButton);break;}
                if(!Test(Opened,TEXT("right-click the worn magazine after moving from the shelf")))return;
            }
            if(Stage==858)
            {
                if(!Test(Menu.Open()&&Menu.Place==EFogItemPlace::Pocket&&ChooseAction(Op::Stow),
                    TEXT("use the selected quick slot menu to send the shell home")))return;
            }
            if(Stage==859)
            {
                if(!Test(!Q.Pouches.Num()&&!L.Wearing.Pockets.Num()&&L.Revision==V->Expected+4&&
                    L.Count(RifleFull)==2&&At(First,RifleFull)&&RoundsInStore()==int(V->Sample.Z)&&L.Placed(),
                    TEXT("stow from quick menu and read back both shells exactly once")))return;
                V->Expected=L.Revision;
                const auto Stock=H->Board.Tiles.FindByPredicate([&](const auto& T){return T.Kind==RifleFull&&T.Cell!=First;});
                if(!Test(Stock&&H->PocketSites.Num()>=3&&FMath::IsNearlyEqual(H->CellSide,H->QuickSide),
                    TEXT("both grids agree after a raid and still accept real pointer input")))return;
                const auto Start=H->BoardAt+FVector2D(Stock->Cell%DepotWidth+.5,Stock->Cell/DepotWidth+.5)*H->CellSide;
                if(!Test(H->BeginDrag(this,Start),TEXT("grab second full shell from merged locker")))return;
                H->ReleaseDrag(this,H->PocketSites[1]+FVector2D(10,10));
                if(!Test(L.Revision==V->Expected&&Q.Pouches.IsEmpty()&&L.Count(RifleFull)==2&&H->BeginDrag(this,Start),
                    TEXT("one-cell pocket rejects a vertical magazine with no fallback into another pocket")))return;
                H->ReleaseDrag(this,H->PocketSites[0]+FVector2D(10,10));
                if(!Test(L.Revision==V->Expected+1&&Q.Pouches==TArray<int32>{RifleFull}&&At(First,RifleFull)&&
                    L.Wearing.Count(RifleFull)==1&&L.Count(RifleFull)==2,TEXT("exact pointer drop moves only one matching magazine")))return;
            }
            if(Stage==860)
            {
                const auto* Slot=H->Buttons.FindByPredicate([](const auto& B){return B.Key==EKeys::F7&&B.Index==0;});
                if(!Test(Slot&&Hit(EKeys::F7,0)&&H->DragQuick==0,TEXT("exact quick tile takes the pointer")))return;
                const FVector2D Land=H->BoardAt+FVector2D(15.5,16.5)*H->CellSide;
                H->ReleaseDrag(this,Land);
                if(!Test(L.Revision==V->Expected+2&&Q.Pouches.IsEmpty()&&At(271,RifleFull)&&At(First,RifleFull)&&
                    L.Count(RifleFull)==2&&L.Wearing.Pockets.IsEmpty()&&L.Placed(),
                    TEXT("drag quick shell back to lower right without a duplicate or a second save")))return;
                KeyPress(EKeys::B);
            }
            if(Stage==861)
            {
                const int At271=L.Shelves.IndexOfByPredicate([](const auto& T){return T.Cell==271&&T.Kind==RifleFull;});
                const auto* Unit=H->Buttons.FindByPredicate([](const auto& B){return B.Key==EKeys::F10&&B.Index==2;});
                if(!Test(Page==EFogPage::Market&&Unit&&!H->BeginDrag(this,Unit->P+Unit->Size*.5)&&
                    Hit(EKeys::F10,2)&&Choice==Primary&&CompareTier==2&&!bSelling&&L.Revision==V->Expected+2&&
                    At271>=0&&Hit(EKeys::F8,At271)&&bSelling&&OfferRow==At271,
                    TEXT("read-only merchant catalog and separate exact sell-side pointer selection")))return;
            }
            if(Stage==862)
            {
                if(!Test(bSelling&&Hit(EKeys::F3,-1),TEXT("open personal card during exact sell-side selection")))return;
                Advance(1862);return;
            }
            if(Stage==1862)
            {
                if(!Test(PersonalVitals&&Page==EFogPage::Market&&bSelling,TEXT("inspect preserves sale state")))return;
                Hotkey(EKeys::H);Hotkey(EKeys::Enter);Hotkey(EKeys::Escape);Advance(1863);return;
            }
            if(Stage==1863)
            {
                if(!Test(!PersonalVitals&&Page==EFogPage::Market&&bSelling&&L.Shelves.IsValidIndex(OfferRow)&&
                    L.Shelves[OfferRow].Cell==271&&L.Revision==V->Expected+2&&L.Listings.IsEmpty(),
                    TEXT("inspect returns exact mixed magazine without sale or consignment")))return;
                Pic(TEXT("kit-market-sell"));
                V->Expected=L.Credits;
                if(!Test(Hit(EKeys::H,-1),TEXT("submit to the exchange via the visible button")))return;
                Advance(863);return;
            }
            if(Stage==863)
            {
                if(!Test(L.Listings.Num()==1&&L.Listings[0].Kind==RifleFull&&At(First,RifleFull)&&!At(271,RifleFull)&&L.Count(RifleFull)==1&&
                    L.Credits==V->Expected,TEXT("listing takes one exact object, never pays before settlement")))return;
                Pic(TEXT("kit-market-listed"));
                const int Before=L.Revision;
                if(!Test(Hit(EKeys::F11,0)&&L.Listings.IsEmpty()&&L.Count(RifleFull)==2&&L.Revision==Before+1&&
                    !V->RecallListing(0,Before)&&L.Credits==V->Expected,
                    TEXT("recall exactly one listed shell and reject a second click")))return;
                MixedLedger();return;
            }
            Advance();return;
        }
        return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady)return;
    auto& W=Run->Player();
    auto Place=[&](int Id)
    {
        auto* M=Ch->GetCharacterMovement();M->StopMovementImmediately();
        Ch->SetActorLocation(Run->Spot(Id)+FVector(Id==0?-113:22,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        M->SetMovementMode(MOVE_Walking);
    };
    if(V->Phase==1)
    {
        if(Stage==0)
        {
            if(!Test(Outfit(W.Worn)&&W.Worn.Wardrobe()==255&&W.Charge==30&&W.Bullets()==42&&
                W.CarrierLeft()==75&&Ch->Pack()->Capacity==30&&L.Expeditions==1&&L.Revision==V->Expected+1&&
                L.Count(Kind(Safe,3))==1&&L.Count(RifleFull)==1&&L.Count(Box)==1&&Q.Empty()&&
                !L.Count(Kind(Pack,3))&&!V->Start(),TEXT("all eight choices reach gameplay and are charged only once")))return;
            Pic(TEXT("kit-08-deployed"));Run->Pulse(0);Advance();return;
        }
        if(Stage==1)
        {
            if(!Test(W.Charge==29&&S.Sent==1,TEXT("one game action, one round consumed")))return;
            KeyPress(EKeys::R);Advance();return;
        }
        if(Stage==2&&Elapsed>1.5f)
        {
            if(!Test(W.Charge==30&&W.Worn.Pouches.Contains(RifleFull-1)&&W.Bullets()==41,TEXT("reserve contains the partial magazine after the animation")))return;
            Place(0);Advance();return;
        }
        if(Stage==3){KeyPress(EKeys::F);Advance();return;}
        if(Stage==4&&Elapsed>.96f&&W.Activity!=EFogActivity::Search)
        {
            if(!Test(S.Cache(0)->bSearched&&S.Cache(0)->StockCount(RifleFull)==2,TEXT("finite contents of searched physical cache")))return;
            Advance();return;
        }
        if(Stage==5)
        {
            if(!Test(Page==EFogPage::Transfer&&Run->TakeOne(W,1)&&Run->TakeOne(W,3)&&
                Run->CollectExtra(0,RifleFull,false)&&W.Spares.Num()==1&&S.Cache(0)->StockCount(RifleFull)==1&&
                Run->Protect(1)&&W.SafeCount()==1&&W.Vault.Num()==1,TEXT("carry one spare; a protected seal consumes vault space")))return;
            auto* Case=S.Cache(0);
            const int First=Kind(Pack,1),Large=Kind(Pack,3);
            const int WaterCount=Ch->Pack()->Pieces(ERidgeItem::Canteen);
            PickRow(First);Hotkey(EKeys::Enter);
            if(!Test(Case->StockCount(First)==0&&Case->StockCount(Large)==1&&Ch->Pack()->Capacity==20&&
                W.Worn.Rank[Pack]==1&&Outfit(W.Worn)&&W.SafeCount()==1,TEXT("F and Enter exchange a worn pack for the searched pack")))return;
            PickRow(Large);Hotkey(EKeys::Enter);
            if(!Test(Ch->Pack()->Capacity==30&&Ch->Pack()->Pieces(ERidgeItem::Canteen)==WaterCount&&
                Case->StockCount(Large)==0&&Case->StockCount(First)==1&&Outfit(W.Worn),
                TEXT("swap back once without granting another starter kit")))return;
            auto ReplaceHeld=[&](int Level)
            {
                const auto Grid=Case->Shelf(Run->MailAt(0));
                const auto* Piece=Grid.Tiles.FindByPredicate([Level](const FFogTile& T){return T.Kind==Kind(Primary,Level);});
                return Piece&&Run->TakeTile(0,*Piece,nullptr,true,false,Primary);
            };
            if(!Test(ReplaceHeld(1),TEXT("target the occupied card to exchange rather than fill the reserve")))return;
            if(!Test(W.Worn.Rank[Primary]==1&&Outfit(W.Worn)&&W.Bullets()==41&&W.Charge==30&&
                Case->StockCount(Kind(Primary,3))==1,TEXT("worn primary model changes, carried rounds are conserved")))return;
            if(!Test(ReplaceHeld(3),TEXT("request the original held copy by its physical card")))return;
            if(!Test(W.Worn.Rank[Primary]==3&&W.Charge==30&&Outfit(W.Worn)&&Case->StockCount(RifleFull)==1,
                     TEXT("second exchange cannot replenish ammo")))return;
            // Reproduce a stale bag selection followed by an empty item in the middle of a rig.
            const auto Original=W;
            W.Worn.Pouches={Mag+4,Mag,Box};
            PickRow(RifleFull);
            ReservePick=1;
            const int EmptyBefore=Case->StockCount(Mag);
            Hotkey(EKeys::Delete);
            if(!Test(W.Worn.Pouches==TArray<int32>{Mag+4,Box}&&W.Worn.Used()==3&&ReservePick==INDEX_NONE&&
                Case->StockCount(Mag)==EmptyBefore+1&&W.Spares==Original.Spares&&W.Layout==Original.Layout&&Case->StockCount(RifleFull)==1,
                TEXT("quick return moves only the empty selected rig item, never the previously focused bag item")))return;
            if(!Test(Run->CollectExtra(0,Mag,true)&&Case->StockCount(Mag)==EmptyBefore&&W.Worn.Pouches.Last()==Mag,
                TEXT("a zero-count container stays a physical item when recovered")))return;
            W=Original;Run->ApplyCargo(W);
            const auto Dry=W;
            const int AddForOverflow=21-Ch->Pack()->Occupied();
            for(int I=0;I<AddForOverflow;++I)W.Spares.Add(Box);
            Run->ApplyCargo(W);const auto Before=W.Layout;
            if(!Test(AddForOverflow>0&&Ch->Pack()->Occupied()==21&&Before.Num()==Dry.Layout.Num()+AddForOverflow&&
                !Run->ChangeWear(First,0)&&W.Layout==Before&&
                W.Worn.Rank[Pack]==3&&Case->StockCount(First)==1&&Ch->Pack()->Capacity==30&&Outfit(W.Worn),
                TEXT("undersized bag rejected, preserving both inventories, item positions and appearance")))return;
            W=Dry;Run->ApplyCargo(W);
            if(!Test(!Run->ChangeWear(Kind(Safe,3),-1,true)&&W.SafeCount()==1&&Outfit(W.Worn),
                TEXT("locked case cannot be transferred during the round")))return;
            PickRow(Kind(Pack,1));Pic(TEXT("kit-09-transfer"));KeyPress(EKeys::Tab);Advance();return;
        }
        if(Stage==6)
        {
            FFogGrid Layout(5,30);
            if(!Test(Page==EFogPage::Inventory&&Layout.Restore(W.Layout)&&Layout.Used()==Ch->Pack()->Occupied()&&
                W.SafeCount()==1&&W.Count(3)==1,TEXT("live bag and pack capacity agree after securing an item")))return;
            // Identical stock in two places must not move a neighbour or collapse the layout.
            const auto Prior=W;
            W.Worn.Pouches={Box,Mag,Mag+2};
            W.Spares.Add(Mag);Run->ApplyCargo(W);
            const auto FirstEmpty=W.Layout;
            const int PrevCell=W.Layout.IndexOfByPredicate([](const auto& T){return T.Kind==FogStore::Mag;});
            if(!Test(PrevCell>=0,TEXT("first identical bag item has a position")))return;
            const auto Kept=W.Layout[PrevCell];
            const FFogTile Blocked(Mag,Kept.Cell,Kept.bTurned);
            if(!Test(!Run->MoveReserve(Mag,1,INDEX_NONE,&Blocked)&&W.Layout==FirstEmpty&&
                W.Worn.Pouches==TArray<int32>{Box,Mag,Mag+2},TEXT("rejected drop preserves the middle quick item and existing twin")))return;
            ReservePick=1;BagPick=INDEX_NONE;Choice=Mag;
            Hotkey(EKeys::V);
            const int Other=W.Layout.IndexOfByPredicate([&](const auto& T){return T.Kind==Mag&&T.Cell!=Kept.Cell;});
            if(!Test(Other>=0&&W.Layout.Contains(Kept)&&W.Worn.Pouches==TArray<int32>{Box,Mag+2}&&
                ReservePick<0&&W.Worn.Used()==3,TEXT("V transfers an empty item and frees exactly two rig cells")))return;
            PickRow(Mag);BagPick=Other;Hotkey(EKeys::V);
            if(!Test(W.Layout==FirstEmpty&&W.Worn.Pouches==TArray<int32>{Box,Mag+2,Mag},
                TEXT("second identical tile returns to quick storage and first stays in its exact cell")))return;
            const int SpareCells=Ch->Pack()->Capacity-Ch->Pack()->Occupied();
            for(int I=0;I<SpareCells;++I)W.Spares.Add(Box);
            Run->ApplyCargo(W);
            const auto Packed=W.Layout;
            const int DropIndex=W.Worn.Pouches.IndexOfByKey(Mag);
            ReservePick=DropIndex;BagPick=INDEX_NONE;Choice=Mag;
            Hotkey(EKeys::V);
            if(!Test(DropIndex>=0&&ReservePick==DropIndex&&W.Layout==Packed&&W.Worn.Pouches[DropIndex]==Mag&&
                Ch->Pack()->Occupied()==Ch->Pack()->Capacity,TEXT("full bag refuses the transfer and keeps the quick selection")))return;
            const int Serial=S.NextSerial;
            Hotkey(EKeys::Delete);
            const auto FacingBefore=GetControlRotation();
            const int Ahead=Run->Near(W);
            SetControlRotation(FRotator(-72,FacingBefore.Yaw,0));
            if(!Test(Run->Near(W)==Serial,FString::Printf(TEXT("look down to choose the dropped shell next to a crate (level %d down %d drop %d)"),
                Ahead,Run->Near(W),Serial)))return;
            if(!Test(S.Cache(Serial)&&S.Cache(Serial)->StockCount(Mag)==1&&W.Layout==Packed&&!W.Worn.Pouches.Contains(Mag)&&
                W.Worn.Used()==3&&Run->CollectExtra(Serial,Mag,true)&&S.Cache(Serial)->StockCount(Mag)==0&&W.Worn.Used()==5,
                TEXT("full bag permits a direct drop to the ground and one recovery without touching the identical bag item")))return;
            SetControlRotation(FacingBefore);
            W=Prior;Run->ApplyCargo(W);PickRow(0);
            if(!Test(Run->MoveReserve(RifleFull,-1)&&W.Spares.IsEmpty()&&W.Bullets()==71&&
                Run->MoveReserve(-1,W.Worn.Pouches.IndexOfByKey(RifleFull))&&W.Spares.Num()==1&&W.Bullets()==41,
                TEXT("move from backpack to rig and back without duplication")))return;
            if(Render)
            {
                W.Worn.Pouches.Insert(Mag,1);
                Advance(90);return;
            }
            Advance();return;
        }
        if(Stage>=90&&Stage<=96)
        {
            using namespace FogProbe;
            if(!Test(Render&&H&&H->CellSide>0&&H->Board.Tiles==W.Layout,TEXT("live rig and bag view")))return;
            auto Quick=[&](int Slot)
            {
                for(const auto& B:H->Buttons)
                    if(B.Key==EKeys::F7&&B.Index==Slot)return B.P+B.Size*.5;
                return FVector2D(-1,-1);
            };
            auto Cell=[&](int Id){return H->BoardAt+FVector2D(Id%5+.5,Id/5+.5)*H->CellSide;};
            auto Gesture=[&](FVector2D A,FVector2D B)
            {
                if(A.X<0||B.X<0)return false;
                A=A*H->Scale+FVector2D(H->Left,H->Top);B=B*H->Scale+FVector2D(H->Left,H->Top);
                return ProbePointer(GetWorld(),A,EProbe::Down,A)&&(A==B||ProbePointer(GetWorld(),B,EProbe::Move,A))&&
                    ProbePointer(GetWorld(),B,EProbe::Up,B);
            };
            if(Stage==90)
            {
                int Index=W.Layout.IndexOfByPredicate([](const auto& T){return T.Kind==RifleFull;});
                if(!Test(Index>=0,TEXT("full spare in the bag before selecting the empty one")))return;
                const auto At=Cell(W.Layout[Index].Cell);
                if(Test(Gesture(At,At),TEXT("click an existing bag item")))Advance();
                return;
            }
            if(Stage==91)
            {
                if(Test(BagPick>=0&&Choice==RifleFull&&Gesture(Quick(1),Quick(1)),TEXT("choose the middle rig slot after a bag click")))Advance();
                return;
            }
            if(Stage==92)
            {
                if(!Test(ReservePick==1&&BagPick<0&&Choice==Mag&&!H->Dragging(),TEXT("single click selects an empty rig item only")))return;
                Pic(TEXT("kit-quick-selected"));
                if(Test(Gesture(Quick(1),Quick(0)),TEXT("reorder within the chest rig")))Advance();
                return;
            }
            if(Stage==93)
            {
                if(!Test(ReservePick==0&&W.Worn.Pouches[0]==Mag&&W.Bullets()==41&&H->Board.Fits({Mag,24}),
                    TEXT("selection follows the moved item without changing the other stacks")))return;
                if(Test(Gesture(Quick(0),Cell(24)),TEXT("drag empty rig item into backpack")))Advance();
                return;
            }
            if(Stage==94)
            {
                if(!Test(W.Layout.Contains(FFogTile(Mag,24))&&W.Worn.Used()==3&&W.Bullets()==41&&W.Spares.Num()==2&&
                    !W.Worn.Pouches.Contains(Mag)&&H->Board.At(24)==H->Board.At(29),TEXT("empty item placed in cells 24 and 29")))return;
                Pic(TEXT("kit-quick-moved"));
                if(Test(Gesture(Cell(29),Quick(1)),TEXT("aim the lower cell at an occupied short pocket")))Advance();
                return;
            }
            if(Stage==95)
            {
                if(!Test(H->PocketSites.Num()==10&&W.Layout.Contains(FFogTile(Mag,24))&&W.Worn.Pouches==TArray<int32>{RifleFull-1,Box}&&
                    W.Spares.Num()==2&&W.Bullets()==41,TEXT("short pocket blocks an empty magazine and preserves the previous selection")))return;
                const auto Lower=H->PocketSites[8]+FVector2D(.5,.5)*H->QuickSide;
                if(Test(Gesture(Cell(29),Lower),TEXT("drag from its lower cell back into the rig")))Advance();
                return;
            }
            const int Reserved=W.Worn.PocketGrid().At(2);
            if(!Test(W.Worn.Pouches.IsValidIndex(Reserved)&&W.Worn.Pouches[Reserved]==Mag&&W.Worn.PocketGrid().At(8)==Reserved&&
                W.Bullets()==41&&W.Spares.Num()==1&&W.Spares[0]==RifleFull&&H->Board.At(24)<0&&H->Board.At(29)<0,
                TEXT("correct empty item returns to the requested rig position")))return;
            W.Worn.RemovePocket(Reserved);
            PickRow(0);Advance(7);return;
        }
        if(Stage==7)
        {
            Pic(TEXT("kit-10-bag"));
            if(Render)
            {
                if(!Test(Hit(EKeys::BackSpace,Helmet)&&WearPick==Helmet&&H->DragWear==Helmet&&W.Worn.Rank[Helmet]==3,
                    TEXT("one press selects the worn helmet without removing it")))return;
                H->ReleaseDrag(this,FVector2D(-5,-5));
                if(!Test(W.Worn.Rank[Helmet]==3&&!H->Dragging(),TEXT("release outside a target retains the worn item")))return;
                Hotkey(EKeys::Enter);
            }
            else if(!Test(Run->ChangeWear(Kind(Helmet,3),-1,true),TEXT("remove a worn helmet into the bag")))return;
            if(!Test(W.Worn.Rank[Helmet]==0&&W.Spares.Contains(Kind(Helmet,3))&&Outfit(W.Worn),
                     TEXT("an empty head slot has no layer, only the extra item")))return;
            Advance(80);return;
        }
        if(Stage==80)
        {
            const int K=Kind(Helmet,3);
            if(Render)
            {
                int I=W.Layout.IndexOfByPredicate([&](const auto& Tile){return Tile.Kind==K;});
                if(!Test(I>=0&&H&&H->Board.Tiles==W.Layout,TEXT("removed wearable visible in physical bag grid")))return;
                const int A=W.Layout[I].Cell;
                const auto P=H->BoardAt+FVector2D((A%5+.5)*H->CellSide,(A/5+.5)*H->CellSide);
                if(!Test(H->BeginDrag(this,P),TEXT("pick up wearable on carried grid")))return;
                for(const auto& B:H->Buttons)if(B.Key==EKeys::BackSpace&&B.Index==Helmet)
                {H->ReleaseDrag(this,B.P+B.Size*.5);break;}
            }
            else {PickRow(K);BagPick=W.Layout.IndexOfByPredicate([K](const auto& Tile){return Tile.Kind==K;});Hotkey(EKeys::Enter);}
            if(!Test(!W.Spares.Contains(K)&&W.Worn.Rank[Helmet]==3&&Outfit(W.Worn),
                TEXT("wear helmet from bag exactly once via correct body target")))return;
            if(!Test(Run->MoveReserve(RifleFull,-1)&&!Run->ChangeWear(Kind(Rig,3),-1,true)&&
                W.Worn.Rank[Rig]==3&&W.Worn.Used()>3&&Run->MoveReserve(-1,W.Worn.Pouches.IndexOfByKey(RifleFull)),
                TEXT("overfilled quick pockets prevent detaching chest rig")))return;
            Run->Tag(0,1);
            const int Shield=W.CarrierLeft();
            if(!Test(Shield>0&&Shield<75&&Run->ChangeWear(Kind(Vest,3),-1,true)&&!Ch->Wearables[Vest]&&
                W.CarrierLeft()<.01f&&Run->ChangeWear(Kind(Vest,3))&&Shield==W.CarrierLeft()&&
                Outfit(W.Worn)&&W.Spares.Num()==1,TEXT("putting the same vest back on does not restore its protection")))return;
            V->CheckClock=S.Elapsed;Advance(81);return;
        }
        if(Stage>=81&&Stage<90){InspectBench();return;}
        if(Stage==8){V->Phase=2;KeyPress(EKeys::F6);Advance();return;}
    }
    if(V->Phase==3)
    {
        if(Stage==0)
        {
            if(!Test(L.Revision==V->Expected+1&&Outfit(W.Worn)&&W.Worn.Rank[Pack]==3&&W.Vault.Num()==1&&
                W.Spares.Num()==1&&W.Bullets()==41&&W.Charge==30&&S.Cache(0)->StockCount(RifleFull)==1,
                TEXT("F6 resume restores every wearable, remaining rounds, vault and changed case")))return;
            Place(Fog::West);Advance(1901);return;
        }
        if(Stage==1901)
        {
            // Standing at the pier is no longer consent to leave. Use the
            // field binding and still require exactly one ledger settlement.
            if(!Test(!S.bEnded&&W.Exit<0&&W.Waiting==0&&Run->Near(W)==Fog::West,
                TEXT("unpacking beside the west exit does not board the player")))return;
            KeyPress(EKeys::F);Advance(1);return;
        }
        if(Stage==1)
        {
            if(!S.bEnded&&Elapsed<10.f)return;
            auto Stamp=L.Key();
            if(!Test(S.bSaved&&S.ExitUsed==Fog::West&&W.Outcome==EFogOutcome::Evacuated&&Run->Settle()&&
                     L.Key()==Stamp&&L.Revision==V->Expected+2,TEXT("real extraction and duplicate settlement are idempotent")))return;
            if(!Test(CheckShelf(),FString::Printf(TEXT("all %d native preview cells rendered after resume and settlement"),int(UE_ARRAY_COUNT(Dispatch::Names)))))return;
            Pic(TEXT("kit-11-onset"));Advance();return;
        }
        if(Stage==2&&!Run->Ride.Showing()){Pic(TEXT("kit-11-return"));Advance();return;}
        if(Stage==3){V->Phase=4;KeyPress(EKeys::Enter);Advance();return;}
    }
    if(V->Phase==5||V->Phase==7)
    {
        const bool Loan=V->Phase==7;
        if(Stage==0)
        {
            if(Loan&&!Test(W.Worn.Borrowed()&&W.Charge==6&&W.bLoanMagazine&&Ch->Pack()->Capacity==10&&
                W.CarrierLeft()==0&&L.Credits==V->SampleCount&&S.Paid==0,TEXT("loan is a small borrowed bag and a weak six-round game prop only")))return;
            Place(0);Advance();return;
        }
        if(Stage==1){KeyPress(EKeys::F);Advance();return;}
        if(Stage==2&&Elapsed>.92f&&W.Activity!=EFogActivity::Search)
        {
            if(!Test(Page==EFogPage::Transfer&&Run->TakeOne(W,1),TEXT("pick up a fresh seal")))return;
            Hotkey(EKeys::G);
            if(Loan)
            {
                if(!Test(CheckSpoils(),TEXT("assisted physical rival fall retains finite gear and reserve")))return;
                Advance(25);return;
            }
            else
            {
                if(!Test(Run->Protect(1)&&Run->Protect(1,true)&&W.SafeCount()==0&&Run->Protect(1)&&
                    W.ProtectedCount(1)==1,TEXT("remove and replace a secured item without making a copy")))return;
                for(int I=0;I<10&&W.IsActive();++I)Run->Tag(0,1);
            }
            Advance();return;
        }
        if(Loan&&Stage==25&&Elapsed>2.4f)
        {
            auto* Fallen=Run->Node(Subtest);
            if(!Test(Fallen&&S.Cache(Subtest)&&S.Cache(Subtest)->FallenId==1,TEXT("fallen runner has a persistent search site")))return;
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(Fallen->GetActorLocation()+FVector(-82,0,94),false,nullptr,ETeleportType::TeleportPhysics);
            Advance(250);return;
        }
        if(Loan&&Stage==250&&Elapsed>.3f)
        {
            if(!Test(Run->Near(W)==Subtest,TEXT("approach the settled body rather than the original impact point")))return;
            KeyPress(EKeys::F);Advance(26);return;
        }
        if(Loan&&Stage==26&&Elapsed>.91f&&W.Activity!=EFogActivity::Search)
        {
            const auto* Container=S.Cache(Subtest);
            const int Item=Kind(Headset,1);
            if(!Test(Page==EFogPage::Transfer&&SearchId==Subtest&&Container&&Container->bSearched&&
                Container->StockCount(Item)==1&&W.Worn.Rank[Headset]==0,TEXT("first inspection does not grant gear")))return;
            PickRow(Item);Hotkey(EKeys::Enter);
            if(!Test(Container->StockCount(Item)==0&&!Run->CollectExtra(Subtest,Item,true)&&
                W.Worn.Rank[Headset]==1&&!W.Spares.Contains(Item)&&S.NextSerial==Subtest+1&&
                W.Worn.Borrowed()&&Outfit(W.Worn),TEXT("assisted rival drop: finite gear and reserve, equip once from world container")))return;
            Hotkey(EKeys::G);
            // This branch covers accounting. The first trip tested the timed gate.
            Run->EndRound(EFogOutcome::Evacuated);
            Advance(3);return;
        }
        if(Stage==3)
        {
            if(Run->ShowingLoss()&&Elapsed<6.f)return;
            if(!Test(S.bSaved&&Page==EFogPage::Resolve&&W.Outcome==(Loan?EFogOutcome::Evacuated:EFogOutcome::Lost),
                TEXT("record the actual chosen consequence")))return;
            if(!Test(CheckShelf(),TEXT("native preview cells rendered on return to report")))return;
            if(!Loan)Pic(TEXT("kit-12-loss"));Advance();return;
        }
        if(Stage==4){V->Phase=Loan?8:6;KeyPress(EKeys::Enter);Advance();return;}
    }
}
#endif
