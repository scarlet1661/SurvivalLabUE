#include "FogService.h"
#include "RidgeController.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"

// The three views (field, kit and inspection) share one wardrobe and inventory.
// Rotate the camera around a copy of the field pose. Project attachment points in this view.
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
    const float A=X+19,E=X+428;
    const float Centre=Health?A+185:X+309;
    const float StandX=Centre-185;
    const auto& S=Run->R();
    PaperWindow(X,Y,1298,706,Health?TEXT("健康"):TEXT("随身装备"),
        FString::Printf(TEXT("%s     /     %s"),S.MapId==1?TEXT("沉泵湾"):TEXT("北岭转运站"),*Fog::Time(Run->TimeLeft())));
    Box(X+588,Y+18,182,42,TEXT("L   防具与改装"),EKeys::L);
    if(!Health)Box(X+781,Y+18,156,42,TEXT("E   配装细节"),EKeys::E);
    Box(X+948,Y+18,154,42,Health?TEXT("Tab   背包"):TEXT("B   健康"),Health?EKeys::Tab:EKeys::B,true);
    Box(X+1113,Y+18,161,42,Health?TEXT("B   关闭"):TEXT("Tab   关闭"),Health?EKeys::B:EKeys::Tab);

    if(PC->bFitDrag&&CursorPos.X>=0&&CursorPos.Y>=0)PC->MoveFitDrag(CursorPos);
    Buttons.Add({{Health?A:X+140,T},{Health?394.:356.,Health?583.:442.},EKeys::F12});
    Wash(A,T,Health?390:1260,580,Shade,Carbon,true);
    if(Health)for(int I=0;I<21;++I)
    {
        const float Baseline=T+49+I*24;
        Panel(StandX+10,Baseline,I%5==0?14:5,1,I%5?Rule:Opacity(Ash,.43f));
        Panel(StandX+376-(I%5==0?9:0),Baseline,I%5==0?14:5,1,Rule);
    }
    Type(Ch->IsSilver()?TEXT("SILVER H"):TEXT("行动员    /    06"),StandX+(Health?14:33),T+20,164,16,Paper,Heavy);
    Type(FString::Printf(TEXT("%.1f kg"),W.WornMass()),StandX+(Health?248:228),T+20,124,17,Ash,Dial,1);
    FVector2D Anchor[FogStore::WearSlots]{};
    OutfitSubject(PC,Centre,T+(Health?284:224),Health?527:465,Anchor);
    Anchor[FogStore::OtherPrimary]=OtherPin;
    const float TurnY=T+(Health?550.f:410.f);
    auto OrbitTip=[&]()
    {
        Panel(StandX+65,TurnY-4,218,30,Opacity(Carbon,.92f));
        Glyph(Icon::Mouse,StandX+72,TurnY,20,PC->bFitDrag?Warm:Ash);
        Type(TEXT("拖动旋转     /     Home  复位"),StandX+101,TurnY+11,180,15,Ash);
    };
    if(Health)OrbitTip();
    if(Health)
    {
        Type(TEXT("身体状态"),E+23,T+21,223,22,Ivory,Heavy);
        const float Values[]={W.Link,Ch->Vitals->Status.Stamina,Ch->Vitals->Status.Hydration};
        const TCHAR* Names[]={TEXT("健康"),TEXT("体力"),TEXT("水分")};
        const EFogGlyph Signs[]={Icon::Pulse,Icon::Bolt,Icon::Water};
        for(int I=0;I<3;++I)
        {
            const float H=T+55+77*I;
            const auto Hue=Values[I]<27?Alert:I==2?Steel:Moss;
            Wash(E+22,H,399,70,SteelPlate,Shade);
            Glyph(Signs[I],E+43,H+12,26,Hue);
            Type(Names[I],E+85,H+26,148,19,Paper,Heavy);
            Type(FString::FromInt(FMath::RoundToInt(Values[I])),E+244,H+26,152,26,Ivory,Dial,1);
            Meter(E+44,H+49,350,6,Values[I]/100.f,Hue,10);
        }
        Type(TEXT("防护状态"),E+23,T+310,191,20,Paper,Heavy);
        Type(TEXT("有效等级    /    耐久"),E+218,T+310,187,15,Ash,Body,1);
        const auto& Fabric=Rig.Details[FogStore::Vest];
        for(int I=0;I<4;++I)
        {
            const float H=T+349+34*I;
            const int Section=I==0?FogStore::Helmet:FogStore::Vest;
            const auto& Part=I==3?Fabric.Back:Fabric.Front;
            const int Tier=I<=1?Rig.Rank[Section]:Part.Rank;
            const int Id=Tier>0?(I<=1?FogStore::Kind(Section,Tier):FogStore::PlateKind(Tier)):INDEX_NONE;
            const int Worn=I<=1?Rig.Details[Section].Wear:Part.Wear;
            const int Max=FogStore::Endurance(Id);
            const auto Hue=!Max?Ash:Worn==Max?Alert:Worn*2>=Max?Warm:Paper;
            Type(I==0?TEXT("头盔"):I==1?TEXT("衣身"):I==2?TEXT("前板"):TEXT("后板"),E+35,H,55,16,Paper);
            Type(Max?FogStore::Label(Id):FString(TEXT("空")),E+102,H,130,16,Hue);
            if(Max)Type(FString::Printf(TEXT("%d 级       %d / %d"),FogStore::Effective(Id,Worn),Max-Worn,Max),E+241,H,160,17,Hue,Body,1);
            Panel(E+24,H+17,389,1,Rule);
        }
        if(W.LastFamily>=0)
        {
            Type(FString::Printf(TEXT("上次受击    %s    /    %s    /    %s"),FogStore::ZoneName(EFogZone(W.LastZone)),
                FogStore::Series(W.LastFamily).Name,W.LastStopped?W.bLastThrough?TEXT("穿透"):TEXT("防护生效"):TEXT("无减免")),
                E+30,T+507,384,17,Paper,Heavy);
            Type(FString::Printf(TEXT("生命 −%d      防具减免 %d"),W.LastDamage,W.LastStopped),E+30,T+541,384,17,Warm);
        }
        else Type(TEXT("本次行动尚未受击"),E+30,T+520,381,16,Ash);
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
    const bool Worn=FMath::IsWithin(PC->WearPick,0,FogStore::WearSlots);
    const int Tier=Worn?Rig.Rank[PC->WearPick]:0;
    const int K=Worn?(Tier>0?FogStore::Kind(PC->WearPick,Tier):INDEX_NONE):
        Quick?Rig.Pouches[PC->ReservePick]:InBag?PC->Choice:INDEX_NONE;
    const bool Gear=FogStore::IsGear(K);
    const int Slot=Worn?FogStore::FamilySlot(PC->WearPick):Gear?FogStore::SlotOf(K):INDEX_NONE;
    const int Rank=Worn?Tier:Gear?FogStore::GradeOf(K):0;
    const bool Locked=Slot==FogStore::Safe&&Rig.Rank[FogStore::Safe];
    const bool Goods=K>=0&&K<Fog::Slots;
    const bool Ammo=FogStore::IsMag(K)||FogStore::IsBox(K);
    const bool Drink=K==FogStore::Water,Heal=K==FogStore::Patch;
    const bool CanDiscard=K>=0&&K!=FogStore::Echo&&K!=FogStore::Belt&&!(Worn&&Locked);
    const bool CanUse=Worn?Tier>0&&!Locked&&Slot!=FogStore::Pack:
        Gear?!Locked&&((Slot==FogStore::Primary&&!Rig.Rank[FogStore::OtherPrimary])||Rig.Rank[Slot]!=Rank||(InBag&&Grid.Tiles[Pick].State!=Rig.Details[Slot])):Quick?W.bHasPack:Ammo||Goods||Drink||Heal;
    // The figure is the junction. Wearables sit on its left, containers on
    // its right. Each grid shares the origin, border and hit region of its owner.
    using namespace FogStore;
    const int PackRank=Rig.Rank[FogStore::Pack],RigRank=Rig.Rank[FogStore::Rig],SafeRank=Rig.Rank[FogStore::Safe];
    const int PocketSpace=RigCells(RigRank);
    const bool Legacy=!SafeRank&&(PC->Voyage()->Ledger.Locker||S.bPractice);
    const int BaseSpace=W.bHasPack?PackSize(PackRank):0;
    const int Extra=FMath::Max(0,Grid.Capacity-BaseSpace);
    const int Rows=FMath::Max(1,FMath::DivideAndRoundUp(Grid.Capacity,Grid.Width));
    const float Cell=FMath::Min(56.f,FMath::FloorToFloat(282.f/Rows));
    const float U=X+500,M=517,Right=X+1030,Wide=249;
    const float GX=U+360-Cell*Grid.Width*.5f,GY=T+153-Cell*Rows*.5f;
    const float QT=T+316,ST=T+455;
    const int BodySlots[]={Helmet,Headset,Mask,Vest};
    struct FMount {float X,Y,W,H; FLinearColor Color;};
    FMount Mount[WearSlots];
    for(int J=0;J<4;++J)Mount[BodySlots[J]]={A,T+J*112.f,117.f,104.f,Steel};
    for(int Card=0;Card<2;++Card)Mount[Rig.PrimaryAt(Card)]={A+Card*240.f,T+448,230,132,Brass};
    Mount[FogStore::Pack]={U,T,M,306,Moss};
    Mount[FogStore::Rig]={U,QT,M,129,Steel};
    Mount[FogStore::Safe]={U,ST,M,125,Brass};
    const int QK=Quick?FogStore::Rig:INDEX_NONE;
    const int Source=Worn?PC->WearPick:InBag?FogStore::Pack:QK;
    int Hot=INDEX_NONE;
    double NearSq=14.*14.;
    for(int I=0;I<WearSlots;++I)
    {
        const auto& Boxed=Mount[I];
        if(Over(Boxed.X,Boxed.Y,Boxed.W,Boxed.H)){Hot=I;break;}
        if(!Rig.Rank[I]||PC->bFitDrag)continue;
        const double D2=(CursorPos-Anchor[I]).SizeSquared();
        if(D2<NearSq){Hot=I;NearSq=D2;}
    }
    if(Hot<0)Hot=Source;
    const bool Dropping=Dragging()&&Source>=0;
    auto Focused=[&](int I){return Hot==I||(Dropping&&Source==I);};
    auto Container=[](int I){return I==FogStore::Pack||I==FogStore::Rig||I==FogStore::Safe;};
    auto AccentFor=[&](int I)
    {
        if(Focused(I))return Warm;
        if(FamilySlot(I)==Slot&&InBag)return Moss;
        if(!Rig.Rank[I]&&I!=FogStore::Rig&&!(I==FogStore::Safe&&Legacy))return Ash;
        return Mount[I].Color;
    };
    // Project anchors every frame, including during manual rotation. End the
    // line at the model plate, never in the middle of a draggable cell.
    for(int Pass=0;Pass<2;++Pass)for(int I=0;I<WearSlots;++I)
    {
        const auto& Rec=Mount[I];
        const bool Focus=Focused(I),ToRight=Container(I);
        if(bool(Pass)!=Focus)continue;
        const bool Pocket=I==FogStore::Rig&&!RigRank;
        if(!Rig.Rank[I]&&!Pocket&&!Focus)continue;
        if(I==FogStore::Safe&&!SafeRank)continue;
        if(FamilySlot(I)==Primary&&!Rig.Rank[I])continue;
        FVector2D P=Anchor[I];
        if(Pocket)P=Anchor[FogStore::Safe]+FVector2D(3,13);
        if(P.X<X+123||P.X>U||P.Y<T||P.Y>T+580)continue;
        if(FamilySlot(I)==Primary)
        {
            const auto Hue=AccentFor(I);
            const float End=FMath::Clamp(float(P.X),Rec.X+23.f,Rec.X+Rec.W-23.f);
            const float Knee=FMath::Min(Rec.Y-17.f,float(P.Y)+29.f);
            const float Gain=Focus?1.f:Hot>=0?.08f:.27f;
            const FLinearColor Stroke(Hue.R*Gain,Hue.G*Gain,Hue.B*Gain);
            Ink(P.X,P.Y,P.X,Knee,Stroke,Focus?2:1);
            Ink(P.X,Knee,End,Rec.Y-12,Stroke,Focus?2:1);
            Ink(End,Rec.Y-12,End,Rec.Y,Stroke,Focus?2:1);
            Panel(End-3,Rec.Y-3,6,5,Opacity(Hue,Focus?1.f:.6f));
            Panel(P.X-3,P.Y-3,6,6,Carbon);Panel(P.X-2,P.Y-2,4,4,Hue);
            continue;
        }
        const float Dest=ToRight?Rec.X:Rec.X+Rec.W;
        const float Mid=Rec.Y+Rec.H*.5f;
        const float Sign=ToRight?1.f:-1.f;
        const float End=Dest-17*Sign;
        const float Fan=FMath::Clamp(float(FMath::Abs(End-P.X))*.25f,7.f,39.f);
        const float Knee=P.X+Fan*Sign;
        const float Bend=P.Y+FMath::Clamp(float(Mid-P.Y)*.23f,-Fan,Fan);
        auto Stroke=[&](FLinearColor Hue,float Weight)
        {
            Ink(P.X,P.Y,Knee,Bend,Hue,Weight);
            if(I==FogStore::Safe)
            {
                // Route past the narrow gutter beside both cards.
                Ink(Knee,Bend,Dest-6,T+403,Hue,Weight);
                Ink(Dest-6,T+403,Dest-6,Mid,Hue,Weight);
                Ink(Dest-6,Mid,Dest,Mid,Hue,Weight);
            }
            else
            {
                Ink(Knee,Bend,End,Mid,Hue,Weight);
                Ink(End,Mid,Dest,Mid,Hue,Weight);
            }
        };
        const auto Hue=AccentFor(I);
        if(Focus)Stroke(Carbon,4);
        const float Gain=Focus?1.f:Hot>=0?.105f:ToRight?.55f:.20f;
        Stroke(FLinearColor(Hue.R*Gain,Hue.G*Gain,Hue.B*Gain),Focus?2.2f:ToRight?1.35f:1.f);
        const float D=Focus?6:ToRight?4:2.4f;
        Panel(P.X-D-1,P.Y-D-1,D*2+2,D*2+2,Carbon);
        Panel(P.X-D,P.Y-D,D*2,D*2,Opacity(Hue,Hot<0||Focus?1.f:.58f));
        if(ToRight||Focus)Panel(P.X-D+2,P.Y-D+2,D*2-4,D*2-4,Carbon);
        Panel(Dest-3,Mid-4,6,8,Hue);
    }
    OrbitTip();
    auto Ticks=[&](float PX,float PY,int Level,FLinearColor Tone)
    {
        for(int J=0;J<3;++J)Panel(PX+J*7,PY,5,9,J<Level?Tone:Rule);
    };
    for(int I:BodySlots)
    {
        const auto& Rec=Mount[I];
        const int Level=Rig.Rank[I];
        const bool Focus=Focused(I);
        const auto Tint=AccentFor(I);
        const auto H=Rec.Y;
        Wash(A,H,Rec.W,Rec.H,Focus?SelectedInk:Level?SteelPlate:Shade,Shade,true);
        Panel(A+Rec.W-2,H,2,Rec.H,Focus?Tint:Level?Opacity(Tint,.5f):Rule);
        Type(FogStore::Name(I),A+9,H+14,73,14,Focus?Warm:Ash);
        if(Level)
        {
            if(I==Helmet||I==Vest)
            {
                const int Id=Kind(I,Level),N=Endurance(Id),Wear=Rig.Details[I].Wear;
                const int Class=Effective(Id,Wear);
                Type(FString::Printf(TEXT("%d 级"),Class),A+75,H+14,34,14,Class?Moss:Alert,Heavy,1);
                Meter(A+9,H+82,99,2,float(N-Wear)/N,Wear*2>N?Warm:Moss);
            }
            else Ticks(A+88,H+10,Level,Tint);
            Model(OutfitModel(I,Level,Rig.RifleStyle(),Rig.ViewStyle()),A+25,H+21,67);
            Type(Variant(I,Level),A+3,H+93,110,15,Paper,Heavy,.5f);

        }
        else
        {
            Panel(A+49,H+55,18,1,Rule);Panel(A+58,H+46,1,18,Rule);
            Type(TEXT("空槽"),A+3,H+92,110,14,Ash,Body,.5f);
        }
        Buttons.Add({{A,H},{Rec.W,Rec.H},EKeys::BackSpace,I});
    }
    for(int Card=0;Card<2;++Card)
    {
        const int I=Rig.PrimaryAt(Card);
        const auto& Rect=Mount[I];
        const bool Target=InBag&&Slot==Primary&&(Rig.Rank[I]!=Rank||Rig.Details[I]!=Grid.Tiles[Pick].State);
        PrimaryCard(Rig,&W,Card,Rect.X,Rect.Y,Rect.W,Rect.H,Focused(I),Target);
    }
    auto Frame=[&](int I,float WearWidth)
    {
        const auto& Rec=Mount[I];
        const auto Tint=AccentFor(I);
        const bool Focus=Focused(I);
        Wash(U,Rec.Y,M,Rec.H,Focus?SelectedInk:SteelPlate,Shade);
        Panel(U,Rec.Y,3,Rec.H,Tint);
        Panel(U,Rec.Y,M,1,Opacity(Tint,Focus?.95f:.33f));
        Panel(U,Rec.Y+Rec.H-1,M,1,Opacity(Tint,Focus?.95f:.33f));
        if(Focus)Panel(U+M-2,Rec.Y,2,Rec.H,Tint);
        Panel(U-5,Rec.Y+Rec.H*.5f-5,10,10,Tint);
        Panel(U-2,Rec.Y+Rec.H*.5f-2,4,4,Carbon);
        Buttons.Add({{U,Rec.Y},{WearWidth,Rec.H},EKeys::BackSpace,I});
    };
    auto Join=[&](float From,float To,float PY,FLinearColor Hue)
    {
        if(To-From<8)return;
        Panel(From,PY,To-From,1.5f,Hue);
        Panel(To-2,PY-8,2,17,Hue);
    };
    Frame(FogStore::Pack,201);
    const auto PackTint=AccentFor(FogStore::Pack);
    Glyph(Icon::Bag,U+16,T+13,21,PackTint);
    Type(TEXT("背包"),U+43,T+24,93,17,PackTint,Heavy);
    if(PackRank)
    {
        Ticks(U+169,T+20,PackRank,PackTint);
        Type(Variant(FogStore::Pack,PackRank),U+17,T+54,178,21,Ivory,Heavy);
        Model(OutfitModel(FogStore::Pack,PackRank),U+30,T+67,147);
        Join(U+174,GX-6,T+153,PackTint);
        Type(FString::Printf(TEXT("%d / %d 格"),Grid.Used(),Grid.Capacity),U+17,T+229,176,21,Ivory,Heavy);
        const FString Added=Extra?FString::Printf(TEXT("本体 %d   +  扩展 %d"),BaseSpace,Extra):
            FString::Printf(TEXT("本体 %d 格"),BaseSpace);
        Type(Added,U+17,T+254,178,15,Extra?Warm:Ash);
        Meter(U+17,T+271,172,3,Bag->Kg()/FMath::Max(Bag->MaxKg,1.f),PackTint);
        Type(FString::Printf(TEXT("%.1f / %.0f kg"),Bag->Kg(),Bag->MaxKg),U+17,T+289,180,15,Paper);
        if(!SoundLayout)Type(TEXT("物资排布异常，请整理"),U+216,T+152,288,16,Alert,Body,.5f);
    }
    else
    {
        Glyph(Icon::Bag,U+54,T+93,98,Faint);
        Type(TEXT("未穿戴背包"),U+13,T+226,176,18,Ash,Heavy,.5f);
        Glyph(Icon::Grid,U+326,T+85,58,Faint);
        Type(TEXT("暂无储物格"),U+214,T+171,285,21,Paper,Heavy,.5f);
        Type(TEXT("穿上背包后展开"),U+214,T+204,285,16,Ash,Body,.5f);
    }
    Frame(FogStore::Rig,130);
    const auto RigTint=AccentFor(FogStore::Rig);
    if(RigRank)
    {
        Model(OutfitModel(FogStore::Rig,RigRank),U+12,QT+7,101);
        Ticks(U+57,QT+106,RigRank,RigTint);
    }
    else
    {
        Glyph(Icon::Layers,U+31,QT+22,65,RigTint);
        Type(TEXT("衣物自带"),U+7,QT+104,110,15,Paper,Heavy,.5f);
    }
    const float PouchX=U+135;
    Type(RigRank?Variant(FogStore::Rig,RigRank):TEXT("衣服口袋"),PouchX,QT+25,159,19,Ivory,Heavy);
    Type(FString::Printf(TEXT("%d / %d 格    ·    备用 %d 发"),Rig.Used(),PocketSpace,W.Bullets()),
        PouchX+148,QT+25,220,16,RigTint,Heavy,1);
    PouchStrip(PC,Run,PouchX,QT+49,368);
    Join(U+106,PouchX-5,QT+76,RigTint);
    Meter(PouchX,QT+112,QuickWidth-2,2,float(Rig.Used())/PocketSpace,RigTint,PocketSpace);

    Frame(FogStore::Safe,211);
    const auto SafeTint=AccentFor(FogStore::Safe);
    const float VX=U+218;
    if(SafeRank)
    {
        Model(OutfitModel(FogStore::Safe,SafeRank),U+6,ST+18,85);
        Type(Variant(FogStore::Safe,SafeRank),U+91,ST+40,121,17,Ivory,Heavy);
        Ticks(U+95,ST+62,SafeRank,SafeTint);
        const int VaultCap=SafeCells(SafeRank);
        SafeBoard=FFogGrid(SafeWidth(SafeRank),VaultCap);
        if(ensure(SafeBoard.Restore(W.Vault)))
        {
            SafeSide=46;
            SafeAt={VX,ST+(125-46*(VaultCap/SafeBoard.Width))*.5};
            DrawGrid(PC,SafeBoard,SafeAt.X,SafeAt.Y,SafeSide,INDEX_NONE,SafeTint,false);
            for(const auto& Obj:W.Vault)
            {
                const auto D=Shape(Obj.Kind,Obj.bTurned);
                Buttons.Add({SafeAt+FVector2D(Obj.Cell%SafeBoard.Width,Obj.Cell/SafeBoard.Width)*SafeSide,
                    {D.X*SafeSide,D.Y*SafeSide},EKeys::F11,Obj.Kind});
            }
        }
        Join(U+168,VX-6,ST+66,SafeTint);
        const float SX=U+369;
        Type(FString::Printf(TEXT("%d / %d 格"),SafeBoard.Used(),VaultCap),SX,ST+32,136,19,SafeTint,Heavy);
        Type(TEXT("撤离失败仍保留"),SX,ST+64,136,15,Paper);
        Type(W.SafeCount()?TEXT("点击放回背包"):TEXT("拖入物资保护"),SX,ST+91,138,14,Ash);
    }
    else
    {
        Glyph(Icon::BoxLock,U+28,ST+36,55,Legacy?Brass:Faint);
        Type(Legacy?TEXT("基地保险仓"):TEXT("保险箱空槽"),U+91,ST+43,118,18,Paper,Heavy);
        Type(Legacy?TEXT("保一件物资"):TEXT("未穿戴"),U+91,ST+79,113,15,Ash);
        const bool Saved=Legacy&&W.Protected>=0;
        Panel(VX,ST+21,284,82,Shade);
        if(Saved)
        {
            Model(FogStore::Model(W.Protected),VX+9,ST+26,69);
            Type(FogStore::Label(W.Protected),VX+86,ST+44,179,18,Ivory,Heavy);
            Type(TEXT("点击取消保护"),VX+86,ST+78,186,15,Ash);
            Buttons.Add({{VX,ST+21},{284,82},EKeys::F11,W.Protected});
        }
        else Type(Legacy?TEXT("选中物资后按 Enter 保护"):TEXT("穿戴保险箱或解锁基地保险仓"),
            VX+5,ST+62,274,16,Ash,Body,.5f);
    }

    // Show the selected item at full scale with its actual parent container.
    // Action hit boxes stay stationary when a drag starts or a slot changes.
    const bool Info=PC->bItemInfo;
    const bool HasItem=K>=0||Worn;
    const bool StoragePick=Worn&&Container(Slot);
    Wash(Right,T,Wide,399,Info?SelectedInk:SteelPlate,Shade,true);
    Panel(Right,T,Wide,2,Source>=0?Mount[Source].Color:Rule);
    const float C=Right+13;
    if(HasItem)
    {
        const auto ParentSlot=Worn?FString(TEXT("穿戴    /    "))+FogStore::Name(Slot):Quick?
            (RigRank?Variant(FogStore::Rig,RigRank):FString(TEXT("衣服口袋"))):Variant(FogStore::Pack,PackRank);
        Type(ParentSlot,C,T+22,223,15,Paper);
        const FFogSpec Spec=Worn?Rig.Details[PC->WearPick]:InBag?Grid.Tiles[Pick].State:FFogSpec{};
        if(K>=0||Tier)Model(Worn?OutfitModel(Slot,Tier,Spec.Mod,Spec.Sight):FogService::CurrentModel(K,Spec),Right+71,T+34,108);
        else Glyph(Icon::Layers,Right+94,T+55,60,Faint);
        Type(Worn?(Tier?Variant(Slot,Tier):FString(TEXT("空槽"))):FogStore::Label(K),C,T+160,223,20,Ivory,Heavy,.5f);
        const auto Dim=Shape(K,InBag&&Grid.Tiles[Pick].bTurned);
        if(K>=0)
        {
            const FString What=Gear?FString(FogStore::Name(Slot)):Ammo?TEXT("快取"):Goods?TEXT("物资"):Drink||Heal?TEXT("补给"):TEXT("随身");
            Type(What+FString::Printf(TEXT("    %d×%d    %.2f kg"),Dim.X,Dim.Y,Mass(K)+Spec.MassDelta()),C,T+189,223,15,Ash,Body,.5f);
        }
        const FString Effect=Locked&&Worn?TEXT("行动中锁定    ·    失败保留"):
            Worn&&Slot==FogStore::Pack&&Tier>0?TEXT("放下时包含包内所有物资"):
            K>=0&&(Endurance(K)||(Slot==Primary&&Gear))?FogStore::Status(K,Spec):
            Worn||Gear?FogStore::Effect(Slot,Rank):
            Goods?FString::Printf(TEXT("估值 %s    ·    持有 %d 件"),*Credit(Fog::Goods(K).Value),W.Count(K)):
            Ammo?FogStore::Status(K,{}):IsInsert(K)&&InBag?FogStore::Status(K,Grid.Tiles[Pick].State):
            Heal?TEXT("恢复 42 点健康"):Drink?TEXT("补充水分和体力"):
            K==FogStore::Belt?TEXT("随主手装备一同卸下"):K==FogStore::Echo?TEXT("需携带至交付点"):TEXT("中转箱可交接或放下");
        Type(Effect,C,T+222,222,15,Info?Warm:Moss,Heavy,.5f);
        FString Note=K>=0?FogWorks::ShortGoal(PC->Voyage()->Ledger,&W,K):FString();
        if(Worn&&Slot==Primary&&Rig.Rank[OtherPrimary])Note=PC->WearPick==OtherPrimary?TEXT("单击切换    /    拖动移位"):TEXT("3    切换主武器");
        else if(Gear&&Slot==Vest)Note=FString::Printf(TEXT("前板 %d    后板 %d    L 整备"),Spec.Front.Left(),Spec.Back.Left());
        else if(IsLens(K))Note=TEXT("L    瞄具栏");
        else if(IsPlate(K))Note=TEXT("L    选择前板或后板");
        else if(Info&&Goods)Note=FogWorks::Uses(K);
        else if(Info)Note=Gear&&!Worn?FString(TEXT("当前    "))+Variant(Slot,Rig.Rank[Slot]):
            K>=0&&K<Owned?FString(TEXT("回收    "))+Credit(Resale(K)):FString(TEXT("不可出售"));
        else if(Note.IsEmpty()&&StoragePick&&Slot==FogStore::Pack&&W.bHasPack)
            Note=FString::Printf(TEXT("基础 %d    改造 %d    接力 %d    外挂 %d"),BaseSpace,PC->Voyage()->Ledger.Tier*3,
                PC->Voyage()->Ledger.BonusSpace(),W.Module==Fog::Carrier?5:0);
        else if(Note.IsEmpty())Note=TEXT("右键查看详情");
        Type(Note,C,T+250,223,14,Ash,Body,.5f);
        if(IsLens(K))Box(C,T+282,223,43,TEXT("Enter    查看瞄具"),EKeys::Enter,true);
        else if(IsPlate(K))Box(C,T+282,223,43,TEXT("Enter    选择插槽"),EKeys::Enter,true);
        else if(CanUse)
        {
            const auto Verb=Worn?TEXT("收进背包"):Quick?TEXT("收进背包"):Gear?Rig.Rank[Slot]?TEXT("更换"):TEXT("穿戴"):
                Ammo?TEXT("转至快取"):Goods?W.Protected==K?TEXT("取消保护"):TEXT("保护"):Drink?TEXT("饮用"):TEXT("使用");
            Box(C,T+282,223,43,FString(TEXT("Enter   "))+Verb,EKeys::Enter,true);
        }
    }
    else
    {
        // Show actions instead of repeating the backpack model.
        Type(TEXT("随身补给"),C,T+25,144,18,Paper,Heavy);
        Glyph(Icon::Patch,Right+209,T+14,20,Moss);
        for(int I=0;I<2;++I)
        {
            const int Count=I?Water:Med;
            const auto TopY=T+49+I*65;
            const auto Action=I?EKeys::T:EKeys::Four;
            Panel(C,TopY,223,59,Count&&Over(C,TopY,223,59)?TabFill:Shade);
            if(Count)
            {
                Model(FogStore::Model(I?FogStore::Water:FogStore::Patch),C+4,TopY+3,53);
                Buttons.Add({{C,TopY},{223,59},Action});
            }
            else Glyph(I?Icon::Water:Icon::Patch,C+15,TopY+14,30,Faint);
            Type(I?TEXT("水袋"):TEXT("急救包"),C+62,TopY+21,96,16,Count?Ivory:Ash,Heavy);
            Type(I?TEXT("T    饮用"):TEXT("4    使用"),C+62,TopY+42,96,14,Count?Moss:Faint);
            Type(FString::Printf(TEXT("× %d"),Count),C+161,TopY+31,47,17,Count?Paper:Ash,Heavy,1);
        }
        const FString Work=FogWorks::ShortGoal(PC->Voyage()->Ledger,&W,INDEX_NONE,S.bPractice);
        Panel(C,T+191,223,1,Rule);
        if(!Work.IsEmpty())
        {
            Type(TEXT("备料目标"),C,T+215,220,15,Ash);
            Type(Work,C,T+243,223,16,Warm,Heavy);
        }
        else
        {
            Type(TEXT("背包余量"),C,T+216,112,15,Ash);
            Type(W.bHasPack?FString::Printf(TEXT("%d 格"),Grid.Capacity-Grid.Used()):TEXT("未穿戴"),C+115,T+216,108,18,
                W.bHasPack?Moss:Ash,Heavy,1);
            if(W.bHasPack)
                Meter(C,T+241,223,5,float(Grid.Capacity-Grid.Used())/FMath::Max(Grid.Capacity,1),Moss,Grid.Width);
        }
        Type(TEXT("右键  详情"),C,T+284,112,15,Ash);
        Type(TEXT("R  旋转物品"),C+113,T+284,110,15,Ash,Body,1);
    }
    DiscardAt={Right+44,T+340};
    if(CanDiscard)Box(DiscardAt.X,DiscardAt.Y,161,43,Worn&&Slot==FogStore::Pack?TEXT("Del   放下整包"):TEXT("Del   放下"),EKeys::Delete);
    else
    {
        Panel(DiscardAt.X,DiscardAt.Y,161,43,Shade);
        Type(TEXT("拖到这里放下"),Right+12,T+361,225,15,Ash,Body,.5f);
    }
    if(Dragging()&&OverDiscard(CursorPos))Panel(DiscardAt.X,DiscardAt.Y,161,43,Opacity(CanDiscard?Warm:Alert,.29f));
    Box(Right,T+412,80,40,TEXT("I  补匣"),EKeys::I);
    Box(Right+84,T+412,81,40,Quick?TEXT("V  收纳"):TEXT("V  快取"),EKeys::V,Quick&&W.bHasPack);
    Box(Right+169,T+412,80,40,TEXT("O  整理"),EKeys::O);
    Panel(Right,T+464,Wide,1,Rule);
    Type(TEXT("行动物资"),Right,T+482,104,17,Paper,Heavy);
    Type(Credit(W.Value()),Right+99,T+482,148,20,W.Value()?Warm:Ash,Dial,1);
    Type(FString::Printf(TEXT("%d 区   ·   %d 种"),W.CountAreas(),W.Variety()),Right,T+510,117,14,Ash);
    Type(W.bEcho?TEXT("携带回声匣"):TEXT("无回声匣"),Right+119,T+510,128,14,W.bEcho?Warm:Ash,Body,1);
    if(W.bMail)Box(Right,T+534,Wide,43,TEXT("8   放下中转箱"),EKeys::Eight);
    else Type(W.Order==2?TEXT("联运已签收"):W.Order==1?TEXT("等待回执 B"):
        W.Module>=0?Fog::Recipe(W.Module).Name:TEXT("联运未登记"),Right,T+553,Wide,16,W.Order?Moss:Ash);
    if(SoundLayout)DrawGrid(PC,Grid,GX,GY,Cell,InBag?Pick:INDEX_NONE,PackTint,true,BaseSpace);
}
