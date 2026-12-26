// Isolated ExactBench loadout. Use the same widget hits and mouse bindings as play.
    if(IndexTest&&PC.Stage>=700)
    {
        const auto& Menu=H.ItemMenu;
        const int Items[]={Gun,Dot,Hard,FogStore::Echo,CareBrace,HeavyPacket+8,HeavyEmpty+6};
        const int Designs[]={Gun,Dot,Hard,FogStore::Echo,CareBrace,HeavyPacket,HeavyEmpty};
        const int Sections[]={Gear,Lenses,Plates,FogStore::Echo,CareBrace,Ammo,Mag};
        const int Row=(PC.Stage-700)/20,Step=(PC.Stage-700)%20;
        if(!Check(Row<int(UE_ARRAY_COUNT(Items))&&PC.Page==EFogPage::Inventory&&!Outfit.bSecondActive&&Outfit.PrimaryAt(0)==Primary&&
            Active.Sight==2&&Spare.Sight==1&&Coat.Front.Left()==113&&Coat.Back.Left()==69&&W.bEcho,
            TEXT("guide stays on the live bag and preserves equipped gear and mission state")))return;
        const int Actual=Items[Row],Entry=Designs[Row];
        const int Pick=W.Layout.IndexOfByPredicate([&](const FFogTile& T){return T.Kind==Actual&&(Actual!=Hard||T.State.Wear==39);});
        if(!Check(Pick>=0&&W.Layout.ContainsByPredicate([&](const FFogTile& T){return T.Kind==Hard&&T.State.Wear==7;})&&
            W.Layout.ContainsByPredicate([&](const FFogTile& T){return T.Kind==Gun&&T.State.Seated==Supply(1,7,false,30)&&T.State.SeatedLayers==37;}),
            TEXT("same worn plates and chamber order preserved")))return;
        const auto P=Item(Actual,false,Actual==Hard?39:INDEX_NONE);
        auto Hit=[&](EFogItemOp Op)
        {
            int I=Menu.Lines.IndexOfByPredicate([&](const auto& L){return L.Op==Op&&L.Enabled;});
            return Menu.Open()&&I>=0&&Press(Menu.At+FVector2D(Menu.Width*.5,Menu.Top()+(I+.5)*Menu.Step));
        };
        auto Click=[&](FKey Key,int K=INDEX_NONE){return Press(Button(Key,K));};
        auto Same=[&](){return PC.BagPick==Pick&&PC.Choice==Actual&&PC.bItemInfo&&!H.Dragging()&&!Menu.Open()&&H.IndexItem<0&&
            W.Layout==H.Board.Tiles&&W.Layout[Pick].Cell==PC.Voyage()->Expected;};
        const auto Opened=[&](){return !Menu.Open()&&H.IndexItem==Entry&&H.IndexOrigin==Entry&&PC.BagPick==Pick&&H.IndexPair<0;};
        switch(Step)
        {
        case 0:
            PC.Voyage()->Expected=W.Layout[Pick].Cell;
            if(!Check(P.X>0&&Press(P,EKeys::RightMouseButton),TEXT("right click actual selected instance")))return;
            break;
        case 1:
            if(!Check(Menu.Open()&&Menu.Index==Pick&&Menu.Tile==W.Layout[Pick]&&Menu.At.Y+Menu.Height()<=H.Height&&
                Menu.At.X+Menu.Width<=H.Width,TEXT("menu anchored on current copy and fully visible")))return;
            if(!Menu.Expanded&&!Check(Hit(EFogItemOp::Inspect),TEXT("expand existing details safely")))return;
            break;
        case 2:
            if(Row==2)Shot(TEXT("plate-menu"));
            if(!Check(Menu.Expanded&&Menu.At.Y+Menu.Height()<=H.Height&&Hit(EFogItemOp::Guide),TEXT("click visible guide below details")))return;
            break;
        case 3:
            if(!Check(Opened(),TEXT("menu opens exact design without using item")))return;
            if(Row<3||Row==5)PC.TakeFrame(FString::Printf(TEXT("opened-%d"),Row));
            if(!Check(Click(EKeys::Escape),TEXT("click visible return")))return;
            break;
        case 4:
            if(!Check(Same(),TEXT("return from right-click keeps location and selected copy")))return;
            PC.Inject(EKeys::LeftAlt,true);break;
        case 5:
            if(!Check(Press(P,EKeys::RightMouseButton),TEXT("Alt right mouse pointer")))return;
            break;
        case 6:
            PC.Inject(EKeys::LeftAlt,false);
            if(!Check(Opened(),TEXT("Alt opens the same design at the original bag position")))return;
            Tap(EKeys::Escape);break;
        case 7:
            if(!Check(Same()&&Click(EKeys::F2),TEXT("visible index button uses the same selection")))return;
            break;
        case 8:
            if(!Check(Opened()&&Click(EKeys::F2,Row==3?FogStore::Echo:Row==4?CareBrace:Row==5?Ammo:Gear),
                TEXT("enter top level category using actual mouse hit")))return;
            break;
        case 9:
            if(!Check(Click(EKeys::F2,Sections[Row]),TEXT("select subcategory from visible list")))return;
            break;
        case 10:
            if(!Check(Click(EKeys::F2,Entry),TEXT("choose the precise design by category")))return;
            break;
        case 11:
            if(!Check(Opened(),TEXT("category and both item lookups agree")))return;
            if(Row==0||Row==5||Row==6)
            {
                if(!Check(Click(EKeys::V),TEXT("select compatible items")))return;
                break;
            }
            if(Row==2)
            {
                if(!Check(Click(EKeys::F2,SpareVest),TEXT("matching vest from a plate")))return;
                PC.Advance(PC.Stage+2);return;
            }
            Tap(EKeys::Escape);PC.Advance(PC.Stage+5);return;
        case 12:
        {
            const int Match=Row==0?Dot:Row==5?HeavyEmpty:GaleH;
            const int Wrong=Row==0?HeavyEmpty:Row==5?RifleMag:GaleL;
            if(!Check(H.IndexPair>=0&&Button(EKeys::F2,Wrong).X<0&&Button(EKeys::F2,Match).X>=0,
                TEXT("real compatibility shows matching option and hides wrong interface")))return;
            PC.TakeFrame(FString::Printf(TEXT("pairs-%d"),Row));
            if(!Check(Click(EKeys::F2,Match),TEXT("open partner")))return;
            break;
        }
        case 13:
            if(!Check(H.IndexItem==(Row==0?Dot:Row==2?SpareVest:Row==5?HeavyEmpty:GaleH)&&Click(EKeys::Home),
                TEXT("return to original design in one click")))return;
            break;
        case 14:
            if(!Check(Opened(),TEXT("origin preserved across related designs")))return;
            Tap(EKeys::Escape);PC.Advance(PC.Stage+2);return;
        case 16:
            if(!Check(Same(),TEXT("same actual selected tile after category and related browse")))return;
            if(Row==2)Shot(TEXT("plate-return"));
            if(Row+1<int(UE_ARRAY_COUNT(Items))){PC.Advance(700+20*(Row+1));return;}
            PC.Voyage()->SampleCount=Pick;
            Tap(EKeys::F2);Advance();return;
        case 17:
            if(!Check(Opened(),TEXT("keyboard reopens the last item")))return;
            Tap(EKeys::V);Tap(EKeys::Down);Tap(EKeys::Up);Tap(EKeys::Enter);break;
        case 18:
            if(!Check(H.IndexItem==GaleH&&!H.OpenIndex(&PC,Kinds+4)&&H.IndexItem==GaleH&&
                H.IndexOrigin==Entry,TEXT("keyboard shows the heavy match; unknown item cannot replace it or its origin")))return;
            Shot(TEXT("unknown"));Tap(EKeys::Home);Tap(EKeys::Escape);break;
        case 19:
            if(Check(Same()&&PC.Voyage()->SampleCount==Pick,TEXT("keys return to the precise partial magazine")))PC.EndBench();
            return;
        default:Check(false,TEXT("unreachable field index case"));return;
        }
        Advance();return;
    }
