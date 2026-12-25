// Included by CabinBench, outside shipping builds. Only runs under the isolated cabin slot.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeSortCheck")))
{
    using namespace FogProbe;
    using namespace FogStore;
    if(Elapsed<.32f)return;
    auto* H=Cast<ARidgeHUD>(GetHUD());
    if(!Check(H&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&
        FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("dedicated locker check")))return;
    const bool Draw=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const int Mixed=Rifle(1,14);
    const auto Shell=FFogSpec::Magazine(19);
    Built.Seated=Mixed;Built.SeatedLayers=41;
    auto Other=Scuffed;Other.Wear=19;
    auto Press=[&](FKey K){Inject(K,true);Inject(K,false);};
    auto TapButton=[&]()
    {
        if(!Draw){Hotkey(EKeys::J);return true;}
        const auto* Button=H->Buttons.FindByPredicate([](const auto& B){return B.Key==EKeys::J;});
        if(!Check(Button&&Button->Size.X>=120&&Button->Size.Y>=34,TEXT("visible tidy action on current page")))return false;
        const auto P=FVector2D(H->Left,H->Top)+(Button->P+Button->Size*.5)*H->Scale;
        return Check(ProbePointer(GetWorld(),P,EProbe::Down,P)&&ProbePointer(GetWorld(),P,EProbe::Up,P),
            TEXT("pointer hits action without a focus shortcut"));
    };
    auto Reload=[&]()
    {
        const auto Stamp=L.Key();
        const auto Pieces=L.Shelves;
        V->bLoaded=false;V->Load();
        return !V->bWriteBlocked&&Stamp==L.Key()&&L.Shelves==Pieces&&L.Placed();
    };
    auto Preserved=[&]()
    {
        return L.Placed()&&!L.Waiting()&&L.HasPiece(Jacket,Scuffed)&&L.HasPiece(Jacket,Other)&&
            L.HasPiece(Mixed,Shell)&&L.HasPiece(Gun,Built)&&L.Count(Gun)==2&&L.Count(Jacket)==3&&
            L.Count(Mixed)==1&&L.Count(RifleFull)==3&&V->Selected.Rank[FogStore::Pack]==1&&
            V->Selected.Packed.Num()==1&&V->Selected.Packed[0]==FFogTile(RifleFull,7,true)&&
            L.Wearing.Packed==V->Selected.Packed;
    };
    if(Stage==0)
    {
        if(!Check(L.Revision==0&&V->Selected.Empty(),TEXT("fresh fixture")))return;
        auto Stock=L;
        if(!Check(V->Commit({})&&V->Sort()&&L.Revision==1&&L.Shelves.IsEmpty(),TEXT("empty tidy never writes twice")))return;
        auto CapacityTest=L;CapacityTest.Units(0)=CapacityTest.Capacity();
        if(!Check(V->Commit(CapacityTest)&&V->Sort()&&L.Shelves.Num()==L.Capacity()&&!L.Waiting()&&Reload(),
            TEXT("full cabinet has no overflow or duplication")))return;
        CapacityTest=L;
        if(!Check(CapacityTest.Deposit(Gun,Built)&&V->Commit(CapacityTest)&&L.Waiting()==1,TEXT("blocked cabinet retains pending rifle")))return;
        const FString Stamp=L.Key();
        if(!Check(!V->Sort()&&L.Key()==Stamp&&L.Waiting()==1&&L.OverflowPiece(Gun)==Built&&Reload(),
            TEXT("insufficient room leaves both slots and pending state intact")))return;
        Stock.Revision=L.Revision;Stock.Expeditions=Stock.Returns=Stock.Cabin.Issued=1;
        if(!Check(Stock.Deposit(Gun,Built)&&Stock.Deposit(Jacket,Scuffed)&&Stock.Deposit(Jacket,Other)&&
            Stock.Deposit(Mixed,Shell),TEXT("store two unique plates and mixed rounds")))return;
        for(int I=0;I<40;++I)Stock.Deposit(I%7);
        Stock.Arrange();
        auto Scatter=[&](int KindId,FFogSpec State,int Cell)
        {
            const int I=FindPiece(Stock.Shelves,KindId,State);
            if(I<0)return false;
            Stock.Shelves[I].Cell=Cell;Stock.Shelves[I].bTurned=true;
            return true;
        };
        if(!Check(Scatter(Gun,Built,180)&&Scatter(Jacket,Other,955)&&Scatter(Mixed,Shell,981)&&
            Stock.Placed()&&V->Commit(Stock),TEXT("three distant items including a rotated rifle")))return;
        FFogEquipment Outfit;Outfit.Rank[FogStore::Pack]=1;Outfit.Packed.Emplace(RifleFull,7,true);
        if(!Check(V->SetFit(Outfit)&&Preserved(),TEXT("wear a pack with a sideways spare")))return;
        Hotkey(EKeys::Tab);
        if(!Check(Room->Panel==ECabinPage::Drawer&&Room->Site==Locker&&KeyName(EKeys::J)==TEXT("J"),TEXT("Tab presents cabinet and default tidy key")))return;
        Advance();return;
    }
    if(Stage==1){Shot(TEXT("locker-before"));Advance();return;}
    if(Stage==2)
    {
        V->Expected=L.Revision;
        Room->DrawerTop=52;
        const int Index=FindPiece(L.Shelves,Jacket,Other);
        if(!Check(Index>=0,TEXT("locate the worn copy")))return;
        const auto Item=L.Shelves[Index];
        if(Draw)
        {
            const auto At=FVector2D((H->Width-1272)*.5+694+Item.Cell%16*34,(H->Height-714)*.5+135+(Item.Cell/16-52)*34);
            if(!Check(Room->DrawerPointer(true,At)&&Room->bPressed&&Room->InHand==Item,TEXT("real cross-page grab")))return;
            Press(EKeys::J);
            Advance(21);return;
        }
        ShelfMark=Item;
        Advance(22);return;
    }
    if(Stage==21)
    {
        const auto Item=ShelfMark;
        const auto At=FVector2D((H->Width-1272)*.5+694+Item.Cell%16*34,(H->Height-714)*.5+135+(Item.Cell/16-52)*34);
        {
            if(!Check(Room->bPressed&&Room->InHand==Item&&L.Revision==V->Expected&&Room->DrawerPointer(false,At),
                TEXT("sort cannot steal a drag or change its revision")))return;
        }
        Advance(22);return;
    }
    if(Stage==22)
    {
        Shot(TEXT("locker-selection"));Advance(3);return;
    }
    if(Stage==3)
    {
        V->Expected=L.Revision;
        if(!TapButton())return;
        Advance(31);return;
    }
    if(Stage==31)
    {
        if(!Check(L.Revision==V->Expected+1&&Preserved()&&ShelfMark.State==Other&&ShelfMark.Kind==Jacket&&
            ShelfMark.Cell!=955&&Room->DrawerTop<=ShelfMark.Cell/16&&ShelfMark.Cell/16<Room->DrawerTop+PageRows&&
            FindPiece(L.Shelves,Gun,Built)>=0&&L.Shelves[FindPiece(L.Shelves,Gun,Built)].bTurned,TEXT("one click sorts all pages and follows precise vest and orientation")))return;
        Advance(4);return;
    }
    if(Stage==4){Shot(TEXT("locker-after"));Advance();return;}
    if(Stage==5)
    {
        V->Expected=L.Revision;
        Press(EKeys::J);Press(EKeys::O);Advance(51);return;
    }
    if(Stage==51)
    {
        if(!Check(V->Expected==L.Revision&&Reload()&&Preserved(),TEXT("repeat and reload preserve every piece, mark and bag layout")))return;
        Hotkey(EKeys::One);
        if(!Check(Page==EFogPage::Warehouse&&L.Shelves.IsValidIndex(Choice)&&L.Shelves[Choice]==ShelfMark,
            TEXT("same selection in equipment locker")))return;
        TMap<FKey,FKey> Keys;Keys.Add(EKeys::J,EKeys::NumPadFour);
        if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&SaveBindings(Keys),TEXT("save isolated sort shortcut")))return;
        FieldBindings.Reset();LoadBindings();
        if(!Check(KeyName(EKeys::J)==TEXT("Num4"),TEXT("current keyboard label after reopening")))return;
        auto Reposition=L;
        Reposition.Shelves[Choice].Cell=955;
        if(!Check(V->Commit(Reposition),TEXT("spread items again")))return;
        ShelfMark=L.Shelves[Choice];RestoreShelf(ShelfTop,ARidgeHUD::ShelfPage,true);
        V->Expected=L.Revision;
        Press(EKeys::J);Advance(52);return;
    }
    if(Stage==52)
    {
        if(!Check(L.Revision==V->Expected,TEXT("vacated J cannot sort")))return;
        Press(EKeys::NumPadFour);Advance(53);return;
    }
    if(Stage==53)
    {
        if(!Check(L.Revision==V->Expected+1&&L.Shelves.IsValidIndex(Choice)&&L.Shelves[Choice].State==Other&&
            L.Shelves[Choice].Cell!=955&&Preserved(),TEXT("new key sorts at equipment desk with correct selection")))return;
        Advance(6);return;
    }
    if(Stage==6){Shot(TEXT("locker-equipped"));Advance();return;}
    if(Stage==7)
    {
        auto Reposition=L;
        Reposition.Shelves[Choice].Cell=955;
        if(!Check(V->Commit(Reposition),TEXT("set up second mouse pass")))return;
        V->Expected=L.Revision;
        FocusFitting(false);
        Advance();return;
    }
    if(Stage==8)
    {
        if(!TapButton())return;
        Advance(81);return;
    }
    if(Stage==81)
    {
        if(!Check(Page==EFogPage::Warehouse&&L.Revision==V->Expected+1&&Preserved()&&Reload()&&Preserved(),
            TEXT("left focus click tidies without refilling or changing outfit")))return;
        Hotkey(EKeys::Escape);Hotkey(EKeys::Tab);
        auto Reposition=L;
        Reposition.Shelves[FindPiece(L.Shelves,Jacket,Other)].Cell=955;
        if(!Check(V->Commit(Reposition),TEXT("set up remapped cabin pass")))return;
        V->Expected=L.Revision;
        Press(EKeys::J);Advance(82);return;
    }
    if(Stage==82)
    {
        if(!Check(L.Revision==V->Expected,TEXT("old key is inactive in cabin")))return;
        Press(EKeys::NumPadFour);Advance(83);return;
    }
    if(Stage==83)
    {
        if(!Check(L.Revision==V->Expected+1&&Room->Panel==ECabinPage::Drawer&&Reload()&&Preserved(),
            TEXT("changed key also sorts in cabin without leaving it")))return;
        Advance(9);return;
    }
    if(Stage==9){Shot(TEXT("locker-remap"));Advance();return;}
    EndBench();return;
}
