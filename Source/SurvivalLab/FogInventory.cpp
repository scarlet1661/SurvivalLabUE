#include "FogRoom.h"
#include "FogAmounts.h"
#include "FogService.h"
#include "RidgeController.h"
#include "FogGridLayers.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"

// Cards always follow the physical left/right positions, even while the
// held item changes. They are drop targets in the field and on search.
void ARidgeHUD::PrimaryCard(const FFogEquipment& Outfit,const FFogRunner* W,int32 Card,float X,float Y,float D,float H,bool Focus,bool Target,bool Plan)
{
    using namespace FogStyle;
    const int Mount=Outfit.PrimaryAt(Card),Tier=Outfit.Rank[Mount];
    const auto& Spec=Outfit.Details[Mount];
    const bool Slung=W&&W->Body.IsValid()&&(W->Body->HandlingKnife()||W->Body->UsingSidearm())&&Mount==FogStore::Primary&&Tier;
    const bool Held=Tier&&Mount==FogStore::Primary&&!Slung;
    const bool Small=H<110.f;
    const bool ShowLoad=W||(Plan&&Tier>0);
    const int Ammo=W?W->MountedSupply(Mount):Outfit.Attached(Mount);
    const bool Hover=Over(X,Y,D,H),Hot=Focus||Hover;
    const float Light=Highlight(X,Y,Hover);
    const auto Tone=Target?Moss:Held||Hot?Warm:Tier?Steel:Ash;
    Wash(X,Y,D,H,Focus?SelectedInk:FMath::Lerp(Tier?SteelPlate:Shade,TabFill,Light),Carbon,true);
    if(Held||Target)Wash(X,Y,D*.6f,H,Opacity(Tone,.087f),Ghost);
    Panel(X,Y,D,2,Held||Hot||Target?Tone:Rule);
    Panel(X,Y+H-1,D,1,Hot?Tone:Rule);
    if(W&&Mount==FogStore::OtherPrimary&&Tier>0&&!Dragging()&&!Target)
        Panel(X+D-55,Y+4,52,26,Over(X+D-56,Y,56,32)?SelectedInk:SteelPlate);
    Panel(X+8,Y+8,24,18,Held?Warm:Rule);
    Type(Card?TEXT("02"):TEXT("01"),X+8,Y+17,24,14,Held?Carbon:Paper,Dial,.5f);
    Type(Small&&Tier?FogStore::Variant(FogStore::Primary,Tier):FString(TEXT("主武器")),X+39,Y+17,D-99,Small?15:16,Paper,Heavy);
    const bool Accessory=W&&Tier>0&&Dragging()&&(FogStore::IsLens(DragPart.Kind)||FogStore::IsFitting(DragPart.Kind));
    const TCHAR* Label=Accessory?TEXT("改装"):Target?Tier?TEXT("更换"):TEXT("装备"):Slung?TEXT("挂载"):Held?TEXT("手持"):Tier?Hot?TEXT("切换"):W?TEXT("3 切换"):TEXT("挂载"):TEXT("空槽");
    Type(Label,X+D-58,Y+17,48,14,Tone,Body,1);
    if(Tier)
    {
        const int ModelId=FogStore::OutfitModel(FogStore::Primary,Tier,Spec.Mod,Spec.Sight);
        TileModel(ModelId,X+5,Y+(Small?24:26),D-10,H-(Small?29:50),false,false,Ammo);
        if(!Small)
        {
            Type(FogStore::Variant(FogStore::Primary,Tier),X+11,Y+H-16,86,16,Ivory,Heavy);
            if(Spec.Sight)Type(Spec.Sight==1?TEXT("点镜"):TEXT("低倍"),X+94,Y+H-16,D-175,14,Moss,Body,.5f);
        }
        const auto Readout=Ammo<0?FString(TEXT("无匣")):FString::Printf(TEXT("%d/%d 发"),FogStore::Rounds(Ammo),FogStore::ClipSize(Ammo));
        FogSheet::FScope CountLayer(Canvas,FogSheet::Badge);
        if(Small&&ShowLoad)Panel(X+D-72,Y+H-20,71,19,Opacity(Dark,.92f));
        if(ShowLoad)Type(Readout,X+D-84,Y+H-(Small?11:16),Small?78:73,Small?14:16,Ammo<0||!FogStore::Rounds(Ammo)?Warm:Paper,Body,1);
    }
    else
    {
        const float Mid=Y+H*.5f+(Small?11:0);
        Panel(X+D*.5f-10,Mid,20,1.5f,Target?Moss:Rule);
        Panel(X+D*.5f,Mid-10,1.5f,20,Target?Moss:Rule);
        if(!Small)Type(TEXT("拖入装备"),X+5,Y+H-18,D-10,15,Target?Moss:Ash,Body,.5f);
    }
    Buttons.Add({{X,Y},{D,H},Plan?EKeys::F9:EKeys::BackSpace,Mount});
}

