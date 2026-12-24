#include "FogParty.h"
#include "FogBuddy.h"
#include "FogPoint.h"
#include "FogRun.h"
#include "FogStyle.h"
#include "FogFieldFocus.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"

namespace
{
    // Multiplayer maps do not allocate the depot's off-screen model rack.
    EFogGlyph Category(int K)
    {
        using Icon=EFogGlyph;
        if(FogStore::IsCare(K))return Icon::Patch;
        if(FogStore::IsMag(K))return Icon::Layers;
        if(FogStore::IsBox(K))return Icon::Freight;
        if(FogStore::IsPlate(K))return Icon::Shield;
        if(FogStore::IsInsert(K))return Icon::Module;
        if(FogStore::IsWearable(K))
        {
            const int Slot=FogStore::SlotOf(K);
            if(Slot==FogStore::Pack||Slot==FogStore::Rig)return Icon::Bag;
            if(Slot==FogStore::Primary||Slot==FogStore::SideSlot)return Icon::Target;
            return Icon::Shield;
        }
        return Icon::Crate;
    }
    constexpr int Rows=6;
    constexpr float RowH=54.f;
    int RowAt(const TArray<FFogFind>& Items,int Tag)
    {
        return Items.IndexOfByPredicate([Tag](const auto& Found){return Found.Tag==Tag;});
    }
    int TopRow(const TArray<FFogFind>& Items,int Tag)
    {
        return FMath::Clamp(RowAt(Items,Tag)-Rows/2,0,FMath::Max(0,Items.Num()-Rows));
    }
    void CheckSelection(const TArray<FFogFind>& Items,int& Tag)
    {
        if(!Tag&&Items.Num())Tag=Items[0].Tag;
        // In particular, an Enter key repeat must never take a new row when
        // another player took the selected item on the previous frame.
        if(Tag>0&&RowAt(Items,Tag)<0)Tag=-1;
    }
}

void FFogPouchView::Sync(ARidgeController& PC)
{
    auto* Ch=PC.Runner();
    auto* M=UFogBuddy::Field(&PC);
    if(!Ch||!M||!Ch->Buddy->Mark.bArmed)return;
    const auto& View=Ch->Buddy->Cargo;
    if(PanelSite>=0&&PanelSite!=View.Site)
    {
        if(auto* P=M->Node(PanelSite))P->SetOpening(0);
        PanelSite=-1;Shown.Reset();Lid=0;
    }
    if(View.Site<0||LastVisit!=View.Visit)bWantClose=false;
    if(View.Site>=0&&!bReceipt&&!bWantClose&&!PC.bLeaveCrew&&!Ch->Buddy->Busy())
    {
        if(LastVisit!=View.Visit)
        {
            LastVisit=View.Visit;Selected=BagSelected=0;
            bBrowse=true;bBag=false;PC.MessageEnd=0;
            PC.ResetHeld();PC.SetCapture(false);
        }
        if(auto* P=M->Node(View.Site))
        {
            Lid=FMath::Min(1.f,Lid+PC.GetWorld()->GetDeltaSeconds()*4.f);
            if(PanelSite!=View.Site||Shown!=View.Shelf)
            {
                FFogCache Open;
                for(const auto& Item:View.Shelf)Open.Contents.Add(Item.Kind);
                P->ShowStock(Open,false);
                PanelSite=View.Site;Shown=View.Shelf;
            }
            P->SetOpening(Lid);
        }
    }
    else if(bBrowse||(bBag&&Ch->Buddy->Busy()))
    {
        bBrowse=bBag=false;
        if(!bReceipt&&!PC.bLeaveCrew)PC.SetCapture(true);
    }
    CheckSelection(View.Shelf,Selected);CheckSelection(View.Bag,BagSelected);
}

