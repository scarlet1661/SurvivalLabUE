// Opt-in, two real world transitions and a ledger readback. Never addresses a player's slot.
{
    using namespace FogProbe;
    int Scenario=0;
    if(!FParse::Value(FCommandLine::Get(),TEXT("RidgeReceipt="),Scenario)||Scenario<1||Scenario>6||
       !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))||
       !V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_Slip")))
    {Check(false,TEXT("requires a separate receipt fixture"));return;}
    if(Overall>65){Check(false,TEXT("receipt trip timed out"));return;}
    const bool Sale=Scenario==6;
    const bool Full=Scenario==2||Sale,Death=Scenario==3,Expired=Scenario==4,Empty=Scenario==5;
    const bool Failed=Death||Expired;
    const auto& L=V->Ledger;
    auto& S=V->Round;
    auto& Book=S.Receipt;
    auto* H=Cast<ARidgeHUD>(GetHUD());
    if(!H||Elapsed<.31f)return;
    auto ClickKey=[&](FKey KeyCode)
    {
        const auto* B=H->Buttons.FindByPredicate([&](const auto& A){return A.Key==KeyCode;});
        if(!Check(B!=nullptr,TEXT("public report action visible")))return false;
        const auto P=FVector2D(H->Left,H->Top)+(B->P+B->Size*.5)*H->Scale;
        return Check(ProbePointer(GetWorld(),P,EProbe::Down,P)&&ProbePointer(GetWorld(),P,EProbe::Up,P),
            TEXT("viewport received report button press and release"));
    };
    if(V->Phase==0)
    {
        if(!Check(!InFog()&&Room&&Room->Inside()&&V->Slot<0&&!L.Revision&&Page==EFogPage::Field,
            TEXT("start aboard in fresh account")))return;
        FFogLedger Fixture;
        Fixture.Stock[0]=Full?Fixture.Capacity():1;
        Fixture.Cabin.Issued=0;
        if(Sale)
        {
            for(int I:{FogStore::Helmet,FogStore::Vest})Fixture.Listings.Emplace(FogStore::Kind(I,1),INDEX_NONE);
        }
        if(Death)
        {
            ++Fixture.Units(FogStore::Kind(FogStore::Safe,1));
            ++Fixture.Units(FogStore::Kind(FogStore::Vest,1));
        }
        if(!Check(V->Commit(Fixture)&&L.Revision==1&&!L.Waiting(),TEXT("known stock before departure")))return;
        V->bPractice=false;V->MapId=V->Kit=V->Level=0;V->Contract=V->Module=INDEX_NONE;
        if(Sale)V->Kit=1;
        V->Selected={};
        if(Death)V->Selected.Rank[FogStore::Safe]=V->Selected.Rank[FogStore::Vest]=1;
        if(!Check(V->DepartureBlock(true).IsEmpty(),TEXT("eligible real expedition")))return;
        V->Phase=1;ViewPage(EFogPage::Depot);Deploy();
        Check(bChangingWorld&&L.Revision==2&&L.Expeditions==1,TEXT("one real departure debit"));return;
    }
    if(V->Phase==1)
    {
        auto* Session=Fog();
        if(!Session||!Session->bReady||S.Runners.IsEmpty())return;
        auto& W=Session->Player();
        if(Stage==0)
        {
            if(!Check(W.Cargo.IsEmpty()&&!W.bHasPack&&L.Revision==2&&!S.bPractice,TEXT("empty ordinary inventory at start")))return;
            if(!Empty)
            {
                W.Cargo={0,0,1};
                if(Scenario==1)for(int I=2;I<Fog::Slots;++I)W.Cargo.Add(I);
                if(Death)W.Vault.Emplace(0,0);
                if(Expired)W.Protected=0;
            }
            if(Death)W.Condition.Sim.S.Cause=TEXT("胸部重创");
            if(Sale)
            {
                if(!Check(L.Credits==1560&&L.Listings.Num()==2&&S.Paid==240,TEXT("paid departure, both listings still pending")))return;
                V->Expected=0;
                for(const auto& T:L.Listings)
                {
                    const int Quote=FogStore::Resale(T.Kind,T.State);
                    V->Expected+=Quote+Quote/4;
                }
            }
            W.Exit=Failed?INDEX_NONE:Fog::West;
            if(Full)V->bWriteBlocked=true;
            Session->EndRound(Death?EFogOutcome::Lost:Expired?EFogOutcome::Expired:EFogOutcome::Evacuated);
            if(!Check(S.bEnded&&Page==EFogPage::Resolve,TEXT("real report route")))return;
            if(Full)
            {
                if(!Check(!S.bSaved&&L.Revision==2&&!Book.Received&&Book.Rows.IsEmpty(),TEXT("blocked save has no posted line")))return;
                if(Sale&&!Check(L.Listings.Num()==2&&L.Credits==1560&&S.MarketIncome==V->Expected&&
                    Book.Opening==1800&&Book.Net==V->Expected-60,TEXT("unposted receipt is a forecast only")))return;
                Hotkey(EKeys::Tab);
                if(!Check(!bChangingWorld&&Book.Destination==EFogPage::Field,TEXT("cannot leave an unposted receipt")))return;
            }
            Advance(1);return;
        }
        if(Stage==1)
        {
            if(Full)
            {
                if(!Check(H->Buttons.ContainsByPredicate([](const auto& B){return B.Key==EKeys::Enter;})&&
                    !H->Buttons.ContainsByPredicate([](const auto& B){return B.Key==EKeys::Tab;}),
                    TEXT("retry only, no premature storage action")))return;
                Shot(TEXT("retry"));Advance(11);return;
            }
            Advance(2);return;
        }
        if(Stage==11)
        {
            V->bWriteBlocked=false;Hotkey(EKeys::Enter);
            if(!Check(S.bSaved&&L.Revision==3,TEXT("retry uses the original candidate")))return;
            Advance(2);return;
        }
        if(Session->ShowingLoss()||Session->ReportAge()<1.12f)return;
        if(Stage==2)
        {
            const int Items=Failed?1:Empty?0:Full?3:9;
            const int Final=Sale?1740+V->Expected:Failed?1800:1980;
            int Net=0,Sales=0;
            for(const auto& Line:Book.Cash)
            {
                Net+=Line.Amount;
                if(Line.Label.StartsWith(TEXT("寄售")))++Sales;
            }
            if(!Check(Book.Opening==1800&&Book.Net==Net&&Net+Book.Opening==Final&&L.Listings.IsEmpty()&&
                Sales==(Sale?2:0)&&Book.Cash.Num()==(Sale?4:Failed?0:1),TEXT("all cash lines equal ledger change, receipts match listings")))return;
            if(!Check(S.bSaved&&Book.Received==Items&&Book.Lost==(Failed?(Death?3:2):0)&&
                Book.Waiting==(Full?3:0)&&Book.Worn==0&&Book.Shelf+Book.Waiting==L.Total()&&
                Book.Shelf==L.Shelves.Num()&&L.Waiting()==Book.Waiting&&L.Revision==3&&
                L.Credits==Final&&L.Returns==int(!Failed),
                *FString::Printf(TEXT("balanced item and money totals receipt=%d lost=%d held=%d shelf=%d waiting=%d all=%d cr=%d"),
                    Book.Received,Book.Lost,Book.Worn,Book.Shelf,Book.Waiting,L.Total(),L.Credits)))return;
            const auto* First=Book.Rows.FindByPredicate([](const auto& Row){return Row.Kind==0;});
            int Received=0,Lost=0,Stored=0,Worn=0,Pending=0;
            for(const auto& Row:Book.Rows)
            {
                if(!Check(Row.Shelf+Row.Waiting+Row.Worn==L.Count(Row.Kind),TEXT("visible balances include old stock")))return;
                Received+=Row.Received;Lost+=Row.Lost;Stored+=Row.Shelf;Worn+=Row.Worn;Pending+=Row.Waiting;
            }
            if(!Check(Book.Received==Received&&Book.Lost==Lost&&Stored==L.Shelves.Num()&&
                Worn==L.Wearing.Num()&&Pending==L.Waiting(),TEXT("all pages sum to final inventory and field receipts")))return;
            if(!Check(Empty?Book.Rows.Num()==1&&First&&!First->Received&&First->Shelf==1:First&&First->Received==(Failed?1:2)&&First->Lost==int(Failed)&&
                First->Safe==int(Failed)&&L.Stock[0]==(Full?L.Capacity():1)+First->Received,
                TEXT("distinct previous stock, protected copy and loss on same kind")))return;
            if(Death&&!Check(L.Count(FogStore::Kind(FogStore::Safe,1))==1&&!L.Count(FogStore::Kind(FogStore::Vest,1)),
                TEXT("personal safe remains; vest lost")))return;
            auto Key=L.Key();V->Expected=Book.Received;
            const int Lines=Book.Cash.Num();
            Session->EndRound(EFogOutcome::Evacuated);
            if(!Check(Session->Settle()&&Key==L.Key()&&Book.Cash.Num()==Lines&&Book.Net==Net&&Book.Received==V->Expected,TEXT("settlement retry is idempotent")))return;
            Shot(TEXT("result"));
            if(Scenario==1)
            {
                if(!Check(Book.Pages()==2&&Book.Page==0,TEXT("nine receipts and seven visible rows")))return;
                Advance(12);return;
            }
            Advance(6);return;
        }
        if(Stage==12){if(ClickKey(EKeys::Right))Advance(3);return;}
        if(Stage==3)
        {
            if(!Check(Book.Page==1&&L.Revision==3,TEXT("mouse advances to remaining lines without saving")))return;
            Shot(TEXT("page2"));Advance(13);return;
        }
        if(Stage==13){Hotkey(EKeys::M);Advance(4);return;}
        if(Stage==4)
        {
            if(!Check(Book.bMap&&Book.Page==1,TEXT("map is available with original detail cursor")))return;
            Shot(TEXT("route"));Advance(14);return;
        }
        if(Stage==14){Hotkey(EKeys::Escape);Advance(5);return;}
        if(Stage==5)
        {
            if(!Check(!Book.bMap&&Book.Page==1&&L.Revision==3&&!bChangingWorld,TEXT("escape only closes the route")))return;
            Hotkey(EKeys::Left);Advance(6);return;
        }
        if(Stage==6)
        {
            if(!Check(Book.Page==0&&!Book.bMap,TEXT("first page restored")))return;
            V->Phase=2;
            ClickKey(Full?EKeys::Tab:Death?EKeys::E:Expired?EKeys::Q:Empty?EKeys::N:EKeys::B);return;
        }
        return;
    }
    if(V->Phase==2)
    {
        if(InFog())return;
        if(!Room||Room->Resting()||Book.Destination!=EFogPage::Field)return;
        const auto Target=Full?EFogPage::Warehouse:Death?EFogPage::Loadout:Expired?EFogPage::Contracts:
            Empty?EFogPage::Depot:EFogPage::Market;
        if(Stage==0)
        {
            if(!Check(Page==Target&&Room->Inside()&&L.Revision==3&&L.Expeditions==1&&
                Book.Received==V->Expected,TEXT("single hop to selected action, no incidental trade or auto-deploy")))return;
            Advance(20);return;
        }
        if(Stage==20){Shot(TEXT("next"));Advance(21);return;}
        if(Stage==21)
        {
            if(Full)
            {
                if(!Check(Choice==L.Shelves.Num()&&L.OverflowKind()>=0,TEXT("overflow collection focused immediately")))return;
                Hotkey(EKeys::O);
            }
            if(Scenario==1)
            {
                Hotkey(EKeys::F4);
                if(!Check(L.Revision==4&&L.Delivery==L.Returns&&L.Stock[0]==1&&L.Credits==2760,
                    TEXT("confirm order once for two units and 780 credits")))return;
                Hotkey(EKeys::F4);
            }
            Advance();return;
        }
        if(Full&&!Check(L.Waiting()==3&&L.Total()==L.Capacity()+3,TEXT("full storage sort preserves outstanding property")))return;
        const auto Key=L.Key();
        V->bLoaded=false;V->Load();
        if(!Check(L.Key()==Key&&L.Revision==(Scenario==1?4:3)&&L.Expeditions==1&&L.Returns==int(!Failed),
            TEXT("real disk ledger reload and duplicate delivery guard")))return;
        EndBench();return;
    }
}
