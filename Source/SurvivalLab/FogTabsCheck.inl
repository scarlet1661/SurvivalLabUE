// Keyboard regression for the departure strip. The ordinary display audit
// already covers clicks. Run only on a fresh, unsaved test slot.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeNavTabs")))
{
    if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_Tabs_"))&&V->Slot<0&&!V->Suspended()&&
        V->Ledger.Revision==0&&!V->bTrackLine&&V->Contract==0&&V->MapId==0&&V->Module<0,
        TEXT("browsing leaves contract, relay, district, module and ledger untouched")))return;
    if(Stage==0){if(Page==EFogPage::Depot){Press(EKeys::Q);Advance();}else Check(false,TEXT("start on depot"));return;}
    if(Stage==1){Frame(Page==EFogPage::Contracts,TEXT("tab-01-contract"));return;}
    if(Stage==2){Press(EKeys::Down);Advance();return;}
    if(Stage==3)
    {
        if(!Check(Page==EFogPage::Contracts&&Choice==1,TEXT("different sponsor highlighted, no confirmation")))return;
        Press(EKeys::M);Advance();return;
    }
    if(Stage==4)
    {
        if(Page!=EFogPage::LinePlan){TakeFrame(TEXT("tab-before-stuck"));Advance(81);return;}
        Frame(Page==EFogPage::LinePlan,TEXT("tab-02-relay"));return;
    }
    if(Stage==81){Check(false,TEXT("Q then M should open relay directly"));return;}
    if(Stage==5){Press(EKeys::Q);Advance();return;}
    if(Stage==6){Frame(Page==EFogPage::Contracts&&Choice==0,TEXT("tab-03-current"));return;}
    if(Stage==7){Press(EKeys::Q);Advance();return;}
    if(Stage==8)
    {
        if(!Check(Page==EFogPage::Depot,TEXT("repeat Q closes contract")))return;
        Advance(100);return;
    }
    const FKey Keys[]={EKeys::Q,EKeys::M,EKeys::Tab,EKeys::E,EKeys::B,EKeys::R};
    const EFogPage Dest[]={EFogPage::Contracts,EFogPage::LinePlan,EFogPage::Warehouse,
        EFogPage::Loadout,EFogPage::Market,EFogPage::Presets};
    constexpr int32 Count=UE_ARRAY_COUNT(Keys);
    static_assert(Count==UE_ARRAY_COUNT(Dest));
    const int32 PairIndex=Stage%100;
    if(Stage>=100&&Stage<400&&PairIndex<Count*Count)
    {
        const int32 I=PairIndex/Count,J=PairIndex%Count;
        // Dispatch controller input on a viewport tick before reading the resulting page.
        if(Stage<200)
        {
            ViewPage(EFogPage::Depot);Press(Keys[I]);Advance(200+PairIndex);return;
        }
        if(Stage<300)
        {
            if(!Check(Page==Dest[I],FString::Printf(TEXT("source tab opened through input %s"),*Keys[I].ToString())))return;
            Press(I==J?EKeys::P:Keys[J]);Advance(300+PairIndex);return;
        }
        if(!Check(Page==(I==J?EFogPage::Settings:Dest[J]),
            FString::Printf(TEXT("single press %s to %s"),*Keys[I].ToString(),*(I==J?EKeys::P:Keys[J]).ToString())))return;
        Advance(101+PairIndex);return;
    }
    if(Stage==136){ViewPage(EFogPage::Depot);Press(EKeys::N);Advance();return;}
    if(Stage==137)
    {
        if(!Check(Page==EFogPage::Fabricate,TEXT("work desk shares the strip")))return;
        Press(EKeys::M);Advance();return;
    }
    if(Stage==138)
    {
        if(!Check(Page==EFogPage::LinePlan,TEXT("work desk to relay")))return;
        Press(EKeys::M);Advance();return;
    }
    if(Stage==139)
    {
        if(!Check(Page==EFogPage::Depot,TEXT("repeat M closes relay")))return;
        Press(EKeys::J);Advance();return;
    }
    if(Stage==140)
    {
        if(!Check(Page==EFogPage::Watch,TEXT("radio desk shares the strip")))return;
        Press(EKeys::E);Advance();return;
    }
    if(Stage==141)
    {
        if(!Check(Page==EFogPage::Loadout,TEXT("radio to loadout")))return;
        Press(EKeys::Q);Advance(82);return;
    }
    if(Stage==82){Press(EKeys::O);Advance(142);return;}
    if(Stage==142)
    {
        if(!Check(Page==EFogPage::Itinerary,TEXT("route opens as child")))return;
        Press(EKeys::M);Advance();return;
    }
    if(Stage==143)
    {
        if(!Check(Page==EFogPage::Itinerary,TEXT("child without strip keeps input")))return;
        Press(EKeys::Escape);Advance();return;
    }
    if(Stage==144){Check(Page==EFogPage::Contracts,TEXT("child returns to exact tab"));EndBench();return;}
    Check(false,TEXT("unexpected keyboard stage"));return;
}
