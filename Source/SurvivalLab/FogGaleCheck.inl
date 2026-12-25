    // A previous binary saved a complete two-calibre ledger. No player slot is admitted.
    if(FParse::Param(Cmd,TEXT("RidgeGaleUpgrade")))
    {
        if(!Done(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bore144Pre145"))&&!V->bWriteBlocked&&V->Slot>=0&&
            L.Placed()&&L.Valid()&&L.Count(KeyPacket(5,57))==1&&L.Count(KeyPacket(4,9))==1&&L.Count(HeavyEmpty)==1&&
            !L.Count(GaleL)&&!L.Count(GaleH),TEXT("legacy two-calibre save loaded without phantom rifles")))return;
        if(!Done(V->Commit(L)&&V->Commit(L),TEXT("rotate both test slots through normal write validation")))return;
        EndBench();return;
    }
    if(!Done(V->SlotName(0).StartsWith(TEXT("Test_Fog_Gale145"))&&!V->bWriteBlocked,TEXT("Gale isolated fixture")))return;
    using Gun=FFogGunTarget;
    const int Big=BattleMag(0),Packet=KeyPacket(3,12);
    const auto ShelfIndex=[&](int Id){return L.Shelves.IndexOfByPredicate([Id](const FFogTile& T){return T.Kind==Id;});};
    const auto BothReturned=[&]()
    {
        return L.Returns==1&&L.Count(GaleL)==1&&L.Count(GaleH)==1&&L.Count(RifleFull)==1&&L.Count(Big)==1&&
            L.Count(Rifle(0,29))==1&&L.Count(BattleMag(0,19))==1&&L.Count(Packet)==1&&L.Placed()&&L.Valid();
    };
    if(!InFog())
    {
        if(FParse::Param(Cmd,TEXT("RidgeGaleRead")))
        {
            if(!Done(V->Slot>=0&&BothReturned(),TEXT("cold read keeps both rifles, optics and each shell once")))return;
            if(!Done(V->ChooseSet()&&V->Selected.GunAt(Primary)==GaleH&&V->Selected.PlannedMagazine(Primary)==Big,
                TEXT("suggested set picks the correct calibre from a mixed locker")))return;
            EndBench();return;
        }
        if(Stage==0)
        {
            if(!Done(V->Slot<0&&Page==EFogPage::Depot,TEXT("new isolated run at the cabin")))return;
            FFogLedger Seed;
            Seed.Credits=19000;
            if(!Done(Seed.Deposit(Kind(Pack,2))&&Seed.Deposit(Kind(Rig,2))&&Seed.Deposit(Lenses)&&Seed.Deposit(Lenses+1)&&
                Seed.Deposit(Fitting(FrontEnd,1))&&Seed.Deposit(Fitting(FrontEnd,2))&&V->Commit(Seed),TEXT("start with spare accessories but no rifles or magazines")))return;
            const auto Light=Balance(4,{}),Heavy=Balance(5,{});
            if(!Done(Light.Pace>Heavy.Pace&&Light.Focus>Heavy.Focus&&Light.Power<Heavy.Power&&Light.RaiseTime()<Heavy.RaiseTime()&&
               Mass(GaleL)<Mass(GaleH)&&WeaponLine(GaleL).Feed!=WeaponLine(GaleH).Feed,TEXT("distinct handling and feeding")))return;
            for(int K=Mag;K<Owned;++K)if(IsMag(K))
            {
                if(!Done(FitsWell(GaleL,K)==!HeavyShell(K)&&FitsWell(GaleH,K)==HeavyShell(K),TEXT("complete magazine separation")))return;
            }
            ViewPage(EFogPage::Market);PickRow(Primary);Advance();return;
        }
        if(Stage==1||Stage==4)
        {
            if(Elapsed<.4f)return;
            const int Grade=Stage==1?4:5;
            if(Render){if(!Done(Click(EKeys::F10,Grade),TEXT("select real market tile")))return;}
            else Tap(Grade==4?EKeys::Four:EKeys::Five);
            Advance();return;
        }
        if(Stage==2||Stage==5)
        {
            if(Elapsed<.2f)return;
            const int Grade=Stage==2?4:5;
            if(!Done(Page==EFogPage::Market&&Choice==Primary&&CompareTier==Grade&&(!Render||(H&&H->DeskId==(Grade==4?110:113))),
                TEXT("correct bare rifle and shop entry")))return;
            Photo(Grade==4?TEXT("gale-light"):TEXT("gale-heavy"));Tap(EKeys::Enter);Advance();return;
        }
        if(Stage==3||Stage==6)
        {
            if(!Done(L.Count(Stage==3?GaleL:GaleH)==1,TEXT("shop posts exactly one selected rifle")))return;
            Advance();return;
        }
        if(Stage>=7&&Stage<17)
        {
            const int I=(Stage-7)/2;
            const int Rows[]={Slots,Slots+2,Slots,Slots+2,Slots+3};
            if(Stage%2)
            {
                if(!Done(Click(EKeys::F9,Rows[I]),TEXT("pick ammunition by its actual tile")))return;
            }
            else
            {
                if(!Done(Choice==Rows[I],TEXT("selected matching ammunition offer")))return;
                Tap(EKeys::Enter);
            }
            Advance();return;
        }
        if(Stage==17)
        {
            if(!Done(L.Count(Big)==2&&L.Count(RifleFull)==2&&L.Count(Packet)==1&&
               L.Credits==19000-1370-1560-2*ShopCost(RifleFull)-2*ShopCost(Big)-132,TEXT("correct market invoice")))return;
            ViewPage(EFogPage::Warehouse);Advance();return;
        }
        if(Stage==18||Stage==21)
        {
            const bool Large=Stage==21;
            const int GunId=Large?GaleH:GaleL,Shell=Large?Big:RifleFull,Wrong=Large?RifleFull:Big;
            Gun Target;
            if(!Done(ShelfIndex(GunId)>=0&&ShelfIndex(Wrong)>=0&&V->InspectRifle(ShelfIndex(GunId),INDEX_NONE,Target),
                TEXT("open exact physical rifle")))return;
            const int Revision=L.Revision;
            if(!Done(!V->RefitRifle(Target,Gun::Well,&L.Shelves[ShelfIndex(Wrong)])&&L.Revision==Revision,
                TEXT("wrong calibre rejected before debit")))return;
            for(int Socket:{int(Gun::Glass),int(FrontEnd),int(Gun::Well)})
            {
                const int Id=Socket==Gun::Glass?Lenses+int(Large):Socket==Gun::Well?Shell:Fitting(FrontEnd,Large?2:1);
                const int Index=ShelfIndex(Id);
                if(!Done(Index>=0&&V->RefitRifle(Target,Socket,&L.Shelves[Index]),TEXT("shared optic and muzzle fitting path")))return;
            }
            if(!Done(Target.Shell==Shell&&L.Count(Shell)==1&&V->RefitRifle(Target,Gun::Well,nullptr)&&L.Count(Shell)==2&&
                ShelfIndex(Shell)>=0&&V->RefitRifle(Target,Gun::Well,&L.Shelves[ShelfIndex(Shell)])&&
                Target.Shell==Shell&&L.Count(Shell)==1&&OpenRifle(ShelfIndex(GunId)),TEXT("remove, return, refit and inspect")))return;
            Advance();return;
        }
        if(Stage==19||Stage==22)
        {
            if(Elapsed<.45f)return;
            const bool Large=Stage==22;
            if(!Done(GunOpen()&&GunTarget.Piece.Kind==(Large?GaleH:GaleL)&&GunTarget.Shell==(Large?Big:RifleFull)&&
               (!Render||(H&&H->DeskId==(Large?115:111)&&H->BenchMag&&H->BenchMag->GetStaticMesh()&&
                H->BenchMag->GetStaticMesh()->GetName()==(Large?TEXT("SM_GaleCase"):TEXT("SM_LongCase")))),
                TEXT("custom bench and actual detachable shell rendered")))return;
            Photo(Large?TEXT("gale-bench-h"):TEXT("gale-bench-l"));
            Tap(EKeys::Escape);Advance();return;
        }
        if(Stage==20){Advance();return;}
        if(Stage==23)
        {
            if(!Done(V->Choose(Pack,2)&&V->Choose(Rig,2)&&V->Choose(Primary,4)&&V->Choose(OtherPrimary,5)&&
                V->AddSupply(Big)&&V->AddSupply(RifleFull)&&V->FitReady()&&V->Selected.GunAt(Primary)==GaleL&&
                V->Selected.GunAt(OtherPrimary)==GaleH,TEXT("two physically different equipped primary mounts with reverse-order spares")))return;
            V->Contract=-1;V->bPractice=false;V->MapId=0;V->Kit=0;V->Level=0;V->Module=-1;
            ViewPage(EFogPage::Depot);Tap(EKeys::Enter);Advance();return;
        }
        return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady||!Ch)return;
    auto& S=Run->R();
    auto& W=Run->Player();
    const auto FitsArt=[](const UStaticMeshComponent* Mesh,const TCHAR* Name)
    {
        return Mesh&&Mesh->GetStaticMesh()&&Mesh->GetStaticMesh()->GetName()==Name;
    };
    if(Stage==0||Stage==6)
    {
        if(Elapsed<1.f)return;
        const bool Large=Stage==6;
        const int Shell=Large?Big:RifleFull;
        if(!Done(!S.bPractice&&W.bEquipped&&W.Worn.GunAt(Primary)==(Large?GaleH:GaleL)&&W.MountedSupply(Primary)==Shell&&
            W.OtherMagazine==(Large?RifleFull:Big)&&W.Charge==(Large?20:30)&&W.Worn.Pouches.Contains(Shell)&&
            !L.Count(GaleH)&&!L.Count(GaleL)&&!L.Count(Big)&&!L.Count(RifleFull),TEXT("field debut preserves both loads and debits the matching assets")))return;
        if(!Done(FitsArt(Ch->LinkProp,Large?TEXT("SM_GaleHFar"):TEXT("SM_GaleLWindow"))&&
           FitsArt(Ch->Slung,Large?TEXT("SM_GaleLWindow"):TEXT("SM_GaleHFar"))&&
           FitsArt(Ch->MagazineProp,Large?TEXT("SM_GaleCase"):TEXT("SM_LongCase"))&&
           FitsArt(Ch->SlungMagazine,Large?TEXT("SM_LongCase"):TEXT("SM_GaleCase")),
           TEXT("world, shoulder, active and slung meshes all match the equipped items")))return;
        Photo(Large?TEXT("gale-h-field"):TEXT("gale-l-field"));
        KitOrigin.Y=Ch->Ejections;
        SetControlRotation(FRotator(8,0,0));Tap(EKeys::J);Advance();return;
    }
    if(Stage==1||Stage==7)
    {
        const bool Large=Stage==7;
        if(!Done(Ch->Ejections==uint32(KitOrigin.Y)+1&&W.MountedSupply(Primary)==(Large?BattleMag(0,19):Rifle(0,29)),
             TEXT("one shot, one case, correct calibre remains")))return;
        Tap(EKeys::R);Advance();return;
    }
    if(Stage==2||Stage==8)
    {
        if(Elapsed<.52f)return;
        const bool Large=Stage==8;
        if(!Done(W.Activity==EFogActivity::Charge&&W.MagPass.Source==(Large?Big:RifleFull)&&
            W.MagPass.Was==(Large?BattleMag(0,19):Rifle(0,29))&&Ch->Pose.ExchangeNew==(Large?6:3),
            TEXT("exchange filters the opposite spare on the same rig")))return;
        Photo(Large?TEXT("gale-h-swap"):TEXT("gale-l-swap"));
        Advance();return;
    }
    if(Stage==3||Stage==9)
    {
        if(W.Activity!=EFogActivity::None&&Elapsed<3.f)return;
        const bool Large=Stage==9;
        if(!Done(W.Activity==EFogActivity::None&&W.MountedSupply(Primary)==(Large?Big:RifleFull)&&
            W.Worn.Pouches.Contains(Large?BattleMag(0,19):Rifle(0,29)),TEXT("exchange parks correct partial magazine")))return;
        Tap(EKeys::Tab);Advance();return;
    }
    if(Stage==4||Stage==10)
    {
        if(Elapsed<.45f)return;
        if(!Done(Page==EFogPage::Inventory,TEXT("inspect paired primary slots")))return;
        Photo(Stage==4?TEXT("gale-l-pair"):TEXT("gale-h-pair"));Tap(EKeys::Tab);Advance();return;
    }
    if(Stage==5){Tap(EKeys::Three);Advance();return;}
    if(Stage==11){Run->EndRound(EFogOutcome::Evacuated);Advance();return;}
    if(Stage==12)
    {
        const auto Stamp=L.Key();
        UE_LOG(LogTemp,Display,TEXT("GALE_RETURN l=%d h=%d 30=%d 20=%d 29=%d 19=%d pack=%d"),L.Count(GaleL),L.Count(GaleH),L.Count(RifleFull),L.Count(Big),L.Count(Rifle(0,29)),L.Count(BattleMag(0,19)),L.Count(Packet));
        if(!Done(S.bSaved&&S.bEnded&&Run->Settle()&&Stamp==L.Key()&&BothReturned(),
             TEXT("evacuation writes both rifles and their full and partial loads exactly once")))return;
        EndBench();return;
    }
    Done(false,TEXT("invalid pair stage"));return;
