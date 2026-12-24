// Isolate the transferable state, then use actual drop actors, traces and input.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgePickup")))
{
    using namespace FogStore;
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Copy"))&&Page==EFogPage::Depot&&V->Slot<0&&
            !V->Ledger.Revision&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
            TEXT("only vacant isolated pickup replay")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=0;
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady||Elapsed<.35f)return;
    auto& W=Run->Player();
    auto* Bag=Ch->Pack();
    auto ClearStock=[&]()
    {
        W.Cargo.Reset();W.Spares.Reset();W.Vault.Reset();W.Layout.Reset();W.bMail=W.bEcho=false;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;
        Bag->Items.Init(0,Bag->Items.Num());Run->UpdateCapacity(W);Run->ApplyCargo(W);
    };
    auto DropAt=[&](int Kind,FVector Offset,const FFogSpec& Spec=FFogSpec{})->int32
    {
        W.Spares.Add(Kind);Run->ApplyCargo(W);
        const int Slot=W.Layout.IndexOfByPredicate([&](const FFogTile& Item){return Item.Kind==Kind;});
        if(Slot<0)return INDEX_NONE;
        W.Layout[Slot].State=Spec;
        const int Id=S.NextSerial;
        if(!Run->ReleaseExtra(Kind,INDEX_NONE,INDEX_NONE,Slot)||!Run->Node(Id))return INDEX_NONE;
        auto& Bin=*S.Cache(Id);
        Bin.Position=Ch->FootPoint()+Offset;
        Run->Node(Id)->SetActorLocation(Bin.Position);
        return Id;
    };
    auto LookAt=[&](int Id)
    {
        auto* P=Run->Node(Id);
        if(!P||P->ExposedItems.IsEmpty())return false;
        SetControlRotation((P->Inserts[0]->Bounds.Origin-Ch->FieldEye()).Rotation());
        return Run->Near(W)==Id;
    };
    const int Packets=Supply(1,9,true);
    const int Shell=Rifle(1,4);
    const auto MixedLoad=FFogSpec::Magazine(6);
    if(Stage==0)
    {
        if(!Guard(S.bPractice&&!S.bEnded&&Bag,TEXT("only practice pickup state")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        ClearStock();
        V->Expected=DropAt(Shell,{90,-42,1},MixedLoad);
        V->SampleCount=DropAt(Packets,{90,42,1});
        if(!Guard(V->Expected>=0&&V->SampleCount>=0&&ValidLayers(Shell,MixedLoad.Layers),TEXT("separate adjacent dropped magazine and packet")))return;
        Advance();return;
    }
    const int MagId=V->Expected,AmmoId=V->SampleCount;
    if(Stage==1)
    {
        if(!Guard(LookAt(MagId)&&Run->Prompt().Contains(TEXT("拾取")),TEXT("trace matches the visible magazine")))return;
        Advance();return;
    }
    if(Stage==2){Capture(TEXT("direct-mag"));Advance();return;}
    if(Stage==3)
    {
        const auto Before=W.Layout.Num();
        Bag->MaxKg=Bag->Kg();Run->Prompt();Hotkey(EKeys::F);
        if(!Guard(W.Layout.Num()==Before&&S.Cache(MagId)->HasExtra(Shell,MixedLoad)&&Message.Contains(TEXT("负重")),TEXT("overweight leaves exact mixed state")))return;
        Run->UpdateCapacity(W);
        Key(EKeys::F);
        if(!Guard(Page==EFogPage::Field&&W.Activity==EFogActivity::None&&W.Layout.Num()==Before+1&&
            W.Layout.Last().State==MixedLoad&&W.Layout.Last().Kind==Shell&&S.Cache(MagId)->Extras.IsEmpty()&&
            Run->Node(MagId)->ExposedItems.IsEmpty(),TEXT("single press carries exact magazine, no panel or timer")))return;
        if(!Guard(LookAt(AmmoId)&&Run->Prompt().Contains(TEXT("9 发")),TEXT("adjacent rounds visible with quantity")))return;
        Key(EKeys::F);KeyUp(EKeys::F);
        if(!Guard(S.Cache(AmmoId)->StockCount(Packets)==1&&W.Layout.Num()==Before+1,TEXT("held input cannot take another item")))return;
        if(!Guard(Run->ReleaseExtra(Shell),TEXT("drop loaded magazine again")))return;
        const int Dropped=S.NextSerial-1;
        if(!Guard(S.Cache(Dropped)->HasExtra(Shell,MixedLoad)&&LookAt(Dropped),TEXT("same load visible at feet")))return;
        Run->Prompt();Hotkey(EKeys::F);
        if(!Guard(W.Layout.Num()==1&&W.Layout[0].State==MixedLoad&&S.Cache(Dropped)->Extras.IsEmpty(),TEXT("drop and repick unique layers")))return;
        ClearStock();W.Spares.Add(Supply(1,58,true));Run->ApplyCargo(W);Bag->Capacity=1;
        if(!Guard(LookAt(AmmoId),TEXT("return to adjacent packet")))return;
        Run->Prompt();Hotkey(EKeys::F);
        if(!Guard(S.Cache(AmmoId)->StockCount(Supply(1,7,true))==1&&W.Layout.Num()==1&&
            W.Layout[0].Kind==Supply(1,60,true),TEXT("58 plus 9 in a full bag is 60 and world 7")))return;
        Run->Prompt();Hotkey(EKeys::F);
        if(!Guard(S.Cache(AmmoId)->StockCount(Supply(1,7,true))==1&&W.Layout.Num()==1&&Message.Contains(TEXT("空间")),
            TEXT("full capacity preserves everything")))return;
        Run->UpdateCapacity(W);Run->Prompt();Hotkey(EKeys::F);
        if(!Guard(S.Cache(AmmoId)->Extras.IsEmpty()&&W.Spares.Contains(Supply(1,7,true))&&W.Spares.Contains(Supply(1,60,true)),
            TEXT("released and pressed again takes remaining 7")))return;
        W.Cargo.Add(1);Run->ApplyCargo(W);Run->Remove(1);
        const int StampId=S.NextSerial-1;
        if(!Guard(LookAt(StampId)&&Run->Prompt().Contains(FogStore::Label(1)),TEXT("loose postal stamp uses actual model and label")))return;
        const int PriorMask=W.AreaMask;
        Hotkey(EKeys::F);
        if(!Guard(W.Count(1)==1&&W.AreaMask==PriorMask&&!S.Cache(StampId)->StockCount(1),TEXT("returned cargo cannot generate area progress")))return;
        Advance();return;
    }
    if(Stage==4)
    {
        ClearStock();
        const int First=DropAt(Shell,{80,-36,1},MixedLoad);
        const int Second=DropAt(Packets,{80,36,1});
        if(!Guard(First>=0&&Second>=0&&LookAt(First)&&!Run->Prompt().IsEmpty(),TEXT("initial selected entity")))return;
        auto* Taken=S.Cache(First);
        Taken->RemoveExtra(Shell,&MixedLoad);
        Run->Node(First)->ShowStock(*Taken,true);
        if(!Guard(LookAt(Second),TEXT("other entity now in sight")))return;
        Hotkey(EKeys::F);
        Require(W.Layout.IsEmpty()&&S.Cache(Second)->StockCount(Packets)==1,TEXT("lost target cannot redirect same press"));
        // A surface item behind an independent wall is not reachable.
        const FVector Start=Ch->FieldEye();
        const FVector End=Run->Node(Second)->Inserts[0]->Bounds.Origin;
        auto* Wall=NewObject<UBoxComponent>(Run);
        Wall->SetBoxExtent({14,14,14});Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
        Wall->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Wall->SetWorldLocation((Start+End)*.5);Wall->RegisterComponent();
        Require(Run->Near(W)!=Second,TEXT("no pickup through a wall"));Wall->DestroyComponent();
        Require(LookAt(Second),TEXT("pickup returns after obstruction clears"));
        Run->Prompt();Hotkey(EKeys::G);
        Require(Page==EFogPage::Transfer&&SearchId==Second&&W.Layout.IsEmpty(),TEXT("manual placement still available on demand"));
        ViewPage(EFogPage::Field);
        auto* Sealed=S.Cache(0);
        Sealed->bSearched=false;Sealed->Contents={1};Sealed->Extras.Reset();Sealed->Equipment=0;Sealed->PendingFinds.Reset();
        Sealed->Placement.Reset();S.Line.CacheId=5;
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Run->Spot(0)+FVector(-119,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(-19,0,0));Advance();return;
    }
    if(!Guard(Run->Near(W)==0&&Run->Prompt().Contains(TEXT("搜索")),TEXT("one-piece sealed case remains a search")))return;
    Hotkey(EKeys::F);
    Require(Page==EFogPage::Transfer&&W.Activity==EFogActivity::Search&&W.Count(1)==0&&S.Cache(0)->StockCount(1)==1,
        TEXT("closed case never directly awards its sole object"));
    EndBench();return;
}
