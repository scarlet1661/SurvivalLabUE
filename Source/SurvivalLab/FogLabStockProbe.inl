// Per-bay inspection is isolated. Camera moves are only test fixtures. Pickup
// goes through the measured pawn's own eyes, inventory, F input and ownership.
    // Included inside the dedicated inspection step.
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.6f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank131"))&&Page==EFogPage::Depot&&V->Slot<0&&
           !V->Ledger.Revision&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
           TEXT("empty B1 stock test profile")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->Level=Grade;V->MapId=Fog::Lab;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady||Elapsed<.28f)return;
    auto& W=Run->Player();
    constexpr int N=UE_ARRAY_COUNT(LabStock::Bays);
    auto Stand=[&](FVector Feet,FVector Look)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation((Look-Ch->FieldEye()).Rotation());
    };
    if(!Stage)
    {
        for(auto& Rival:S.Runners)if(Rival.Id&&Rival.Pilot.IsValid())
        {
            Rival.Pilot->StopRace();Rival.Pilot->SetActorTickEnabled(false);Rival.NextPlan=1.e5f;
        }
        Ch->View=ERidgeCamera::Eye;
        int Shown=0,Sealed=0,Goods=0,Value=0;
        for(const auto& C:S.Caches)if(C.Serial<Fog::Relay)
        {
            const auto* P=Run->Node(C.Serial);
            if(!Guard(P&&P->GetActorLocation().Equals(C.Position,.1),TEXT("position matches record")))return;
            const bool Outer=C.Serial<=Fog::AccessDesk||C.Serial>=28;
            const bool Core=C.Serial>=16&&C.Serial<=23;
            const double LocalX=C.Position.X-S.StreetBase().X;
            if(!Guard((LocalX<320.)==Outer&&(LocalX>5580.)==Core,TEXT("stock stays in original access zone")))return;
            const auto Items=C.StockPieces(false);
            Goods+=Items.Num();Value+=C.Worth();
            if(!C.bLabDisplay)
            {
                ++Sealed;
                if(!Guard(!C.Exposed()&&!C.bSearched&&P->Frame->IsVisible()&&P->Lid->IsVisible(),TEXT("sealed supplies stay concealed")))return;
                continue;
            }
            ++Shown;
            if(!Guard(C.Exposed()&&C.bSearched&&!C.bSupply&&C.Serial!=Fog::AccessDesk&&C.Serial!=Fog::CoreCase&&
                C.Serial!=Fog::RecordsCase&&!P->Frame->IsVisible()&&!P->Lid->IsVisible()&&P->CaseWall.IsValid()&&
                !P->CaseWall->GetActorEnableCollision()&&P->ExposedItems.Num()==Items.Num(),TEXT("all loose items on site, no shell or collision")))return;
            auto Remaining=Items;
            for(int J=0;J<P->ExposedItems.Num();++J)
            {
                auto T=P->ExposedItems[J];
                const auto* Mesh=P->Inserts[J].Get();
                const auto Pos=LabStock::Place(*LabStock::Find(C.Serial),T.Cell);
                const auto B=Mesh->Bounds.GetBox();
                T.Cell=INDEX_NONE;
                if(!Guard(Mesh->IsVisible()&&Mesh->GetStaticMesh()&&Remaining.RemoveSingle(T)==1&&
                    FMath::Abs(B.Min.Z-(C.Position.Z+Pos.Z))<.9,TEXT("real piece and state resting on its support")))return;
                for(int K=0;K<J;++K)if(!Guard(!B.Intersect(P->Inserts[K]->Bounds.GetBox()),TEXT("distinct physical envelopes")))return;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("B1_STOCK seed=%d grade=%d sites=%d sealed=%d count=%d value=%d"),S.Seed,Grade,Shown,Sealed,Goods,Value);
        if(!Guard(S.Cache(Fog::RecordsCase)&&S.Cache(Fog::RecordsCase)->Contents.Contains(6)&&S.Cache(Fog::CoreCase),
            TEXT("material guide laboratory room 10 starts with insulation and room 18 exists")))return;
        if(!Guard(Shown==N&&Shown+Sealed==Fog::Relay&&S.Cache(Fog::CoreCase)->Contents.Contains(7),TEXT("preserve all sites and recorder")))return;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;
        Run->UpdateCapacity(W);Run->ApplyCargo(W);
        V->SampleCount=0;
        Stand({-4810,0,0},{-4110,263,51});
        Advance();return;
    }
    auto Approach=[&](int J)
    {
        auto* P=Run->Node(LabStock::Bays[J].Id);
        Stand(P->GetActorLocation()+P->GetActorForwardVector()*98.,P->Inserts[0]->Bounds.Origin);
    };
    if(Stage==1)
    {
        if(Elapsed<1.)return;
        Capture(TEXT("00-lane"));Advance();return;
    }
    if(Stage==2){Approach(0);Advance();return;}
    if(Stage==3)
    {
        const int J=V->SampleCount;
        const int Id=LabStock::Bays[J].Id;
        auto* P=Run->Node(Id);
        auto* Bin=S.Cache(Id);
        for(int I=0;I<P->ExposedItems.Num();++I)
        {
            const FVector Centre=P->Inserts[I]->Bounds.Origin;
            SetControlRotation((Centre-Ch->FieldEye()).Rotation());
            double Score=0;
            const int Hit=Run->AimPiece(*P,*Bin,Score);
            if(Hit!=I||Run->Near(W)!=Id)
            {
                UE_LOG(LogTemp,Error,TEXT("B1_RAY id=%d i=%d hit=%d near=%d feet=%s centre=%s"),Id,I,Hit,Run->Near(W),*Ch->FootPoint().ToString(),*Centre.ToString());
                Require(false,TEXT("exact item available within reach"));
            }
        }
        SetControlRotation((P->Inserts[0]->Bounds.Origin-Ch->FieldEye()).Rotation());
        Require(Run->Prompt().Contains(TEXT("拾取")),TEXT("loose pickup prompt without lid search"));
        if(Id==0||Id==2||Id==6||Id==16||Id==20||Id==4||Id==23)
        {Advance(4);return;}
        Advance(5);return;
    }
    if(Stage==4)
    {
        Capture(*FString::Printf(TEXT("bay-%02d"),LabStock::Bays[V->SampleCount].Id+1));
        Advance();return;
    }
    if(Stage==5)
    {
        if(++V->SampleCount<N){Approach(V->SampleCount);Advance(3);return;}
        Approach(0);Advance();return;
    }
    if(Stage==6)
    {
        auto* P=Run->Node(0);
        auto* Bin=S.Cache(0);
        const auto First=P->ExposedItems[0];
        const FVector Pos=P->Inserts[0]->Bounds.Origin;
        SetControlRotation((Pos-Ch->FieldEye()).Rotation());
        const int Count=Bin->StockCount(First.Kind),Tiles=W.Layout.Num(),Old=P->ExposedItems.Num();
        const int Owned=W.Count(First.Kind);
        Run->Prompt();
        Bin->ClaimedBy=1;
        Hotkey(EKeys::F);
        if(!Guard(Bin->StockCount(First.Kind)==Count&&W.Layout.Num()==Tiles,TEXT("no theft from concurrent claim")))return;
        Bin->ClaimedBy=INDEX_NONE;
        Run->Prompt();Hotkey(EKeys::F);
        if(!Guard(Page==EFogPage::Field&&W.Activity==EFogActivity::None&&W.Count(First.Kind)==Owned+1&&
            W.Layout.Num()==Tiles+1&&Bin->StockCount(First.Kind)==Count-1&&P->ExposedItems.Num()==Old-1,
            TEXT("one press one physical item at conserved total")))return;
        for(int K=0;K<P->ExposedItems.Num();++K)
            Require(!P->Inserts[K]->Bounds.Origin.Equals(Pos,1.),TEXT("vacant place stays vacant"));
        Require(P->DisplayLab(*Bin,S.StreetBase(),false)&&Bin->StockCount(First.Kind)==Count-1&&
            P->ExposedItems.Num()==Old-1,TEXT("restore without minting inventory"));
        Stand(P->GetActorLocation()+P->GetActorForwardVector()*320,Pos);
        double Score=0;
        Require(Run->AimPiece(*P,*Bin,Score)<0,TEXT("no distant pickup"));
        auto& Other=S.Runners[1];
        auto* Rival=Other.Body.Get();
        if(!Guard(Rival&&Other.IsActive()&&Bin->Contents.Num()==1,TEXT("second contestant and one unclaimed goods tile")))return;
        const auto Station=P->GetActorLocation();
        Rival->SetActorLocation(Station+FVector(20,-100,92),false,nullptr,ETeleportType::TeleportPhysics);
        Rival->GetCharacterMovement()->StopMovementImmediately();
        Other.bHasPack=true;Other.Worn.Rank[FogStore::Pack]=1;
        Other.Activity=EFogActivity::None;Other.Visited.Remove(0);
        Run->UpdateCapacity(Other);Run->ApplyCargo(Other);
        Approach(0);
        Advance();return;
    }
    if(Stage==7)
    {
        auto& Other=S.Runners[1];
        auto* Bin=S.Cache(0);
        const auto* P=Run->Node(0);
        const int K=Bin->Contents[0];
        const int Before=Other.Count(K)+W.Count(K);
        SetControlRotation((P->Inserts[0]->Bounds.Origin-Ch->FieldEye()).Rotation());
        if(!Guard(Run->Near(Other)==0&&Run->Near(W)==0,TEXT("two actors within reach of one piece")))return;
        Run->Prompt();
        Run->GatherAtCase(Other,0);
        if(!Guard(Other.Count(K)+W.Count(K)==Before+1&&S.Cache(0)->Contents.IsEmpty(),TEXT("rival reaches final piece first")))return;
        const int Left=P->ExposedItems.Num();
        Hotkey(EKeys::F);
        if(!Guard(P->ExposedItems.Num()==Left&&Other.Count(K)+W.Count(K)==Before+1,TEXT("stale player press cannot steal or redirect")))return;
        V->SampleCount=Left;
        Other.Body->SetActorLocation(P->GetActorLocation()+FVector(0,-218,92),false,nullptr,ETeleportType::TeleportPhysics);
        Other.Body->GetCharacterMovement()->StopMovementImmediately();
        Stand(P->GetActorLocation()+FVector(-125,-218,0),P->GetActorLocation()+FVector(0,-218,12));
        Advance();return;
    }
    if(Stage==8)
    {
        V->Expected=S.NextSerial;
        auto& Other=S.Runners[1];
        TGuardValue<bool> Live(S.bPractice,false);
        Other.Link=1;
        Run->Tag(1,0,EFogZone::Limb);
        const auto* Body=S.Cache(V->Expected);
        if(!Guard(Body&&Body->FallenId==1&&!Body->bLabDisplay&&!Body->bSearched&&
            S.Cache(0)->bLabDisplay,TEXT("fallen actor has separate unopened inventory")))return;
        Advance();return;
    }
    if(Stage==9)
    {
        if(Elapsed<5.6f)return;
        const auto* Body=S.Cache(V->Expected);
        if(!Guard(Body&&!Body->Exposed(),TEXT("settled fall still needs search")))return;
        Stand(Body->Position-FVector(119,0,0),Body->Position+FVector(0,0,14));
        Advance();return;
    }
    if(Stage==10)
    {
        if(!Guard(Run->Near(W)==V->Expected,TEXT("search focuses on remains instead of bench")))return;
        Hotkey(EKeys::F);
        Advance();return;
    }
    if(Stage==11)
    {
        if(!Guard(Page==EFogPage::Transfer&&SearchId==V->Expected&&S.Cache(SearchId)->FallenId==1&&
            S.Cache(SearchId)->ClaimedBy==0&&W.Activity==EFogActivity::Search&&
            Run->Node(0)->ExposedItems.Num()==V->SampleCount,TEXT("body search timer leaves loose stock untouched")))return;
        EndBench();return;
    }
    return;