void ARidgeHUD::FogInventory(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    auto& W=Run->Player();auto* Ch=W.Body.Get();
    const auto* Bag=Ch->Pack();
    const float X=(Width-1298)*.5f,Y=(Height-706)*.5f;
    const float A=X+23,B=X+397,C=X+821,T=Y+91;
    auto* Bin=Run->R().Cache(Run->Near(W));
    const int Serial=Bin?Bin->Serial:INDEX_NONE;
    const bool Reading=Bin&&W.Activity==EFogActivity::Search&&W.ActivityNode==Serial&&Bin->ClaimedBy==W.Id;
    if(Serial!=PC->SearchId||!Bin||(!Reading&&(!Bin->bSearched||Bin->ClaimedBy>=0)))Bin=nullptr;
    auto Shelf=Bin?Bin->SeenShelf(Run->MailAt(Serial)):FFogGrid(1,0);
    auto List=Bin?Bin->SearchList(Shelf):TArray<FFogTile>{};
    BodyHits.Reset();FallenPocketSide=0;
    if(BoardPage!=PC->Page||SearchSerial!=Serial||!Bin)
    {
        CancelDrag();
        PC->SearchPick=INDEX_NONE;
    }
    else if(SearchItems!=List)
    {
        // A new discovery can prepend loose tiles ahead of a body slot. Keep
        // the exact source (including cell and state), not its former index.
        auto Remap=[&](int32 I){return SearchItems.IsValidIndex(I)?List.IndexOfByKey(SearchItems[I]):INDEX_NONE;};
        if(DragSearch>=0)
        {
            const int32 NewIndex=Remap(DragSearch);
            if(NewIndex<0)CancelDrag();else DragSearch=NewIndex;
        }
        PC->SearchPick=Remap(PC->SearchPick);
    }
    SearchSerial=Bin?Serial:INDEX_NONE;
    SearchBoard=MoveTemp(Shelf);
    SearchItems=MoveTemp(List);
    const auto& Rig=W.Worn;
    const bool FromQuick=Rig.Pouches.IsValidIndex(PC->ReservePick);
    const int Chosen=FromQuick?INDEX_NONE:PC->Choice;
    if(!FromQuick&&PC->WearPick<0&&PC->BagPick<0&&
        (!SearchItems.IsValidIndex(PC->SearchPick)||SearchItems[PC->SearchPick].Kind!=Chosen))
        PC->SearchPick=SearchItems.IndexOfByPredicate([&](const auto& Item){return Item.Kind==Chosen;});
    FogSheet::FScope Sheet(Canvas,FogSheet::Base,
        Bin&&Bin->FallenId<0&&!Dragging()&&W.Activity!=EFogActivity::PackRounds);
    PaperWindow(X,Y,1298,706,TEXT("搜取物资"),
        !Bin?FString(TEXT("超出范围")):Bin->FallenId>=0?FString(TEXT("行动员遗留装备")):
        Bin->RoomSlot>=0?FString(FogRoom::Source(Bin->RoomSlot)):
        Bin->bSupply?FString(TEXT("到站补给")):Bin->Serial>=Fog::FirstDrop?FString(TEXT("地面物资")):Run->PlaceName(Bin->Serial));
    Box(C-148,Y+18,121,42,TEXT("F2  图鉴"),EKeys::F2);
    Glyph(Icon::Wallet,C+10,Y+29,23,Ash);
    Type(TEXT("物资估值"),C+41,Y+40,81,16,Paper);
    Type(Credit(W.Value()),C+122,Y+40,142,22,Ivory,Dial,1);
    Box(C+304,Y+18,147,42,PC->KeyName(EKeys::G)+TEXT("    关闭"),EKeys::G);
    Panel(B-19,T+8,1,563,Rule);Panel(C-20,T+8,1,563,Rule);
    Type(TEXT("背包"),A,T+19,82,21,Ivory,Heavy);
    FFogGrid Grid(FogStore::BagWidth,W.bHasPack?Bag->Capacity:0);
    const float Cell=FMath::Min(67.f,FMath::FloorToFloat(413.f/FMath::Max(1,(Grid.Capacity+4)/5)));
    const float Origin=A+(.5f*(335-Cell*Grid.Width));
    int Pick=PC->BagPick;
    if(W.bHasPack)
    {
        if(!Run->FitBag(W,Grid))
        {
            Type(TEXT("物资排布异常，请整理"),A,T+114,345,17,Alert);
        }
        else if(W.Layout!=Grid.Tiles)W.Layout=Grid.Tiles;
        if(FromQuick||!Grid.Tiles.IsValidIndex(Pick)||Grid.Tiles[Pick].Kind!=Chosen)Pick=INDEX_NONE;
        Type(FString::Printf(TEXT("%d / %d 格"),Grid.Used(),Grid.Capacity),A+75,T+20,118,16,Paper);
        Type(FogAmount::Load(Bag->Kg(),Bag->MaxKg),A+180,T+20,152,17,
            Bag->Kg()>=Bag->MaxKg-.6?Warm:Paper,Body,1);
        Meter(A,T+41,333,3,Bag->Kg()/FMath::Max(Bag->MaxKg,1.f),Moss);
        if(W.Activity!=EFogActivity::PackRounds)
        {
            if(Grid.Tiles.IsValidIndex(Pick))
            {
                const int Id=Grid.Tiles[Pick].Kind;
                const auto Dim=FogStore::Shape(Id,Grid.Tiles[Pick].bTurned);
                Type(FogStore::Label(Id),A,T+495,191,17,Ivory,Heavy);
                Type(FString::Printf(TEXT("%d×%d   %.2f kg"),Dim.X,Dim.Y,FogStore::Mass(Id)+Grid.Tiles[Pick].State.MassDelta()),A+180,T+495,156,16,Ash,Body,1);
            }
            else if(!Dragging()&&!PC->bAway)Type(Grid.Tiles.IsEmpty()?TEXT("背包为空"):TEXT("选中物品查看详情"),A,T+494,333,16,Ash);
            Box(A,T+525,157,43,TEXT("O   整理"),EKeys::O);
            if(!FromQuick)Box(A+168,T+525,167,43,TEXT("Del   放回"),EKeys::Delete);
        }
    }
    else
    {
        Board=Grid;CellSide=0;BoardPage=PC->Page;
        Panel(A,T+60,335,405,Shade);
        Glyph(Icon::Bag,A+136,T+174,62,Faint);
        Type(TEXT("未装备背包"),A+10,T+277,315,21,Paper,Heavy,.5f);
        Type(Bin&&!Reading&&Bin->Rank(1)?TEXT("将右侧背包拖到穿戴栏"):TEXT("可从物资箱或对手处获得"),A+10,T+316,315,16,Ash,Body,.5f);
    }
    if(W.Activity==EFogActivity::PackRounds)
        PackingBar(W.Pressing,1.f-W.ActivityLeft/W.ActivityTime,A,T+474,335,97);
    const bool FromBag=Grid.Tiles.IsValidIndex(PC->BagPick)&&Grid.Tiles[PC->BagPick].Kind==Chosen;
    const bool FromBox=SearchItems.IsValidIndex(PC->SearchPick)&&SearchItems[PC->SearchPick].Kind==Chosen;
    const bool Ready=(FromBag||FromBox)&&FogStore::IsWearable(Chosen);
    const FFogSpec SelectedState=FromBag?Grid.Tiles[PC->BagPick].State:
        FromBox?SearchItems[PC->SearchPick].State:FFogSpec{};
    Type(TEXT("穿戴"),B,T+19,80,21,Ivory,Heavy);
    const bool FittingNow=(FromBag||FromBox)&&FogStore::IsInsert(Chosen);
    Type(Dragging()?PC->GridDragHint():FittingNow?(FogStore::IsPlate(Chosen)?TEXT("拖到防弹衣加装"):TEXT("拖到指定主武器改装")):
        FromBag&&FogStore::IsGear(Chosen)&&(FogStore::SlotOf(Chosen)==FogStore::Vest||FogStore::RifleGun(Chosen))?
        TEXT("双击改装"):Ready?TEXT("拖到对应位置换装"):W.Module<0?FString():FString(Fog::Recipe(W.Module).Name),
        B+98,T+20,286,15,Ready||FittingNow?Moss:Ash,Body,1);
    for(int Card=0;Card<2;++Card)
    {
        const int Mount=Rig.PrimaryAt(Card);
        const bool Target=Ready&&FogStore::SlotOf(Chosen)==FogStore::Primary&&
            (Rig.Rank[Mount]!=FogStore::GradeOf(Chosen)||Rig.Details[Mount]!=SelectedState);
        PrimaryCard(Rig,&W,Card,B+Card*196,T+43,189,88,PC->WearPick==Mount,Target);
    }
    constexpr int Sites[]={FogStore::Pack,FogStore::Rig,FogStore::Vest,FogStore::Helmet,
        FogStore::Mask,FogStore::Headset,FogStore::Safe,FogStore::SideSlot};
    for(int J=0;J<UE_ARRAY_COUNT(Sites);++J)
    {
        const int I=Sites[J],Rank=Rig.Rank[I];
        const float U=B+J%2*196,D=T+137+J/2*39;
        const bool Target=Ready&&FogStore::SlotOf(Chosen)==I&&!(Rank&&I==FogStore::Safe)&&
            (FogStore::GradeOf(Chosen)!=Rank||Rig.Details[I]!=SelectedState);
        const bool Hot=Over(U,D,189,35);
        Panel(U,D,189,35,Hot?TabFill:Target?SelectedInk:Rank?SteelPlate:Shade);
        if(Hot||Target)Panel(U,D,3,35,Target?Moss:Brass);
        Buttons.Add({{U,D},{189,35},EKeys::BackSpace,I});
        if(Rank)Model(FogStore::OutfitModel(I,Rank),U+4,D+1,33);
        else
        {
            Panel(U+14,D+17,12,1.5,Target?Moss:Ash);
            Panel(U+19,D+12,1.5,12,Target?Moss:Ash);
        }
        Type(FogStore::Variant(I,Rank),U+40,D+17,105,15,Rank?Ivory:Ash,Heavy);
        const int Id=Rank>0?FogStore::Kind(I,Rank):INDEX_NONE;
        const int End=FogStore::Endurance(Id);
        const auto Tip=FittingNow&&Dragging()&&FogStore::IsPlate(Chosen)&&I==FogStore::Vest&&Rank>0?
            (Rig.Details[I].Front.Rank&&!Rig.Details[I].Back.Rank?TEXT("后板"):TEXT("前板")):
            Target?Rank?TEXT("更换"):TEXT("穿戴"):!Rank?TEXT("空槽"):
            I==FogStore::SideSlot?(W.Body.IsValid()&&W.Body->bSideOut?TEXT("手持"):TEXT("手枪")):Hot&&!Dragging()?I==FogStore::Safe?TEXT("锁定"):I==FogStore::Pack||Rank<0?TEXT("替换"):TEXT("卸下"):FogStore::Grade(Rank);
        Type(Tip,U+140,D+17,41,14,Hot?Warm:Rank>0?Moss:Rank<0?Warm:Ash,Body,1);
        if(End)Meter(U+40,D+31,139,2,float(End-Rig.Details[I].Wear)/End,Moss);
    }
    QuickPanel(PC,Run,B,T,385.f);
    SearchPanel(PC,Run,C,T);
    if(W.bHasPack)DrawGrid(PC,Grid,Origin,T+58,Cell,Pick,Steel);
    Sheet.End();
    DrawSearchDrag(PC);
}

