// Start from a blank test slot. Only seed the contents and search state of
// the crates. Transfer, stow, line verification and reward logic are live.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeOrderStep")))
{
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Copy"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated commission replay")))return;
        V->bPractice=true;V->Contract=0;V->Module=-1;V->Kit=0;V->MapId=0;
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady||Elapsed<.35f)return;
    auto& W=Run->Player();
    auto MoveToSite=[&](int Id)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Run->Spot(Id)+FVector(-119,0,92),false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto StockSite=[&](int Id,int Kind)
    {
        auto* C=S.Cache(Id);
        if(!C)return false;
        C->bSearched=true;C->ClaimedBy=INDEX_NONE;C->Contents={Kind};C->Returned.Reset();C->Placement.Reset();
        MoveToSite(Id);
        return Run->Near(W)==Id;
    };
    auto CheckPay=[&](int Gate,int Amount)
    {
        auto Sample=MakeUnique<FFogRound>();
        Sample->Contract=S.Contract;Sample->Chapter=S.Chapter;Sample->Level=0;Sample->ExitUsed=Gate;
        Fog::Award(*Sample,W);
        return Sample->TaskReward==Amount&&Sample->Pending.Completed[S.Contract]==int(Amount>0)&&S.TaskReward==0;
    };
    if(Stage==0)
    {
        if(!Guard(S.bPractice&&!S.bEnded,TEXT("commission practice only")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        S.Contract=0;S.Chapter=0;S.Level=0;S.bIntroduction=false;S.Line.CacheId=5;
        W.Cargo.Reset();W.Layout.Reset();W.Spares.Reset();W.Order=0;W.bMail=W.bEcho=W.bRelayRead=false;W.AreaMask=0;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;
        Run->UpdateCapacity(W);Run->ApplyCargo(W);Run->SyncOrderStep();Run->OrderReceipt=0;
        Run->Track(6);
        if(!Guard(StockSite(0,1)&&!Run->TakeOne(W,7),TEXT("only opened, wrong cargo unavailable")))return;
        ViewPage(EFogPage::Transfer);Advance();return;
    }
    if(Stage==1)
    {
        if(!Guard(!Run->OrderReceipt&&Run->OrderBrief().Contains(TEXT("邮戳"))&&Run->TakeOne(W,1),TEXT("open crate is not a pickup")))return;
        Advance();return;
    }
    if(Stage==2)
    {
        Require(Run->OrderBrief().Contains(TEXT("再取 1 件"))&&!Run->OrderBrief().Contains(TEXT("找邮戳")),TEXT("stamp collected, one cross-zone pickup remains"));
        Require(Run->OrderReceipt==1&&Run->OrderBrief().Contains(TEXT("换区"))&&CheckPay(Fog::North,0),TEXT("first stamp during transfer requests another region without reward"));
        if(!Guard(Run->Stow(1),TEXT("return stamp")))return;
        Advance();return;
    }
    if(Stage==3)
    {
        Require(Run->OrderReceipt==2&&!W.Count(1)&&Run->OrderBrief().Contains(TEXT("找邮戳")),TEXT("loss visible on return"));
        if(!Guard(Run->TakeOne(W,1),TEXT("retrieve returned piece")))return;
        Run->Track(6,Fog::East,true);ViewPage(EFogPage::Inventory);Advance();return;
    }
    if(Stage==4)
    {
        Require(Run->OrderReceipt==3&&W.CountAreas()==1&&S.bManualTrack&&S.MarkNode==Fog::East,TEXT("same area not credited twice, retain personal marker"));
        int Site=INDEX_NONE;
        for(const auto& C:S.Caches)if(C.Serial>=1&&C.Serial<30&&C.Serial!=5&&!(W.AreaMask&(1<<Fog::Area(C.Position))))
        {Site=C.Serial;break;}
        if(!Guard(Site>=0&&StockSite(Site,0)&&Run->TakeOne(W,0),TEXT("move into another region and take cargo")))return;
        Advance();return;
    }
    if(Stage==5)
    {
        Require(!Run->OrderBrief().Contains(TEXT("再取"))&&!Run->OrderBrief().Contains(TEXT("找邮戳")),TEXT("no stale pickup after both targets complete"));
        Require(Run->OrderReceipt==4&&W.CountAreas()==2&&Run->OrderBrief().Contains(TEXT("撤离"))&&
            CheckPay(Fog::East,800)&&CheckPay(Fog::North,800)&&S.MarkNode==Fog::East&&Page==EFogPage::Inventory,TEXT("two stamps, two valid payout simulations, live reward still zero"));
        ViewPage(EFogPage::Field);Run->Track(6);Press(EKeys::M);Advance();return;
    }
    if(Stage==6)
    {
        Require(Page==EFogPage::District&&Run->OrderReceipt==4,TEXT("viewing the map cannot replay pickup"));
        Capture(TEXT("order-map"));Advance();return;
    }
    if(Stage==7)
    {
        Press(EKeys::M);Press(EKeys::U);
        Run->LastOrder=INDEX_NONE;Run->LastParcel=INDEX_NONE;
        Run->SyncOrderStep();Run->SyncOrderStep();
        Require(Run->OrderReceipt==4&&Run->OrderBrief().Contains(TEXT("撤离")),TEXT("restored baseline, no second pickup toast"));
        Advance();return;
    }
    if(Stage==8)
    {
        Require(Page==EFogPage::FieldOrders,TEXT("task tab accessible"));Capture(TEXT("order-review"));
        Advance();return;
    }
    if(Stage==9)
    {
        ViewPage(EFogPage::Field);S.Contract=1;S.Chapter=0;S.RelayBy=INDEX_NONE;W.bRelayRead=false;
        Run->SyncOrderStep();
        Require(Run->OrderBrief().Contains(TEXT("中继"))&&CheckPay(Fog::North,0),TEXT("must read relay before carrying cargo to north"));
        // Return to the original, still-open case for both deposits.
        // The second pickup can be an emptied loose display.
        MoveToSite(0);SetControlRotation(FRotator(-12,0,0));
        W.LastHit=S.Elapsed;S.RelayBy=0;W.bRelayRead=true;Advance();return;
    }
    if(Stage==10)
    {
        Require(Run->OrderReceipt==5&&Run->OrderBrief().Contains(TEXT("03"))&&Run->Assignment()==Fog::North&&
            CheckPay(Fog::North,980)&&CheckPay(Fog::East,0),TEXT("north-only contract agrees with both settlement outcomes"));
        Capture(TEXT("order-north"));Advance();return;
    }
    if(Stage==11)
    {
        const int Prior=Run->OrderReceipt;
        if(!Guard(Run->Near(W)==0,TEXT("back in reach of the original open case")))return;
        const bool ReturnAll=Run->Stow(1)&&Run->Stow(0);
        Run->SyncOrderStep();
        if(!Guard(ReturnAll&&Run->OrderReceipt==Prior+1&&Run->OrderBrief().Contains(TEXT("再取"))&&
            CheckPay(Fog::North,0)&&Run->FieldFeed.bOrderLoss&&
            Run->FieldFeed.Banner(S.Elapsed,TEXT("已完成"),true,false).Contains(TEXT("重新取货")),
            TEXT("losing last cargo removes north eligibility and takes priority over success")))return;
        if(!Guard(Run->TakeOne(W,0),TEXT("reacquire required cargo")))return;
        Run->SyncOrderStep();
        Require(Run->OrderReceipt==Prior+2&&!Run->FieldFeed.bOrderLoss&&CheckPay(Fog::North,980)&&Run->OrderBrief().Contains(TEXT("03")),TEXT("retaking restores only one north prompt"));
        S.Line.Leg=0;S.Line.bGone=S.Line.bVerified=S.Line.bCheckIn=false;S.Line.CacheId=5;
        if(!Guard(StockSite(5,2)&&Run->TakeMail(W,5),TEXT("take north relay parcel")))return;
        Advance();return;
    }
    if(Stage==12)
    {
        Require(Run->OrderReceipt==8&&Run->ParcelBrief().Contains(TEXT("中继台"))&&Run->LineTarget(W)==Fog::Relay,TEXT("parcel relay is a separate objective"));
        SetControlRotation(FRotator(-9,0,0));
        for(int Id:{Fog::Dispatch,Fog::Receipt,Fog::Echo,Fog::Relay})
        {
            MoveToSite(Id);
            if(!Guard(Run->Near(W)==Id,*FString::Printf(TEXT("console %d accepts its own front panel"),Id)))return;
        }
        // Even a partition 62 cm from the interaction origin blocks use.
        const FTransform Location(Run->Spot(Fog::Relay)+FVector(-62,0,99));
        auto* Partition=GetWorld()->SpawnActorDeferred<ARidgeBarrier>(ARidgeBarrier::StaticClass(),Location,
            nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!Guard(Partition!=nullptr,TEXT("isolate relay with thin wall")))return;
        Partition->HalfSize=FVector(3,62.5,99);Partition->FinishSpawning(Location);
        Run->RegisterLine(W,Fog::Relay);
        const bool Blocked=Run->Near(W)!=Fog::Relay&&!S.Line.bCheckIn;
        Partition->SetActorEnableCollision(false);Partition->Destroy();
        if(!Guard(Blocked,TEXT("a real partition still blocks relay registration")))return;
        Run->RegisterLine(W,Fog::Relay);
        if(!S.Line.bCheckIn)
        {
            FHitResult Hit;
            const auto Foot=Ch->FootPoint();
            const auto Goal=Run->Spot(Fog::Relay);
            GetWorld()->LineTraceSingleByChannel(Hit,Foot+FVector(0,0,90),Goal+FVector(0,0,94),
                ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FogTestRelay),false,Ch));
            UE_LOG(LogTemp,Error,TEXT("RELAY_PROBE near=%d want=%d mail=%d page=%d hit=%s %s at=%s foot=%s goal=%s"),
                Run->Near(W),Fog::NextDesk(S,W),int(W.bMail),int(Page),*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),
                *Hit.ImpactPoint.ToString(),*Foot.ToString(),*Goal.ToString());
        }
        if(!Guard(S.Line.bCheckIn,TEXT("register parcel at real desk")))return;
        Advance();return;
    }
    if(Stage==13)
    {
        if(!S.Line.bVerified&&Elapsed<6.f)return;
        Require(Run->OrderReceipt==10&&S.Line.bVerified&&Run->ParcelBrief().Contains(TEXT("已核验"))&&
            Run->LineTarget(W)==Fog::North&&S.TaskReward==0,TEXT("verification not payment, suggest joint exit"));
        Run->LeaveMail(W);Advance();return;
    }
    Require(Run->OrderReceipt==11&&!W.bMail&&S.TaskReward==0,TEXT("mail drop emits once without credit"));
    EndBench();return;
}
