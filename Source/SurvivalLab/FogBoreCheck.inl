    if(!Done(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bore144"))&&!V->bWriteBlocked,
        TEXT("isolated ammunition fixtures only")))return;
    if(FParse::Param(Cmd,TEXT("RidgeBoreSeed")))
    {
        if(!Done(V->Slot<0&&L.Revision==0,TEXT("legacy pair requires an empty test directory")))return;
        auto Seed=L;
        Seed.Credits=17000;
        FFogSpec Order;Order.Layers=5;
        if(!Done(Seed.Deposit(Rifle(1,4),Order)&&Seed.Deposit(WideMag)&&Seed.Deposit(Mag)&&Seed.Deposit(RifleMag)&&
            Seed.Deposit(Supply(2,57,true))&&Seed.Deposit(Supply(1,9,true))&&V->Commit(Seed)&&V->Commit(L),
            TEXT("create both mixed save slots")))return;
        for(int SlotIndex=0;SlotIndex<2;++SlotIndex)
        {
            const FString SlotId=V->SlotName(SlotIndex);
            auto* File=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(SlotId,0));
            if(!Done(File&&File->Format==14&&File->Ledger.Placed(),TEXT("valid v14 before trimming")))return;
            File->Ledger.Supplies.SetNum(373);
            File->Stamp=File->Ledger.Key(14);
            if(!Done(UGameplayStatics::SaveGameToSlot(File,SlotId,0),TEXT("recreate previous stock table length")))return;
        }
        EndBench();return;
    }
    const auto Tile=[&](int Id)
    {
        auto* Found=L.Shelves.FindByPredicate([&](const auto& T){return T.Kind==Id;});
        return Found?*Found:FFogTile{};
    };
    if(FParse::Param(Cmd,TEXT("RidgeBoreField")))
    {
        const bool Lost=FParse::Param(Cmd,TEXT("RidgeBoreLoss"));
        const bool Read=FParse::Param(Cmd,TEXT("RidgeBoreReturn"));
        const int PacketId=KeyPacket(5,12),LegacyId=Supply(0,8,false,20);
        if(!InFog())
        {
            if(Read)
            {
                if(!Done(L.Placed()&&L.Returns==int(!Lost)&&L.Count(BattleMag(2,12))==int(!Lost)&&
                    L.Count(LegacyId)==int(!Lost)&&L.Count(HeavyEmpty)==0&&L.Count(PacketId)==0&&
                    L.Count(Supply(2,12,true))==int(!Lost)&&L.Count(KeyPacket(5,7))==1,
                    TEXT("cold read: evac keeps the loaded shell, loss preserves only undisturbed stock")))return;
                EndBench();return;
            }
            if(Stage>0)return;
            FFogLedger Start;
            Start.GrantStock();
            if(!Done(Start.Deposit(LegacyId)&&Start.Deposit(KeyPacket(5,7))&&V->Slot<0&&V->Commit(Start)&&
               V->Choose(Primary,1)&&V->Choose(Pack,1)&&V->Choose(Rig,1)&&
               V->AddSupply(RifleFull)&&V->AddSupply(LegacyId)&&V->FitReady(),TEXT("equip a light rifle, a 30 and a legacy 20")))return;
            V->Contract=-1;V->bPractice=false;V->MapId=int(Basin);V->Kit=0;V->Level=0;V->Module=-1;
            ViewPage(EFogPage::Depot);
            Tap(EKeys::Enter);Advance();return;
        }
        auto* Run=Fog();
        if(!Run||!Run->bReady||!Ch)return;
        auto& S=Run->R();auto& W=Run->Player();
        if(Stage==0)
        {
            if(Elapsed<.65f)return;
            if(!Done(!S.bPractice&&W.bHasPack&&W.bMagazine&&W.Charge==30&&W.Worn.Pouches.Contains(LegacyId)&&
                !L.Count(LegacyId)&&L.Count(KeyPacket(5,7))==1,TEXT("paid deployment debits only the selected light stock")))return;
            Subtest=FogService::Lead(S,W,Ch->FootPoint(),3,5);
            auto* Bin=S.Cache(Subtest);
            if(!Done(Bin&&Bin->HasExtra(PacketId,{})&&Bin->HasExtra(HeavyEmpty,{})&&Bin->HasExtra(Supply(2,12,true),{}),
                TEXT("physical postal fixture carries two calibres of red and separate empties")))return;
            for(int I=0;I<8;++I)
            {
                const FVector Delta=FVector(-128.,0,92).RotateAngleAxis(I*45.f,FVector::UpVector);
                Ch->SetActorLocation(Run->Spot(Subtest)+Delta,false,nullptr,ETeleportType::TeleportPhysics);
                if(Run->Near(W)==Subtest)break;
            }
            Bin->bSearched=true;
            Advance();return;
        }
        if(Stage==1)
        {
            if(!Done(Run->Near(W)==Subtest,FString::Printf(TEXT("postal case in reach: need=%d near=%d"),Subtest,Run->Near(W)))||
               !Done(S.Cache(Subtest)->Readable(W),FString::Printf(TEXT("case available to player: owner=%d act=%d"),S.Cache(Subtest)->ClaimedBy,int(W.Activity)))||
               !Done(Run->CollectExtra(Subtest,HeavyEmpty,false),TEXT("loot empty heavy shell"))||
               !Done(Run->CollectExtra(Subtest,PacketId,false),TEXT("loot heavy red"))||
               !Done(Run->CollectExtra(Subtest,Supply(2,12,true),false),TEXT("loot light red"))||
               !Done(!Run->CollectExtra(Subtest,HeavyEmpty,false),TEXT("cannot loot the same shell twice")))return;
            const int Row=W.Layout.IndexOfByPredicate([](const auto& T){return T.Kind==HeavyEmpty;});
            const int Wrong=W.Layout.IndexOfByPredicate([](const auto& T){return T.Kind==Supply(2,12,true);});
            if(!Done(Row>=0&&Wrong>=0&&!Run->BeginPacking(W,false,Row,Wrong,true,true)&&
                W.Activity==EFogActivity::None&&W.BagPieces(HeavyEmpty)==1&&W.BagPieces(Supply(2,12,true))==1&&
                Run->FillMag(W,INDEX_NONE,Row),TEXT("wrong packet cannot start packing; auto-choice selects same calibre")))return;
            Advance();return;
        }
        if(Stage==2)
        {
            if(W.Activity!=EFogActivity::None&&Elapsed<18.f)return;
            if(!Done(W.BagPieces(BattleMag(2,12))==1&&W.BagPieces(Supply(2,12,true))==1&&
                !W.BagPieces(HeavyEmpty)&&!W.BagPieces(PacketId)&&Run->MoveReserve(BattleMag(2,12),INDEX_NONE),
                TEXT("live packing consumed 12 heavy, leaving all twelve light in the bag")))return;
            if(!Done(W.ReadyMag()>=0&&W.Worn.Pouches[W.ReadyMag()]==LegacyId&&
                Run->MoveReserve(BattleMag(2,12),W.Worn.Pouches.IndexOfByKey(BattleMag(2,12))),
                TEXT("larger fill of an incompatible calibre never beats the fitting 20 in the rig")))return;
            ViewPage(EFogPage::Inventory);Advance();return;
        }
        if(Stage==3){Photo(TEXT("supplies"));Advance();return;}
        if(Stage==4)
        {
            ViewPage(EFogPage::Field);
            Run->EndRound(Lost?EFogOutcome::Lost:EFogOutcome::Evacuated);Advance();return;
        }
        const auto Stamp=L.Key();
        if(!Done(S.bSaved&&S.bEnded&&Run->Settle()&&Stamp==L.Key()&&L.Count(BattleMag(2,12))==int(!Lost)&&
           L.Count(Supply(2,12,true))==int(!Lost)&&L.Count(LegacyId)==int(!Lost)&&L.Count(KeyPacket(5,7))==1,
           TEXT("settlement cannot duplicate either calibre on replay")))return;
        EndBench();return;
    }

    if(FParse::Param(Cmd,TEXT("RidgeBoreDesk")))
    {
        if(Stage==0)
        {
            if(!Done(V->Slot<0&&Page==EFogPage::Depot,TEXT("normal service entry on a new isolated ledger")))return;
            FFogLedger Start;
            Start.Credits=9000;
            Start.Units(Kind(Rig,1))=1;
            Start.Units(Supply(0,57,true))=1;
            if(!Done(V->Commit(Start)&&V->Choose(Rig,1),TEXT("rack and 57 standard light rounds in stock")))return;
            OpenService(RifleMag);
            Advance();return;
        }
        if(Stage==1)
        {
            if(!Done(Page==EFogPage::Service&&ServicePage==3&&ServiceCalibre==ECalibre::Light&&
               Click(EKeys::T),TEXT("light standard pack bought from the armourer")))return;
            Advance();return;
        }
        if(Stage==2)
        {
            if(!Done(L.Count(KeyPacket(0,60))==1&&L.Count(KeyPacket(0,9))==1&&Click(EKeys::O),
                TEXT("buying twelve tops a 57 stack to 60 and creates exactly nine loose")))return;
            Advance();return;
        }
        if(Stage==3){Photo(TEXT("light"));Advance(103);return;}
        if(Stage==103)
        {
            if(!Done(L.Count(RifleMag)&&Click(EKeys::Six),TEXT("switch from 5.56 to 7.62 with an empty light shell")))return;
            Advance(4);return;
        }
        if(Stage==4)
        {
            if(!Done(ServiceCalibre==ECalibre::Heavy&&Click(EKeys::F9,1),TEXT("select frost within heavy without changing calibre")))return;
            Advance();return;
        }
        if(Stage==5)
        {
            V->Expected=L.Revision;
            if(!Done(Click(EKeys::C),TEXT("attempt heavy order with stock solely in light calibre")))return;
            Advance();return;
        }
        if(Stage==6)
        {
            if(!Done(L.Revision==V->Expected&&ServiceNote.Contains(TEXT("7.62"))&&L.Count(KeyPacket(0,60))==1&&
                L.Count(KeyPacket(0,9))==1&&Click(EKeys::F9,0),TEXT("shortage neither consumes other calibre nor charges fee")))return;
            Advance();return;
        }
        if(Stage==7)
        {
            if(!Done(Click(EKeys::T),TEXT("buy the matching 7.62 packet")))return;
            Advance();return;
        }
        if(Stage==8)
        {
            if(!Done(L.Count(KeyPacket(3,12))==1&&Click(EKeys::O),TEXT("buy heavy empty separately")))return;
            Advance();return;
        }
        if(Stage==9){Photo(TEXT("heavy"));Advance(109);return;}
        if(Stage==109)
        {
            if(!Done(L.Count(HeavyEmpty)&&Click(EKeys::F9,1),TEXT("choose the first alternative heavy shell colour")))return;
            Advance(10);return;
        }
        if(Stage==10)
        {
            V->Expected=L.Revision;
            if(!Done(Click(EKeys::C),TEXT("submit order from the visible recipe")))return;
            Advance();return;
        }
        if(Stage==11){Photo(TEXT("crafted"));Advance(111);return;}
        if(Stage==111)
        {
            if(!Done(!L.Count(KeyPacket(3,12))&&L.Count(KeyPacket(4,12))==1&&L.Revision==V->Expected+1&&
                !V->MakePacket(4,V->Expected)&&L.Credits==9000-90-105-132-160-235&&Click(EKeys::I),
                TEXT("pay once for 12 frost, block stale repeat, request heavy-only fill")))return;
            Advance(12);return;
        }
        if(Stage==12)
        {
            if(!Done(!L.Count(HeavyEmpty)&&L.Count(RifleMag)&&L.Count(BattleMag(1,12))==1&&
                !L.Count(KeyPacket(4,12))&&Click(EKeys::Enter),TEXT("fill correct gauge, send heavy to chest rig")))return;
            Advance();return;
        }
        if(Stage==13)
        {
            if(!Done(V->Selected.Pouches.Contains(BattleMag(1,12))&&Click(EKeys::Five),
                TEXT("switch back to light with the same first round colour")))return;
            Advance();return;
        }
        if(Stage==14)
        {
            if(!Done(Click(EKeys::C),TEXT("convert twelve light rounds independently")))return;
            Advance();return;
        }
        if(Stage==15)
        {
            if(!Done(L.Count(KeyPacket(1,12))&&Click(EKeys::I),TEXT("fill light frost only")))return;
            Advance();return;
        }
        if(Stage==16)
        {
            if(!Done(L.Count(Rifle(1,12))==1&&L.Count(BattleMag(1,12))==1&&Click(EKeys::Enter),
               TEXT("same fill and colour, distinct 12/30 and 12/20")))return;
            Advance();return;
        }
        if(Stage==17)
        {
            const auto& Rack=V->Selected.Pouches;
            if(!Done(Rack.Contains(Rifle(1,12))&&Rack.Contains(BattleMag(1,12))&&L.Placed(),
                TEXT("adjacent mixed calibres retain both physical identities")))return;
            Photo(TEXT("rack"));Advance();return;
        }
        EndBench();return;
    }
    auto Old=Tile(Rifle(1,4));
    auto Order=Old.State.Layers;
    if(!Done(L.Placed()&&L.Valid()&&L.Supplies.Num()==Owned-Plates&&L.Count(Mag)&&L.Count(RifleMag)&&
        L.Count(WideMag)&&L.Count(Supply(2,57,true))&&L.Count(Supply(1,9,true))&&Order==5&&
        Unseat(Old.Kind,Order)==1&&Unseat(Old.Kind,Order)==0&&Unseat(Old.Kind,Order)==1&&
        Unseat(Old.Kind,Order)==1&&Old.Kind==RifleMag&&!Order,
        TEXT("old slots retain empty 12/20/30, 57+9 loose and frost/plain/frost/frost in order")))return;
    const auto RedPack=KeyPacket(5,57),BluePack=KeyPacket(4,9);
    if(FParse::Param(Cmd,TEXT("RidgeBoreRead")))
    {
        if(!Done(L.Count(RedPack)==1&&L.Count(BluePack)==1&&L.Count(HeavyEmpty)==1&&L.Placed()&&
            L.Count(KeyPacket(3,12))==1&&L.Count(Supply(0,12,true))>=1,
            TEXT("second cold load retains both identical-looking packet pairs without merging calibres")))return;
        for(int J=0;J<2;++J)
        {
            const auto* Data=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(J),0));
            if(!Done(Data&&Data->Ledger.Placed()&&Data->Stamp==Data->Ledger.Key(),TEXT("verified new pair")))return;
        }
        EndBench();return;
    }
    if(!Done(V->Slot>=0&&L.Revision==2&&L.Count(HeavyEmpty)==0&&!L.Count(RedPack)&&L.Credits==17000,
        TEXT("legacy stock is extended without giving free gear or credits")))return;
    const FWeaponLine Trial={TEXT("Probe"),TEXT("H"),ECalibre::Heavy,EFeed::Heavy};
    for(int KindId=Mag;KindId<Owned;++KindId)
    {
        if(!IsMag(KindId)&&!IsBox(KindId))continue;
        const bool HeavyId=KindId>=438;
        const int Size=Rounds(KindId);
        bool Good=KeyPacket(AmmoKey(KindId),FMath::Max(1,Size))>=0&&Size>=0&&
            Calibre(KindId)==(HeavyId?ECalibre::Heavy:ECalibre::Light);
        if(IsMag(KindId))
        {
            Good&=ShellLike(KindId,Family(KindId),Size)==KindId&&Size<=ClipSize(KindId)&&
                (PortIssue(Trial,KindId)==nullptr)==HeavyId&&FitsWell(Sidearms,KindId)==(ClipSize(KindId)==12);
            for(int Rank=1;Rank<=3;++Rank)Good&=FitsWell(Kind(Primary,Rank),KindId)==!HeavyId;
            for(int KeyId=0;KeyId<6;++KeyId)
            {
                int Source=KeyPacket(KeyId,60),Dest=KindId;
                int64 PatternBits=0;
                const int Taken=Feed(Dest,PatternBits,Source,60);
                const int Expect=HeavyId==(KeyId>=3)?ClipSize(KindId)-Size:0;
                Good&=Taken==Expect&&Source==KeyPacket(KeyId,60-Expect);
                for(int J=0;J<Taken;++J)Good&=Unseat(Dest,PatternBits)==KeyId%3;
                Good&=Dest==KindId&&!PatternBits;
            }
        }
        else
        {
            Good&=PacketLike(KindId,Size)==KindId&&Size>=1&&Size<=60;
            for(int KeyId=0;KeyId<6;++KeyId)for(int N=1;N<=60;++N)
            {
                int Target=KindId,Source=KeyPacket(KeyId,N);
                const int Expect=HeavyId==(KeyId>=3)&&KeyId%3==Family(KindId)?FMath::Min(60-Size,N):0;
                Good&=StackRounds(Target,Source)==Expect&&Target==PacketLike(KindId,Size+Expect)&&
                    Source==KeyPacket(KeyId,N-Expect);
            }
        }
        if(!Done(Good,FString::Printf(TEXT("calibre, interface and conserved round matrix %d"),KindId)))return;
    }
    auto Restock=L;
    if(!Done(Restock.Deposit(RedPack)&&Restock.Deposit(BluePack)&&V->Commit(Restock)&&V->Buy(HeavyEmpty)&&
        V->Buy(KeyPacket(3,12)),TEXT("buy a physical 20-round heavy empty and a packet of standard rounds")))return;
    const auto Prior=L.Key();
    auto SameLight=Tile(Supply(2,57,true)),SameHeavy=Tile(RedPack);
    if(!Done(!V->BeginDeskPack(Tile(WideMag),true,SameHeavy,true)&&!V->BeginDeskPack(Tile(HeavyEmpty),true,SameLight,true)&&
        !V->TransferRounds(&SameLight,false,false,INDEX_NONE,&SameHeavy)&&!V->DeskPack.Goal&&L.Key()==Prior,
        TEXT("cross-calibre drag, feed and merge are rejected without reserving a round or saving")))return;
    if(!Done(V->BeginDeskPack(Tile(HeavyEmpty),true,SameHeavy,true)&&V->SetDeskRounds(6)&&V->ConfirmDeskPack()&&
        V->BeginDeskPack(Tile(BattleMag(2,6)),true,Tile(BluePack),true)&&V->SetDeskRounds(3)&&V->ConfirmDeskPack()&&
        L.Count(BattleMag(1,9))&&Tile(BattleMag(1,9)).State.Layers==9,
        TEXT("stack six red then three frost in a distinct heavy shell")))return;
    if(!Done(V->BeginDeskStrip(Tile(BattleMag(1,9)),true)&&V->SetDeskRounds(9)&&V->ConfirmDeskPack()&&
        L.Count(HeavyEmpty)==1&&L.Count(BluePack)==1&&L.Count(RedPack)==1&&L.Count(Supply(2,57,true))==1&&
        L.Count(Supply(1,9,true))==1,TEXT("stripping a mixed heavy magazine returns each round to its original calibre")))return;
    auto Whole=Tile(RedPack);
    if(!Done(V->TransferRounds(&Whole,false,false,INDEX_NONE,nullptr,false,30,true)&&
        L.Count(KeyPacket(5,28))==1&&L.Count(KeyPacket(5,29))==1,TEXT("divide the exact 57-round heavy packet 29/28")))return;
    auto A=Tile(KeyPacket(5,29)),B=Tile(KeyPacket(5,28));
    if(!Done(V->TransferRounds(&A,false,false,INDEX_NONE,&B)&&L.Count(RedPack)==1&&L.Count(Supply(2,57,true))==1,
        TEXT("restore two separate full identities after splitting and merging")))return;
    EndBench();return;