void ARidgeHUD::SearchPanel(ARidgeController* PC,AFogRun* Run,float X,float Y)
{
    using namespace FogStyle;
    const auto& W=Run->Player();
    const auto* Bin=Run->R().Cache(SearchSerial);
    SearchSide=0;
    if(Bin&&Bin->FallenId>=0){FallenPanel(PC,Run,X,Y);return;}
    const bool Reading=Bin&&!Bin->bSearched&&Bin->ClaimedBy==W.Id&&W.ActivityNode==SearchSerial;
    if(Reading&&SearchItems.IsEmpty())
    {
        // Don't enumerate even the shape or the number of items while sealed.
        const float Progress=FMath::Clamp(Bin->Opening,0.f,1.f);
        Type(TEXT("搜索物资"),X,Y+19,270,21,Ivory,Heavy);
        Type(FString::Printf(TEXT("%d%%"),FogAmount::Pending(Progress)),X+310,Y+20,141,18,Brass,Dial,1);
        Meter(X,Y+41,451,3,Progress,Brass);
        Panel(X,Y+47,453,324,Shade);
        for(int J=0;J<5;++J)for(int I=0;I<7;++I)
        {
            const float Highlight=FMath::Max(0.f,1.f-FMath::Abs(I+J*.35f-11*Progress+1)*.52f);
            Panel(X+3+64*I,Y+49+64*J,62,62,Opacity(SteelPlate,.25f+.68f*Highlight));
        }
        Panel(X+106,Y+185,241,47,Carbon);
        Type(FString::Printf(TEXT("正在搜索     %.1f 秒"),FogAmount::Tenths(W.ActivityLeft)),X+106,Y+208,241,19,Paper,Heavy,.5f);
        Panel(X,Y+381,453,76,Opacity(SteelPlate,.84f));
        Type(TEXT("发现物资后即可拿取"),X+14,Y+419,428,18,Paper,Heavy);
        return;
    }
    if(!Bin||!SearchBoard.Capacity)
    {
        Type(TEXT("容器已不可用"),X,Y+56,453,19,Alert,Heavy,.5f);
        return;
    }
    const bool Relay=SearchItems.ContainsByPredicate([](const FFogTile& T){return T.Kind==FogStore::Mail;});
    const int Rows=FMath::DivideAndRoundUp(SearchBoard.Capacity,SearchBoard.Width);
    SearchSide=FMath::FloorToFloat(FMath::Min(451.f/SearchBoard.Width,324.f/Rows));
    if(Bin->RoomSlot>=0)SearchSide=FMath::Min(SearchSide,87.f);
    SearchAt={X+(453-SearchSide*SearchBoard.Width)*.5f,Y+47+(324-Rows*SearchSide)*.5f};
    const bool Out=PC->BagPick>=0||PC->ReservePick>=0||PC->WearPick>=0;
    const int Pick=Out?INDEX_NONE:PC->SearchPick;
    const int Hot=SearchBoard.At(SearchCellAt(CursorPos));
    const int Inspect=Hot>=0&&!Dragging()?Hot:Pick;
    const bool Dropped=Bin->Serial>=Fog::FirstDrop&&!Bin->bSupply;
    Type(Bin->bLabDisplay?TEXT("散放物资"):Bin->RoomSlot>=0?FogRoom::Source(Bin->RoomSlot):Bin->FallenId>=0?TEXT("遗留物品"):Dropped?TEXT("掉落物"):Bin->bSupply?TEXT("到站补给"):TEXT("容器"),X,Y+19,124,21,Ivory,Heavy);
    Type(Relay?TEXT("8    中转箱"):FString::Printf(TEXT("%d 件"),SearchBoard.Tiles.Num()),X+120,Y+19,151,16,Relay?Warm:Ash);
    if(Relay)Buttons.Add({{X+116,Y+2},{152,35},EKeys::Eight});
    Type(Reading?FString::Printf(TEXT("搜索中    %.1f 秒"),FogAmount::Tenths(W.ActivityLeft)):
        FString::Printf(TEXT("%d / %d 格"),SearchBoard.Used(),SearchBoard.Capacity),X+270,Y+20,181,17,Reading?Warm:Paper,Body,1);
    Meter(X,Y+41,451,3,Reading?Bin->Opening:float(SearchBoard.Used())/SearchBoard.Capacity,Brass);
    Panel(X,Y+47,453,324,Shade);
    DrawGrid(PC,SearchBoard,SearchAt.X,SearchAt.Y,SearchSide,Pick,Brass,false);
    if(!Reading&&!SearchBoard.Tiles.Num()&&!Dragging())Type(TEXT("已取空    /    可拖入存放"),X,Y+206,453,17,Paper,Heavy,.5f);
    Panel(X,Y+381,453,76,Opacity(SteelPlate,.84f));
    if(SearchBoard.Tiles.IsValidIndex(Inspect))
    {
        const auto& Tile=SearchBoard.Tiles[Inspect];
        const int K=Tile.Kind;
        const auto Size=FogStore::Shape(K,Tile.bTurned);
        const bool Gear=FogStore::IsWearable(K);
        const int Slot=Gear?FogStore::SlotOf(K):INDEX_NONE;
        const auto& L=PC->Voyage()->Ledger;
        const auto Need=FogWorks::Need(L,K,&W);
        const bool Quick=FogStore::PocketItem(K);
        Panel(X,Y+381,3,76,Hot==Inspect?Moss:Brass);
        Type(FogStore::Label(K),X+12,Y+401,221,18,Ivory,Heavy);
        Type(FString::Printf(TEXT("%d×%d    %.2f kg"),Size.X,Size.Y,FogStore::Mass(K)+Tile.State.MassDelta()),X+235,Y+401,205,16,Paper,Body,1);
        FString Detail=FogStore::Status(K,Tile.State);
        if(Need>0)Detail=FogWorks::ShortGoal(L,&W,K);
        else if(K==FogStore::Mail)Detail=TEXT("复线任务    拖入背包接箱");
        else if(K==FogStore::Echo)Detail=TEXT("回声任务    携带记录撤离");
        else if(Slot==FogStore::Vest)Detail+=TEXT("    ")+FogStore::Inserts(Tile.State);
        else if(K<0||K>=FogStore::Kinds)Detail=TEXT("物品未识别");
        else if(K<FogStore::Device||FogStore::IsPart(K))Detail=FogWorks::Uses(K);
        else if(K<FogStore::Gear)Detail=Fog::Recipe(K-FogStore::Device).Effect;
        else if(Detail.IsEmpty()&&Gear)Detail=FogStore::Effect(Slot,FogStore::GradeOf(K));
        else if(Detail.IsEmpty())Detail=Quick?TEXT("可放入快取区"):TEXT("拖入背包");
        const bool Tag=K>=0&&K<FogStore::Owned&&FogStore::Resale(K,Tile.State)>0;
        if(FogStore::IsMag(K)&&Need<=0)
        {
            AmmoTrack(K,Tile.State,X+147,Y+388,155,60);
            if(FogStore::Rounds(K))Type(FString(TEXT("下一发   "))+FogStore::Series(FogStore::Family(K)).Name,X+12,Y+434,136,15,Paper);
        }
            else Type(Detail,X+12,Y+434,Tag?301:427,15,Need>0?Warm:Paper);
        if(Tag)Type(Credit(FogStore::Resale(K,Tile.State)),X+315,Y+434,125,16,Ash,Body,1);
    }
    else
    {
        Type(Out?TEXT("拖入容器"):TEXT("拖到背包或对应穿戴栏"),X+14,Y+403,428,18,Ivory,Heavy);
        if(!PC->bAway&&!Dragging()&&!SearchItems.IsEmpty())
            Type(PC->bPointerHints?TEXT("右键查看操作"):TEXT("滚轮选择物品"),X+14,Y+434,428,15,Ash);
    }
    int Extras=0;
    for(const auto& T:SearchItems)if(FogStore::IsGear(T.Kind))Extras|=1<<FogStore::SlotOf(T.Kind);
    Extras&=W.MissingGear();
    Box(X,Y+470,145,38,TEXT("1   装备步枪"),EKeys::One,Extras&Fog::LinkUnit);
    Box(X+153,Y+470,145,38,TEXT("2   装备背包"),EKeys::Two,Extras&Fog::FieldPack);
    Box(X+306,Y+470,147,38,TEXT("3   放入背包"),EKeys::Three,Pick>=0&&W.bHasPack);
    if(SearchBoard.Tiles.IsValidIndex(Pick))
    {
        const int K=SearchBoard.Tiles[Pick].Kind;
        const bool CanQuick=FogStore::PocketItem(K);
        Box(X,Y+518,298,49,FogStore::IsWearable(K)?TEXT("Enter    穿戴或收纳"):K==FogStore::Mail?
            TEXT("Enter    接单"):TEXT("Enter    取出所选"),EKeys::Enter,true);
        Box(X+306,Y+518,147,49,TEXT("V    快取"),EKeys::V,CanQuick);
    }
    else Type(TEXT("选择一件物品或直接拖动"),X,Y+542,453,16,Ash,Body,.5f);
}

