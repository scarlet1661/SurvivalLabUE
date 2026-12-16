#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"

void ARidgeHUD::FogInventory(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    auto& W=Run->Player();auto* Ch=W.Body.Get();
    const auto* Bag=Ch->Pack();
    const float X=(Width-1298)*.5f,Y=(Height-706)*.5f;
    const float A=X+23,B=X+397,C=X+821,T=Y+91;
    const bool Trade=PC->Page==EFogPage::Transfer;
    const auto* Bin=Trade?Run->R().Cache(Run->Near(W)):nullptr;
    const auto& Rig=W.Worn;
    const bool FromQuick=Rig.Pouches.IsValidIndex(PC->ReservePick);
    const int Chosen=FromQuick?INDEX_NONE:PC->Choice;
    const auto& S=Run->R();
    PaperWindow(X,Y,1298,706,Trade?TEXT("搜取物资"):TEXT("随身装备"),
        Trade?(Bin?Bin->bSupply?FString(TEXT("到站补给")):Fog::Site(Bin->Serial):FString(TEXT("不在箱旁"))):
        (Ch->IsSilver()?FString(TEXT("SILVER H")):FString(TEXT("06    /    行动员"))));
    if(!Trade)Box(B+200,Y+18,182,42,TEXT("E    人物配装"),EKeys::E,true);
    Glyph(Icon::Wallet,C+10,Y+29,23,Ash);
    Type(TEXT("物资估值"),C+41,Y+40,81,16,Paper);
    Type(Credit(W.Value()),C+122,Y+40,142,22,Ivory,Dial,1);
    Box(C+304,Y+18,147,42,Trade?TEXT("G    关闭"):TEXT("Tab    关闭"),Trade?EKeys::G:EKeys::Tab);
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
        if(FromQuick)Pick=INDEX_NONE;
        else if(!Grid.Tiles.IsValidIndex(Pick)||Grid.Tiles[Pick].Kind!=Chosen)
            Pick=Grid.Tiles.IndexOfByPredicate([&](const auto& V){return V.Kind==Chosen;});
        Type(FString::Printf(TEXT("%d / %d 格"),Grid.Used(),Grid.Capacity),A+75,T+20,118,16,Paper);
        Type(FString::Printf(TEXT("%.1f / %.0f kg"),Bag->Kg(),Bag->MaxKg),A+180,T+20,152,17,
            Bag->Kg()>=Bag->MaxKg-.6?Warm:Paper,Body,1);
        Meter(A,T+41,333,3,Bag->Kg()/FMath::Max(Bag->MaxKg,1.f),Moss);
        if(Grid.Tiles.IsValidIndex(Pick))
        {
            const int Id=Grid.Tiles[Pick].Kind;
            const auto Dim=FogStore::Shape(Id,Grid.Tiles[Pick].bTurned);
            Type(FogStore::Label(Id),A,T+495,191,17,Ivory,Heavy);
            Type(FString::Printf(TEXT("%d×%d   %.2f kg"),Dim.X,Dim.Y,FogStore::Mass(Id)),A+180,T+495,156,16,Ash,Body,1);
        }
        else Type(TEXT("拖动放置    /    拖动时 R 旋转"),A,T+494,333,16,Ash);
        Box(A,T+525,157,43,TEXT("O   整理"),EKeys::O);
        if(!FromQuick)Box(A+168,T+525,167,43,Trade?TEXT("Del   放回"):TEXT("Del   放下"),EKeys::Delete);
    }
    else
    {
        Panel(A,T+60,335,405,Shade);
        Glyph(Icon::Bag,A+136,T+174,62,Faint);
        Type(TEXT("未装备背包"),A+10,T+277,315,21,Paper,Heavy,.5f);
        Type(Bin&&Bin->Rank(1)?TEXT("按 2 装备箱内背包"):TEXT("可从物资箱或对手处获得"),A+10,T+316,315,16,Ash,Body,.5f);
    }
    const bool FromBag=Grid.Tiles.IsValidIndex(PC->BagPick)&&Grid.Tiles[PC->BagPick].Kind==Chosen;
    const bool Ready=FromBag&&FogStore::IsGear(Chosen);
    Type(TEXT("穿戴"),B,T+19,80,21,Ivory,Heavy);
    Type(Ready?TEXT("拖到对应位置换装"):W.Module<0?FString(TEXT("点击穿戴件可卸下")):FString(Fog::Recipe(W.Module).Name),
        B+98,T+20,286,15,Ready?Moss:Ash,Body,1);
    for(int I=0;I<FogStore::Slots;++I)
    {
        float U=B+I%2*196,D=T+48+I/2*59;
        const int Rank=Rig.Rank[I];
        const bool Target=Ready&&FogStore::SlotOf(Chosen)==I&&FogStore::GradeOf(Chosen)!=Rank;
        const bool Hot=Over(U,D,189,54);
        Panel(U,D,189,54,Hot?TabFill:Target?SelectedInk:Rank?SteelPlate:Shade);
        if(Hot||Target)Panel(U,D,3,54,Target?Moss:Brass);
        Buttons.Add({{U,D},{189,54},EKeys::BackSpace,I});
        if(Rank)Model(FogStore::OutfitModel(I,Rank),U+3,D+2,49);
        else
        {
            Panel(U+3,D+3,48,48,Opacity(Carbon,.56f));
            Panel(U+20,D+26,14,2,Target?Moss:Ash);
            Panel(U+26,D+20,2,14,Target?Moss:Ash);
        }
        Type(FogStore::Variant(I,Rank),U+55,D+17,124,16,Rank?Ivory:Ash,Heavy);
        const FString Line=I==0&&Rank?FString::Printf(TEXT("%s   %d / 12"),FogStore::Grade(Rank),W.Charge):
            I==2&&Rank?FString::Printf(TEXT("护甲  %d"),FMath::CeilToInt(W.Shield)):FString(FogStore::Grade(Rank));
        const auto Tip=Target?(Rank?TEXT("更换"):TEXT("穿戴")):!Rank?TEXT("拖入穿戴"):
            I==FogStore::Safe?TEXT("行动中锁定"):I==FogStore::Pack||Rank<0?TEXT("可用同类替换"):TEXT("卸入背包");
        Type(Hot?FString(Tip):Line,U+55,D+39,124,14,Hot?Warm:Rank>0?Moss:Rank<0?Warm:Ash);
    }
    const int Space=FogStore::RigCells(Rig.Rank[FogStore::Rig]);
    Type(Rig.Rank[FogStore::Rig]?TEXT("胸挂快取"):TEXT("口袋快取"),B,T+308,163,17,Paper,Heavy);
    Type(FString::Printf(TEXT("%d / %d 格   ·   备用 %d 发"),Rig.Used(),Space,W.Bullets()),
        B+155,T+308,229,15,Ash,Body,1);
    const float Each=FMath::Min(59.f,385.f/Space);
    QuickAt=FVector2D(B,T+330);QuickWidth=Space*Each;
    const bool ToQuick=DragIndex!=INDEX_NONE&&(FogStore::IsMag(Chosen)||FogStore::IsBox(Chosen));
    int Spent=0;
    for(int I=0;I<Space;++I)Panel(B+I*Each,T+330,Each-2,55,SteelPlate);
    for(int I=0;I<Rig.Pouches.Num();++I)
    {
        const int K=Rig.Pouches[I];
        const float U=B+Spent*Each,L=Each*FogStore::Area(K)-2;
        const bool Picked=PC->ReservePick==I,Hover=Over(U,T+330,L,55);
        Panel(U,T+330,L,55,Picked?SelectedInk:Hover?Opacity(Moss,.28f):TabFill);
        Panel(U,T+330,L,Picked?3:2,Picked?Brass:Hover?Ivory:Moss);
        if(Picked){Panel(U,T+330,2,55,Brass);Panel(U+L-2,T+330,2,55,Brass);Panel(U,T+383,L,2,Brass);}
        const float D=FMath::Min(53.f,L);
        Model(FogStore::Model(K),U+(L-D)*.5,T+331,D);
        Panel(U+L-20,T+366,20,19,Veil);
        Type(LexToString(FogStore::Rounds(K)),U+L-20,T+375,19,14,Ivory,Dial,.5f);
        Buttons.Add({{U,T+330},{L,55},EKeys::F7,I});
        Spent+=FogStore::Area(K);
    }
    if(ToQuick&&OverQuick(CursorPos))
        Panel(B,T+330,QuickWidth-2,55,Opacity(Rig.Used()+FogStore::Area(Chosen)<=Space?Moss:Alert,.34f));
    if(FromQuick&&QuickWidth<240)
        Type(FogStore::Label(Rig.Pouches[PC->ReservePick]),B+QuickWidth+8,T+358,377.f-QuickWidth,16,Paper,Heavy);
    Box(B,T+394,125,37,TEXT("I  补备用匣"),EKeys::I);
    Box(B+131,T+394,129,37,FromQuick?TEXT("V  转至背包"):TEXT("V  转至快取"),EKeys::V,FromQuick&&W.bHasPack);
    if(FromQuick)Box(B+266,T+394,119,37,Trade?TEXT("Del  放回"):TEXT("Del  放下"),EKeys::Delete);
    else Type(TEXT("点击或拖动"),B+266,T+412,119,15,Ash,Body,.5f);
    const int Rank=Rig.Rank[FogStore::Safe];
    const bool Legacy=PC->Voyage()->Ledger.Locker||S.bPractice;
    Type(Rank?TEXT("保险箱"):TEXT("基地保险仓"),B,T+466,178,18,Ivory,Heavy);
    Type(FString::Printf(TEXT("保护 %d 件"),W.SafeCount()),B+186,T+466,196,16,W.SafeCount()?Moss:Ash,Body,1);
    if(Rank)
    {
        FFogGrid Secure(FogStore::SafeWidth(Rank),FogStore::SafeCells(Rank));
        if(ensure(Secure.Restore(W.Vault)))DrawGrid(PC,Secure,B,T+491,45,-1,Moss,false);
        for(const auto& Obj:W.Vault)
        {
            const auto D=FogStore::Shape(Obj.Kind,Obj.bTurned);
            Buttons.Add({{B+Obj.Cell%Secure.Width*45,T+491+Obj.Cell/Secure.Width*45},{D.X*45.,D.Y*45.},EKeys::F11,Obj.Kind});
        }
        Type(TEXT("失败仍保留"),B+157,T+508,205,16,Moss);
        Type(TEXT("点击物品可放回背包"),B+157,T+538,218,15,Ash);
    }
    else
    {
        Type(!Legacy?FString(TEXT("需装备保险箱或解锁基地保险仓")):W.Protected>=0?
            FString(Fog::Goods(W.Protected).Title)+TEXT("    × 1"):FString(TEXT("可标记一件物资")),B,T+518,374,16,Ash);
    }

    if(Trade&&Bin)
    {
        auto List=Bin->Picks();
        if(!List.Contains(Chosen)&&Chosen>=0&&Chosen<Fog::Slots&&W.Count(Chosen))List.Add(Chosen);
        const int Index=List.IndexOfByKey(Chosen);
        const int First=FMath::Clamp(Index-2,0,FMath::Max(0,List.Num()-5));
        Type(TEXT("箱内与掉落"),C,T+19,182,21,Ivory,Heavy);
        Type(FString::Printf(TEXT("%d / %d    ← →"),FMath::Max(0,Index+1),List.Num()),C+205,T+19,243,16,Paper,Body,1);
        for(int I=0;I<5;++I)
        {
            const float TopY=T+48+I*60;
            if(!List.IsValidIndex(First+I)){Panel(C,TopY,453,55,Opacity(Shade,.4f));continue;}
            const int K=List[First+I];
            const bool Equipment=FogStore::IsGear(K);
            const int N=Bin->StockCount(K);
            Panel(C,TopY,453,55,Shade);SelectRow(C,TopY,453,55,K,Chosen);
            Model(FogStore::Model(K),C+7,TopY+2,51);
            Type(FogStore::Label(K),C+68,TopY+17,253,17,K==Chosen?Warm:Ivory,Heavy);
            const auto D=FogStore::Shape(K);
            Type(FString::Printf(TEXT("%d × %d    %.2f kg"),D.X,D.Y,FogStore::Mass(K)),C+68,TopY+39,149,14,Ash);
            if(Equipment&&Rig.Rank[FogStore::SlotOf(K)]!=FogStore::GradeOf(K))
                Type(!Rig.Rank[FogStore::SlotOf(K)]?TEXT("可穿戴"):FogStore::SlotOf(K)==FogStore::Safe?
                    TEXT("仅收纳"):TEXT("可换装"),C+264,TopY+27,102,16,Moss);
            else Type(Credit(FogStore::Resale(K)),C+234,TopY+28,124,16,Ash,Body,1);
            Type(FString::Printf(TEXT("× %d"),N),C+371,TopY+28,64,17,N?Ivory:Ash,Body,1);
        }
        if(List.IsEmpty())Type(TEXT("已取空"),C,T+141,445,18,Ash,Body,.5f);
        const int Extras=Bin->Equipment&W.MissingGear();
        Box(C,T+353,221,36,TEXT("1   装备步枪"),EKeys::One,Extras&Fog::LinkUnit);
        Box(C+232,T+353,221,36,TEXT("2   装备背包"),EKeys::Two,Extras&Fog::FieldPack);
        const bool Gear=FogStore::IsGear(Chosen);
        const int Slot=Gear?FogStore::SlotOf(Chosen):0;
        const bool Filled=Gear&&Rig.Rank[Slot];
        const bool Wear=Gear&&Rig.Rank[Slot]!=FogStore::GradeOf(Chosen)&&!(Filled&&Slot==FogStore::Safe);
        const bool Quick=FogStore::IsMag(Chosen)||FogStore::IsBox(Chosen);
        const bool Available=FromBag||Bin->StockCount(Chosen)>0;
        const TCHAR* Verb=Wear?Filled?TEXT("Enter   更换"):TEXT("Enter   穿戴"):Gear?
            TEXT("Enter   装入背包"):Quick?TEXT("Enter   收到快取区"):TEXT("Enter   取一件");
        const FKey Confirm=FromBag&&Quick?EKeys::V:Gear&&!Wear?EKeys::Three:EKeys::Enter;
        const bool MoveBack=FromBag||(!Quick&&!Gear);
        if(FromQuick)
        {
            Type(FogStore::Label(Rig.Pouches[PC->ReservePick]),C,T+419,213,18,Paper,Heavy);
            Type(TEXT("已选快取物品"),C+230,T+419,221,17,Moss,Body,1);
        }
        else
        {
            Box(C,T+399,221,41,FromBag&&Quick?TEXT("V   移至快取"):Verb,Confirm,Available&&(!FromBag||Quick||Wear));
            Box(C+232,T+399,221,41,MoveBack?TEXT("Del   放回"):TEXT("3   装进背包"),MoveBack?EKeys::Delete:EKeys::Three);
        }
        if(Run->MailAt(Bin->Serial))Box(C,T+449,453,39,TEXT("8    接走中转箱    /    2 格   1.4 kg"),EKeys::Eight,true);
        else if(FromQuick)Type(W.bHasPack?TEXT("拖至背包空格    /    R 旋转"):TEXT("未装备背包，可直接放回容器"),C,T+469,451,16,Ash);
        else if(Gear)Type(FogStore::Effect(Slot,FogStore::GradeOf(Chosen))+
            (Wear&&Filled?(FromBag?TEXT("    /    原件放回背包"):TEXT("    /    原件留在箱中")):TEXT("")),C,T+469,453,16,Paper);
        else Type(TEXT("左右或滚轮选物品    /    备用装备放进背包"),C,T+469,454,15,Ash);
        ActionButton(C,T+501,453,58,Extras?TEXT("F   装备空槽并收取物资"):TEXT("F   收取可装物资"),EKeys::F);
    }
    else
    {
        Type(TEXT("身体状态"),C,T+19,236,21,Ivory,Heavy);
        Type(Ch->IsSilver()?TEXT("SILVER H"):TEXT("行动员 06"),C+273,T+19,174,16,Ash,Body,1);
        const float Values[]={W.Link,W.Shield,Ch->Vitals->Status.Stamina,Ch->Vitals->Status.Hydration};
        const TCHAR* Names[]={TEXT("健康"),TEXT("护甲"),TEXT("体力"),TEXT("水分")};
        const EFogGlyph Signs[]={Icon::Link,Icon::Shield,Icon::Bolt,Icon::Water};
        for(int I=0;I<4;++I)
        {
            const float D=T+73+I*38;
            const auto Hue=I==1||I==3?Steel:Values[I]<27?Alert:Moss;
            Glyph(Signs[I],C,D-10,20,Hue);
            Type(Names[I],C+27,D,62,16,Paper);
            Meter(C+89,D-3,296,6,Values[I]/100.f,Hue,10);
            Type(FString::FromInt(FMath::RoundToInt(Values[I])),C+389,D,60,21,Ivory,Dial,1);
        }
        Box(C,T+226,220,42,FString::Printf(TEXT("H   急救包   × %d"),Bag->Pieces(ERidgeItem::Patch)),EKeys::H);
        Box(C+231,T+226,220,42,FString::Printf(TEXT("T   水袋   × %d"),Bag->Pieces(ERidgeItem::Canteen)),EKeys::T);
        Box(C,T+277,451,40,TEXT("X   线轴 + 电芯    制作急救包"),EKeys::X,W.Count(0)>W.ProtectedCount(0)&&W.Count(2)>W.ProtectedCount(2));
        if(W.bMail)Box(C,T+329,451,39,TEXT("8    放下中转箱"),EKeys::Eight);
        else Type(FString::Printf(TEXT("已取货 %d 区    /    %d 种物资"),W.CountAreas(),W.Variety()),C,T+349,441,16,Ash);
        Type(W.bEcho?TEXT("携带回声匣"):TEXT("无回声匣"),C,T+391,200,16,W.bEcho?Warm:Ash);
        Type(W.Order==2?TEXT("联运已签收"):W.Order==1?TEXT("等待回执 B"):TEXT("联运未登记"),C+211,T+391,238,16,W.Order?Moss:Ash,Body,1);
        Panel(C,T+419,451,1,Rule);
        const bool Good=Chosen>=0&&Chosen<Fog::Slots&&W.Count(Chosen)>0;
        Type(FromQuick?FogStore::Label(Rig.Pouches[PC->ReservePick]):
            Good||Grid.Tiles.IsValidIndex(Pick)?FogStore::Label(Chosen):FString(TEXT("选择物品")),C,T+450,285,21,Ivory,Heavy);
        if(Good)Type(FString::Printf(TEXT("持有 %d 件"),W.Count(Chosen)),C+291,T+450,158,17,Ash,Body,1);
        if(FromQuick)
        {
            const int QuickItem=Rig.Pouches[PC->ReservePick];
            const auto Size=FogStore::Shape(QuickItem);
            Type(FString::Printf(TEXT("%d × %d    %.2f kg"),Size.X,Size.Y,FogStore::Mass(QuickItem)),C+265,T+450,184,16,Ash,Body,1);
            Type(W.bHasPack?TEXT("拖至背包空格    /    R 旋转"):TEXT("未装备背包，可放到脚边"),C,T+508,449,16,Ash);
        }
        else if(Good)ActionButton(C,T+501,451,58,Rank||Legacy?
            W.ProtectedCount(Chosen)&&W.ProtectedCount(Chosen)==W.Count(Chosen)?TEXT("Enter  取消保护"):TEXT("Enter  放入保险箱"):
            TEXT("未装备保险箱"),EKeys::Enter);
        else if(Chosen==FogStore::Water||Chosen==FogStore::Patch)
            Box(C,T+501,451,58,Chosen==FogStore::Water?TEXT("T  喝水"):TEXT("H  急救"),Chosen==FogStore::Water?EKeys::T:EKeys::H);
        else if(FogStore::IsGear(Chosen)&&Grid.Tiles.IsValidIndex(Pick))
        {
            const int I=FogStore::SlotOf(Chosen),Q=FogStore::GradeOf(Chosen);
            Type(FogStore::Effect(I,Q),C,T+480,451,15,Ash);
            const bool Locked=Rig.Rank[I]&&I==FogStore::Safe;
            const bool Same=Rig.Rank[I]==Q;
            Box(C,T+506,451,53,Locked?TEXT("保险箱出发后锁定"):Same?TEXT("已穿戴同款"):
                Rig.Rank[I]?TEXT("Enter   换装并收好原件"):TEXT("Enter   穿戴"),EKeys::Enter,!Locked&&!Same);
        }
        else if(FogStore::IsMag(Chosen)||FogStore::IsBox(Chosen))
            Box(C,T+501,451,58,TEXT("V    转至快取区"),EKeys::V);
        else Type(TEXT("点击背包物品或用左右键选择，拖动可调整位置。"),C,T+522,451,17,Ash);
    }
    if(W.bHasPack)DrawGrid(PC,Grid,Origin,T+58,Cell,Pick,Steel);
}
