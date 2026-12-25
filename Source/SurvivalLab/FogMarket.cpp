#include "FogMarkers.h"
#include "FogService.h"
#include "RidgeController.h"
#include "FogCareer.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"

void ARidgeController::SelectOffer(int32 Row)
{
    auto* V=Voyage();
    if(Page!=EFogPage::Market||!V||V->Suspended())return;
    const auto& L=V->Ledger;
    if(V->Cart.Open()){V->Cart.Toggle(*V,Row);return;}
    bSelling=true;
    OfferRevision=L.Revision;
    OfferRow=INDEX_NONE;
    if((L.Shelves.IsValidIndex(Row)&&V->LockerItems().Contains(L.Shelves[Row]))||
        (Row==L.Shelves.Num()&&L.Waiting()))OfferRow=Row;
    V->Report.Reset();
}

bool ARidgeController::MerchantKey(FKey K)
{
    auto* V=Voyage();
    if(Page!=EFogPage::Market||!V||V->Suspended())return false;
    const auto& L=V->Ledger;
    if(V->Cart.Open()||K==EKeys::C)
    {
        auto& Batch=V->Cart;
        if(K==EKeys::C||K==EKeys::Escape)
        {
            if(Batch.Open())Batch.Clear();
            else Batch.Revision=L.Revision;
            OfferRevision=L.Revision;OfferRow=INDEX_NONE;bSelling=true;
            V->Report.Reset();
            return true;
        }
        if(K==EKeys::Enter)
        {
            if(Batch.Revision!=L.Revision)V->Report=TEXT("库存已变，退出多选后重选");
            else if(Batch.Items.IsEmpty())V->Report=TEXT("请先选择待售物品");
            else
            {
                ViewPage(EFogPage::SellConfirm);
                SaleItem=SaleRow=INDEX_NONE;SaleRevision=L.Revision;bConsigning=false;
            }
            return true;
        }
        if(K==EKeys::Y||K==EKeys::F4||K==EKeys::H||K==EKeys::V||K==EKeys::X)
        {V->Report=TEXT("按 C 退出多选后再操作");return true;}
        if(K==EKeys::SpaceBar)
        {Batch.Toggle(*V,OfferRow);return true;}
    }
    if(K==EKeys::Y)
    {
        if(!L.Quantity()){V->Report=TEXT("没有可回收的原料。");return true;}
        ViewPage(EFogPage::SellConfirm);
        SaleRevision=L.Revision;
        bConsigning=false;
        return true;
    }
    if(K==EKeys::F4)
    {
        if(V->Deliver()){OfferRevision=L.Revision;OfferRow=INDEX_NONE;}
        return true;
    }
    if(!bSelling)return false;
    if(K==EKeys::Up||K==EKeys::Down||K==EKeys::MouseScrollUp||K==EKeys::MouseScrollDown)
    {
        const bool Up=K==EKeys::Up||K==EKeys::MouseScrollUp;
        const auto Items=V->LockerItems();
        const int End=Items.Num()+int(L.Waiting()>0);
        if(End)
        {
            const int Row=L.Shelves.IsValidIndex(OfferRow)?Items.IndexOfByKey(L.Shelves[OfferRow]):
                OfferRow==L.Shelves.Num()?Items.Num():Up?0:End-1;
            const int I=(Row+End+(Up?-1:1))%End;
            const int To=Items.IsValidIndex(I)?L.Shelves.IndexOfByKey(Items[I]):L.Shelves.Num();
            if(V->Cart.Open())OfferRow=To;
            else SelectOffer(To);
        }
        return true;
    }
    if(K==EKeys::V||K==EKeys::X)return true;
    if(K!=EKeys::Enter&&K!=EKeys::H)return false;
    if(OfferRevision!=L.Revision)
    {SelectOffer(INDEX_NONE);V->Report=TEXT("库存已变，请重新选择。");return true;}
    const int Index=L.Shelves.IsValidIndex(OfferRow)?OfferRow:INDEX_NONE;
    const int Id=Index>=0&&V->LockerItems().Contains(L.Shelves[Index])?L.Shelves[Index].Kind:
        OfferRow==L.Shelves.Num()?L.OverflowKind():INDEX_NONE;
    if(Id<0){if(V->Report.IsEmpty())V->Report=TEXT("请先选择待售物品");return true;}
    const bool List=K==EKeys::H;
    if(L.LastPart(Id))
    {
        ViewPage(EFogPage::SellConfirm);
        SaleItem=Id;SaleRow=Index;SaleRevision=L.Revision;bConsigning=List;
        return true;
    }
    if(V->Trade(Id,Index,List))
    {
        OfferRow=INDEX_NONE;OfferRevision=L.Revision;
        SyncFitting();
        if(Runner())Runner()->ItemCue(Id,true);
    }
    return true;
}

