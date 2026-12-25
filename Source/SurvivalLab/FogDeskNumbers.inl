// Run only from StoresBench, after the isolated-profile guard.
auto FindStock=[&](int K)
{
    for(const auto& T:L.Shelves)if(T.Kind==K)return FFogTile(T);
    return FFogTile{};
};
const int PackA=Supply(1,29,true),PackB=Supply(2,2,true);
if(Stage==0)
{
    auto Seed=L;
    if(!Test(V->Slot<0&&L.Revision==0&&Q.Empty()&&Seed.Deposit(RifleMag)&&
        Seed.Deposit(PackA)&&Seed.Deposit(PackB)&&V->Commit(Seed),
        TEXT("one empty 30 and two loose packets in a clean locker")))return;
    V->Expected=L.Revision;
    KeyPress(EKeys::Tab);Advance();return;
}
if(Stage==1)
{
    const auto Empty=FindStock(RifleMag),Source=FindStock(PackA);
    if(!Test(Page==EFogPage::Warehouse&&!V->BeginDeskStrip(Empty,true)&&
        V->BeginDeskPack(Empty,true,Source,true)&&V->DeskPack.Goal==29&&
        !V->SetDeskRounds(0)&&!V->SetDeskRounds(30)&&FogKey(EKeys::Home)&&
        V->DeskPack.Done==1&&V->DeskTile(Empty,true).Kind==Rifle(1,1)&&
        V->DeskTile(Source,true).Kind==Supply(1,28,true)&&L.Revision==V->Expected,
        TEXT("preview one, refuse zero and 30 against only 29 without changing stock")))return;
    Pic(TEXT("desk-select"));Advance();return;
}
if(Stage==2)
{
    const auto Empty=FindStock(RifleMag),Source=FindStock(PackA);
    if(!Test(FogKey(EKeys::Escape)&&!V->DeskPack.Goal&&V->BeginDeskPack(Empty,true,Source,true),
        TEXT("cancel reload and reopen the same physical pair")))return;
    ViewPage(EFogPage::Loadout);ViewPage(EFogPage::Warehouse);
    if(!Test(!V->DeskPack.Goal&&!V->ConfirmDeskPack()&&L.Revision==V->Expected&&L.Count(PackA)==1&&
        V->BeginDeskPack(Empty,true,Source,true)&&FogKey(EKeys::Enter)&&!V->ConfirmDeskPack()&&
        L.Revision==V->Expected+1&&!L.Count(PackA)&&!L.Count(RifleMag)&&
        FindStock(Rifle(1,29)).Cell==Empty.Cell&&L.Count(RifleFull)==3,
        TEXT("tab change aborts, next confirmation takes 29 exactly once from the selected packet")))return;
    if(!Test(V->BeginDeskPack(FindStock(Rifle(1,29)),true,FindStock(PackB),true)&&V->DeskPack.Goal==1&&
        V->ConfirmDeskPack()&&!L.Count(PackB)&&L.Count(Supply(2,1,true))==1&&L.Count(Rifle(2))==1,
        TEXT("top up a 29 with one other round and leave its twin in the packet")))return;
    auto MixedPreview=FindStock(Rifle(2));
    if(!Test(MixedPreview.Cell==Empty.Cell&&!V->BeginDeskPack(MixedPreview,true,FindStock(Supply(2,1,true)),true)&&
        Unseat(MixedPreview.Kind,MixedPreview.State.Layers)==2&&CountOf(MixedPreview.Kind,MixedPreview.State.Layers,1)==29,
        TEXT("mixed 30 in original cell, no overfill, last loaded fires first")))return;
    for(int I=0;I<29;++I)if(Unseat(MixedPreview.Kind,MixedPreview.State.Layers)!=1)break;
    if(!Test(MixedPreview.Kind==RifleMag&&!MixedPreview.State.Layers&&V->BeginDeskStrip(FindStock(Rifle(2)),true)&&
        V->DeskPack.Goal==30&&V->SetDeskRounds(1)&&V->DeskPack.Mag.Kind==Rifle(1,29),
        TEXT("all 30 discharge in recorded order, preview removes only the top round")))return;
    Pic(TEXT("desk-strip"));Advance();return;
}
if(Stage==3)
{
    if(!Test((Render?(Hit(EKeys::Right,-128)&&V->DeskPack.Done==2&&Hit(EKeys::Left,-128)&&Hit(EKeys::Enter,-128)):
        V->ConfirmDeskPack())&&!V->DeskPack.Goal&&L.Count(PackB)==1&&L.Count(Rifle(1,29))==1&&
        !L.Count(Rifle(2))&&L.Revision==V->Expected+3,TEXT("use quantity buttons to return exactly one top round")))return;
    const auto Stock=L;
    FFogGrid Filled(DepotWidth,L.Capacity());
    if(!Test(Filled.Restore(L.Shelves),TEXT("load original physical tiles before full locker test")))return;
    L.Units(Supply(2,60,true))+=L.Capacity()-Filled.Used();L.Arrange();
    const auto Jam=FindStock(Rifle(1,29));
    const bool SafeReturn=!L.Waiting()&&V->BeginDeskStrip(Jam,true)&&!V->ConfirmDeskPack()&&
        V->Report.Contains(TEXT("空间不足"))&&L.Revision==Stock.Revision&&L.Shelves.Contains(Jam)&&!L.Count(PackA);
    L=Stock;
    if(!Test(SafeReturn,TEXT("no free space or compatible partial packet, keep the entire magazine")))return;
    S.bStarted=true;
    const bool Refused=!V->BeginDeskStrip(Jam,true)&&!V->ChangeAmmo(Jam,false,true)&&
        !V->BeginDeskPack(Jam,true,FindStock(PackB),true);
    S.bStarted=false;
    if(!Test(Refused&&L.Revision==Stock.Revision,TEXT("live raid blocks all instant ship operations")))return;
    if(!Test(V->BeginDeskStrip(Jam,true)&&FogKey(EKeys::Home)&&FogKey(EKeys::End)&&V->DeskPack.Done==29&&
        V->ConfirmDeskPack()&&!V->ConfirmDeskPack()&&L.Count(PackA)==1&&L.Count(PackB)==1&&L.Count(RifleMag)==1&&
        L.Count(RifleFull)==3&&L.Revision==V->Expected+4&&L.Placed(),
        TEXT("unload all restores the exact 29 and 2, original empty and three untouched magazines")))return;
    EndBench();return;
}
