// Only called inside the isolated Stores test profile, after the slot guard.
const int HeadPiece=Kind(Helmet,1),Stack=LooseRoundsFor(1,60,ECalibre::Light);
const int Cost=ShopCost(HeadPiece);
const int Price=Resale(HeadPiece,FFogSpec{})+Resale(Stack,FFogSpec{})+Fog::Goods(0).Value;
auto ShelfIndex=[&](int K){return L.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==K;});};
auto SelectStock=[&](int K){const int I=ShelfIndex(K);return I>=0&&Hit(EKeys::F8,I);};
auto& Basket=V->Cart;
switch(Stage)
{
    case 0:
    {
        auto Seed=L;
        Seed.Stock={3,2,1,1,1,1,1,1};Seed.Modules[0]=1;Seed.Recipe=104;
        if(!Test(Seed.Deposit(Stack)&&V->Commit(Seed)&&!L.Waiting()&&L.LastPart(0)&&!L.Count(HeadPiece),
            TEXT("fixture fits one full ammo stack, eight raw types and a reserved part")))return;
        V->Module=0;
        ViewPage(EFogPage::Market);PickRow(Helmet);
        V->Expected=L.Revision;
        break;
    }
    case 1:
        if(!Test(Hit(EKeys::Enter,-1),TEXT("purchase helmet from real buy button")))return;
        FogKey(EKeys::Enter);
        if(!Test(L.Revision==V->Expected+1&&L.Count(HeadPiece)==1&&L.Credits==1800-Cost&&V->Report.Contains(TEXT("入柜")),
            TEXT("a second immediate activation of the same product cannot double debit")))return;
        break;
    case 2:
        if(!Test(Hit(EKeys::C,-1)&&Basket.Open(),TEXT("open multiple selection at the locker")))return;
        break;
    case 3:
        if(!Test(SelectStock(Device)&&Basket.Items.IsEmpty()&&!V->Trade(Device,ShelfIndex(Device))&&L.Count(Device)==1&&
            L.Revision==V->Expected+1,TEXT("active module rejected by GUI and transaction")))return;
        Pic(TEXT("protected"));break;
    case 4:
        if(!Test(SelectStock(HeadPiece)&&SelectStock(Stack)&&SelectStock(0)&&SelectStock(Stack)&&Basket.Items.Num()==2&&
            SelectStock(Stack)&&Basket.Items.Num()==3&&Basket.Value()==Price&&Basket.NeedsParts(L)&&L.Count(Stack)==1,
            TEXT("toggle an exact piece, calculate full stack and warn about pinned recipe")))return;
        break;
    case 5: Pic(TEXT("mixed"));break;
    case 6:
        if(!Test(Hit(EKeys::Enter,-1)&&Page==EFogPage::SellConfirm&&L.Revision==V->Expected+1,
            TEXT("review does not remove inventory or credit the account")))return;
        break;
    case 7: Pic(TEXT("check"));break;
    case 8:
        if(!Test(Hit(EKeys::Escape,-1)&&Page==EFogPage::Market&&Basket.Items.Num()==3&&Basket.Value()==Price&&
            L.Credits==1800-Cost&&L.Count(Stack)==1,TEXT("cancel restores the same pieces and debit")))return;
        break;
    case 9:
    {
        // A piece becomes claimed after the order was opened. No earlier row may be sold.
        V->FitClaims.Add(Basket.Items.Last());
        FogKey(EKeys::Enter);FogKey(EKeys::Enter);
        const bool Preserved=Basket.Items.Num()==3&&L.Count(HeadPiece)==1&&L.Count(Stack)==1&&L.Count(0)==3&&
            L.Revision==V->Expected+1&&L.Credits==1800-Cost&&Page==EFogPage::Market&&!V->Report.IsEmpty();
        V->FitClaims.Reset();
        if(!Test(Preserved,TEXT("protected final row rolls back earlier rows, preserves basket and current balance")))return;
        break;
    }
    case 10: FogKey(EKeys::Enter);break;
    case 11:
        if(!Test(Page==EFogPage::SellConfirm&&Hit(EKeys::Enter,-1),TEXT("click exact mixed order checkout action")))return;
        FogKey(EKeys::Enter);
        if(!Test(Page==EFogPage::Market&&!Basket.Open()&&!L.Count(HeadPiece)&&!L.Count(Stack)&&L.Count(0)==2&&L.Count(Device)==1&&
            L.Revision==V->Expected+2&&L.Credits==1800-Cost+Price&&V->Report.Contains(TEXT("已回收")),
            TEXT("one mixed credit, full 60 round stack removed, second Enter ignored")))return;
        break;
    case 12: Pic(TEXT("paid"));break;
    case 13:
    {
        FogKey(EKeys::C);
        if(!Test(SelectStock(0)&&Basket.Items.Num()==1,TEXT("next order starts with a clean selection")))return;
        FogKey(EKeys::Enter);
        auto Other=L;Other.Credits++;
        if(!Test(V->Commit(Other),TEXT("competing revision before checkout")))return;
        FogKey(EKeys::Enter);
        if(!Test(L.Count(0)==2&&!Basket.Open()&&L.Credits==1801-Cost+Price&&V->Report.Contains(TEXT("已变")),
            TEXT("stale selection cannot touch another revision")))return;
        V->Expected=L.Credits+L.Value();FogKey(EKeys::Y);break;
    }
    case 14:
        if(!Test(Page==EFogPage::SellConfirm&&L.Quantity()==10&&L.Count(Device)==1,
            TEXT("all raw review contains ten units, excluding modules and equipment")))return;
        Pic(TEXT("all-raw"));break;
    case 15:
        FogKey(EKeys::Enter);FogKey(EKeys::Enter);
        if(!Test(!L.Quantity()&&L.Count(Device)==1&&L.Credits==V->Expected&&V->Report.Contains(TEXT("已回收原料")),
            TEXT("bulk action counts raw materials exactly once and protects module")))return;
        break;
    case 16:
    {
        auto Tight=L;
        int Free=Tight.Capacity();
        for(const auto& Item:Tight.Shelves)Free-=Area(Item.Kind);
        Tight.Stock[0]+=Free;
        if(!Test(Area(0)==1&&V->Commit(Tight)&&!L.Waiting()&&L.Shelves.Num()>=Free,TEXT("fill every remaining locker cell")))return;
        PickRow(Helmet);
        const int Before=L.Revision;
        FogKey(EKeys::Enter);
        if(!Test(Choice==Helmet&&L.Revision==Before&&L.Credits==V->Expected&&!L.Count(HeadPiece)&&V->Report.Contains(TEXT("满")),
            TEXT("full locker keeps selected offer, credits and physical inventory")))return;
        break;
    }
    case 17: Pic(TEXT("full"));break;
    default: EndBench();return;
}
Advance();
