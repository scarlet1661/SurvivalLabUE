// Three separate invocations on one disposable slot: fit, play, reload.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeMagAudit")))
{
    using namespace FogStore;
    using namespace FogProbe;
    using Origin=EFogMagOrigin;
    constexpr int Socket=FFogGunTarget::Well;
    const int Mixed=Rifle(1,7),Short=Supply(2,6),FullWide=Supply(1,20,false,20);
    auto& Ledger=V->Ledger;
    auto& Fit=V->Selected;
    auto Check=[&](bool OK,const TCHAR* Description)
    {
        if(!OK)UE_LOG(LogTemp,Error,TEXT("MAG_AUDIT phase=%d stage=%d page=%d rev=%d report=%s"),
            V->Phase,Stage,int(Page),Ledger.Revision,*V->Report);
        return Guard(OK,Description);
    };
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.65f||Stage)return;
        if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_Copy142"))&&Page==EFogPage::Depot&&
            !V->bWriteBlocked&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated magazine audit only")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeMagReturned")))
        {
            if(!Check(V->Slot>=0&&Ledger.Returns==2&&Ledger.Placed()&&Fit.Attached(Primary)==Short&&
                Fit.Attached(OtherPrimary)==Mixed&&Fit.AttachedOrder(OtherPrimary)==38&&Fit.Pouches.Contains(RifleMag)&&
                Ledger.Count(Mixed)==2&&Ledger.Count(RifleMag)==1&&Ledger.Count(Short)==1&&
                Ledger.Shelves.ContainsByPredicate([&](const auto& T){return T.Kind==Mixed&&T.State.Layers==37;}),
                TEXT("cold return restores both feed orders and the exact spent well, pack went to shelf")))return;
            EndBench();return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeMagField")))
        {
            if(!Check(V->Slot>=0&&V->FitReady()&&Ledger.Returns==1&&Fit.Attached(Primary)==Mixed&&
                Fit.AttachedOrder(Primary)==37&&Fit.Attached(OtherPrimary)==RifleMag&&
                Fit.Packed.Num()==1&&Fit.Packed[0].State.Layers==38&&Fit.Pouches.Num()==1&&Fit.Pouches[0]==Short,
                TEXT("new process restores main, back, bag and pocket independently")))return;
            V->Phase=1;BenchTaps.Add(EKeys::Enter);Advance();return;
        }
        if(!Check(V->Slot<0&&Ledger.Revision==0&&!V->bPractice,TEXT("vacant ledger for fit matrix")))return;
        FFogLedger Stock;
        for(int K:{Kind(Primary,1),Kind(Primary,2),Kind(Primary,3),Kind(Rig,2),Kind(FogStore::Pack,1),Sidearms,Short,FullWide,RifleMag})
            if(!Check(Stock.Deposit(K),TEXT("deposit unique fixture item")))return;
        if(!Check(Stock.Deposit(Mixed,FFogSpec::Magazine(37))&&Stock.Deposit(Mixed,FFogSpec::Magazine(38)),
            TEXT("identical leading round and shell with two different tails")))return;
        Stock.Arrange();
        if(!Check(V->Commit(Stock)&&Ledger.Placed(),TEXT("place all fixture items")))return;
        auto Find=[&](int K,int64 Order=0)
        {return Ledger.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==K&&T.State.Layers==Order;});};
        FFogGunTarget Target;
        for(int I=1;I<=3;++I)
        {
            if(!Check(V->InspectRifle(Find(Kind(Primary,I)),INDEX_NONE,Target),TEXT("inspect exact current model")))return;
            for(int K:{Short,FullWide,Mixed,RifleMag})
            {
                const int64 Order=K==Mixed?37:0;
                const int Row=Find(K,Order);
                if(!Check(Row>=0&&V->RefitRifle(Target,Socket,&Ledger.Shelves[Row])&&Target.Shell==K&&
                    Target.Order==Order&&Find(K,Order)<0&&V->RefitRifle(Target,Socket,nullptr)&&
                    Find(K,Order)>=0&&Ledger.Placed(),TEXT("same physical shell can travel via every rifle and back")))return;
            }
        }
        const auto Before=Ledger.Key();
        if(!Check(V->InspectRifle(Find(Sidearms),INDEX_NONE,Target)&&!V->RefitRifle(Target,Socket,&Ledger.Shelves[Find(FullWide)])&&
            V->Report.Contains(TEXT("12"))&&Ledger.Key()==Before&&!FitsWell(Kind(Vest,1),Short)&&!FitsWell(Kind(Primary,1),Box),
            TEXT("reject wrong interface or target with a specific reason before ownership changes")))return;
        FFogEquipment Plan;
        Plan.Rank[Primary]=1;Plan.Rank[OtherPrimary]=3;Plan.Rank[Rig]=2;Plan.Rank[FogStore::Pack]=Plan.Rank[SideSlot]=1;
        Plan.Details[Primary].Seated=Plan.Details[OtherPrimary].Seated=INDEX_NONE;
        Plan.Packed.Emplace(Mixed,0,false,FFogSpec::Magazine(38));
        if(!Check(Plan.PutPocket(Mixed,INDEX_NONE,37)&&Plan.PutPocket(Short)&&V->SetFit(Plan)&&V->FitReady(),
            TEXT("first-time fit claims the precise two magazines")))return;
        const auto Pocket=Fit.PocketGrid().Tiles[0];
        if(!Check(V->InspectRifle(INDEX_NONE,Primary,Target)&&V->RefitRifle(Target,Socket,&Pocket,Origin::Pocket)&&
            Fit.Pouches.Num()==1&&Fit.AttachedOrder(Primary)==37&&Fit.Packed[0].State.Layers==38&&V->FitReady(),
            TEXT("consume only the reserved rig cell, leave twin in the bag")))return;
        if(!Check(V->InspectRifle(INDEX_NONE,OtherPrimary,Target)&&Find(RifleMag)>=0&&
            V->RefitRifle(Target,Socket,&Ledger.Shelves[Find(RifleMag)])&&V->FitReady(),TEXT("back rifle has a physical empty shell")))return;
        auto Returned=Ledger;
        Returned.Returns=Returned.Expeditions=1;
        if(!Check(Returned.Dress(Fit)&&V->Commit(Returned),TEXT("first fitting becomes a persisted outfit")))return;
        Fit=Ledger.Outfit();
        for(int64 Desired:{38,37})
        {
            const auto PackTile=Fit.Packed[0];
            if(!Check(V->InspectRifle(INDEX_NONE,Primary,Target)&&V->RefitRifle(Target,Socket,&PackTile,Origin::Bag)&&
                Fit.AttachedOrder(Primary)==Desired&&Fit.Packed.Num()==1&&Fit.Packed[0].State.Layers==75-Desired&&
                !V->RefitRifle(Target,Socket,&PackTile,Origin::Bag)&&V->FitReady()&&Ledger.Placed(),
                TEXT("staged bag swap preserves the old magazine and refuses a stale tile")))return;
        }
        EndBench();return;
    }
    if(!Run||!Run->bReady||Elapsed<.22f)return;
    auto& W=Run->Player();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    if(!H||H->Scale<=0)return;
    FString Note;
    if(Stage==0)
    {
        if(!Check(!S.bPractice&&W.bMagazine&&W.MountedSupply(Primary)==Mixed&&W.LoadedLayers==37&&
            W.OtherMagazine==RifleMag&&W.Layout.Num()>=1&&W.Layout[0].State.Layers==38&&
            W.Worn.Pouches.Contains(Short),TEXT("exact items deployed from the reopened ledger")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        const auto Original=W;
        for(int Rank=1;Rank<=3;++Rank)for(int Source:{Short,FullWide,Mixed,RifleMag})
        {
            W=Original;
            W.Worn.Rank[Primary]=Rank;
            W.Worn.Pouches.Reset();W.Worn.PocketLayers.Reset();W.Worn.PocketCells.Reset();
            const int64 Order=Source==Mixed?38:0;
            if(!Check(W.Worn.PutPocket(Source,INDEX_NONE,Order),TEXT("prepared one exact source in rig")))return;
            const auto T=W.Worn.PocketGrid().Tiles[0];
            const float Weight=W.WornMass();
            if(!Check(Run->RefitMagazine(Primary,&T,true,Note,true)&&W.Activity==EFogActivity::None&&
                Run->RefitMagazine(Primary,&T,true,Note)&&Run->StepSwap(W,.67f),TEXT("preview is pure and draw reserves only this magazine")))return;
            Run->Abort(W);
            if(!Check(W.Worn.PocketGrid().Tiles.Contains(T)&&W.MountedSupply(Primary)==Mixed&&W.LoadedLayers==37&&
                FMath::IsNearlyEqual(W.WornMass(),Weight),TEXT("cancel restores order, selected cell and mass")))return;
            if(!Check(Run->RefitMagazine(Primary,&T,true,Note)&&Run->StepSwap(W,1.f)&&
                W.MountedSupply(Primary)==Source&&W.LoadedLayers==Order&&W.Worn.Pouches[0]==Mixed&&W.Worn.LayersAt(0)==37&&
                W.OtherMagazine==RifleMag&&FMath::IsNearlyEqual(W.WornMass(),Weight),TEXT("explicit reload matrix: compact, wide, mixed and empty")))return;
            Run->Abort(W);
        }
        W=Original;Run->ApplyCargo(W);
        const auto T=W.Layout[0];
        if(!Check(!Run->RefitMagazine(SideSlot,&T,false,Note,true)&&Note.Contains(TEXT("12"))&&
            !Run->RefitMagazine(SideSlot,&T,false,Note)&&W.Layout==Original.Layout&&
            Run->RefitMagazine(Primary,&T,false,Note)&&Run->StepSwap(W,.68f),
            TEXT("long magazine rejected on sidearm, rifle allows bag reload")))return;
        Run->Abort(W);
        if(!Check(W.Layout==Original.Layout&&W.LoadedLayers==37&&Run->RefitMagazine(Primary,&T,false,Note),
            TEXT("bag cancellation keeps exact shell in hand and bag")))return;
        W.Layout[0].State.Layers=39;
        if(!Check(!Run->StepSwap(W,1.f)&&W.Layout[0].State.Layers==39&&W.LoadedLayers==37,
            TEXT("another same-kind magazine cannot silently replace a reservation")))return;
        Run->Abort(W);
        W=Original;Run->ApplyCargo(W);
        auto* Carry=Ch->Pack();
        const auto SavedItems=Carry->Items;
        W.Cargo.Reset();W.Spares={Mixed};W.Layout={T};
        Carry->Items.Init(0,Carry->Items.Num());
        for(int I=2;I<Carry->Capacity;++I)W.Spares.Add(CareGauze);
        Run->ApplyCargo(W);
        const auto Filled=W.Layout;
        if(!Check(Filled.Num()==Carry->Capacity-1&&Filled.Contains(T)&&
            Run->RefitMagazine(OtherPrimary,&T,false,Note)&&W.Layout.Num()==Filled.Num()&&
            W.Layout[0].Kind==RifleMag&&W.Layout[0].Cell==T.Cell&&W.OtherLayers==38&&W.LoadedLayers==37,
            TEXT("full bag exchange returns a physical empty magazine to the vacated cell")))return;
        W=Original;Carry->Items=SavedItems;Run->ApplyCargo(W);
        Ch->Pose.ReloadPhase=Ch->Pose.BoltPhase=-1.f;Ch->bReturningMagazine=false;
        ViewPage(EFogPage::Inventory);Advance();return;
    }
    auto Point=[&](FKey Key,int Slot)
    {
        for(const auto& B:H->Buttons)if(B.Key==Key&&B.Index==Slot&&!B.bPin&&!B.bNav)return B.P+B.Size*.5;
        return FVector2D(-100,-100);
    };
    auto Pointer=[&](FVector2D From,FVector2D To,FKey Key=EKeys::LeftMouseButton)
    {
        if(From.X<0||To.X<0)return false;
        const auto U=From*H->Scale+FVector2D(H->Left,H->Top);
        const auto B=To*H->Scale+FVector2D(H->Left,H->Top);
        return ProbePointer(GetWorld(),U,EProbe::Down,U,Key)&&(U==B||ProbePointer(GetWorld(),B,EProbe::Move,U))&&
            ProbePointer(GetWorld(),B,EProbe::Up,U,Key);
    };
    const auto& T0=W.Layout[0];
    const FVector2D PackPos=H->BoardAt+FVector2D(T0.Cell%BagWidth+(T0.bTurned?1.5:.5),T0.Cell/BagWidth+(T0.bTurned?.5:1.5))*H->CellSide;
    if(Stage==1)
    {
        if(!Check(Page==EFogPage::Inventory&&H->Board.Tiles==W.Layout,TEXT("inventory grid matches live pack")))return;
        const FVector2D Where=Point(EKeys::BackSpace,OtherPrimary);
        // Input bindings consume viewport samples on the next input tick.
        if(!Check(Pointer(PackPos,Where),TEXT("send drag to the second physical slot")))return;
        Advance();return;
    }
    if(Stage==2)
    {
        if(!Check(W.Layout.Num()>=1&&
            W.OtherMagazine==Mixed&&W.OtherLayers==38&&W.Layout[0].Kind==RifleMag&&W.LoadedLayers==37,
            TEXT("real pointer drags from lower bag cell onto second rifle only")))return;
        if(!Check(Pointer(PackPos,PackPos,EKeys::RightMouseButton),TEXT("open empty shell context menu")))return;
        Advance();return;
    }
    if(Stage==3)
    {
        const auto& M=H->ItemMenu;
        const int I=M.Lines.IndexOfByPredicate([](const auto& L){return L.Op==EFogItemOp::Reload&&L.Enabled;});
        const auto Pick=M.At+FVector2D(M.Width*.5,M.Top()+(I+.5)*M.Step);
        if(!Check(M.Open()&&I>=0&&Pointer(Pick,Pick),TEXT("choose fit from real menu")))return;
        Advance();return;
    }
    if(Stage==4)
    {
        if(!Check(Page==EFogPage::Field&&W.Activity==EFogActivity::Charge&&W.LoadedLayers==37,
            TEXT("bag context action starts rather than bypasses the interruptible reload")))return;
        Advance();return;
    }
    if(W.Activity!=EFogActivity::None&&Elapsed<5.f)return;
    if(Stage==5)
    {
        if(!Check(W.MountedSupply(Primary)==RifleMag&&W.Layout[0].State.Layers==37&&W.OtherLayers==38,
            TEXT("live seat moves mixed mag to original bag slot")))return;
        Press(EKeys::R);Advance();return;
    }
    if(Stage==6)
    {
        if(!Check(W.MountedSupply(Primary)==Short&&W.Worn.Pouches.Contains(RifleMag)&&W.OtherLayers==38,
            TEXT("R uses a loaded matching reserve; other weapon untouched")))return;
        W.Exit=Fog::West;Run->EndRound(EFogOutcome::Evacuated);Advance();return;
    }
    if(!Check(S.bSaved&&W.Outcome==EFogOutcome::Evacuated&&Ledger.Returns==2,
        TEXT("successful extraction settlement wrote the live outfit")))return;
    EndBench();return;
}
