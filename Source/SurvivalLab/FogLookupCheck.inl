// Entered only by the isolated fabrication route after its slot assertion.
if(Stage==0&&!Check(WorkHUD&&Render,TEXT("source drill-down requires a rendered HUD")))return;
auto& Path=WorkHUD->SourcePath;
const auto At=[&](int Item,int Order,int Depth)
{
    return Path.Num()==Depth&&Path.Last().Item==Item&&Path.Last().Order==Order;
};
switch(Stage)
{
    case 0:
    {
        auto Seed=L;Seed.Stock[0]=1;Seed.Stock[1]=1;
        if(!Check(V->Commit(Seed),TEXT("seed one spool and one stamp")))return;
        OpenOrder(104);
        V->Expected=L.Revision;
        break;
    }
    case 1:
        if(!Check(Choice==0&&WorkOrders()[Choice]==104&&WorkPending<0&&Input(EKeys::F2)&&At(Bag2,104,1),
            TEXT("query a craft order directly from its visible control")))return;
        break;
    case 2:
        if(!Check(Input(EKeys::Z)&&L.Recipe==104&&L.Needed(0)==3&&L.Needed(1)==1&&
            L.Revision==V->Expected+1,TEXT("pin the finished pack with three net spools")))return;
        break;
    case 3: Pic(TEXT("plan"));break;
    case 4:
        if(!Check(Input(EKeys::One)&&At(Cloth,100,2),TEXT("open the cloth production step")))return;
        break;
    case 5: Pic(TEXT("cloth"));break;
    case 6:
        if(!Check(Input(EKeys::One)&&At(0,INDEX_NONE,3)&&Path.Last().Map==0,TEXT("raw spool opens first map")))return;
        break;
    case 7: Pic(TEXT("ridge"));break;
    case 8:
        if(!Check(Input(EKeys::Right)&&Path.Last().Map==1&&Input(EKeys::Down)&&Path.Last().FirstUse==1,
            TEXT("second map and alternate uses can be browsed without deployment")))return;
        break;
    case 9: Pic(TEXT("basin"));break;
    case 10:
        if(!Check(Input(EKeys::F11,101)&&At(Clasps,101,4),TEXT("raw material links to another output")))return;
        break;
    case 11:
        if(!Check(Input(EKeys::One)&&At(0,INDEX_NONE,3)&&Path.Last().FirstUse==1&&Path.Last().Map==1,
            TEXT("cyclic reference restores old marker and page instead of growing history")))return;
        break;
    case 12:
        FogKey(EKeys::BackSpace);
        if(!Check(At(Cloth,100,2),TEXT("back to component")))return;
        Advance(41);return;
    case 41:
        if(!Check(Input(EKeys::F11,104)&&At(Bag2,104,1),
            TEXT("back to component then follow it to the same finished pack")))return;
        Advance(13);return;
    case 13:
        if(!Check(Input(EKeys::F11,Bag2+1)&&At(Bag2+1,Bag2+1,2),
            TEXT("an upgrade can be reached without crafting or spending")))return;
        break;
    case 14: Pic(TEXT("upgrade"));break;
    case 15:
    {
        FogKey(EKeys::Escape);FogKey(EKeys::Escape);
        if(!Check(Path.IsEmpty()&&WorkHUD->IndexItem<0&&Page==EFogPage::Fabricate&&WorkOrders()[Choice]==104&&
            WorkPending<0&&L.Revision==V->Expected+1&&L.Credits==1800,TEXT("return to original order without losing choice")))return;
        auto Restocked=L;
        if(!Check(Restocked.Deposit(Cloth)&&V->Commit(Restocked)&&L.Needed(0)==1&&L.Needed(1)==1&&
            ShortGoal(L).Contains(Label(Clasps)),TEXT("one finished part removes its upstream shortage immediately")))return;
        WorkMaterial=0;WorkMore=3;
        FogKey(EKeys::F2);
        if(!Check(At(0,INDEX_NONE,2),TEXT("explicitly selected raw row takes priority on reopen")))return;
        break;
    }
    case 16: Pic(TEXT("restocked"));break;
    case 17:
        FogKey(EKeys::F2);
        if(!Check(WorkHUD->IndexItem<0&&WorkMaterial==0&&WorkMore==3&&WorkOrders()[Choice]==104&&L.Recipe==104,
            TEXT("closing all preserves recipe, usage page and material")))return;
        ViewPage(EFogPage::Warehouse);
        if(!Check(Stashed(0),TEXT("select the real spool in stock")))return;
        FogKey(EKeys::F2);
        if(!Check(WorkHUD->IndexItem==0&&Path.IsEmpty(),TEXT("open the matching index page from inventory")))return;
        break;
    case 18: Pic(TEXT("index"));break;
    case 19:
        if(!Check(Input(EKeys::G)&&At(0,INDEX_NONE,1),TEXT("follow source action in index")))return;
        break;
    case 20:
    {
        const int OldSlot=Choice,Offset=ShelfTop;
        if(!Check(Input(EKeys::Escape)&&Path.IsEmpty()&&WorkHUD->IndexItem==0,TEXT("return to the same index item")))return;
        FogKey(EKeys::Escape);
        if(!Check(WorkHUD->IndexItem<0&&Page==EFogPage::Warehouse&&Choice==OldSlot&&ShelfTop==Offset,
            TEXT("warehouse slot and vertical scroll survive index round trip")))return;
        if(!Check(WorkHUD->OpenIndex(this,6),TEXT("inspect special supply")))return;
        FogKey(EKeys::G);
        if(!Check(At(6,INDEX_NONE,1)&&Path.Last().Map==Fog::Lab,TEXT("rare supply locates records case")))return;
        break;
    }
    case 21: Pic(TEXT("lab"));break;
    case 22:
        FogKey(EKeys::F2);
        if(!Check(WorkHUD->OpenIndex(this,5),TEXT("inspect regional resource")))return;
        FogKey(EKeys::G);FogKey(EKeys::Left);
        if(!Check(At(5,INDEX_NONE,1)&&Path.Last().Map==Fog::Campus,TEXT("cycle to campus material landmark")))return;
        break;
    case 23: Pic(TEXT("campus"));break;
    case 24:
        FogKey(EKeys::F2);
        if(!Check(WorkHUD->OpenIndex(this,Kind(Primary,1)),TEXT("inspect an item with no craft job")))return;
        FogKey(EKeys::G);FogKey(EKeys::Z);FogKey(EKeys::Enter);
        if(!Check(At(Kind(Primary,1),INDEX_NONE,1)&&L.Recipe==104&&L.Revision==V->Expected+2&&L.Credits==1800,
            TEXT("no missing recipe redirects, phantom pin or payment")))return;
        break;
    case 25: Pic(TEXT("plain"));break;
    case 26:
        FogKey(EKeys::F2);OpenOrder(104);FogKey(EKeys::F2);FogKey(EKeys::Z);
        if(!Check(L.Recipe==INDEX_NONE&&L.Needed(0)==0&&L.Credits==1800,TEXT("unpin without an accidental manufacture")))return;
        break;
    default:EndBench();return;
}
Advance();return;
