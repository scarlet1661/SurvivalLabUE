if(FParse::Param(FCommandLine::Get(),TEXT("RidgeOriginPicker")))
{
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgePickerRead"));
    const bool Mouse=FParse::Param(FCommandLine::Get(),TEXT("RidgePickerMouse"));
    const FKey Fields[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
    static_assert(UE_ARRAY_COUNT(Fields)==Fog::FieldCount);
    if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_View_Pick"))&&!V->bWriteBlocked&&
        V->Ledger.Expeditions==int(Read)&&V->Ledger.Returns==int(Read)&&
        V->Ledger.Revision==int(Read)&&V->Ledger.Credits==1800&&!V->Round.bStarted&&!bChangingWorld,
        TEXT("only a fresh or previously saved test account, never charged during preview")))return;
    auto Act=[&](FKey K){if(Mouse)return Click(K);Press(K);return true;};
    auto Count=[&](FKey K){int N=0;for(auto& B:H->Buttons)N+=B.Key==K;return N;};
    if(Stage==0)
    {
        if(!Check(Page==EFogPage::Depot&&V->MapId==0,TEXT("single entry starts at North Ridge")))return;
        V->Contract=1;V->Kit=1;V->Level=1;
        if(V->Shift==EFogShift::Live)Press(EKeys::T);
        if(bDepartureHints==Read)Press(EKeys::H);
        Advance();return;
    }
    if(!Check(V->Contract==1&&V->Kit==1&&V->Level==1&&V->Shift==EFogShift::Night&&bDepartureHints!=Read,
        TEXT("same contract, kit, risk, shift and preference")))return;
    const int Step=(Stage-1)/9;
    if(Step<Fog::FieldCount)
    {
        const int Target=(Step+1)%Fog::FieldCount;
        switch((Stage-1)%9)
        {
        case 0:
            if(!Check(Page==EFogPage::Depot&&V->MapId==Step&&Count(EKeys::O)==1&&Count(EKeys::T)==1&&
                Count(EKeys::Enter)==1&&!Count(EKeys::D)&&!Count(EKeys::PageDown),TEXT("one picker, one clock, one deploy")))return;
            Press(EKeys::D);Press(EKeys::PageDown);
            break;
        case 1:
            if(!Check(Page==EFogPage::Depot&&V->MapId==Step,TEXT("retired keys cannot silently change or open a map")))return;
            if(!Act(EKeys::O))return;
            break;
        case 2:case 5:
            if(!Check(Page==EFogPage::Itinerary&&PreviewField==Step&&V->MapId==Step,TEXT("reopen at committed start")))return;
            for(auto K:Fields)if(!Check(Count(K)==1,TEXT("all six choices are unique")))return;
            if(!Act(Fields[Target]))return;
            break;
        case 3:
            if(!Check(PreviewField==Target&&V->MapId==Step&&Page==EFogPage::Itinerary,TEXT("preview only")))return;
            if(!Act(EKeys::Escape))return;
            break;
        case 4:
            if(!Check(Page==EFogPage::Depot&&V->MapId==Step,TEXT("cancel leaves origin intact")))return;
            if(!Act(EKeys::O))return;
            break;
        case 6:
            if(!Check(PreviewField==Target&&V->MapId==Step,TEXT("second preview is still uncommitted")))return;
            for(const auto& B:H->Buttons)if(B.Key==EKeys::Enter)ProbeOrigin=FVector(B.P+B.Size*.5,0.);
            if(!Act(EKeys::Enter))return;
            break;
        case 7:
            if(!Check(Page==EFogPage::Depot&&V->MapId==Target,TEXT("confirmed once, still at base")))return;
            if(Mouse)
            {
                const auto P=Physical(FVector2D(ProbeOrigin));
                if(!Check(ProbePointer(GetWorld(),P,EProbe::Down,P)&&ProbePointer(GetWorld(),P,EProbe::Up,P),
                    TEXT("second pointer tap at old confirm position")))return;
            }
            break;
        case 8:
            Frame(Page==EFogPage::Depot&&V->MapId==Target&&!FirstSteps.bGuide,
                *FString::Printf(TEXT("chosen-%d"),Target));return;
        }
        Advance();return;
    }
    switch(Stage-9*Fog::FieldCount)
    {
    case 1:
        Press(EKeys::J);Press(EKeys::Two);Advance();return;
    case 2:
        if(!Check(Page==EFogPage::Itinerary&&PreviewField==1&&!V->MapId,TEXT("watch opens a preview without changing the departure")))return;
        Press(EKeys::Escape);Advance();return;
    case 3:
        if(!Check(Page==EFogPage::Depot&&!V->MapId,TEXT("watch preview also cancels")))return;
        if(!Read)
        {
            auto Next=V->Ledger;Next.Returns=Next.Expeditions=1;
            if(!Check(V->Commit(Next),TEXT("write isolated returning-player fixture once")))return;
        }
        EndBench();return;
    }
}
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeTripTest")))
{
    if(!Check(V->Slot<0&&V->Ledger.Revision==0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_"))&&
        !V->Ledger.Expeditions&&V->Ledger.Credits==1800&&!V->Round.bStarted,TEXT("no launch, transaction or stock change")))return;
    const FKey Keys[]={EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
    if(Stage>=3&&Stage<13)
    {
        const int Step=(Stage-3)/2;
        if(Stage%2){if(Click(Keys[Step]))Advance();}
        else Frame(Page==EFogPage::Itinerary&&V->MapId==0&&PreviewField==Step+1&&
            (!Fog::DistrictRaid(PreviewField)||(H->ImageSite==PreviewField&&H->bFloorImage&&H->DistrictImage)),
            *FString::Printf(TEXT("trip-%d"),Step+1));
        return;
    }
    switch(Stage)
    {
        case 0:Frame(Page==EFogPage::Depot&&V->MapId==0,TEXT("trip-intro"));break;
        case 1:if(Click(EKeys::O))Advance();break;
        case 2:Frame(Page==EFogPage::Itinerary&&PanelReturn==EFogPage::Depot&&PreviewField==0,TEXT("trip-0"));break;
        case 13:Press(EKeys::Right);Advance();break;
        case 14:
            if(!Check(PreviewField==0&&V->MapId==0,TEXT("cycle to first starting point")))return;
            Press(EKeys::Left);Advance();break;
        case 15:
            if(!Check(PreviewField==Fog::Campus&&V->MapId==0,TEXT("wrap to last without applying")))return;
            if(Click(EKeys::Escape))Advance();break;
        case 16:if(!Check(Page==EFogPage::Depot&&V->MapId==0&&V->Selected.Empty(),TEXT("preview canceled")))return;
            Press(EKeys::E);Press(EKeys::X);Press(EKeys::Escape);Press(EKeys::Q);Advance();break;
        case 17:Press(EKeys::Right);Press(EKeys::Enter);Advance();break;
        case 18:Press(EKeys::Q);Advance();break;
        case 19:Frame(Page==EFogPage::Contracts&&Choice==1&&V->Contract==1,TEXT("trip-accepted"));break;
        case 20:
        if(!Check(Fog::FContractPick(*V,Choice).Action()==TEXT("Enter  返回整备")&&
            H->Buttons.FilterByPredicate([](const auto& B){return B.Key==EKeys::Enter;}).Num()==1,
            TEXT("accepted job has one return button and no sign-again action")))return;
        if(Click(EKeys::F9,3))Advance(190);break;
    case 190:
        if(!Check(Choice==3&&V->Contract==1&&Fog::FContractPick(*V,Choice).Action()==TEXT("Enter  改为自由行动"),
            TEXT("mouse selects free preview only")))return;
        if(Click(EKeys::Enter))Advance();break;
    case 191:
        if(!Check(Page==EFogPage::Depot&&V->Contract==-1,TEXT("clicked action changes to free deployment")))return;
        Press(EKeys::Q);Advance();break;
    case 192:
        if(!Check(Choice==Fog::Guilds&&Fog::FContractPick(*V,Choice).Current,TEXT("free row current on reopen")))return;
        if(Click(EKeys::F9,1))Advance();break;
    case 193:Frame(Choice==1&&V->Contract==-1&&Fog::FContractPick(*V,Choice).Action()==TEXT("Enter  接取 · 北线来电"),
        TEXT("trip-available"));break;
    case 194:if(Click(EKeys::Enter))Advance();break;
    case 195:
        if(!Check(Page==EFogPage::Depot&&V->Contract==1,TEXT("mouse signs named job once")))return;
        Press(EKeys::Q);Advance();break;
    case 196:if(Click(EKeys::F9,0))Advance();break;
    case 197:Frame(Choice==0&&V->Contract==1&&Fog::FContractPick(*V,Choice).Action()==TEXT("Enter  改接 · 两地邮戳"),
        TEXT("trip-change"));break;
    case 198:if(Click(EKeys::Escape))Advance();break;
    case 199:
        if(!Check(Page==EFogPage::Depot&&V->Contract==1,TEXT("escape discards click preview")))return;
        Press(EKeys::Q);Advance();break;
    case 200:
        if(!Check(Choice==1&&V->Contract==1,TEXT("back to accepted row")))return;
        if(Click(EKeys::Enter))Advance();break;
    case 201:
        if(!Check(Page==EFogPage::Depot&&V->Contract==1&&!V->Ledger.Standing(),TEXT("click on current returns without reward")))return;
        Press(EKeys::Q);Advance();break;
    case 202:if(Click(EKeys::O))Advance(21);break;
        case 21:Press(EKeys::Right);Advance();break;
        case 22:Frame(Page==EFogPage::Itinerary&&PanelReturn==EFogPage::Contracts&&Choice==1&&
            V->MapId==0&&PreviewField==1&&V->Contract==1,TEXT("trip-commission"));break;
        case 23:if(Click(EKeys::Enter))Advance();break;
        case 24:if(!Check(Page==EFogPage::Contracts&&Choice==1&&V->MapId==1&&V->Contract==1,TEXT("selected origin, same job row")))return;
            Press(EKeys::Left);Press(EKeys::O);Press(EKeys::Four);Press(EKeys::Escape);Advance();break;
        case 25:if(!Check(Page==EFogPage::Contracts&&Choice==0&&V->MapId==1&&V->Contract==1,TEXT("browsing cannot accept another order")))return;
            Press(EKeys::Escape);Press(EKeys::O);Press(EKeys::Four);Advance();break;
        case 26:Frame(Page==EFogPage::Itinerary&&PreviewField==Fog::Hall&&V->MapId==1,TEXT("trip-hall"));break;
        case 27:Press(EKeys::Enter);Advance();break;
        case 28:Frame(Page==EFogPage::Depot&&V->MapId==Fog::Hall&&V->Contract==1&&V->Selected.Pouches.Num()==3&&
            V->Selected.Rank[FogStore::Primary]==1&&V->Selected.Rank[FogStore::Pack]==1&&
            FogStore::Rounds(V->Selected.PlannedMagazine(FogStore::Primary))==FogStore::RifleSize,TEXT("trip-ready"));break;
        case 29:Press(EKeys::Q);Advance(203);break;
    case 203:Frame(Choice==1&&V->Contract==1&&V->MapId==Fog::Hall,TEXT("trip-away"));break;
    case 204:Press(EKeys::Escape);Press(EKeys::E);Advance(30);break;
        case 30:Frame(Page==EFogPage::Loadout&&V->MapId==Fog::Hall,TEXT("trip-check-kit"));break;
        default:EndBench();break;
    }
    return;
}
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
        if(!Check(Page==EFogPage::Depot&&Count(EKeys::Enter)==1&&Count(EKeys::O)==1&&
            !Count(EKeys::D)&&!Count(EKeys::PageDown),TEXT("one departure and one starting-point action")))return;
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
        Press(EKeys::Up);Press(EKeys::O);Press(EKeys::Three);Press(EKeys::Enter);Advance();return;
    case 5:
        Frame(Fog::DistrictRaid(V->MapId)&&DepartureReason.IsEmpty(),TEXT("home-street"));return;
    case 6:
        V->Round.bStarted=V->Round.bAway=true;V->Round.bPractice=false;
        V->Round.Limit=840;V->Round.Elapsed=130;Advance();return;
    case 7:
        for(FKey K:Keys)if(!Check(Count(K)==(K==EKeys::F6?1:0),TEXT("no locked action ")+K.ToString()))return;
        Frame(Count(EKeys::Enter)==1&&!Count(EKeys::O)&&!Count(EKeys::T)&&!Count(EKeys::D)&&
            !Count(EKeys::PageDown),TEXT("home-resume"));return;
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
