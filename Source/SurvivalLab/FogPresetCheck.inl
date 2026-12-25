    if(!Done(V->SlotName(0).StartsWith(TEXT("Test_Fog_Service_Preset"))&&!V->bWriteBlocked&&!InFog(),
        TEXT("presets use isolated service fixtures only")))return;
    if(Elapsed<.2f)return;
    auto& Book=V->PresetPane;
    const int NewVest=Kind(Vest,2),Second=Kind(Primary,2);
    FFogSpec Used,Fresh;
    Used.Wear=17;
    Fresh.Wear=3;Fresh.Front.Rank=1;Fresh.Front.Wear=4;
    const bool Cold=FParse::Param(Cmd,TEXT("RidgePresetRead"));
    if(Cold)
    {
        if(!Done(V->Slot>=0&&L.Returns==1&&L.Placed()&&L.Wearing.Hand==RifleFull&&
            L.Wearing.Count(Unit)==1&&L.Wearing.Count(NewVest)==0&&L.Wearing.Packed.Num()==1&&
            L.Wearing.Packed[0].Kind==FogStore::Box&&L.Wearing.Packed[0].Cell==2,TEXT("restored physical kit survived a process restart")))return;
        V->Selected=L.Outfit();
        FogKey(EKeys::R);FogKey(EKeys::G);
        if(!Done(Book.Open&&Book.Cards[0].Items[Vest]==NewVest&&Book.Cards[0].Items[Primary]==Second&&
            !Book.Cards[1].Count()&&Book.CanApply()&&Book.Cards[2].Items[Primary]==Unit&&Book.Target.Details[Vest]==Fresh,
            TEXT("saved preferences resolve only real stock after restart")))return;
        EndBench();return;
    }
    if(Stage==0)
    {
        if(!Done(Page==EFogPage::Depot&&V->Slot<0,TEXT("new fitting desk")))return;
        // No exit has happened yet. Even the first fit must resolve two
        // distinct physical items before it can be applied.
        const auto Before=L.Key();
        const FFogEquipment Original=V->Selected;
        V->Selected={};
        Book.Cards[0].Items[Primary]=Book.Cards[0].Items[OtherPrimary]=Unit;
        Book.Preview(*V);
        if(!Done(Book.Change==1&&Book.Missing==1&&Book.Short[OtherPrimary]&&!Book.CanApply()&&L.Key()==Before,
            TEXT("one rifle cannot fill both slots on a fresh profile")))return;
        Book.Cards[0].Items[OtherPrimary]=0;
        Book.Preview(*V);
        if(!Done(Book.CanApply()&&L.Key()==Before,TEXT("first fit only reserves on a copy")))return;
        V->Selected=Original;
        FFogLedger Seed;
        Seed.GrantStock();Seed.Returns=Seed.Expeditions=1;
        if(!Done(Seed.Deposit(Second)&&Seed.Deposit(NewVest,Used)&&Seed.Deposit(NewVest,Fresh)&&
           Seed.Deposit(Cap)&&Seed.Deposit(Kind(Headset,1))&&V->Commit(Seed),TEXT("two items, same name, different wear and plates")))return;
        FFogEquipment KitToSave;
        KitToSave.Rank[Primary]=2;KitToSave.Rank[Vest]=2;KitToSave.Details[Vest]=Fresh;
        KitToSave.Rank[Pack]=1;KitToSave.Rank[Rig]=1;KitToSave.Rank[Helmet]=1;
        if(!Done(V->SetFit(KitToSave),TEXT("equip the intended set through normal ledger write")))return;
        Tap(EKeys::R);Advance();return;
    }
    if(Stage==1)
    {
        if(!Done(Page==EFogPage::Presets&&!Book.Open&&Click(EKeys::G),TEXT("old components remain the default tab")))return;
        Advance();return;
    }
    if(Stage==2)
    {
        if(!Done(Book.Open&&!Book.CanApply()&&!Book.Cards[0].Count()&&Book.Stamp==L.Key(),TEXT("empty plan cannot change outfit")))return;
        Photo(TEXT("plan-empty"));Tap(EKeys::V);Advance();return;
    }
    if(Stage==3)
    {
        if(!Done(Book.Cards[0].Count()==5&&!Book.Replacing&&Book.Keep==5&&!Book.Change&&L.Revision==2,
            TEXT("saving stores item preferences without buying, consuming or committing inventory")))return;
        Photo(TEXT("plan-saved"));
        Advance(30);return;
    }
    if(Stage==30)
    {
        FFogEquipment Starting;
        for(int SlotIndex:{Primary,Vest,Rig,Pack,Headset})Starting.Rank[SlotIndex]=1;
        Starting.MainShell=RifleFull;
        Starting.Packed.Emplace(FogStore::Box,2,false,FFogSpec{});
        if(!Done(Starting.PutPocket(RifleFull)&&V->SetFit(Starting),TEXT("original gear has an unrelated headset, quick slot and mounted magazine")))return;
        // A stale panel may refresh its comparison but must not apply.
        const auto Before=L.Key();
        FogKey(EKeys::Enter);
        if(!Done(Book.Stamp==Before&&L.Key()==Before&&Book.Status.Contains(TEXT("重新确认"))&&Book.CanApply(),
            TEXT("reject stale comparison, refresh all decisions")))return;
        FogKey(EKeys::V);
        if(!Done(Book.Replacing&&Book.Cards[0].Items[Vest]==NewVest,TEXT("writing over an existing plan requires a second action")))return;
        FogKey(EKeys::Escape);
        if(!Done(Book.Open&&!Book.Replacing&&Book.Cards[0].Items[Vest]==NewVest,TEXT("cancel leaves the old plan intact")))return;
        auto Fewer=L;
        if(!Done(Fewer.Withdraw(Cap,{})&&V->Commit(Fewer),TEXT("remove one locker item")))return;
        Tap(EKeys::One);Advance(4);return;
    }
    if(Stage==4)
    {
        if(!Done(Book.Missing==1&&Book.Change==2&&Book.Keep==3&&Book.Short[Helmet]&&!Book.CanApply(),
            TEXT("one missing helmet is located alongside possible swaps and preserved slots")))return;
        const auto Before=L.Key();
        FogKey(EKeys::Enter);
        if(!Done(L.Key()==Before&&L.Wearing.Hand==RifleFull&&V->Selected.Rank[Primary]==1&&V->Selected.Rank[Headset]==1,
            TEXT("missing item leaves every original piece in place")))return;
        Photo(TEXT("plan-short"));Advance();return;
    }
    if(Stage==5)
    {
        auto FullLocker=L;
        if(!Done(FullLocker.Deposit(Cap),TEXT("return missing helmet")))return;
        auto FullFit=V->Selected;
        FullFit.Rank[Helmet]=1;
        if(!Done(FullLocker.Dress(FullFit),TEXT("wear the helmet to avoid freeing extra space")))return;
        FullLocker.Arrange();
        int Room=FullLocker.Capacity();
        for(const auto& T:FullLocker.Shelves)Room-=Area(T.Kind);
        FullLocker.Stock[0]+=Room;
        FullLocker.Arrange();
        if(!Done(Room>0&&FullLocker.Placed()&&!FullLocker.Waiting()&&V->Commit(FullLocker),TEXT("fill locker without an overflow")))return;
        V->Selected=L.Outfit();
        Tap(EKeys::Enter);Advance();return;
    }
    if(Stage==6)
    {
        if(!Done(Book.Change==2&&!Book.Missing&&!Book.CanApply()&&Book.Problem.Contains(TEXT("储物柜")),
            TEXT("preview includes old rifle magazine space before accepting a full locker swap")))return;
        const auto Before=L.Key();
        FogKey(EKeys::Enter);
        if(!Done(L.Key()==Before&&V->Selected.MainShell==RifleFull&&L.Wearing.Hand==RifleFull,
            TEXT("no implicit magazine loss on a full locker")))return;
        Photo(TEXT("plan-full"));Advance();return;
    }
    if(Stage==7)
    {
        auto Clear=L;
        Clear.Stock[0]=0;
        if(!Done(V->Commit(Clear),TEXT("free storage")))return;
        FogKey(EKeys::G);Tap(EKeys::G);Advance();return;
    }
    if(Stage==8)
    {
        if(!Done(Book.CanApply()&&Book.Change==2&&Book.Keep==4&&Book.Target.Details[Vest]==Fresh&&
            Book.Target.MainShell==FFogEquipment::AutoLoad&&Book.Target.Rank[Headset]==1&&
            Book.Target.Pouches==V->Selected.Pouches&&Book.Target.Packed==V->Selected.Packed&&
            Book.Target.Packed.Num()==1&&Book.Target.Packed[0].Cell==2&&L.Credits==1800&&Book.Stamp==L.Key(),
            TEXT("highest durability, matching insert, no spending and no changes to unrelated slots")))return;
        Photo(TEXT("plan-compare"));Tap(EKeys::Enter);Advance();return;
    }
    if(Stage==9)
    {
        if(!Done(Book.HasUndo&&V->Selected.Rank[Primary]==2&&V->Selected.Details[Vest]==Fresh&&
            L.Wearing.Packed==Book.Undo.Packed&&L.Wearing.Count(NewVest)==1&&L.HasStored(NewVest,Used)&&L.HasStored(Unit,{})&&
            L.Count(RifleFull)==3&&L.Wearing.Count(RifleFull)==1&&V->Selected.Rank[Headset]&&
            L.Credits==1800&&L.Placed(),TEXT("no duplication, swapped rifle and magazine return to locker, lower durability stays in stock")))return;
        Photo(TEXT("plan-applied"));Advance(90);return;
    }
    if(Stage==90)
    {
        if(!Done(Click(EKeys::BackSpace),TEXT("undo through the visible button")))return;
        Advance(10);return;
    }
    if(Stage==10)
    {
        if(!Done(!Book.HasUndo&&V->Selected.MainShell==RifleFull&&L.Wearing.Count(RifleFull)==2&&
            L.Wearing.Count(Unit)==1&&L.HasStored(Second,{})&&L.HasStored(NewVest,Fresh)&&L.HasStored(NewVest,Used)&&
            L.Credits==1800&&L.Placed()&&L.Valid(),TEXT("undo returns the exact primary, quick items, mounted shell and plates")))return;
        Photo(TEXT("plan-restored"));
        Tap(EKeys::Two);Advance();return;
    }
    if(Stage==11)
    {
        if(!Done(Book.Pick==1&&!Book.CanApply()&&!Book.Cards[1].Count(),TEXT("switching cards does not reuse the previous order")))return;
        FogKey(EKeys::Three);
        const auto Before=L.Key();
        FogKey(EKeys::V);
        FogKey(EKeys::G);
        FogKey(EKeys::G);
        if(!Done(Book.Open&&Book.Pick==2&&Book.Cards[2].Items[Primary]==Unit&&
            Book.Cards[0].Items[Primary]==Second&&Book.Cards[1].Count()==0&&Before==L.Key(),
            TEXT("independent preferences survive close and reopen and cannot debit gear")))return;
        Tap(EKeys::Escape);Advance();return;
    }
    if(!Done(Page==EFogPage::Depot&&!Book.Open&&V->FitReady(),TEXT("return to departure with usable original equipment")))return;
    EndBench();return;
