#include "RidgeController.h"
#include "FogRun.h"
#include "FogPointerCheck.h"
#include "FogCabinStores.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/SecureHash.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::StagingBench()
{
    using namespace FogStore;
    using namespace FogProbe;
    auto* V=Voyage();
    auto& L=V->Ledger;
    auto& Q=V->Selected;
    auto* H=Cast<ARidgeHUD>(GetHUD());
    if(!H)return;
    const bool Reopen=FParse::Param(FCommandLine::Get(),TEXT("RidgeStagingRead"));
    auto Test=[&](bool OK,const TCHAR* What)
    {
        Require(OK,What);
        if(!OK)
        {
            UE_LOG(LogTemp,Error,TEXT("STAGE_STOP phase=%d stage=%d page=%d row=%d bag=%d pocket=%d revision=%d report=%s"),
                V->Phase,Stage,int(Page),Choice,Q.Packed.Num(),Q.Pouches.Num(),L.Revision,*V->Report);
            EndBench();
        }
        return OK;
    };
    const int K=Supply(2,4),Daypack=Kind(Pack,1);
    const FFogSpec A=FFogSpec::Magazine(6),B=FFogSpec::Magazine(3);
    const FFogTile Mixed(K,7,false,A);
    auto Kept=[&]()
    {
        return Q.Packed.Num()==2&&Q.Packed.Contains(Mixed)&&Q.Packed.Contains(FFogTile(CareBrace,0))&&
            L.Wearing.Packed==Q.Packed&&L.Count(K)==2&&FindPiece(L.Shelves,K,A)<0&&FindPiece(L.Shelves,K,B)>=0&&
            Q.Pouches.IsEmpty()&&Q.Rank[Pack]==1&&L.Placed()&&V->FitReady();
    };
    auto Physical=[&](FVector2D P){return P*H->Scale+FVector2D(H->Left,H->Top);};
    auto At=[&](const FFogGrid& G,FVector2D TopLeft,double D,int Cell)
    {
        return Physical(TopLeft+FVector2D(Cell%G.Width+.5,Cell/G.Width+.5)*D);
    };
    auto Shelf=[&](int Id,const FFogSpec& State=FFogSpec{},int Add=0)
    {
        const int I=FindPiece(H->Board.Tiles,Id,State);
        return I<0?FVector2D(-1,-1):At(H->Board,H->BoardAt,H->CellSide,H->Board.Tiles[I].Cell+Add);
    };
    auto Staged=[&](int Cell){return At(H->StagedBag,H->StagedAt,H->StagedSide,Cell);};
    auto Click=[&](FVector2D P,FKey Button=EKeys::LeftMouseButton)
    {
        return Test(P.X>=0&&ProbePointer(GetWorld(),P,EProbe::Down,P,Button)&&
            ProbePointer(GetWorld(),P,EProbe::Up,P,Button),TEXT("staging mouse click from rendered controls"));
    };
    auto Drag=[&](FVector2D From,FVector2D To)
    {
        return Test(From.X>=0&&To.X>=0&&ProbePointer(GetWorld(),From,EProbe::Down,From)&&
            ProbePointer(GetWorld(),To,EProbe::Move,From)&&ProbePointer(GetWorld(),To,EProbe::Up,To),
            TEXT("staging mouse drag and release from rendered controls"));
    };
    if(Stage==0&&!Test(V->SlotName(0).StartsWith(TEXT("Test_Fog_Staging_"))&&!V->bWriteBlocked,
        TEXT("only isolated staging proof slots are accessible")))return;
    if(InFog())
    {
        auto* Field=Fog();
        if(!Field||!Field->bReady||Field->R().Runners.IsEmpty())return;
        auto& W=Field->Player();
        if(Stage==0)
        {
            if(!Test(Reopen&&V->Phase==1&&W.Worn.Packed.IsEmpty()&&W.Layout.Contains(Mixed)&&W.BagPieces(K)==1&&
                W.BagPieces(CareBrace)==1&&W.Layout.Contains(FFogTile(CareBrace,0))&&L.Count(K)==1&&
                FindPiece(L.Shelves,K,B)>=0&&!L.Count(CareBrace)&&L.Revision==V->Expected+1&&!V->Start(),
                TEXT("one copied order, brace and positions survive real departure, no second charge")))return;
            if(!Test(W.BagPieces(CareGauze)==16&&W.Layout.Num()==18&&W.Body->Pack()->Occupied()==20&&
                !W.BagPieces(Water)&&!W.BagPieces(Patch),TEXT("no issued supplies overwrite the full staged grid")))return;
            int N=0;
            for(const auto& Cache:Field->R().Caches)
                if(Cache.bSearched&&Cache.Serial>=Fog::FirstDrop&&Cache.Extras.Contains(Water)&&Cache.Extras.Contains(Patch))++N;
            if(!Test(N==1,TEXT("one sealed supply bundle at entry when all bag cells are full")))return;
            BenchTaps.Add(EKeys::Tab);Advance();return;
        }
        if(Stage==1)
        {
            if(!Test(Page==EFogPage::Inventory&&H->Board.Tiles==W.Layout,TEXT("live bag matches selected equipment")))return;
            TakeFrame(TEXT("staging-deployed"));Advance();return;
        }
        if(Stage==2)
        {
            Inject(EKeys::LeftControl,true);Advance();return;
        }
        if(Stage==3)
        {
            if(Click(Shelf(K,A)))Advance();
            return;
        }
        if(Stage==4)
        {
            Inject(EKeys::LeftControl,false);
            if(!Test(W.Layout.Contains(Mixed)&&W.BagPieces(K)==1&&W.Worn.Pouches.IsEmpty(),
                TEXT("Ctrl on already packed item cannot use or throw it")))return;
            Require(true,TEXT("staged bag verified after process restart and deployment"));
            EndBench();return;
        }
        return;
    }
    const bool Bulk=FParse::Param(FCommandLine::Get(),TEXT("RidgeShelfCheck"));
    if(Reopen&&Bulk)
    {
        if(!Test(V->Slot>=0&&L.Placed()&&!L.Waiting()&&L.Count(K)==2&&Q.Packed.Num()==2&&Q.Packed.Contains(Mixed)&&
            Q.Packed.Contains(FFogTile(CareBrace,0))&&L.Wearing.Packed==Q.Packed&&FindPiece(L.Shelves,K,B)>=0&&
            FindPiece(L.Shelves,K,A)<0&&Q.Rank[Pack]==1&&V->FitReady(),
            TEXT("partial transfer survived a process restart with the other two pieces untouched")))return;
        EndBench();return;
    }
    if(Reopen)
    {
        if(!Test(Stage==0&&V->Phase==0&&V->Slot>=0&&Kept(),TEXT("real writable ledger reopens packed bag unchanged")))return;
        auto* File=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(V->Slot),0));
        if(!Test(File&&File->Format==14&&File->Stamp==L.Key()&&File->Ledger.Wearing.Packed==Q.Packed,
            TEXT("version 13 stamp covers packed instances")))return;
        for(int I=0;I<16;++I)if(!Test(V->PackPiece(FindPiece(L.Shelves,CareGauze,{})),TEXT("fill the remaining cells")))return;
        if(!Test(!V->PackPiece(FindPiece(L.Shelves,K,B))&&Q.Packed.Num()==18&&L.Placed(),
            TEXT("packed grid has no virtual extra cells")))return;
        V->Expected=L.Revision;V->Phase=1;BenchTaps.Add(EKeys::Enter);Advance();return;
    }
    switch(Stage)
    {
    case 0:
    {
        if(!Test(V->Slot<0&&L.Total()==10&&!V->bPractice&&L.Revision==0,TEXT("fresh reversible fitting")))return;
        const auto Original=L.Key();
        const int Rifle=FindPiece(L.Shelves,RifleFull,{});
        if(!Test(!V->PackPiece(Rifle)&&V->Choose(Pack,1)&&V->PackPiece(Rifle,4)&&
            !V->PackPiece(Rifle,1)&&!V->Choose(Pack,0)&&!V->MovePacked(0,19,false)&&
            V->LockerItems().Num()==8&&V->FitReady()&&V->SetFit({})&&V->LockerItems()==L.Shelves&&
            L.Key()==Original&&V->Slot<0,TEXT("first try-on, exact reservation, occupied and edge rejection, undo without writing")))return;
        auto* Prev=NewObject<UFogSave>();
        Prev->Format=12;Prev->Ledger=L;
        auto& Old=Prev->Ledger;
        Old.Expeditions=Old.Returns=1;Old.Revision=5;
        if(!Test(Old.Deposit(K,A)&&Old.Deposit(K,B)&&Old.Deposit(CareBrace),TEXT("two mixed magazines of the same kind")))return;
        for(int I=0;I<16;++I)if(!Old.Deposit(CareGauze)){Test(false,TEXT("supply fixture"));return;}
        Old.Shelves.Reset();Old.Arrange(false,true);Prev->Stamp=Old.Key(12);
        if(!Test(Old.Placed(true)&&!Old.Waiting()&&UGameplayStatics::SaveGameToSlot(Prev,V->SlotName(0),0),
            TEXT("isolated previous-format ledger stored")))return;
        V->bLoaded=false;V->Load();
        auto Converted=Old;
        for(auto& T:Converted.Shelves)T.Cell=T.Cell/10*16+T.Cell%10;
        if(!Test(V->Slot==0&&Q.Empty()&&L.Placed()&&L.Revision==5&&L.Key()==Converted.Key(),TEXT("reopen version 12 before any transaction")))return;
        BenchTaps.Add(EKeys::Tab);Advance();break;
    }
    case 1:
        if(!Test(Page==EFogPage::Warehouse&&H->CellSide>0,TEXT("preparation desk visible")))return;
        if(Click(Shelf(Daypack)))Advance();break;
    case 2:
        if(!Test(Q.Empty()&&L.Revision==5&&Choice==FindPiece(L.Shelves,Daypack,{}),
            TEXT("plain left click selects without moving")))return;
        Inject(EKeys::LeftAlt,true);Advance();break;
    case 3:
        if(Click(Shelf(Daypack)))Advance();break;
    case 4:
    {
        Inject(EKeys::LeftAlt,false);
        if(!Test(Q.Rank[Pack]==1&&L.Revision==6&&H->StagedSide==H->CellSide&&H->StagedBag.Capacity==20&&
            !H->Dragging()&&!H->ItemMenu.Open(),TEXT("Alt equips daypack with full-size 1 by 1 cells")))return;
        TArray<uint8> Prev,Copy;
        if(!Test(UGameplayStatics::LoadDataFromSlot(Prev,V->SlotName(0),0),TEXT("old staging slot still present")))return;
        FMD5 Hash;uint8 Digest[16];
        Hash.Update(Prev.GetData(),Prev.Num());Hash.Final(Digest);
        if(!Test(UGameplayStatics::LoadDataFromSlot(Copy,V->SlotName(0)+TEXT("_Before1740_")+BytesToHex(Digest,16),0)&&
            Prev==Copy,TEXT("legacy backup remains byte-identical before rotating slots")))return;
        if(Drag(Shelf(K,A,DepotWidth),Staged(12)))Advance();break;
    }
    case 5:
        if(!Test(Q.Packed.Num()==1&&Q.Packed[0]==Mixed&&L.Wearing.Packed==Q.Packed&&L.Count(K)==2&&
            FindPiece(L.Shelves,K,A)<0&&FindPiece(L.Shelves,K,B)>=0,TEXT("grab second cell, retain precise mixed order in backpack")))return;
        if(Drag(Shelf(K,B),Staged(7)))Advance();break;
    case 6:
        if(!Test(Q.Packed.Num()==1&&Q.Packed[0]==Mixed&&L.Revision==7&&FindPiece(L.Shelves,K,B)>=0,
            TEXT("overlap rejected without consuming duplicate")))return;
        if(!Test(!H->PocketSites.IsEmpty(),TEXT("pocket drop point present")))return;
        if(Drag(Staged(7),Physical(H->PocketSites[0]+FVector2D(12,12))))Advance();break;
    case 7:
        if(!Test(Q.Packed.IsEmpty()&&Q.Pouches.Num()==1&&Q.LayersAt(0)==A.Layers&&L.Count(K)==2,
            TEXT("backpack to ready pocket moves rather than copies the magazine")))return;
        if(Drag(Physical(H->PocketSites[0]+FVector2D(12,12)),Staged(7)))Advance();break;
    case 8:
        if(!Test(Q.Packed.Num()==1&&Q.Packed[0]==Mixed&&Q.Pouches.IsEmpty()&&L.Count(K)==2,
            TEXT("ready pocket to bag preserves mixed ammunition")))return;
        if(Drag(Staged(7),At(H->Board,H->BoardAt,H->CellSide,204)))Advance();break;
    case 9:
        if(!Test(Q.Packed.IsEmpty()&&L.Shelves.Contains(FFogTile(K,204,false,A))&&FindPiece(L.Shelves,K,B)>=0,
            TEXT("return to exact shelf position without moving the other magazine")))return;
        if(Drag(Shelf(K,A),Staged(7)))Advance();break;
    case 10:
        Inject(EKeys::LeftControl,true);Advance();break;
    case 11:
        if(Click(Shelf(CareBrace)))Advance();break;
    case 12:
    {
        Inject(EKeys::LeftControl,false);
        if(!Test(Kept(),TEXT("Ctrl takes the brace into the first fitting pair of cells")))return;
        auto Broken=L;
        Broken.Wearing.Packed[0].Cell=0;
        if(!Test(!Broken.Placed()&&Broken.Key()!=L.Key(),TEXT("reject invalid overlap and cover changed positions in stamp")))return;
        Broken=L;Broken.Wearing.Packed[0].State=B;
        if(!Test(Broken.Key()!=L.Key(),TEXT("mixed order covered in stamp")))return;
        TakeFrame(TEXT("staging-bag"));Advance();break;
    }
    case 13:
        if(Click(Staged(12),EKeys::RightMouseButton))Advance();break;
    case 480:
        H->ItemMenuKey(this,EKeys::Escape);
        if(Click(Shelf(K,B),EKeys::RightMouseButton))Advance();return;
    case 481:
    {
        const auto& M=H->ItemMenu;
        const int Last=M.Lines.Num()-1;
        if(!Test(M.Open()&&Last>0&&M.Lines[Last].Op==EFogItemOp::Offer&&M.Tile.State==B&&
            M.Row(M.At+FVector2D(40,M.Top()+Last*M.Step+1))<0,TEXT("separate final offer on the other exact magazine")))return;
        TakeFrame(TEXT("staging-offer"));
        if(Click(Physical(M.At+FVector2D(62,M.Top()+(Last+.5)*M.Step))))Advance();
        return;
    }
    case 482:
        if(Test(Page==EFogPage::Market&&bSelling&&OfferRow==FindPiece(L.Shelves,K,B)&&V->Expected==L.Revision&&
            Kept(),TEXT("market opened on the right physical twin without selling or moving anything")))EndBench();
        return;
    case 14:
        if(!Test(H->ItemMenu.Open()&&H->ItemMenu.Place==EFogItemPlace::Pack&&H->ItemMenu.Tile==Mixed,
            TEXT("right-click inspects the exact staged item")))return;
        TakeFrame(TEXT("staging-menu"));
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeMenuCheck")))
        {
            const auto& Menu=H->ItemMenu;
            if(!Test(!Menu.Lines.ContainsByPredicate([](const auto& Line){return Line.Risk();}),
                TEXT("carried mixed magazine is not a market offer")))return;
            for(int I=0;I<8;++I)
            {
                auto Copy=Menu;
                Copy.Expanded=(I&4)!=0;
                Copy.Extent={42,84};Copy.Origin={(I&1)?H->Width-42.:0.,(I&2)?H->Height-84.:0.};
                Copy.PlaceNear(H->Width,H->Height);
                if(!Test(Copy.At.X>=10&&Copy.At.Y>=10&&Copy.At.X+Copy.Width<=H->Width-10&&
                    Copy.At.Y+Copy.Height()<=H->Height-10&&
                    (Copy.At.X+Copy.Width<=Copy.Origin.X||Copy.At.X>=Copy.Origin.X+42),
                    TEXT("expanded and collapsed corners keep the entire tile and panel on screen")))return;
            }
            V->Expected=L.Revision;
            Advance(480);return;
        }
        if(!Test(!V->Choose(Pack,0)&&Kept(),TEXT("cannot detach nonempty pack")))return;
        {
            using namespace CabinStock;
            const int Rev=L.Revision;
            const auto Twin=L.Shelves[FindPiece(L.Shelves,K,B)];
            const FFogTile Stored(K,223,false,A);
            if(!Test(Transfer(*V,{Rev,TravelBag,Locker,Mixed,223,false})&&L.Revision==Rev+1&&
                L.Cabin.Locker.IsEmpty()&&L.Shelves.Contains(Stored)&&Q.Packed.Num()==1&&L.Count(K)==2&&L.Shelves.Contains(Twin),
                TEXT("carried to locker in a single write without touching the twin")))return;
            const auto Key=L.Key();
            if(!Test(!Transfer(*V,{Rev,Locker,TravelBag,Stored,7,false})&&
                !Transfer(*V,{Rev+1,Locker,TravelBag,Stored,0,false})&&L.Key()==Key&&Q.Packed.Num()==1&&
                L.Cabin.Locker.IsEmpty()&&L.Shelves.Contains(Stored),TEXT("stale or overlapping locker drop preserves the original state")))return;
            if(!Test(Transfer(*V,{Rev+1,Locker,TravelBag,Stored,7,false})&&L.Revision==Rev+2&&L.Cabin.Locker.IsEmpty()&&!L.Shelves.Contains(Stored)&&
                L.Shelves.Contains(Twin)&&Kept(),TEXT("restore from personal locker without exposing a duplicate on the ready shelf")))return;
        }
        if(!Test(Kept(),TEXT("staged bag verified with reversible fitting, v12 restore and v14 commit")))return;
        if(!Bulk){EndBench();return;}
        H->ItemMenu={};
        if(!Test(V->PackPiece(FindPiece(L.Shelves,CareGauze,{}))&&Q.Packed.Num()==3&&Area(CareGauze)==1&&
            Area(CareBrace)>1&&Area(K)>1,TEXT("two large pieces followed by a single-cell piece")))return;
        {
            auto Filled=L;
            FFogGrid OccupiedShelf(DepotWidth,L.Capacity());
            if(!Test(OccupiedShelf.Restore(L.Shelves),TEXT("valid shelf before fill")))return;
            Filled.Units(CareGauze)+=L.Capacity()-OccupiedShelf.Used()-1;
            if(!Test(V->Commit(Filled)&&!L.Waiting()&&V->FitReady(),TEXT("leave exactly one empty cell in an isolated locker")))return;
            Advance();break;
        }
    case 15:
    {
        V->Expected=L.Revision;Subtest=L.Total();
        const auto* Button=H->Buttons.FindByPredicate([](const auto& P){return P.Key==EKeys::Nine;});
        if(!Test(Button!=nullptr,TEXT("visible pack-only bulk return button")))return;
        const auto P=Physical(Button->P+Button->Size*.5);
        if(Click(P))Advance(4601);
        break;
    }
    case 4601:
    {
        const int Rev=V->Expected,Total=Subtest;
        if(!Test(L.Revision==Rev+1&&L.Total()==Total&&Kept()&&ShelfMark.Kind==CareGauze&&
            V->LockerItems().Contains(ShelfMark)&&V->Report.Contains(TEXT("已移 1 件"))&&V->Report.Contains(TEXT("未移 2 件")),
            TEXT("one commit, skip large pieces, move one small piece and identify the destination")))return;
        Hotkey(EKeys::Nine);
        if(!Test(L.Revision==Rev+1&&L.Total()==Total&&Kept()&&V->Report.Contains(TEXT("已移 0 件"))&&
            V->Report.Contains(TEXT("未移 2 件")),TEXT("full retry leaves exact remaining items and revision untouched")))return;
        Advance(16);break;
    }
    case 16:
        TakeFrame(TEXT("shelf-full"));Advance();break;
    case 17:
        EndBench();break;
    default:Test(false,TEXT("unexpected staging stage"));break;
    }
}
#endif