bool FFogPouchView::Input(ARidgeController& PC,FKey K)
{
    auto* Ch=PC.Runner();
    auto* Room=UFogParty::Get(PC.GetWorld());
    if(!Ch||!Room)return false;
    auto& Aid=*Ch->Buddy;
    const auto& View=Aid.Cargo;
    if(!bReceipt&&!bBrowse&&!bBag)
    {
        if(K==EKeys::L&&Last.Trip.IsValid()&&(Room->bChoose||Aid.Mark.Outcome==uint8(EFogOutcome::Evacuated)))
        {bReceipt=true;Line=0;PC.SetCapture(false);return true;}
        if(!Room->bLive||!Aid.Mark.bArmed||Aid.Busy()||Aid.Mark.ReloadAt)return false;
        if(K==EKeys::Tab)
        {
            BagSelected=View.Bag.Num()?View.Bag[0].Tag:0;
            bBag=true;PC.ResetHeld();PC.SetCapture(false);
            return true;
        }
        if(K!=EKeys::F)return false;
        if(View.Copy>0&&View.Copy<100)return true;
        const auto* M=UFogBuddy::Field(&PC);
        if(!M||FFogStock::Gate(*M,*Ch)>=0)return false;
        const auto Focus=FogFieldFocus::Crew(*M,*Ch);
        if(Focus.bDesk)
        {
            Aid.Trade(EFogTrade::Copy,0,View.Visit);
            return true;
        }
        if(Focus.Mate>=0)return true;
        const int Site=Focus.Crate;
        if(Site<0)return false;
        Aid.Trade(EFogTrade::Inspect,Site,View.Visit);
        return true;
    }
    if(K==EKeys::Escape||K==EKeys::RightMouseButton||K==EKeys::F||
        (bReceipt&&K==EKeys::L)||(!bBrowse&&K==EKeys::Tab))
    {
        if(bBrowse){bWantClose=true;Aid.Trade(EFogTrade::Close,0,View.Visit);}
        bReceipt=bBrowse=bBag=false;
        PC.SetCapture(Room->bLive);
        return true;
    }
    if(K==EKeys::LeftMouseButton)
    {
        auto* H=Cast<ARidgeHUD>(PC.GetHUD());
        if(!H||PC.PointerDownAt.X<0)return true;
        const FVector2D P=(PC.PointerDownAt-FVector2D(H->Left,H->Top))/H->Scale;
        for(const auto& B:H->Buttons)
        {
            const auto D=P-B.P;
            if(B.Index<=0||D.X<0||D.Y<0||D.X>=B.Size.X||D.Y>=B.Size.Y)continue;
            if(B.Key!=EKeys::Left&&B.Key!=EKeys::Right)continue;
            bBag=B.Key==EKeys::Right;
            if(RowAt(bBag?View.Bag:View.Shelf,B.Index)>=0)(bBag?BagSelected:Selected)=B.Index;
            return true;
        }
        H->DispatchClick(PC.PointerDownAt.X,PC.PointerDownAt.Y);
        return true;
    }
    const int Move=(K==EKeys::Down||K==EKeys::MouseScrollDown)?1:(K==EKeys::Up||K==EKeys::MouseScrollUp)?-1:0;
    if(bReceipt)
    {
        Line=FMath::Clamp(Line+Move,0,FMath::Max(Last.Kept.Num()-Rows,0));return true;
    }
    if(bBrowse&&(K==EKeys::Tab||K==EKeys::Left||K==EKeys::Right))
    {bBag=K==EKeys::Tab?!bBag:K==EKeys::Right;return true;}
    auto& Choice=bBag?BagSelected:Selected;
    const auto& Entries=bBag?View.Bag:View.Shelf;
    const int Index=RowAt(Entries,Choice);
    if(Move&&Entries.Num())
    {
        const int Prev=Index>=0?Index:Move<0?Entries.Num():-1;
        Choice=Entries[FMath::Clamp(Prev+Move,0,Entries.Num()-1)].Tag;
    }
    if(K==EKeys::Enter&&bBrowse&&Index>=0&&View.Site>=0&&View.Visit==LastVisit)
    {
        if(bBag&&Entries[Index].Origin!=View.Site)PC.Notice(TEXT("请回到原箱放回这件物资"));
        else Aid.Trade(bBag?EFogTrade::Return:EFogTrade::Take,Choice,LastVisit);
    }
    return true;
}

