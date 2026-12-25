// Isolated field HUD rehearsal. Seed a visible case and wounds, then use
// real collection, packing, sights, inventory and boarding state machines.

{
    using namespace FogStore;
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Copy"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
            TEXT("HUD rehearsal in new isolated slot")))return;
        V->bPractice=true;V->Contract=0;V->Module=-1;V->Kit=0;V->MapId=0;
        for(int I=0;I<Slots;++I){V->Ledger.Equipment[Kind(I,2)-Gear]=1;V->Selected.Rank[I]=2;}
        V->Selected.Pouches={RifleFull,RifleFull,Box};
        if(!Guard(V->FitReady(),TEXT("real kit ready")))return;
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady||Elapsed<.27f)return;
    auto& W=Run->Player();
    auto& Feed=Run->FieldFeed;
    auto& BodyState=W.Condition;
    auto Place=[&](int Site,int Delta)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Run->Spot(Site)+FVector(Delta,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        SetControlRotation(FRotator(-8,0,0));Ch->ResetCamera();
    };
    auto Snap=[&](const TCHAR* Name)
    {
        UE_LOG(LogTemp,Display,TEXT("HUD_CAPTURE %d %s"),Stage,Name);
        Capture(Name);Advance();
    };
    switch(Stage)
    {
    case 0:
    {
        if(!Guard(S.bPractice&&!S.bEnded&&W.bEquipped&&W.bHasPack&&BodyState.Sim.S.Ready()&&!DebugField(),
            TEXT("real non-debug field and body")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        FFogFieldFeed Example;
        Example.Collect(1.,1,TEXT("甲"));Example.Collect(2.,2,TEXT("乙"));Example.Collect(2.5,1,TEXT("甲"));
        Require(Example.Items.Num()==2&&Example.Items.Last().Count==2,TEXT("A/B/A retains both, sums only A"));
        Example.Collect(3.,80,TEXT("弹"),17,0,TEXT("发"));Example.Collect(4.,80,TEXT("弹"),4,0,TEXT("发"));
        Require(Example.Loot(4.).Contains(TEXT("21 发"))&&Example.Loot(7.).IsEmpty(),TEXT("partial stacks total rounds then expire"));
        Example.Collect(7.,1,TEXT("甲"));
        Require(Example.Items.Num()==1&&Example.Items[0].Count==1,TEXT("expired stack starts at one"));
        Require(FFogFieldFeed::NearSight(683,384,1366,768,0,0)&&
            !FFogFieldFeed::NearSight(683,468,1366,768,14,20),TEXT("centre suppressed, shifted navigation visible"));
        Example.Collect(7.1,1,TEXT("甲"),-1,0,TEXT("件"),TEXT("放回"));
        Require(Example.Items.Num()==1&&Example.Items.Last().Count==0&&Example.Loot(7.1).Contains(TEXT("合计 0 件")),TEXT("return cancels gain"));
        Example.Collect(7.2,80,TEXT("弹"),17,0,TEXT("发"));
        Example.Collect(7.3,80,TEXT("弹"),-5,0,TEXT("发"),TEXT("放回"),12);
        Example.Collect(7.4,81,TEXT("弹"),4,0,TEXT("发"));
        Require(Example.Items.Num()==3&&Example.Latest(7.5)&&Example.Latest(7.5)->Kind==80&&
            Example.Loot(7.5).Contains(TEXT("合计 +12 发"))&&Example.Loot(7.5).Contains(TEXT("原位剩 12 发")),
            TEXT("round change, last remainder and different calibres are independent"));
        Example.Collect(7.6,2,TEXT("乙"),-1,-300,TEXT("件"),TEXT("放下"));
        Example.Collect(7.7,3,TEXT("材料"));
        Require(Example.Banner(7.8,TEXT("已完成"),true,false).Contains(TEXT("−1 件")),TEXT("loss survives other gains"));
        Example.Objective(TEXT("缺少物资"),7.9,true);
        Require(Example.Banner(8.,TEXT("已完成"),true,false)==TEXT("缺少物资"),TEXT("eligibility loss takes priority over success"));
        Example.Interrupted(8.,TEXT("中断"));
        Require(Example.Banner(8.1,TEXT("已完成"),false,true)==TEXT("中断")&&
            Example.Banner(8.1,TEXT("已完成"),true,true)==TEXT("中断")&&
            Example.Banner(13.,FString(),true,false).IsEmpty(),TEXT("interruption beats success in play and panels and expires"));
        W.Cargo.Reset();W.Layout.Reset();W.Spares.Reset();W.AreaMask=0;
        W.Worn.Pouches={Mag,Supply(0,10,true)};W.Worn.PocketCells={0,3};W.Worn.PocketLayers.Reset();
        Run->ApplyCargo(W);
        auto* Bin=S.Cache(0);
        if(!Guard(Bin!=nullptr,TEXT("stock site")))return;
        Bin->Contents={1,1};Bin->bSearched=true;Bin->ClaimedBy=INDEX_NONE;Bin->Placement.Reset();Bin->Returned.Reset();
        S.Contract=0;S.Chapter=0;
        Place(0,-119);Run->Track(6,Fog::East,true);Run->SyncOrderStep();Advance();return;
    }
    case 1:
        if(!Guard(FFogFieldFeed::Danger(W).IsEmpty()&&Run->Near(W)==0,TEXT("no phantom warning on approach")))return;
        Snap(TEXT("hud-healthy"));return;
    case 2:
        BodyState.Sim.Wound(FFogBodyState::ShinL,true);BodyState.Sim.RevealAt=-1;BodyState.Project();
        W.LastHit=S.Elapsed;W.LastDamage=25;
        if(!Guard(Run->TakeOne(W,1)&&Run->TakeOne(W,1),TEXT("two real pickups")))return;
        W.AreaMask|=3;Run->SyncOrderStep();
        Run->Track(6,Fog::East,true);
        if(!Guard(Feed.Items.Num()==1&&Feed.Items[0].Count==2&&W.Count(1)==2&&Feed.ShowingOrder(S.Elapsed)&&
            Feed.Order.Contains(TEXT("撤离"))&&FFogFieldFeed::Danger(W)==TEXT("严重失血"),
            TEXT("objective and heavy bleed survive merged pickups")))return;
        Advance();return;
    case 3:
        if(!Guard(!Ch->bClose&&S.bManualTrack&&Feed.ShowingOrder(S.Elapsed)&&
            !Feed.Loot(S.Elapsed).IsEmpty()&&!FFogFieldFeed::Danger(W).IsEmpty(),TEXT("simultaneous field layers")))return;
        Require(Feed.Banner(S.Elapsed,Feed.Welcome,false,true).IsEmpty(),TEXT("no obsolete entry notice under urgent wound"));
        Capture(TEXT("hud-injured"));Advance(203);return;
    case 203:
        if(!Guard(Run->Stow(1)&&W.Count(1)==1&&Feed.Items.Num()==1&&Feed.Items[0].Count==1&&
            Feed.Items[0].Value==Fog::Goods(1).Value&&Feed.Loot(S.Elapsed).Contains(TEXT("合计 +1 件")),
            TEXT("two items in, one back to the case leaves exactly one")))return;
        Advance(204);return;
    case 204:
        Capture(TEXT("hud-return"));Advance(205);return;
    case 205:
        if(!Guard(Run->TakeOne(W,1)&&W.Count(1)==2&&Feed.Items.Num()==1&&Feed.Items[0].Count==2&&!Feed.Items[0].bOut,
           TEXT("retrieving the returned item restores the net count")))return;
        Advance(4);return;
    case 4:
        Key(EKeys::RightMouseButton);Advance();return;
    case 5:
        if(Elapsed<.51f)return;
        if(!Guard(Ch->bClose&&BodyState.Sim.S.Bleeding(),TEXT("still bleeding while aiming")))return;
        Snap(TEXT("hud-aim"));return;
    case 6:
        KeyUp(EKeys::RightMouseButton);Advance();return;
    case 7:
        if(!Guard(Run->BeginPacking(W,false,0,1),TEXT("start manual packing")))return;
        Advance();return;
    case 8:
        if(!Guard(W.Activity==EFogActivity::PackRounds&&Run->Prompt().Contains(TEXT("压弹"))&&
            BodyState.Sim.S.Bleeding()&&Feed.ShowingOrder(S.Elapsed),TEXT("packing independent of danger and order")))return;
        Snap(TEXT("hud-pack"));return;
    case 9:
        Key(EKeys::Tab);KeyUp(EKeys::Tab);
        if(!Guard(Page==EFogPage::Inventory&&W.Activity==EFogActivity::None&&
            !Run->Prompt().Contains(TEXT("压弹")),*FString::Printf(TEXT("opening bag interrupts field packing and clears progress (page=%d work=%d exit=%d prompt=%s)"),int(Page),int(W.Activity),int(W.Exit),*Run->Prompt())))return;
        Advance();return;
    case 10:
        if(!Guard(!FFogFieldFeed::Danger(W).IsEmpty()&&Run->BeginPacking(W,false,0,1),
            TEXT("new action from inside the inventory")))return;
        Advance(100);return;
    case 100:
        if(!Guard(Page==EFogPage::Inventory&&W.Activity==EFogActivity::PackRounds&&
            !FFogFieldFeed::Danger(W).IsEmpty(),TEXT("live injury and action in bag")))return;
        Snap(TEXT("hud-bag"));return;
    case 101:
        Key(EKeys::F);KeyUp(EKeys::F);
        if(!Guard(W.Activity==EFogActivity::None&&!Run->Prompt().Contains(TEXT("压弹")),*FString::Printf(TEXT("cancel clears action in same input (page=%d work=%d exit=%d prompt=%s)"),int(Page),int(W.Activity),int(W.Exit),*Run->Prompt())))return;
        Advance(102);return;
    case 102:
        Require(Feed.Stopped(S.Elapsed)&&Feed.Banner(S.Elapsed,TEXT("已完成"),true,true).Contains(TEXT("已停")),
            TEXT("cancel result still present after next frame"));
        Snap(TEXT("hud-stopped-bag"));return;
    case 103:Press(EKeys::Tab);Advance(12);return;
    case 12:
        if(!Guard(Page==EFogPage::Field&&W.Activity==EFogActivity::None,TEXT("returned from bag")))return;
        Snap(TEXT("hud-cancel"));return;
    case 13:
        if(!Guard(Run->BeginPacking(W,false,0,1),TEXT("resume remaining rounds")))return;
        Advance();return;
    case 14:
        if(W.Activity!=EFogActivity::None&&Elapsed<10)return;
        if(!Guard(W.Activity==EFogActivity::None&&Rounds(W.Worn.Pouches[0])==10&&
            !Run->Prompt().Contains(TEXT("压弹"))&&!Feed.ShowingOrder(S.Elapsed)&&Feed.Loot(S.Elapsed).IsEmpty(),
            *FString::Printf(TEXT("completion, stock exact, both feeds expired (page=%d work=%d exit=%d prompt=%s)"),int(Page),int(W.Activity),int(W.Exit),*Run->Prompt())))return;
        Ch->SetPosture(ERidgeStance::Low,false);Advance();return;
    case 15:
        if(!Guard(Ch->Stance==ERidgeStance::Low&&BodyState.Sim.S.Bleeding(),TEXT("low by cover still critical")))return;
        Snap(TEXT("hud-cover"));return;
    case 16:
        Ch->SetPosture(ERidgeStance::Standing,false);Place(Fog::East,12);Advance();return;
    case 17:
        Press(EKeys::F);Advance();return;
    case 18:
        if(!Guard(W.Exit==Fog::East&&W.Waiting>0&&!FFogFieldFeed::Danger(W).IsEmpty(),*FString::Printf(TEXT("evacuation with live warning (page=%d work=%d exit=%d prompt=%s)"),int(Page),int(W.Activity),int(W.Exit),*Run->Prompt())))return;
        Snap(TEXT("hud-exit"));return;
    case 19:
        Press(EKeys::Tab);Advance();return;
    case 20:
        if(!Guard(Page==EFogPage::Inventory&&W.Exit==Fog::East,*FString::Printf(TEXT("inventory retains boarding time (page=%d work=%d exit=%d prompt=%s)"),int(Page),int(W.Activity),int(W.Exit),*Run->Prompt())))return;
        Snap(TEXT("hud-exit-bag"));return;
    case 21:
        Press(EKeys::B);Advance();return;
    case 22:
        if(!Guard(Page==EFogPage::Health&&V->Ledger.Revision==0&&W.Exit==Fog::East,*FString::Printf(TEXT("treatment keys and remaining time available (page=%d work=%d exit=%d prompt=%s)"),int(Page),int(W.Activity),int(W.Exit),*Run->Prompt())))return;
        Snap(TEXT("hud-care"));return;
    case 23:
        Key(EKeys::Enter);KeyUp(EKeys::Enter);
        if(!Guard(Page==EFogPage::Field&&W.Activity==EFogActivity::Mend&&!W.bFromPocket&&
            W.DressingItem==Patch&&W.DressingSite==FFogBodyState::ShinL&&Run->Prompt().Contains(TEXT("本人"))&&
            Run->Prompt().Contains(TEXT("背包")),TEXT("care confirmation matches the actual bag, remedy and injured limb")))return;
        Advance();return;
    case 24:
        if(!Guard(W.AvailableCare(Patch)==1,TEXT("actual bag held until completion")))return;
        UE_LOG(LogTemp,Display,TEXT("HUD_CAPTURE %d hud-treating"),Stage);
        Capture(TEXT("hud-treating"));Advance(124);return;
    case 124:
        Run->Abort(W);Advance(25);return;
    case 25:
        if(!Guard(W.Activity==EFogActivity::None&&!W.Condition.Sim.S.Job.Active()&&W.AvailableCare(Patch)==1&&
            !Run->Prompt().Contains(TEXT("急救包")),TEXT("only this treatment stopped, one kit retained")))return;
        Key(EKeys::B);KeyUp(EKeys::B);Advance();return;
    case 26:
        if(!Guard(Page==EFogPage::Health&&CarePick==Patch&&MessageEnd<=GetWorld()->GetRealTimeSeconds(),
            TEXT("reopen injury has no old stop notice")))return;
        ViewPage(EFogPage::Field);
        Feed.Interrupted(S.Elapsed,TEXT("已停止"));
        Feed.Collect(S.Elapsed,1,TEXT("材料"));
        Feed.Objective(TEXT("条件已满足"),S.Elapsed);
        Press(EKeys::P);Advance();return;
    case 27:
        if(!Guard(Page==EFogPage::Pause&&Feed.Banner(S.Elapsed,FString(),true,false).IsEmpty()&&
            Feed.Items.IsEmpty()&&!Feed.ShowingOrder(S.Elapsed)&&!Feed.Stopped(S.Elapsed),*FString::Printf(TEXT("pause clears all transient receipts page=%d pause=%d items=%d order=%d stop=%d"),int(Page),int(EFogPage::Pause),Feed.Items.Num(),int(Feed.ShowingOrder(S.Elapsed)),int(Feed.Stopped(S.Elapsed)))))return;
        Press(EKeys::Escape);Advance();return;
    case 28:
        Require(Page==EFogPage::Field&&Feed.Banner(S.Elapsed,FString(),false,true).IsEmpty()&&
            !FFogFieldFeed::Danger(W).IsEmpty(),TEXT("resume keeps injury but cannot replay frozen popups"));
        Advance();return;
    default:EndBench();return;
    }
}
