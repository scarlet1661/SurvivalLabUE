// Sample fixed states of the real departure page without starting a raid.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgePrepAudit")))
{
    if(!Check(V->Slot<0&&V->Ledger.Revision==0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_"))&&
        !V->Ledger.Returns&&!V->Ledger.Expeditions,TEXT("disposable first fitting, no bill or departure")))return;
    auto DepotFrame=[&](bool State,const TCHAR* Title)
    {
        int Actions=0;
        for(const auto& Button:H->Buttons)if(Button.Key==EKeys::Enter)++Actions;
        Frame(State&&Page==EFogPage::Depot&&Actions==1,Title);
    };
    switch(Stage)
    {
    case 0:
        if(!Check(Page==EFogPage::Depot&&V->Selected.Empty(),TEXT("original empty plan")))return;
        V->bPractice=false;V->bCabinFlow=true;V->Ledger.Cabin.Issued=-1;
        Advance();break;
    case 1:DepotFrame(V->NeedsReport(),TEXT("prep-register"));break;
    case 2:V->Ledger.Cabin.Issued=0;Advance();break;
    case 3:DepotFrame(!V->NeedsReport()&&V->DepartureBlock(true).IsEmpty()&&!V->CanBorrow(),TEXT("prep-empty"));break;
    case 4:Press(EKeys::E);Press(EKeys::X);Press(EKeys::Escape);Advance();break;
    case 5:DepotFrame(V->Selected.Rank[FogStore::Primary]==1&&V->Selected.Rank[FogStore::Pack]==1&&
            V->Selected.Pouches.Num()==3&&FogStore::Rounds(V->Selected.PlannedMagazine(FogStore::Primary))==FogStore::RifleSize&&V->FitReady(),TEXT("prep-ready"));break;
    case 6:V->Kit=1;V->Ledger.Credits=230;Advance();break;
    case 7:DepotFrame(V->DepartureBlock(false).Contains(TEXT("10 CR")),TEXT("prep-due"));break;
    case 8:Press(EKeys::Enter);Advance();break;
    case 9:DepotFrame(DepartureReason.Contains(TEXT("10 CR"))&&V->Ledger.Credits==230,TEXT("prep-refused"));break;
    case 10:
        Press(EKeys::Up);Press(EKeys::E);Advance(100);break;
    case 100:
        if(!Check(Page==EFogPage::Loadout&&V->Kit==0,TEXT("entered fitting with base kit after shortage")))return;
        if(Click(EKeys::N))Advance(101);
        break;
    case 101:
        if(!Check(Page==EFogPage::Loadout&&V->Selected.Empty(),FString::Printf(TEXT("remove through controls page %d slot %d report %s"),int(Page),Choice,*V->Report)))return;
        if(!Check(!V->Choose(FogStore::Primary,3)&&!V->Report.IsEmpty()&&V->Selected.Empty(),
            TEXT("unavailable selection still explains failure")))return;
        if(!Check(V->Choose(FogStore::Rig,1)&&V->Report.IsEmpty()&&V->Selected.Rank[FogStore::Rig]==1&&
            V->AddSupply(FogStore::RifleFull)&&V->Report.IsEmpty()&&V->Selected.Pouches.Num()==1,
            TEXT("slot and supply display changes without stale success text")))return;
        Press(EKeys::N);Advance(102);break;
    case 102:
        if(!Check(Page==EFogPage::Loadout&&V->Selected.Empty(),TEXT("N clears the isolated selection")))return;
        Press(EKeys::Escape);
        V->Ledger=FFogLedger{};V->Ledger.Credits=0;V->Ledger.Cabin.Issued=0;Advance(11);break;
    case 11:DepotFrame(V->CanBorrow()&&!V->NeedsReport(),TEXT("prep-poor"));break;
    case 12:Press(EKeys::E);Press(EKeys::F);Press(EKeys::Escape);Advance();break;
    case 13:DepotFrame(V->Selected.Borrowed()&&V->FitReady()&&V->DepartureBlock(true).IsEmpty(),TEXT("prep-loan"));break;
    case 14:Press(EKeys::G);Advance();break;
    case 15:DepotFrame(V->bPractice&&V->Selected.Borrowed()&&!V->NeedsReport(),TEXT("prep-practice"));break;
    case 16:EndBench();break;
    default:Check(false,TEXT("unexpected preparation state"));break;
    }
    return;
}