void ARidgeHUD::Market(ARidgeController* PC)
{
    using namespace FogStyle;
    using namespace FogStore;
    const auto* V=PC->Voyage();
    const auto& L=V->Ledger;
    const bool Selling=PC->bSelling;
    const bool Medicine=IsCare(CounterProduct(PC->Choice));
    const float X=Width*.5f-648,Y=(Height-768)*.5f;
    constexpr int ItemsAcross=4, BandRows=5, Bay=DepotWidth/ItemsAcross;
    static_assert(DepotWidth%ItemsAcross==0);
    constexpr float Span=ShelfSpan;
    const float Mid=X+391,Right=X+936;
    constexpr float Center=514;
    MarketStamp=L.Revision;
    Panel(0,0,Width,Height,Opacity(FogBlack,.93f));
    Wash(0,0,Width,Height,Opacity(SteelPlate,.22f),Ghost,true);
    NavBar(PC,X,0,1296);
    Panel(Mid-16,Y+92,1,648,Rule);
    Panel(Right-16,Y+92,1,648,Rule);
    Glyph(Icon::Freight,X,Y+96,24,Brass);
    Type(Medicine?TEXT("医疗 · 买入"):TEXT("商人 · 买入"),X+34,Y+108,170,23,Ivory,Heavy);
    Box(X+221,Y+91,139,35,Medicine?TEXT("J    装备"):TEXT("J    医疗补给"),EKeys::J,Medicine);

    // The merchant and the player's stock are separate hit lists. Neither is a drag board.
    // Fit the two rifle rows without changing item footprints or shrinking text.
    const int GearIds[]={Kind(Primary,1),Kind(Primary,2),Kind(Primary,3),RifleFull,
        GaleL,GaleH,BattleMag(0),LooseRoundsFor(0,12,ECalibre::Heavy),
        Kind(Pack,1),Kind(Vest,1),Kind(Rig,1),Kind(Safe,1),
        Kind(Helmet,1),Kind(Headset,1),Kind(Mask,1),FogStore::Box};
    const int Count=Medicine?UE_ARRAY_COUNT(CounterGoods):UE_ARRAY_COUNT(GearIds),Bands=Count/ItemsAcross;
    static_assert(UE_ARRAY_COUNT(GearIds)%ItemsAcross==0&&UE_ARRAY_COUNT(CounterGoods)%ItemsAcross==0);
    const auto Rows=[Medicine](int Band){return Medicine||Band==2?3:2;};
    const auto ShelfBandY=[Medicine](int Band){return Medicine?Band*BandRows*ShelfCell:Band*80.f+(Band>2?ShelfCell:0.f);};
    FFogGrid GoodsGrid(DepotWidth,DepotWidth*BandRows*Bands);
    for(int I=0;I<Count;++I)
    {
        const int K=Medicine?CounterGoods[I]:GearIds[I];
        const auto D=Shape(K);
        const int ColumnStart=I%ItemsAcross*Bay+(Bay-D.X)/2;
        const int RowStart=I/ItemsAcross*BandRows+(Rows(I/ItemsAcross)-D.Y)/2;
        verify(GoodsGrid.Place(FFogTile(K,RowStart*DepotWidth+ColumnStart)));
    }
    FFogGrid Stock(DepotWidth,L.Capacity());
    if(!ensure(Stock.Restore(V->LockerItems())))return;
    const bool ChooseSale=Selling&&PC->OfferRevision==L.Revision;
    const bool Overflow=ChooseSale&&PC->OfferRow==L.Shelves.Num()&&L.Waiting();
    const int Shelf=ChooseSale&&L.Shelves.IsValidIndex(PC->OfferRow)?
        Stock.Tiles.IndexOfByKey(L.Shelves[PC->OfferRow]):INDEX_NONE;
    const int Row=PC->Choice;
    const int ProductId=Medicine?CounterProduct(Row):EquipmentOffer(Row,PC->CompareTier);
    const int Catalog=Selling?INDEX_NONE:GoodsGrid.Tiles.IndexOfByPredicate([&](const auto& T){return T.Kind==ProductId;});
    const FFogTile* Piece=Selling?(Stock.Tiles.IsValidIndex(Shelf)?&Stock.Tiles[Shelf]:nullptr):
        GoodsGrid.Tiles.IsValidIndex(Catalog)?&GoodsGrid.Tiles[Catalog]:nullptr;
    const int Id=Piece?Piece->Kind:Overflow?L.OverflowKind():INDEX_NONE;
    auto Show=[&](const FFogGrid& G,float A,bool Personal,int Focus)
    {
        const float OriginY=Y+140;
        constexpr float Cell=ShelfCell;
        if(Personal)DrawShelf(PC,G,A,OriginY,Focus,false);
        else for(int Band=0;Band<Bands;++Band)
        {
            const int First=Band*BandRows;
            DrawGrid(PC,G,A,OriginY+ShelfBandY(Band),Cell,Focus,Brass,false,INDEX_NONE,First,Rows(Band));
        }
        const float Bottom=OriginY+(Personal?ShelfPage:G.Capacity/G.Width)*Cell;
        for(int I=0;I<G.Tiles.Num();++I)
        {
            const auto& T=G.Tiles[I];
            const auto D=Shape(T.Kind,T.bTurned);
            const int Band=T.Cell/G.Width/BandRows;
            const float Base=Personal?OriginY-PC->ShelfTop*Cell:OriginY+ShelfBandY(Band)-Cell*Band*BandRows;
            const float U=A+Cell*(T.Cell%G.Width),Y0=Base+Cell*(T.Cell/G.Width);
            const float B=FMath::Max(Y0,OriginY),W=Cell*D.X,H=FMath::Min(Y0+Cell*D.Y,Bottom)-B;
            if(H<=0)continue;
            const float TagX=A+Cell*Bay*((T.Cell%G.Width)/Bay);
            const float Tag=OriginY+ShelfBandY(Band)+Rows(Band)*Cell+9;
            const bool Hot=Over(U,B,W,H)||(!Personal&&Over(TagX+2,Tag-9,Bay*Cell-4,34));
            if(Hot)DrawTile(T,G.Width,A,Base,Cell,I==Focus,true,false,OriginY,Bottom);
            if(Personal&&V->Cart.Open())
            {
                const int Order=V->Cart.Items.IndexOfByKey(T);
                if(Order>=0)
                {
                    Panel(U+1,B+1,W-2,H-2,Opacity(Moss,.18f));
                    Panel(U+1,B+1,W-2,2,Moss);
                    Panel(U+2,B+2,19,19,Moss);
                    Type(LexToString(Order+1),U+2,B+11,19,15,Carbon,Dial,.5f);
                }
            }
            const bool Gun=IsGear(T.Kind)&&SlotOf(T.Kind)==Primary;
            const FKey Button=Personal?EKeys::F8:Gun?EKeys::F10:EKeys::F9;
            const int Pick=Personal?L.Shelves.IndexOfByKey(T):Gun?GradeOf(T.Kind):Medicine?CounterRow(T.Kind):
                IsGear(T.Kind)?SlotOf(T.Kind):Slots+(Calibre(T.Kind)==ECalibre::Heavy?2:0)+int(IsBox(T.Kind));
            Buttons.Add({{U,B},{W,H},Button,Pick});
            if(!Personal)
            {
                const float Lit=Highlight(TagX,Tag,Hot);
                const bool Current=I==Focus;
                if(Current||Lit>.01f)
                {
                    Wash(TagX+1,Tag-9,Bay*Cell-2,34,Current?Opacity(SelectedInk,.88f):Opacity(TabFill,Lit),Opacity(Carbon,.22f),true);
                    Panel(TagX+1,Tag+24,Bay*Cell-2,2,Current?Brass:Opacity(Steel,Lit));
                }
                const auto Name=IsMag(T.Kind)||IsBox(T.Kind)?FString(ShortGauge(T.Kind))+(IsMag(T.Kind)?TEXT(" 弹匣"):TEXT(" 散装弹")):FogStore::Label(T.Kind);
                const int Ask=ShopCost(T.Kind);
                Type(Name,TagX+2,Tag,Bay*Cell-4,14,I==Focus||Hot?Warm:Ivory,Heavy,.5f);
                Type(Ask?Credit(Ask):FString(TEXT("行动带出")),TagX+2,Tag+16,Bay*Cell-4,14,Ask?Paper:Ash,Ask?Dial:Body,.5f);
                // Captions are a separate target. Even a single cell is easy to select at 720p.
                Buttons.Add({{TagX+2,Tag-9},{Bay*Cell-4,34},Button,Pick});
            }
        }
    };
    Show(GoodsGrid,X,false,Catalog);
    Glyph(Icon::Crate,Right,Y+96,24,Steel);
    Type(TEXT("库存 · 卖出"),Right+34,Y+108,106,19,Ivory,Heavy);
    if(L.Waiting())
    {
        Box(Right+143,Y+91,111,35,FString::Printf(TEXT("待入库 %d"),L.Waiting()),EKeys::F8,Overflow);
        Buttons.Last().Index=L.Shelves.Num();
    }
    Type(FString::Printf(TEXT("%d / %d 格"),Stock.Used(),Stock.Capacity),Right+254,Y+109,106,16,Ash,Body,1);
    Show(Stock,Right,true,Shelf);
    Box(Right,Y+701,174,38,TEXT("Y   回收全部原料"),EKeys::Y);
    Box(Right+182,Y+701,178,38,V->Cart.Open()?TEXT("C   退出多选"):TEXT("C   多选回收"),EKeys::C,V->Cart.Open());
    const float OrderY=Y+484;
    Panel(X,OrderY,Span,1,Rule);
    const int Ask=Fog::Requested(L);
    const bool Delivered=L.Delivery==L.Returns;
    const int Missing=FMath::Max(0,2-L.Stock[Ask]);
    Type(TEXT("本期收购"),X,OrderY+26,180,18,Paper,Heavy);
    Type((Delivered?FString(TEXT("已收 ")):FString())+Credit(Fog::Offer(L)),X+168,OrderY+26,192,22,Delivered?Moss:Warm,Heavy,1);
    Model(FogStore::Model(Ask),X,OrderY+46,48);
    Type(FString::Printf(TEXT("%s ×2"),Fog::Goods(Ask).Title),X+54,OrderY+69,172,16,Ivory);
    if(Delivered)Type(TEXT("本期已交付"),X+228,OrderY+69,132,16,Moss,Heavy,.5f);
    else if(Missing)Type(FString::Printf(TEXT("还差 %d 件"),Missing),X+228,OrderY+69,132,16,Warm,Heavy,.5f);
    else Box(X+228,OrderY+50,132,37,TEXT("F4   交付"),EKeys::F4,true);
    Panel(X,OrderY+110,Span,1,Rule);
    int Pending=0;
    for(const auto& T:L.Listings)Pending+=ConsignValue(T.Kind,T.State);
    Type(Pending?TEXT("寄售 · 正式行动后到账"):TEXT("寄售"),X,OrderY+135,200,17,Paper,Heavy);
    const FString EmptyBoard=Selling?FString::Printf(TEXT("可用 %d 格"),FFogLedger::ListingLimit-L.Listings.Num()):
        FString(TEXT("下场正式行动结束后到账"));
    Type(Pending?Credit(Pending):EmptyBoard,X+(Pending?202:112),OrderY+135,Pending?158:248,17,Pending?Warm:Ash,Body,1);
    for(int I=0;I<FFogLedger::ListingLimit;++I)
    {
        const float A=X+I*122,T=OrderY+157;
        Panel(A,T,116,98,Shade);
        if(!L.Listings.IsValidIndex(I)){Type(TEXT("空位"),A,T+49,116,15,Ash,Body,.5f);continue;}
        const auto& Offer=L.Listings[I];
        TileModel(FogService::CurrentModel(Offer.Kind,Offer.State),A+5,T+5,106,39,false,false,Offer.State.Seated);
        Type(Credit(ConsignValue(Offer.Kind,Offer.State)),A,T+55,116,16,Warm,Dial,.5f);
        Box(A,T+69,116,29,TEXT("撤回"),EKeys::F11);
        Buttons.Last().Index=I;
    }
    Type(V->Cart.Open()?TEXT("多选回收"):Id<0?TEXT("交易明细"):Selling?TEXT("卖出   × 1"):TEXT("买入   × 1 入柜"),Mid,Y+108,202,23,Ivory,Heavy);
    Box(Mid+221,Y+91,133,35,TEXT("K   穿戴升级"),EKeys::K);
    Box(Mid+362,Y+91,152,35,TEXT("L   枪匠与弹药"),EKeys::L);
    const float U=Mid+16,F=Y+140;
    LedgerLeaf(Mid,F,Center,512,Shade,Selling?Steel:Brass,.17f);
    Panel(Mid,F,Center,2,Selling?Steel:Brass);
    if(V->Cart.Open())V->Cart.Draw(*this,L,U,F);
    else if(Id>=0)
    {
        const auto Spec=Piece?Piece->State:L.OverflowPiece(Id);
        const auto Dim=Shape(Id,Piece&&Piece->bTurned);
        const int Price=Selling?Resale(Id,Spec):ShopCost(Id);
        Type(FogStore::Label(Id),U,F+33,320,24,Ivory,Heavy);
        FString OwnedText;
        if(IsBox(Id))
        {
            int Total=0;
            for(int N=1;N<=LooseMax;++N)Total+=N*L.Count(PacketLike(Id,N));
            OwnedText=FString::Printf(TEXT("同种散装  %d 发"),Total);
        }
        else if(IsMag(Id))OwnedText=FString::Printf(TEXT("同款  %d 匣"),L.Count(Id));
        else OwnedText=FString::Printf(TEXT("拥有  %d"),L.Count(Id));
        Type(OwnedText,U+322,F+33,160,17,Ash,Body,1);
        Panel(U,F+60,482,1,Rule);
        const int Art=FogService::CurrentModel(Id,Spec);
        const bool LongGun=IsGear(Id)&&SlotOf(Id)==Primary;
        if(LongGun||IsBox(Id))BenchCloth(U,F+62,482,192);
        else Vignette(U+241,F+159,238,97,Opacity(Medicine?Moss:Steel,.11f));
        if(LongGun)
        {
            // The purchased and listed models share a real-scale lens with
            // the armourer. Do not put a planned magazine into an empty well.
            DeskModel(Art,Spec,Spec.Seated,U+73,F+68,336,180);
            if(Over(U+73,F+68,336,180))Glyph(Icon::Mouse,U+449,F+72,22,Ash);
        }
        else if(IsMag(Id))
        {
            Model(Art,U+7,F+64,142);
            Type(TEXT("弹序"),U+161,F+97,90,18,Paper,Heavy);
            Type(FString::Printf(TEXT("%d/%d 发"),Rounds(Id),ClipSize(Id)),U+343,F+97,120,22,Ivory,Body,1);
            AmmoTrack(Id,Spec,U+161,F+124,302,65);
        }
        else if(IsBox(Id))
        {
            InspectRound(Family(Id),U+69,F+69,344,172);
            Glyph(Icon::Mouse,U+12,F+76,17,Paper);
            Type(TEXT("拖动旋转"),U+35,F+84,105,15,bRoundGrab?Warm:Paper);
        }
        else Model(Art,U+147,F+68,188);
        Type(FString::Printf(TEXT("%d × %d 格"),Dim.X,Dim.Y),U+9,F+235,108,16,Paper);
        Type(FString::Printf(TEXT("%.2f kg"),Mass(Id)+Spec.MassDelta()),U+346,F+235,127,16,Paper,Body,1);
        FString Info=Status(Id,Spec);
        if(Info.IsEmpty()&&IsGear(Id))Info=Effect(SlotOf(Id),GradeOf(Id));
        if(Info.IsEmpty())Info=FogWorks::Uses(Id);
        if(LongGun&&!Selling)
        {
            const auto Specs=Balance(GradeOf(Id),Spec);
            const auto& Active=V->Selected;
            const auto Comparison=Balance(Active.Rank[Primary],Active.Details[Primary]);
            const bool Compare=Active.Rank[Primary]>0;
            auto Stat=[&](int I,const TCHAR* Title,int Value,int Base)
            {
                const float Col=U+124.f*I;
                const int Delta=Compare?Value-Base:0;
                if(I)Panel(Col-8,F+263,1,31,Rule);
                Type(Title,Col,F+273,48,15,Ash);
                Type(LexToString(Value),Col+45,F+273,40,18,Ivory,Dial);
                if(Delta)Type(FString::Printf(TEXT("%+d"),Delta),Col+76,F+273,34,14,Delta>0?Moss:Alert,Dial,1);
                Meter(Col,F+289,108,3,Value/150.f,Delta<0?Alert:Delta>0?Moss:Steel);
                if(Compare)Panel(Col+108*FMath::Clamp(Base/150.f,0.f,1.f)-1,F+287,2,7,Ivory);
            };
            Stat(0,TEXT("射速"),Specs.Pace,Comparison.Pace);
            Stat(1,TEXT("控制"),Specs.Control,Comparison.Control);
            Stat(2,TEXT("举起"),Specs.Focus,Comparison.Focus);
            Stat(3,TEXT("威力"),Specs.Power,Comparison.Power);
            Type(Compare?TEXT("对比主武器    /    ")+Variant(Primary,Active.Rank[Primary]):TEXT("武器性能"),
                U+4,F+392,275,16,Ash);
            Type(FString::Printf(TEXT("%d RPM    /    %.2f MOA"),Specs.RPM(),Specs.MOA),U+282,F+392,196,16,Paper,Body,1);
        }
        else if(IsMag(Id)&&Rounds(Id))
        {
            RoundDetail(Family(Id),U+144,F+254,78,40);
            Type(FString(TEXT("下一发    "))+Series(Family(Id)).Name,U+239,F+277,184,17,Paper,Heavy);
        }
        else Type(Info,U,F+278,482,17,Paper,Heavy,.5f);
        Panel(U,F+301,482,1,Rule);
        if(Selling)
        {
            const bool Using=Id>=Device&&Id<Gear&&V->Module==Id-Device&&L.Count(Id)<=1;
            const bool Can=!Using&&Price>0&&Spec.Seated<0&&!Spec.HasFittings()&&!Spec.Sight&&!Spec.Loaded();
            const FString Hint=Using?TEXT("最后一件正在使用，请在预设卸下"):Spec.Seated>=0?TEXT("请先卸下弹匣"):Spec.Loaded()?TEXT("请先取下插板"):Spec.HasFittings()||Spec.Sight?
                TEXT("请先由枪匠取下瞄具和改件"):!Price?TEXT("此物品暂不收购"):
                L.LastPart(Id)?TEXT("固定配方需要此物品，卖出前需确认"):TEXT("");
            if(!Hint.IsEmpty())Type(Hint,U,F+333,482,16,Warm);
            const bool FullBoard=L.Listings.Num()>=FFogLedger::ListingLimit;
            Type(TEXT("立即到账 · 无法撤销"),U,F+387,233,16,Ash,Heavy);
            Type(TEXT("下场正式行动结束后到账"),U+248,F+387,234,16,Ash,Heavy);
            Box(U,F+419,234,40,Can?FString(TEXT("Enter   回收  +"))+Credit(Price):FString(TEXT("暂不可回收")),EKeys::Enter,Can);
            Box(U+248,F+419,234,40,FullBoard?FString(TEXT("寄售位已满")):!Can?FString(TEXT("暂不可寄售")):
                FString(TEXT("H   寄售  +"))+Credit(ConsignValue(Id,Spec)),EKeys::H,Can&&!FullBoard);
            if(Can)Type(TEXT("回收后余额  ")+Credit(L.Credits+Price),U,F+483,234,16,Moss);
            if(Can&&!FullBoard)Type(TEXT("可撤回 · 余额  ")+Credit(L.Credits),U+248,F+483,234,16,Moss);
        }
        else
        {
            if(Medicine)MedicineStock(PC,U,F);
            else if(Row==Primary)
            {
                const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
                for(int I=0;I<Levels(Primary);++I)
                    Box(U+97*I,F+321,92,39,LexToString(I+1)+TEXT(" ")+FogStore::Label(Kind(Primary,I+1)).Left(2)+(I==3?TEXT("轻"):I==4?TEXT("重"):TEXT("")),Keys[I],GradeOf(Id)==I+1);
                Type(GaugeName(Calibre(Id)),U+179,F+235,124,16,Paper,Heavy,.5f);
            }
            else if(IsMag(Id)||IsBox(Id)||Row==Safe)
                Type(IsMag(Id)?(Rounds(Id)?TEXT("右键可卸出子弹"):TEXT("拖入散装弹即可装填")):IsBox(Id)?TEXT("可装入同口径弹匣"):
                    TEXT("撤离失败仍保留"),U,F+340,482,16,Moss);
            if(Price>0)
            {
                const bool Enough=L.Credits>=Price;
                const auto Amount=Credit(FMath::Abs(L.Credits-Price));
                const FString Projection=L.Count(Id)>0?TEXT("再买一件后余额"):TEXT("购后余额");
                if(Medicine)Type((Enough?Projection:TEXT("还缺"))+TEXT("  ")+Amount,U+222,F+425,260,15,Enough?Paper:Alert,Body,.5f);
                else
                {
                    Type(Enough?Projection:TEXT("余额不足 · 还缺"),U,F+446,206,15,Enough?Ash:Alert);
                    Type(Amount,U,F+471,206,20,Enough?Paper:Alert,Dial);
                }
            }
            if(Price)ActionButton(U+222,F+441,260,40,TEXT("Enter   购买    ")+Credit(Price),EKeys::Enter);
            else Type(TEXT("需在行动中带出"),U+211,F+463,271,17,Warm,Body,.5f);
        }
    }
    else
    {
        Glyph(Icon::Wallet,Mid+231,F+102,52,Pending?Brass:Steel);
        Type(Pending?TEXT("寄售待收"):TEXT("可用余额"),U,F+202,482,19,Paper,Heavy,.5f);
        Type(Credit(Pending?Pending:L.Credits),U,F+250,482,37,Pending?Warm:Ivory,Dial,.5f);
        if(Pending)
        {
            Type(TEXT("下场正式行动结束后到账"),U,F+297,482,17,Paper,Body,.5f);
            Panel(U+68,F+334,346,1,Rule);
            Type(TEXT("可用余额   ")+Credit(L.Credits),U,F+374,482,19,Moss,Heavy,.5f);
        }
    }
    if(!V->Report.IsEmpty())Type(V->Report,Mid,Y+680,Center,16,Warm,Body,.5f);
    Box(Mid,Y+701,151,38,TEXT("N    制造"),EKeys::N);
    Box(Mid+160,Y+701,173,38,TEXT("Tab    储物柜"),EKeys::Tab);
    Box(Mid+342,Y+701,172,38,V->Cart.Open()?TEXT("Esc  退出多选"):TEXT("Esc    返回"),EKeys::Escape);
}
