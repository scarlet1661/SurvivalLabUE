#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"

// The three views (field, kit and inspection) share one wardrobe and inventory.
// Project the animated mannequin before routing the leaders to the slot column.
void ARidgeHUD::FieldKit(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const auto& W=Run->Player();
    auto* Ch=W.Body.Get();
    if(!Ch||!Ch->Pack()||!Ch->Vitals)return;
    const auto* Bag=Ch->Pack();
    const auto& Rig=W.Worn;
    const int Med=Bag->Pieces(ERidgeItem::Patch),Water=Bag->Pieces(ERidgeItem::Canteen);
    const bool Health=PC->Page==EFogPage::Health;
    const float X=(Width-1298)*.5f,Y=(Height-706)*.5f,T=Y+91;
    const float A=X+19,E=X+428,R=X+675,B=X+966;
    const float Centre=A+185;
    const auto& S=Run->R();
    PaperWindow(X,Y,1298,706,Health?TEXT("健康"):TEXT("随身装备"),
        FString::Printf(TEXT("%s     /     %s"),S.MapId==1?TEXT("沉泵湾"):TEXT("北岭转运站"),*Fog::Time(Run->TimeLeft())));
    if(!Health)Box(X+781,Y+18,156,42,TEXT("E   配装细节"),EKeys::E);
    Box(X+948,Y+18,154,42,Health?TEXT("Tab   背包"):TEXT("B   健康"),Health?EKeys::Tab:EKeys::B,true);
    Box(X+1113,Y+18,161,42,Health?TEXT("B   关闭"):TEXT("Tab   关闭"),Health?EKeys::B:EKeys::Tab);

    if(PC->bFitDrag&&CursorPos.X>=0&&CursorPos.Y>=0)PC->MoveFitDrag(CursorPos);
    Buttons.Add({{A,T},{394,583},EKeys::F12});
    Wash(A,T,390,580,Shade,Carbon,true);
    for(int I=0;I<21;++I)
    {
        const float Baseline=T+49+I*24;
        Panel(A+10,Baseline,I%5==0?14:5,1,I%5?Rule:Opacity(Ash,.43f));
        Panel(A+376-(I%5==0?9:0),Baseline,I%5==0?14:5,1,Rule);
    }
    Type(Ch->IsSilver()?TEXT("SILVER H"):TEXT("行动员    /    06"),A+14,T+20,164,16,Paper,Heavy);
    Type(FString::Printf(TEXT("%.1f kg"),Rig.Load()),A+248,T+20,124,17,Ash,Dial,1);
    FVector2D Anchor[FogStore::Slots]{};
    OutfitSubject(PC,Centre,T+284,527,Anchor);
    Glyph(Icon::Mouse,A+72,T+550,20,PC->bFitDrag?Warm:Ash);
    Type(TEXT("拖动旋转     /     Home  复位"),A+101,T+561,261,15,Ash);
    if(Health)
    {
        Type(TEXT("身体状态"),E+23,T+21,223,22,Ivory,Heavy);
        const float Values[]={W.Link,W.Shield,Ch->Vitals->Status.Stamina,Ch->Vitals->Status.Hydration};
        const TCHAR* Names[]={TEXT("健康"),TEXT("护甲"),TEXT("体力"),TEXT("水分")};
        const EFogGlyph Signs[]={Icon::Pulse,Icon::Shield,Icon::Bolt,Icon::Water};
        for(int I=0;I<4;++I)
        {
            const float H=T+62+122*I;
            const auto Hue=I==1?Steel:Values[I]<27?Alert:I==3?Steel:Moss;
            Wash(E+22,H,399,105,SteelPlate,Shade);
            Glyph(Signs[I],E+43,H+21,30,Hue);
            Type(Names[I],E+85,H+37,148,21,Paper,Heavy);
            Type(FString::FromInt(FMath::RoundToInt(Values[I])),E+244,H+36,152,31,Ivory,Dial,1);
            Meter(E+44,H+73,350,8,Values[I]/100.f,Hue,10);
        }
        const float C=E+459;
        Type(TEXT("随身补给"),C,T+21,220,22,Ivory,Heavy);
        for(int I=0;I<2;++I)
        {
            const float H=T+62+I*160;
            const int Count=I?Water:Med;
            Panel(C,H,385,147,Shade);
            Model(FogStore::Model(I?FogStore::Water:FogStore::Patch),C+3,H+8,124);
            Type(I?TEXT("水袋"):TEXT("急救包"),C+142,H+27,145,20,Ivory,Heavy);
            Type(FString::Printf(TEXT("× %d"),Count),C+286,H+27,78,18,Count?Moss:Ash,Body,1);
            Type(I?TEXT("补充水分和体力"):TEXT("完成治疗后恢复 42 点健康"),C+142,H+59,227,16,Ash);
            Box(C+142,H+87,223,43,I?TEXT("T   饮用"):TEXT("4   使用"),I?EKeys::T:EKeys::Four,Count>0);
        }
        const bool Ready=W.Count(0)>W.ProtectedCount(0)&&W.Count(2)>W.ProtectedCount(2);
        Type(TEXT("应急制作"),C,T+412,221,20,Paper,Heavy);
        Type(TEXT("纤维线轴  ×1     +     旧式电芯  ×1"),C,T+454,377,17,Ready?Moss:Ash);
        Box(C,T+491,385,42,TEXT("X   制作急救包"),EKeys::X,Ready);
        return;
    }

    FFogGrid Grid(FogStore::BagWidth,W.bHasPack?Bag->Capacity:0);
    const bool SoundLayout=Run->FitBag(W,Grid)&&W.Layout==Grid.Tiles;
    const int Pick=PC->BagPick;
    const bool InBag=SoundLayout&&Grid.Tiles.IsValidIndex(Pick)&&Grid.Tiles[Pick].Kind==PC->Choice;
    const bool Quick=Rig.Pouches.IsValidIndex(PC->ReservePick);
    const bool Worn=FMath::IsWithin(PC->WearPick,0,FogStore::Slots);
    const int Tier=Worn?Rig.Rank[PC->WearPick]:0;
    const int K=Worn?(Tier>0?FogStore::Kind(PC->WearPick,Tier):INDEX_NONE):
        Quick?Rig.Pouches[PC->ReservePick]:InBag?PC->Choice:INDEX_NONE;
    const bool Gear=FogStore::IsGear(K);
    const int Slot=Worn?PC->WearPick:Gear?FogStore::SlotOf(K):INDEX_NONE;
    const int Rank=Worn?Tier:Gear?FogStore::GradeOf(K):0;
    const bool Locked=Slot==FogStore::Safe&&Rig.Rank[FogStore::Safe];
    const bool Goods=K>=0&&K<Fog::Slots;
    const bool Ammo=FogStore::IsMag(K)||FogStore::IsBox(K);
    const bool Drink=K==FogStore::Water,Heal=K==FogStore::Patch;
    const bool CanDiscard=K>=0&&K!=FogStore::Echo&&K!=FogStore::Belt&&!(Worn&&Locked);
    const bool CanUse=Worn?Tier>0&&!Locked&&Slot!=FogStore::Pack:
        Gear?!Locked&&Rig.Rank[Slot]!=Rank:Quick?W.bHasPack:Ammo||Goods||Drink||Heal;
    Type(TEXT("穿戴"),E,T+15,96,20,Ivory,Heavy);
    Type(W.Module>=0?Fog::Recipe(W.Module).Name:TEXT(""),E+91,T+15,128,15,Ash,Body,1);
    constexpr int Order[]={FogStore::Helmet,FogStore::Headset,FogStore::Mask,FogStore::Pack,
        FogStore::Vest,FogStore::Rig,FogStore::Primary,FogStore::Safe};
    static_assert(UE_ARRAY_COUNT(Order)==FogStore::Slots);
    const float Step=68;
    // Keep slots stable while the body rotates. A near-socket hover is a
    // highlight only: dragging anywhere on the model must still rotate it.
    int Hot=INDEX_NONE;
    double Nearest=14.*14.;
    for(int J=0;J<FogStore::Slots;++J)
    {
        const int I=Order[J];
        if(Over(E,T+38+Step*J,220,61)){Hot=I;break;}
        if(PC->bFitDrag||!Rig.Rank[I])continue;
        const double Dist=(CursorPos-Anchor[I]).SizeSquared();
        if(Dist<Nearest){Hot=I;Nearest=Dist;}
    }
    if(Hot<0)Hot=InBag?Slot:PC->WearPick;
    // Draw the selected path last so a crossing never covers the highlighted socket.
    for(int Pass=0;Pass<=1;++Pass)for(int J=0;J<FogStore::Slots;++J)
    {
        const int I=Order[J],Grade=Rig.Rank[I];
        const float H=T+38+Step*J;
        const bool Target=InBag&&Slot==I;
        const bool Focus=Hot==I;
        if(Focus!=bool(Pass))continue;
        const auto Base=J<3?Steel:J<6?Moss:Brass;
        const auto Accent=Target?Moss:Focus?Warm:Grade?Base:Ash;
        const float Mid=H+30;
        if((Grade||Focus)&&Anchor[I].X>A&&Anchor[I].X<E)
        {
            const auto P=Anchor[I];
            const auto Hue=Opacity(Accent,Focus?.98f:Hot>=0?.09f:.34f);
            const float Weight=Focus?2.f:1.f;
            // Fan out immediately; avoid eight lines sharing the same
            // horizontal track across the face of a prone character.
            const float Port=E-17.f;
            const float DX=Port-P.X,DY=Mid-P.Y;
            const float Spread=FMath::Clamp(DX*.38f,0.f,55.f);
            const float Turn=P.X+Spread;
            const float Lane=P.Y+FMath::Clamp(DY*.49f,-Spread*1.62f,Spread*1.62f);
            if(Focus)
            {
                Ink(P.X,P.Y,Turn,Lane,Carbon,4.f);
                Ink(Turn,Lane,Port,Mid,Carbon,4.f);
            }
            Ink(P.X,P.Y,Turn,Lane,Hue,Weight);
            Ink(Turn,Lane,Port,Mid,Hue,Weight);
            Ink(Port,Mid,E,Mid,Hue,Weight);
            const float Node=Focus?6.f:3.5f;
            Panel(P.X-Node,P.Y-Node,2*Node,2*Node,Carbon);
            Panel(P.X-Node+1.5f,P.Y-Node+1.5f,2*Node-3,2*Node-3,Opacity(Accent,Focus||Hot<0?1.f:.4f));
            if(Focus)Panel(P.X-2,P.Y-2,4,4,Carbon);
            Panel(E-4,Mid-4,8,8,Accent);
        }
        Panel(E,H,220,61,Focus?SelectedInk:Grade?SteelPlate:Shade);
        if(Focus||Grade)Panel(E,H,2,61,Accent);
        Buttons.Add({{E,H},{220,61},EKeys::BackSpace,I});
        if(Grade)
        {
            Model(FogStore::OutfitModel(I,Grade),E+6,H+1,59);
            Type(FogStore::Variant(I,Grade),E+71,H+19,142,17,Ivory,Heavy);
            const FString Sub=I==FogStore::Primary?FString::Printf(TEXT("%s     %d / 12"),FogStore::Name(I),W.Charge):
                FString(FogStore::Name(I))+TEXT("   ·   ")+FogStore::Grade(Grade);
            Type(Sub,E+71,H+43,143,14,Focus?Warm:Paper);
        }
        else
        {
            Panel(E+17,H+12,37,37,Opacity(Rule,.62f));Panel(E+28,H+30,15,1,Accent);Panel(E+35,H+23,1,15,Accent);
            Type(FogStore::Name(I),E+71,H+30,143,17,Focus?Warm:Ash);
        }
    }
    Panel(R-14,T+3,1,570,Rule);
    Type(TEXT("背包"),R,T+15,74,20,Ivory,Heavy);
    Type(FString::Printf(TEXT("%d / %d 格"),Grid.Used(),Grid.Capacity),R+85,T+15,180,16,Ash,Body,1);
    const int Rows=FMath::Max(1,(Grid.Capacity+Grid.Width-1)/Grid.Width);
    const float Cell=FMath::Min(54.f,FMath::FloorToFloat(359.f/Rows));
    const float Origin=R+(270-Cell*Grid.Width)*.5f;
    Panel(R,T+39,270,359,Shade);
    if(!W.bHasPack)
    {
        Glyph(Icon::Bag,R+107,T+165,56,Faint);
        Type(TEXT("未穿戴背包"),R,T+246,270,19,Paper,Heavy,.5);
    }
    else if(!SoundLayout)Type(TEXT("物资排布异常，请整理"),R,T+219,270,16,Alert,Body,.5);
    else
    {
        Meter(R,T+405,270,3,Bag->Kg()/FMath::Max(Bag->MaxKg,1.f),Moss);
        Type(FString::Printf(TEXT("%.1f  /  %.0f kg"),Bag->Kg(),Bag->MaxKg),R,T+427,156,16,Paper);
        Type(Credit(W.Value()),R+142,T+427,128,16,W.Value()>0?Warm:Ash,Dial,1);
    }
    QuickPanel(PC,Run,B,T-292,307);
    Panel(B,T+309,307,1,Rule);
    Type(TEXT("行动物资"),B,T+333,131,17,Ivory,Heavy);
    Type(FString::Printf(TEXT("%d 区    ·    %d 种"),W.CountAreas(),W.Variety()),B+144,T+333,161,15,Paper,Body,1);
    Type(W.bEcho?TEXT("携带回声匣"):TEXT("无回声匣"),B,T+365,149,15,W.bEcho?Warm:Ash);
    Type(W.Order==2?TEXT("联运已签收"):W.Order==1?TEXT("等待回执 B"):TEXT("联运未登记"),B+131,T+365,174,15,W.Order?Moss:Ash,Body,1);
    if(W.bMail)Box(B,T+388,307,44,TEXT("8   放下中转箱"),EKeys::Eight);
    else Type(TEXT("拖动放置    /    R  旋转物品"),B,T+415,297,15,Ash);

    const float D=T+453;
    const bool Info=PC->bItemInfo;
    Wash(R,D,598,125,Info?SelectedInk:SteelPlate,Shade);
    Panel(R,D,598,1,Info?Brass:Rule);
    if(K>=0||Worn)
    {
        if(K>=0||Tier)Model(Worn?FogStore::OutfitModel(Slot,Tier):FogStore::Model(K),R+3,D+6,101);
        Type(Worn?FogStore::Variant(Slot,Tier):FogStore::Label(K),R+109,D+22,288,20,Ivory,Heavy);
        const auto Dim=FogStore::Shape(K,InBag&&Grid.Tiles[Pick].bTurned);
        FString Where=Worn?TEXT("穿戴"):Quick?(Rig.Rank[FogStore::Rig]?TEXT("胸挂"):TEXT("口袋")):TEXT("背包");
        if(Gear||Worn)Where+=TEXT("   /   ")+FString(FogStore::Name(Slot));
        else if(Ammo)Where+=TEXT("   /   快取");
        else if(Goods)Where+=TEXT("   /   物资");
        else Where+=Drink||Heal?TEXT("   /   补给"):TEXT("   /   随身");
        if(K>=0)Where+=FString::Printf(TEXT("    %d×%d    %.2f kg"),Dim.X,Dim.Y,FogStore::Mass(K));
        Type(Where,R+109,D+52,291,15,Paper);
        const FString Effect=Locked&&Worn?TEXT("行动中锁定    ·    失败保留"):
            Worn&&Slot==FogStore::Pack&&Tier>0?TEXT("放下时包含包内所有物资"):
            Worn||Gear?FogStore::Effect(Slot,Rank):
            Goods?FString::Printf(TEXT("估值 %s    ·    持有 %d 件"),*Credit(Fog::Goods(K).Value),W.Count(K)):
            Ammo?FString::Printf(TEXT("快取区    %d 格    ·    余量 %d"),FogStore::Area(K),FogStore::Rounds(K)):
            Heal?TEXT("恢复 42 点健康"):Drink?TEXT("补充水分和体力"):
            K==FogStore::Belt?TEXT("随主手装备一同卸下"):K==FogStore::Echo?TEXT("需携带至交付点"):TEXT("中转箱可交接或放下");
        Type(Effect,R+109,D+81,291,16,Info?Warm:Moss);
        if(Info)
        {
            const auto Note=Gear&&!Worn?FString(TEXT("当前    "))+FogStore::Variant(Slot,Rig.Rank[Slot]):
                K>=0&&K<FogStore::Owned?FString(TEXT("回收    "))+Credit(FogStore::Resale(K)):FString(TEXT("不可出售"));
            Type(Note,R+109,D+107,288,14,Ash);
        }
        else Type(TEXT("右键查看详情"),R+109,D+107,288,14,Ash);
        if(CanUse)
        {
            const auto Verb=Worn?TEXT("收进背包"):Quick?TEXT("收进背包"):Gear?Rig.Rank[Slot]?TEXT("更换"):TEXT("穿戴"):
                Ammo?TEXT("转至快取"):Goods?W.Protected==K?TEXT("取消保护"):TEXT("保护"):Drink?TEXT("饮用"):TEXT("使用");
            Box(R+423,D+13,161,43,FString(TEXT("Enter   "))+Verb,EKeys::Enter,true);
        }
    }
    else
    {
        Glyph(Icon::Grid,R+24,D+40,40,Ash);
        Type(TEXT("选择一件物品"),R+85,D+43,289,20,Paper,Heavy);
        Type(TEXT("右键查看用途和对应栏位"),R+85,D+79,309,16,Ash);
    }
    DiscardAt={R+423,D+68};
    if(CanDiscard)Box(R+423,D+68,161,43,Worn&&Slot==FogStore::Pack?TEXT("Del   放下整包"):TEXT("Del   放下"),EKeys::Delete);
    else Type(TEXT("放下物品"),R+423,D+90,161,15,Ash,Body,.5);
    if(Dragging()&&OverDiscard(CursorPos))Panel(R+423,D+68,161,43,Opacity(CanDiscard?Warm:Alert,.29f));
    if(SoundLayout)DrawGrid(PC,Grid,Origin,T+39,Cell,InBag?Pick:INDEX_NONE,Steel);
}
