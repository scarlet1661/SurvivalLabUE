#include "RidgeController.h"
#include "FogAmounts.h"
#include "FogRun.h"
#include "FogService.h"
#include "FogMarkers.h"

int32 ARidgeHUD::FallenPickAt(FVector2D Point)const
{
    int Pick=INDEX_NONE;
    double Best=DBL_MAX;
    for(const auto& Hit:BodyHits)
    {
        const auto Delta=Point-Hit.Pos;
        if(Delta.X<0||Delta.Y<0||Delta.X>=Hit.Size.X||Delta.Y>=Hit.Size.Y)continue;
        const double Distance=(Delta-Hit.Size*.5).SizeSquared();
        if(Distance<Best){Best=Distance;Pick=Hit.Pick;}
    }
    return Pick;
}

int32 ARidgeHUD::FallenPocketAt(FVector2D Point)const
{
    if(FallenPocketSide<=0||BoardPage!=EFogPage::Transfer)return INDEX_NONE;
    const auto At=(Point-FallenPocketOrigin)/FallenPocketSide;
    if(At.X<0||At.Y<0||At.X>=FallenPocketWidth||At.Y>=2)return INDEX_NONE;
    const int Cell=int(At.Y)*FallenPocketWidth+int(At.X);
    return Cell<FallenPocketCount?Cell:INDEX_NONE;
}