// Dedicated -RidgeDisplay -RidgeHomeRoutes regression. Exercise the same viewport
// dispatch as a player. Never start, bill or save a run from the artificial states.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeHomeRoutes")))
{
    if(!Check(V->Slot<0&&V->Ledger.Revision==0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_")),TEXT("isolated empty depot")))return;
    const FKey Keys[]={EKeys::E,EKeys::B,EKeys::Q,EKeys::M,EKeys::R,EKeys::Tab,EKeys::F6};
    const EFogPage Want[]={EFogPage::Loadout,EFogPage::Market,EFogPage::Contracts,EFogPage::LinePlan,
        EFogPage::Presets,EFogPage::Warehouse,EFogPage::Field};
    auto Count=[&](FKey K)
    {
        int N=0;
        for(const auto& B:H->Buttons)if(B.Key==K)++N;
        return N;
    };
    if(Stage==0)
    {
        if(!Check(Page==EFogPage::Depot&&Count(EKeys::Enter)==1,TEXT("one departure action")))return;
        bool Unique=true;
        for(FKey K:Keys)
        {
            const bool One=Count(K)==1;
            Require(One,TEXT("one visible target for ")+K.ToString());
            Unique&=One;
        }
        if(!Unique){EndBench();return;}
        Frame(true,TEXT("home-first"));return;
    }
    constexpr int Length=UE_ARRAY_COUNT(Keys);
    if(Stage<=4*Length)
    {
        const int Step=(Stage-1)/2, Item=Step%Length;
        if(Stage%2)
        {
            if(!Check(Page==EFogPage::Depot,TEXT("back at home between first clicks")))return;
            if(Step<Length){if(!Click(Keys[Item],-1,true))return;}
            else Press(Keys[Item]);
        }
        else
        {
            if(!Check(Page==Want[Item],FString::Printf(TEXT("first %s reaches %s"),Step<Length?TEXT("click"):TEXT("key"),*Keys[Item].ToString())))return;
            Press(Keys[Item]==EKeys::F6?EKeys::F6:EKeys::Escape);
        }
        Advance();return;
    }
    switch(Stage-4*Length)
    {
    case 1:
        if(!Check(Page==EFogPage::Depot,TEXT("training returns to depot")))return;
        V->bPractice=false;V->bCabinFlow=false;V->Contract=-1;V->Kit=1;V->Ledger.Credits=230;
        Advance();return;
    case 2:
        if(!Check(V->DepartureBlock(false).Contains(TEXT("10 CR"))&&V->Ledger.Credits==230,TEXT("predict exact shortage without billing")))return;
        Frame(true,TEXT("home-low"));return;
    case 3:
        if(Click(EKeys::Enter))Advance();
        return;
    case 4:
        if(!Check(!bChangingWorld&&V->Ledger.Credits==230&&DepartureReason.Contains(TEXT("10 CR")),TEXT("shortfall without debit")))return;
        Press(EKeys::Up);Press(EKeys::PageDown);Advance();return;
    case 5:
        Frame(Fog::DistrictRaid(V->MapId)&&DepartureReason.IsEmpty(),TEXT("home-street"));return;
    case 6:
        V->Round.bStarted=V->Round.bAway=true;V->Round.bPractice=false;
        V->Round.Limit=840;V->Round.Elapsed=130;Advance();return;
    case 7:
        for(FKey K:Keys)if(!Check(Count(K)==(K==EKeys::F6?1:0),TEXT("no locked action ")+K.ToString()))return;
        Frame(Count(EKeys::Enter)==1,TEXT("home-resume"));return;
    case 8:
        V->Round=FFogRound{};V->Kit=0;V->MapId=0;
        V->bCabinFlow=true;V->Ledger.Cabin.Issued=INDEX_NONE;
        Advance();return;
    case 9:
        Frame(V->NeedsReport()&&Count(EKeys::Enter)==1,TEXT("home-register"));return;
    case 10:
        V->bCabinFlow=false;V->Contract=1;V->Ledger.Completed[1]=3;V->Level=0;
        if(!Check(!V->DepartureBlock(false).IsEmpty(),TEXT("conditional contract warns before clicking")))return;
        V->Level=1;
        if(!Check(V->DepartureBlock(false).IsEmpty(),TEXT("meeting difficulty clears requirement")))return;
        V->bPractice=true;V->Kit=2;
        if(!Check(V->DepartureBlock(false).IsEmpty()&&V->Fee()==0,TEXT("free practice ignores fee without mutating ledger")))return;
        EndBench();return;
    default:Check(false,TEXT("bad home test stage"));return;
    }
}