void ARidgeHUD::QuickPanel(ARidgeController* PC,AFogRun* Run,float B,float T,float Length)
{
    using namespace FogStyle;
    const auto& W=Run->Player();
    const auto& Rig=W.Worn;
    const auto& S=Run->R();
    const bool FromQuick=Rig.Pouches.IsValidIndex(PC->ReservePick);
    const bool Trade=PC->Page==EFogPage::Transfer;
    const int Space=FogStore::RigCells(Rig.Rank[FogStore::Rig]);
    Type(Rig.Rank[FogStore::Rig]?TEXT("胸挂快取"):TEXT("口袋快取"),B,T+308,98,17,Paper,Heavy);
    Type(FString::Printf(TEXT("%d / %d 格   ·   备用 %d 发"),Rig.Used(),Space,W.Bullets()),
        B+98,T+308,Length-98,15,Ash,Body,1);
    PouchStrip(PC,Run,B,T+321,Length);
    const float Half=(Length-6)/2.f;
    Box(B,T+394,Half,37,FromQuick?TEXT("V  收纳"):TEXT("V  快取"),EKeys::V,FromQuick&&W.bHasPack);
    if(FromQuick&&Trade)Box(B+Half+6,T+394,Half,37,TEXT("Del  放回"),EKeys::Delete);
    else if(!Trade)Box(B+Half+6,T+394,Half,37,TEXT("O  整理"),EKeys::O);
    else Type(TEXT("点击或拖动"),B+Half+6,T+412,Half,15,Ash,Body,.5f);
    const int Rank=Rig.Rank[FogStore::Safe];
    const bool Legacy=PC->Voyage()->Ledger.Locker||S.bPractice;
    Type(Rank?TEXT("保险箱"):TEXT("基地保险仓"),B,T+466,178,18,Ivory,Heavy);
    Type(FString::Printf(TEXT("保护 %d 件"),W.SafeCount()),B+134,T+466,Length-134,16,W.SafeCount()?Moss:Ash,Body,1);
    if(Rank)
    {
        SafeBoard=FFogGrid(FogStore::SafeWidth(Rank),FogStore::SafeCells(Rank));
        SafeSide=45;SafeAt={B,T+491};
        auto& Secure=SafeBoard;
        if(ensure(Secure.Restore(W.Vault)))DrawGrid(PC,Secure,B,T+491,45,W.Vault.IndexOfByKey(PC->VaultPick),Moss,false);
        for(const auto& Obj:W.Vault)
        {
            const auto D=FogStore::Shape(Obj.Kind,Obj.bTurned);
            Buttons.Add({{B+Obj.Cell%Secure.Width*45,T+491+Obj.Cell/Secure.Width*45},{D.X*45.,D.Y*45.},EKeys::F11,Obj.Kind});
        }
        Type(TEXT("失败仍保留"),B+146,T+508,Length-146,16,Moss);
        Type(PC->VaultPick.Kind>=0?TEXT("Enter  放回背包"):TEXT("Ctrl + 左键取回"),B+146,T+538,Length-146,15,Ash);
    }
    else
    {
        Type(!Legacy?FString(TEXT("穿戴保险箱或解锁基地保险仓")):W.Protected>=0?
            FString(Fog::Goods(W.Protected).Title)+TEXT("    × 1"):FString(TEXT("可标记一件物资")),B,T+518,Length,16,Ash);
        if(Legacy&&W.Protected>=0)Buttons.Add({{B,T+491},{Length,54},EKeys::F11,W.Protected});
    }
}