bool FFogPouchView::Screen(ARidgeHUD& H,ARidgeController& PC)const
{
    if(!bReceipt&&!bBag&&!bBrowse)return false;
    const auto* Ch=PC.Runner();
    if(!Ch)return false;
    using namespace FogStyle;
    const auto& View=Ch->Buddy->Cargo;
    const bool Split=bBrowse&&!bReceipt;
    const int Visible=Split?Rows:FMath::Clamp(bReceipt?Last.Kept.Num():View.Bag.Num(),1,Rows);
    const float Shorter=(Rows-Visible)*RowH;
    const float W=Split?882.f:556.f,X=(H.Width-W)/2,Y=(H.Height-558+Shorter)/2;
    const float Footer=Y+466-Shorter;
    H.Panel(0,0,H.Width,H.Height,Veil);
    H.Plate(X,Y,W,558-Shorter,Shade,12);
    H.Panel(X,Y,W,3,bReceipt?Brass:Moss);
    H.Glyph(bReceipt?Icon::Gate:Split?Icon::Crate:Icon::Bag,X+25,Y+25,27,bReceipt?Warm:Moss);
    H.Type(bReceipt?TEXT("撤离清单"):Split?TEXT("搜索物资"):TEXT("随行物资"),X+65,Y+38,195,24,Ivory,Heavy);
    H.Type(bReceipt?FString::Printf(TEXT("+%d CR"),Last.Award):
        FString::Printf(TEXT("%d 件    /    %d CR"),View.Bag.Num(),View.Sum()),X+W-302,Y+38,276,22,Warm,Heavy,1);
    H.Panel(X+26,Y+73,W-52,1,Rule);
    const float Col=Split?(W-74)/2:W-52;
    auto List=[&](float L,const TArray<FFogFind>& Items,bool Bag)
    {
        const int Tag=Bag?BagSelected:Selected;
        const int Top=bReceipt?Line:TopRow(Items,Tag);
        const bool Focus=bReceipt||bBag==Bag;
        const auto Tone=Bag?Moss:Warm;
        const auto Head=bReceipt?FString::Printf(TEXT("%s    /    %s侧撤离"),Fog::FieldName(Last.Map),
            Last.Gate==Fog::West?TEXT("西"):TEXT("东")):
            Bag?FString(TEXT("我的背包")):FString::Printf(TEXT("物资箱  %02d    /    %s"),View.Site+1,
                View.Progress>=100?TEXT("搜完"):TEXT("搜索中"));
        H.Type(Head,L,Y+102,Col-108,17,Focus?Ivory:Paper,Heavy);
        H.Type(!Bag&&View.Progress<100?FString::Printf(TEXT("%d%%"),View.Progress):
            Items.Num()?Items.Num()>Rows?FString::Printf(TEXT("%d – %d  /  %d"),Top+1,FMath::Min(Items.Num(),Top+Rows),Items.Num()):FString::Printf(TEXT("%d 件"),Items.Num()):
            FString(TEXT("0")),L+Col-108,Y+102,108,15,Tone,Heavy,1);
        H.Meter(L,Y+123,Col,2,Bag?1.f:View.Progress*.01f,Focus?Tone:Rule);
        for(int R=0;R<Rows&&Items.IsValidIndex(Top+R);++R)
        {
            const auto& Piece=Items[Top+R];
            const float T=Y+135+R*RowH;
            const bool On=!bReceipt&&Focus&&Tag==Piece.Tag;
            H.Panel(L,T,Col,RowH-3,On?SelectedInk:!bReceipt&&H.Over(L,T,Col,RowH-3)?TabFill:SteelPlate);
            if(On)H.Panel(L,T,3,RowH-3,Brass);
            H.Glyph(Category(Piece.Kind),L+17,T+12,26,On?Warm:Tone);
            H.Type(FogStore::Label(Piece.Kind),L+64,T+17,Col-180,17,On?Warm:Ivory,Heavy);
            H.Type(FString::Printf(TEXT("箱 %02d    /    %d 格    %.2f kg"),Piece.Origin+1,FogStore::Area(Piece.Kind),
                        double(FogStore::Mass(Piece.Kind))),L+64,T+36,Col-168,13,Ash);
            H.Type(FString::Printf(TEXT("%d CR"),Piece.Price),L+Col-114,T+25,101,16,Paper,Heavy,1);
            if(!bReceipt)H.Buttons.Add({{L,T},{Col,RowH-3},Bag?EKeys::Right:EKeys::Left,Piece.Tag});
        }
        if(!Items.Num())H.Type(Bag?(bReceipt?TEXT("未携带额外物资"):TEXT("背包里还没有物资")):
            View.Progress<100?TEXT("正在翻找"):TEXT("箱子已空"),L,Y+135+Visible*RowH*.5f,Col,18,Ash,Heavy,.5f);
    };
    if(Split)List(X+26,View.Shelf,false);
    List(X+W-26-Col,bReceipt?Last.Kept:View.Bag,true);
    H.Panel(X+26,Footer,W-52,1,Rule);
    H.Box(X+26,Footer+20,137,48,TEXT("Esc  返回"),EKeys::Escape);
    if(bReceipt)
    {
        const auto& Notes=UFogParty::Get(PC.GetWorld())->Brief;
        const bool Pending=Notes.Log.Pending()||Notes.Retry.IsValid();
        H.Type(!bSaved?TEXT("仅本场可见"):TEXT("含撤离奖励 500 CR"),X+172,Footer+44,162,15,bSaved?Moss:Alert,Heavy,.5f);
        H.Box(X+W-201,Footer+20,175,48,Pending?TEXT("U  待交证据"):TEXT("U  个人任务"),EKeys::U,Pending);
    }
    else if(!Split)H.Type(TEXT("撤离后结算    /    回到原箱可放回"),X+180,Footer+44,W-206,16,Paper,Heavy,1);
    else
    {
        const bool Valid=RowAt(bBag?View.Bag:View.Shelf,bBag?BagSelected:Selected)>=0;
        H.Type(PC.MessageEnd>PC.GetWorld()->GetRealTimeSeconds()?PC.Message:TEXT("Tab  切换    /    方向键或滚轮选择"),
            X+192,Footer+44,W-460,16,Paper,Heavy);
        if(Valid)H.Box(X+W-251,Footer+20,225,48,bBag?TEXT("Enter  放回原箱"):TEXT("Enter  收进背包"),EKeys::Enter,true);
        else H.Type(TEXT("请先选择物品"),X+W-251,Footer+44,225,16,Ash,Heavy,.5f);
    }
    return true;
}
