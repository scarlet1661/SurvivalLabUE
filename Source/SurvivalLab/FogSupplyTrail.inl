// Isolated practice. Pin through the ordinary ledger, use the drawn V target.
const bool CoreTrail=FParse::Param(FCommandLine::Get(),TEXT("RidgeCoreTrail"));
const bool CampusTrail=FParse::Param(FCommandLine::Get(),TEXT("RidgeCampusTrail"));
const int Material=CampusTrail?5:CoreTrail?7:6;
const int Place=CampusTrail?Fog::Maize:CoreTrail?Fog::CoreCase:Fog::RecordsCase;
if(!InFog())
{
    if(bStartDepot||Elapsed<.6f||Stage)return;
    if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank52"))&&Page==EFogPage::Depot&&V->Slot<0&&
        !V->Ledger.Revision&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
        TEXT("isolated source map profile")))return;
    auto Seed=V->Ledger;
    if(CampusTrail)Seed.Stock[2]=1;
    else
    {
        Seed.Units(FogStore::Regulator)=1;
        Seed.Units(FogStore::Clasps)=2;
    }
    if(!Guard(V->Commit(Seed)&&V->PinRecipe(CampusTrail?102:CoreTrail?110:108)&&
        V->Ledger.Needed(Material)==1&&V->Ledger.Count(Material)==0,TEXT("pin target using existing subassemblies")))return;
    V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->Level=Grade;V->MapId=CampusTrail?Fog::Campus:Fog::Lab;
    if(V->Shift==EFogShift::Live)V->CycleShift();
    Advance();Deploy();return;
}
if(!Run||!Run->bReady||Elapsed<.38f)return;
const auto& PlayerStateNow=Run->Player();
if(Stage==0)
{
    if(!Guard(S.Cache(Place)&&S.Cache(Place)->Contents.Contains(Material)&&S.bPractice&&
        S.MapId==(CampusTrail?Fog::Campus:Fog::Lab),TEXT("actual district contains the advertised material on arrival")))return;
    const int FirstHint=FogWorks::NextLead(V->Ledger,S,PlayerStateNow,Ch->FootPoint());
    if(!Guard(FirstHint>=0&&S.Cache(FirstHint)&&S.Cache(FirstHint)->Contents.Contains(Material),
        TEXT("the candidate uses a local placement including district overrides")))return;
    if(!CampusTrail&&!Guard(FirstHint==Place,TEXT("the laboratory override is authoritative")))return;
    ViewPage(EFogPage::District);Advance();return;
}
if(Stage==1)
{
    auto* Board=Cast<ARidgeHUD>(GetHUD());
    if(!Guard(Board&&Page==EFogPage::District,TEXT("district chart is visible")))return;
    const auto* Pin=Board->Buttons.FindByPredicate([](const auto& B){return B.Key==EKeys::V;});
    if(!Guard(Pin!=nullptr,TEXT("supply target is a clickable action")))return;
    const auto Click=Pin->P+Pin->Size*.5;
    if(!Guard(Board->DispatchClick(Board->Left+Click.X*Board->Scale,Board->Top+Click.Y*Board->Scale)&&S.bManualTrack,
        TEXT("candidate dispatch is accepted by city layout")))return;
    if(CampusTrail)
    {
        for(int I=0;I<Fog::Relay&&S.MarkNode!=Place;++I)FogKey(EKeys::V);
        if(!Guard(S.MarkNode==Place,TEXT("campus cycle reaches maize landmark")))return;
    }
    else if(!Guard(S.MarkNode==Fog::AccessDesk&&S.BeyondLabGate==Place,
        TEXT("route respects the locked laboratory and keeps the true target")))return;
    Advance();return;
}
if(Stage==2)
{
    Capture(TEXT("map-lead"));
    auto Seen=PlayerStateNow;
    for(const auto& Case:S.Caches)Seen.Visited.Add(Case.Serial);
    if(!Guard(FogWorks::NextLead(V->Ledger,S,Seen,Ch->FootPoint())==INDEX_NONE,
        TEXT("no candidate once all own visits are accounted for")))return;
    V->Phase=52;
    Advance();return;
}
if(!Guard(Stage==3&&V->Phase==52,TEXT("completed physical map interaction in the new district controller")))return;
EndBench();return;