void ARidgeHUD::PouchStrip(ARidgeController* PC,AFogRun* Run,float B,float TopY,float Length)
{
    DrawPockets(PC,Run->Player().Worn,B,TopY,Length,PC->Page==EFogPage::Transfer?68.f:80.f);
}

int32 ARidgeHUD::PocketCellAt(FVector2D Point)const
{
    if(QuickWidth<1||QuickSide<1)return INDEX_NONE;
    for(int I=0;I<PocketSites.Num();++I)
    {
        const auto D=Point-PocketSites[I];
        if(D.X>=0&&D.X<QuickSide&&D.Y>=0&&D.Y<QuickSide)return I;
    }
    return INDEX_NONE;
}

void ARidgeHUD::DrawPockets(ARidgeController* PC,const FFogEquipment& Rig,float X,float Y,float Length,float RowsHeight)
{
    using namespace FogStyle;
    const int Deep=FogStore::DeepPockets(Rig.Rank[FogStore::Rig]);
    const auto Grid=Rig.PocketGrid();
    const bool Compact=RowsHeight<60;
    const bool Home=PC->AtFittingDesk();
    const float Gap=Home?3.f:Compact?5.f:8.f,Split=Deep==Grid.Width?0.f:(Home||Compact)?9.f:16.f;
    QuickSide=FMath::Min(RowsHeight*.5f,(Length-Gap*(Grid.Width-1)-Split)/Grid.Width);
    QuickWidth=Grid.Width*(QuickSide+Gap)-Gap+Split;
    QuickAt=FVector2D(X,Y);
    PocketSites.SetNum(Grid.Capacity);
    const auto Edge=Opacity(Ash,.55f);
    const int Kind=Board.Tiles.IsValidIndex(DragIndex)?Board.Tiles[DragIndex].Kind:
        SearchItems.IsValidIndex(DragSearch)?SearchItems[DragSearch].Kind:DragKind;
    const bool Active=Dragging()&&(Home||PC->Page==EFogPage::Inventory||PC->Page==EFogPage::Transfer);
    for(int I=0;I<Grid.Width;++I)
    {
        const bool Tall=I<Deep;
        const float A=X+I*(QuickSide+Gap)+(Tall?0.f:Split);
        const float B=Y+(Tall?0.f:QuickSide*.5f);
        const float D=QuickSide*(Tall?2.f:1.f);
        PocketSites[I]=FVector2D(A,B);
        if(Tall)PocketSites[Grid.Width+I]=FVector2D(A,B+QuickSide);
        Panel(A,B,QuickSide,D,Edge);
        Panel(A+1,B+1,QuickSide-2,D-2,Shade);
        if(Tall)
        {
            Panel(A+1,B+QuickSide-.5f,QuickSide-2,1,Rule);
            Panel(A+2,B+2,QuickSide-4,2,Opacity(Steel,.58f));
        }
        if(Grid.At(I)<0&&(!Tall||Grid.At(I+Grid.Width)<0))
            Type(Tall?TEXT("1×2"):TEXT("1×1"),A,B+D*.5f,QuickSide,16,Ash,Dial,.5f);
    }
    const float Cut=X+Deep*(QuickSide+Gap)+(Split-Gap)*.5f;
    if(Split>0)Panel(Cut,Y+2,1,QuickSide*2-4,Rule);
    if(!Compact&&Split>0)
    {
        const float Small=Cut+(Split+Gap)*.5f;
        Type(TEXT("小袋"),Small,Y+QuickSide*1.5f+10,X+QuickWidth-Small,14,Ash,Body,.5f);
    }
    const int Hover=PocketCellAt(CursorPos);
    ItemSignals.Observe(FFogLanding::Quick,Grid,Grid.Width);
    const bool CountOnly=QuickSide<29.f&&(Home||Length-QuickWidth>=79.f);
    bool CountShown=false;
    const int Anchor=Rig.PocketAnchor(Kind,Hover);
    const bool Fits=Active&&Anchor>=0&&Rig.PocketFits(Kind,Anchor,DragQuick);
    for(int I=0;I<Grid.Tiles.Num();++I)
    {
        const auto Tile=Home?PC->Voyage()->DeskTile(Grid.Tiles[I],false):Grid.Tiles[I];
        if(Tile.Kind<0)continue;
        const int K=Tile.Kind,Cell=Tile.Cell;
        const float A=PocketSites[Cell].X,B=PocketSites[Cell].Y,D=QuickSide*FogStore::Area(K);
        const bool Pick=PC->ReservePick==I;
        const auto Ink=Pick?Brass:Hover>=0&&Grid.At(Hover)==I?Ivory:Moss;
        Panel(A,B,QuickSide,D,Pick?SelectedInk:SteelPlate);
        if(FogStore::IsBox(K))Panel(A,B,QuickSide,3,RoundTint(FogStore::Family(K)));
        else Panel(A,B,QuickSide,2,Ink);
        if(Pick){Panel(A,B,2,D,Ink);Panel(A+QuickSide-2,B,2,D,Ink);Panel(A,B+D-2,QuickSide,2,Ink);}
        TileModel(FogStore::Model(K),A+1,B+2,QuickSide-2,D-4,Tile.bTurned);
        DrawArrivalMark(FFogLanding::Quick,Tile,A,B,QuickSide,D);
        if(FogStore::IsMag(K)||FogStore::IsBox(K))
        {
            const int N=FogStore::Rounds(K);
            FogSheet::FScope CountLayer(Canvas,FogSheet::Badge);
            if(QuickSide>=29.f&&D>=35.f)
            {
                const float Tag=FMath::Min(QuickSide,34.f);
                Panel(A,B+3,Tag,15,Opacity(Dark,.89f));
                Type(FogStore::ShortGauge(K),A+1,B+10.5f,Tag-2,14,
                     FogStore::Calibre(K)==FogStore::ECalibre::Heavy?Warm:SeaGlass,Dial,.5f);
            }
            const bool FullReadout=FogStore::IsMag(K)&&QuickSide>=36.f;
            const float Badge=FMath::Min(QuickSide,FullReadout?43.f:N>9?33.f:27.f);
            const FString Amount=FullReadout?FString::Printf(TEXT("%d/%d"),N,FogStore::ClipSize(K)):
                CountOnly?LexToString(N):LexToString(N)+TEXT("发");
            CountShown|=CountOnly;
            Panel(A+QuickSide-Badge,B+D-16,Badge,16,Veil);
            Type(Amount,A+QuickSide-Badge,B+D-8,Badge,CountOnly?16:14,N?Ivory:Warm,CountOnly?Dial:Body,.5f);
        }
        Buttons.Add({{A,B},{QuickSide,D},EKeys::F7,I});
    }
    if(CountShown)
    {
        // Keep the same pitch as the pack and locker when dragging between grids.
        const bool Beside=Length-QuickWidth>=79;
        Type(TEXT("弹量 / 发"),Beside?X+QuickWidth+7:X,Beside?Y+QuickSide:Y+RowsHeight+12,
            Beside?Length-QuickWidth-7:Length,15,Paper);
    }
    if(Active&&Hover>=0&&PackDrag(PC,CursorPos,true))return;
    if(Active&&Anchor>=0)
    {
        const auto At=PocketSites[Anchor];
        const float HeightHere=QuickSide*(FogStore::PocketItem(Kind)&&FogStore::Area(Kind)==2&&Anchor<Deep?2.f:1.f);
        const auto Tint=Fits?Moss:Alert;
        if(Fits)TileModel(FogStore::Model(Kind),At.X+2,At.Y+2,QuickSide-4,HeightHere-4,FogStore::Shape(Kind).X>1);
        Panel(At.X,At.Y,QuickSide,HeightHere,Opacity(Tint,.42f));
        Panel(At.X,At.Y,QuickSide,3,Tint);
        if(!Fits)Type(TEXT("×"),At.X,At.Y+HeightHere*.5f,QuickSide,21,Ivory,Heavy,.5f);
    }
}