void ARidgeHUD::FallenPanel(ARidgeController* PC,AFogRun* Run,float X,float Y)
{
    using namespace FogStyle;
    const auto* Cache=Run->R().Cache(SearchSerial);
    if(!Cache||Cache->FallenId<0)return;
    const bool Reading=!Cache->bSearched;
    const float Progress=FMath::Clamp(Cache->Opening,0.f,1.f);
    const int Selected=PC->SearchPick;
#if !UE_BUILD_SHIPPING
    LitEquipmentSlot=INDEX_NONE;
#endif
    const float Span=453;
    Type(TEXT("搜身"),X,Y+19,93,21,Ivory,Heavy);
    Type(Reading?TEXT("正在检查"):TEXT("穿戴装备"),X+60,Y+20,188,16,Ash);
    Type(Reading?FString::Printf(TEXT("%.1f 秒   /   %d%%"),FogAmount::Tenths(Run->Player().ActivityLeft),FogAmount::Pending(Progress)):
        FString::Printf(TEXT("剩余  %d 件"),SearchItems.Num()),X+260,Y+20,193,16,Reading?Warm:Paper,Body,1);
    Meter(X,Y+38,Span,2,Reading?Progress:1.f,Reading?Brass:Rule);
    Wash(X,Y+45,Span,304,Shade,Carbon,true);
    FVector2D Pins[FogStore::Slots]{};
    const bool Visible=FallenSubject(Run->Node(SearchSerial),X,Y+97,Span,200,Pins);
    if(Reading&&SearchItems.IsEmpty())
    {
        Panel(X,Y+358,Span,147,Shade);
        Type(FString::Printf(TEXT("搜查随身物品     %.1f 秒"),FogAmount::Tenths(Run->Player().ActivityLeft)),X,Y+421,Span,18,Paper,Heavy,.5f);
        Meter(X+96,Y+447,Span-192,3,Progress,Brass);
        return;
    }
    // Pick the closest free edge for each projected part. Keep every item
    // addressable even with a full seven-piece loadout and a tightly curled pose.
    TArray<int,TInlineAllocator<7>> PartsShown;
    for(int I=SearchBoard.Tiles.Num();I<SearchItems.Num();++I)
        if(SearchItems[I].Cell==INDEX_NONE)PartsShown.Add(I);
    auto SlotFor=[&](int I){return FogStore::SlotOf(SearchItems[I].Kind);};
    PartsShown.StableSort([&](int L,int R)
    {
        const auto A=Pins[SlotFor(L)],B=Pins[SlotFor(R)];
        return A.X!=B.X?A.X<B.X:A.Y<B.Y;
    });
    const int Count=PartsShown.Num();
    int Plan=0;
    double Best=DBL_MAX;
    for(int Try=0;Try<(1<<Count);++Try)
    {
        const int Upper=FMath::CountBits64(uint64(Try)),Lower=Count-Upper;
        if(Upper>4||Lower>4||FMath::Abs(Upper-Lower)>1)continue;
        int N[2]={0,0};
        double Cost=0;
        for(int J=0;J<Count;++J)
        {
            const int Row=(Try>>J)&1;
            const FVector2D Pin=Pins[SlotFor(PartsShown[J])];
            const double Band=Span/(Row?Upper:Lower);
            const double Dist=FMath::Max(0.,FMath::Abs(X+Band*(N[Row]++ + .5)-Pin.X)-Band*.29);
            const double Rise=FMath::Abs(Pin.Y-Y-(Row?94:300));
            Cost+=Dist*Dist+Rise*Rise;
        }
        if(Cost<Best){Best=Cost;Plan=Try;}
    }
    FVector2D Marks[FogStore::Slots]{};
    TArray<int,TInlineAllocator<7>> VisibleSlots;
    for(int J=0;J<Count;++J)
    {
        const int S=SlotFor(PartsShown[J]);
        VisibleSlots.Add(S);
        Marks[S]=Pins[S];
    }
    FogMarks::Separate(Marks,VisibleSlots,{X+14,Y+111},{X+Span-14,Y+283});
    const int Upper=FMath::CountBits64(uint64(Plan));
    int Next[2]={0,0};
    for(int J=0;J<Count;++J)
    {
        const int Pick=PartsShown[J],Row=(Plan>>J)&1;
        const float Band=(Span+6)/(Row?Upper:Count-Upper);
        const float D=FMath::Min(182.f,Band-6),V=Y+(Row?45:300);
        const FVector2D Mark=Marks[SlotFor(Pick)];
        const float Base=X+Band*Next[Row]++;
        const float U=FMath::Clamp(float(Mark.X)-D*.5f,Base,Base+Band-D-6);
        BodyHits.Add({{U,V},{D,49},Pick});
        if(Visible)BodyHits.Add({Mark-FVector2D(13,13),{26,26},Pick});
    }
    // Resolve the same visible tile for the detail panel and its leader.
    // Register pocket hits first, but never treat those as equipment cards.
    const int GearHits=BodyHits.Num();
    const auto Pockets=Cache->FallenCarrier();
    const auto Carrier=Pockets.PocketGrid();
    const float SlotSide=FMath::Min(52,166/Carrier.Width);
    const float Base=Y+389;
    FallenPocketOrigin={X,Base};FallenPocketSide=SlotSide;
    FallenPocketCount=Carrier.Capacity;FallenPocketWidth=Carrier.Width;
    for(int Cell=0;Cell<Carrier.Capacity;++Cell)
    {
        const float A=X+SlotSide*(Cell%Carrier.Width),B=Base+SlotSide*(Cell/Carrier.Width);
        Panel(A,B,SlotSide-1,SlotSide-1,SteelPlate);
        Panel(A,B,SlotSide-1,1,Rule);
    }
    int VisibleCells=0;
    for(int I=0;I<Carrier.Tiles.Num();++I)
    {
        const auto& Tile=Carrier.Tiles[I];
        const auto Dim=FogStore::Shape(Tile.Kind,Tile.bTurned);
        const float A=X+SlotSide*(Tile.Cell%Carrier.Width),B=Base+SlotSide*(Tile.Cell/Carrier.Width);
        const int Pick=SearchItems.IndexOfByPredicate([I](const FFogTile& T){return T.Cell==FFogCache::FirstPocket-I;});
        if(Pick<0)continue;
        VisibleCells+=Dim.X*Dim.Y;
        BodyHits.Add({{A,B},{SlotSide*Dim.X,SlotSide*Dim.Y},Pick});
        if(Pick!=DragSearch)DrawTile(Tile,Carrier.Width,X,Base,SlotSide,Selected==Pick,Over(A,B,SlotSide*Dim.X,SlotSide*Dim.Y),false);
    }
    const int Rows=FMath::DivideAndRoundUp(SearchBoard.Capacity,SearchBoard.Width);
    SearchSide=FMath::FloorToFloat(FMath::Min(146.f/SearchBoard.Width,120.f/Rows));
    SearchAt={X+174,Base};
    const int Cell=SearchCellAt(CursorPos);
    const int Hover=Cell>=0?SearchBoard.At(Cell):FallenPickAt(CursorPos);
    const int Read=SearchItems.IsValidIndex(Selected)?Selected:Hover;
    const bool InPouch=SearchItems.IsValidIndex(Read)&&SearchItems[Read].Cell<=FFogCache::FirstPocket;
    const bool InBag=SearchBoard.Tiles.IsValidIndex(Read);
    const int OwnerSlot=InPouch?FogStore::Rig:InBag?FogStore::Pack:INDEX_NONE;
    int Lit=Read;
    if(OwnerSlot>=0)for(int Pick:PartsShown)if(SlotFor(Pick)==OwnerSlot){Lit=Pick;break;}
    FogMarks::FLeaders Links;
    for(const auto& Hit:MakeArrayView(BodyHits).Left(GearHits))
    {
        if(Hit.Size.X<30)continue;
        const int Pick=Hit.Pick;
        const auto& Item=SearchItems[Pick];
        const int K=Item.Kind,Slot=SlotFor(Pick);
        const FVector2D Mark=Marks[Slot];
        const float U=Hit.Pos.X,V=Hit.Pos.Y,D=Hit.Size.X;
        const bool Row=V>Y+160;
        const bool Focus=Lit==Pick;
        const bool Long=Slot==FogStore::Primary;
        if(Visible)
        {
            const float A=FMath::Clamp(float(Mark.X),U+17,U+D-17),B=Row?V:V+49;
            const float L=FMath::Min(13.f,float(FMath::Abs(Mark.Y-B)*.25));
            Links.Add({Mark,{A,B+(Row?-L:L)},{A,B}},Focus?Warm:Long?Brass:Steel,Focus);
#if !UE_BUILD_SHIPPING
            if(Focus)LitEquipmentSlot=Slot;
#endif
        }
        const bool Fresh=Item==Cache->LastFind&&GetWorld()->GetRealTimeSeconds()<Cache->FindUntil;
        Panel(U,V,D,49,Focus||Fresh?SelectedInk:SteelPlate);
        Panel(U,V+(Row?0:47),D,Focus?2:1,Focus?Warm:Rule);
        const float Art=Long?D*.46f:D>140?48.f:36.f;
        if(DragSearch!=Pick)TileModel(FogService::CurrentModel(K,Item.State),U+2,V+3,Art,43,false,false,Item.State.Seated);
        Type(FogStore::Label(K),U+Art+5,V+15,D-Art-9,15,Focus?Warm:Ivory,Heavy);
        const int End=FogStore::Endurance(K);
        Type(End?FString::Printf(TEXT("%d/%d"),FMath::Max(0,End-Item.State.Wear),End):
            FogStore::Name(Slot),U+Art+5,V+34,D-Art-9,14,Focus?Paper:Ash);
    }
    FogInk::FFieldInk Stroke(*this,*Canvas);
    Links.Draw(Stroke);
    Stroke.Render();
    Type(Cache->Rank(FogStore::Rig)?TEXT("胸挂"):Cache->FallenRig>0?TEXT("原胸挂"):TEXT("口袋"),
        X,Y+372,79,16,InPouch?Warm:Ivory,Heavy);
    Type(Cache->Rank(FogStore::Pack)?TEXT("背包"):TEXT("散落物品"),X+174,Y+372,80,16,InBag?Warm:Ivory,Heavy);
    Type(FString::Printf(TEXT("%d / %d 格"),SearchBoard.Used(),SearchBoard.Capacity),X+241,Y+372,80,15,Ash,Body,1);
    Type(FString::Printf(TEXT("%d / %d"),VisibleCells,Carrier.Capacity),X+75,Y+372,91,15,Ash,Body,1);
    const int Landing=FallenPocketAt(CursorPos);
    if(!Reading&&Dragging()&&Landing>=0)
    {
        const int From=SearchItems.IsValidIndex(DragSearch)&&SearchItems[DragSearch].Cell<=FFogCache::FirstPocket?
            FFogCache::FirstPocket-SearchItems[DragSearch].Cell:INDEX_NONE;
        const int Target=Pockets.PocketAnchor(PC->Choice,Landing);
        const bool Fits=Pockets.PocketFits(PC->Choice,Target,From);
        const float W=FogStore::PocketItem(PC->Choice)?FogStore::Area(PC->Choice):1;
        Panel(X+Target%Carrier.Width*SlotSide,Base+Target/Carrier.Width*SlotSide,SlotSide,SlotSide*W,Opacity(Fits?Moss:Alert,.31f));
    }
    DrawGrid(PC,SearchBoard,SearchAt.X,SearchAt.Y,SearchSide,Selected,Brass,false);
    const float Close=X+332;
    Panel(Close,Base,121,116,Shade);
    if(SearchItems.IsValidIndex(Read))
    {
        const auto& Item=SearchItems[Read];
        TileModel(FogService::CurrentModel(Item.Kind,Item.State),Close+7,Base+6,107,78,false,false,Item.State.Seated);
        Type(FogStore::Label(Item.Kind),Close+4,Base+99,113,15,Paper,Heavy,.5f);
    }
    else
    {
        Glyph(Icon::Mouse,Close+46,Base+28,28,Ash);
        Type(TEXT("拖动取放"),Close,Base+83,121,15,Ash,Heavy,.5f);
    }
    Panel(X,Y+514,Span,1,Rule);
    if(SearchItems.IsValidIndex(Read))
    {
        const auto& Item=SearchItems[Read];
        const auto Size=FogStore::Shape(Item.Kind,Item.bTurned);
        Type(FogStore::Label(Item.Kind),X,Y+535,186,17,Ivory,Heavy);
        Type(FString::Printf(TEXT("%d×%d   %.2f kg"),Size.X,Size.Y,FogStore::Mass(Item.Kind)+Item.State.MassDelta()),
            X+190,Y+535,113,15,Ash,Body,1);
        const auto Status=FogStore::Status(Item.Kind,Item.State);
        Type(Status.IsEmpty()?TEXT("拖至背包或穿戴栏"):Status,X,Y+557,303,14,Ash);
        if(SearchItems.IsValidIndex(Selected))Box(X+316,Y+523,137,44,TEXT("3   放入背包"),EKeys::Three,true);
    }
    else
    {
        Type(SearchItems.IsEmpty()?TEXT("已取空"):TEXT("拖至背包或穿戴栏"),X,Y+541,232,17,Paper,Heavy);
        Type(TEXT("R 旋转    /    右键取消"),X+226,Y+541,227,15,Ash,Body,1);
    }
}
