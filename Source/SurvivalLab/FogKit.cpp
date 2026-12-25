#include "FogService.h"
#include "FogAmounts.h"
#include "RidgeController.h"
#include "FogOrigin.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogMarkers.h"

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
    const int Med=W.AvailableCare(FogStore::Patch),Water=W.AvailableCare(FogStore::Water);
    const bool Health=PC->Page==EFogPage::Health;
    const float X=(Width-1298)*.5f,Y=(Height-706)*.5f,T=Y+91;
    const float A=X+19;
    const float Centre=X+309;
    const float StandX=Centre-185;
    const auto& S=Run->R();
    PaperWindow(X,Y,1298,706,Health?TEXT("健康"):TEXT("随身装备"),FString());
    KitTabs(PC,X,Y);

    if(PC->bFitDrag&&CursorPos.X>=0&&CursorPos.Y>=0)PC->MoveFitDrag(CursorPos);
    if(Health){HealthView(PC,Run,X,T);return;}
    Buttons.Add({{X+140,T},{356.,442.},EKeys::F12});
    Wash(A,T,1260,580,Shade,Carbon,true);
    Type((Ch==PC->Runner()?UFogOrigin::Badge(*PC,Ch->IsSilver()?TEXT("SILVER H"):TEXT("行动员    /    06")):FString(Ch->IsSilver()?TEXT("SILVER H"):TEXT("行动员    /    06"))),StandX+33,T+20,164,16,Paper,Heavy);
    Type(FString::Printf(TEXT("%.1f kg"),W.WornMass()),StandX+228,T+20,124,17,Ash,Dial,1);
    FVector2D Anchor[FogStore::WearSlots]{};
    OutfitSubject(PC,Centre,T+224,465,Anchor);
    Anchor[FogStore::OtherPrimary]=OtherPin;
    Anchor[FogStore::SideSlot]=SidePin;
    const float TurnY=T+410.f;
    auto OrbitTip=[&]()
    {
        Panel(StandX+65,TurnY-4,218,30,Opacity(Carbon,.92f));
        Glyph(Icon::Mouse,StandX+72,TurnY,20,PC->bFitDrag?Warm:Ash);
        Type(TEXT("拖动旋转     /     Home  复位"),StandX+101,TurnY+11,180,15,Ash);
    };

    FFogGrid Grid(FogStore::BagWidth,W.bHasPack?Bag->Capacity:0);
    const bool SoundLayout=Run->FitBag(W,Grid)&&W.Layout==Grid.Tiles;
    const int Pick=PC->BagPick;
    const bool InBag=SoundLayout&&Grid.Tiles.IsValidIndex(Pick)&&Grid.Tiles[Pick].Kind==PC->Choice;
    const bool VaultSelected=PC->VaultPick.Kind>=0&&PC->VaultPick.Kind==PC->Choice&&
        (PC->VaultPick.Cell>=0?W.Vault.Contains(PC->VaultPick):!Rig.Rank[FogStore::Safe]&&W.Protected==PC->Choice);
    const bool Quick=Rig.Pouches.IsValidIndex(PC->ReservePick);
    const bool Worn=FMath::IsWithin(PC->WearPick,0,FogStore::WearSlots);
    const int Tier=Worn?Rig.Rank[PC->WearPick]:0;
    const int K=Worn?(Tier>0?FogStore::Kind(PC->WearPick,Tier):INDEX_NONE):
        Quick?Rig.Pouches[PC->ReservePick]:InBag||VaultSelected?PC->Choice:INDEX_NONE;
    const bool Gear=FogStore::IsWearable(K);
    const int Slot=Worn?FogStore::FamilySlot(PC->WearPick):Gear?FogStore::SlotOf(K):INDEX_NONE;
    const int Rank=Worn?Tier:Gear?FogStore::GradeOf(K):0;
    const bool Locked=Slot==FogStore::Safe&&Rig.Rank[FogStore::Safe];
    const bool Goods=K>=0&&K<Fog::Slots;
    const bool ToPocket=FogStore::IsMag(K)||FogStore::IsBox(K)||FogStore::IsCast(K);
    const bool Drink=K==FogStore::Water,Heal=K==FogStore::Patch;
    const bool CanDiscard=!VaultSelected&&K>=0&&K!=FogStore::Echo&&!(Worn&&Locked);
    const bool CanUse=Worn?Tier>0&&!Locked&&Slot!=FogStore::Pack:
        Gear?!Locked&&((Slot==FogStore::Primary&&!Rig.Rank[FogStore::OtherPrimary])||Rig.Rank[Slot]!=Rank||(InBag&&Grid.Tiles[Pick].State!=Rig.Details[Slot])):FogStore::IsCare(K)?true:Quick?W.bHasPack:ToPocket||Goods||Drink||Heal;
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
    const int BodySlots[]={Helmet,Headset,Mask,Vest,SideSlot};
    struct FMount {float X,Y,W,H; FLinearColor Color;};
    FMount Mount[WearSlots];
    for(int J=0;J<UE_ARRAY_COUNT(BodySlots);++J)Mount[BodySlots[J]]={A,T+J*90.f,117.f,84.f,J==4?Brass:Steel};
    for(int Card=0;Card<2;++Card)Mount[Rig.PrimaryAt(Card)]={A+Card*240.f,T+448,230,132,Brass};
    Mount[FogStore::Pack]={U,T,M,306,Moss};
    Mount[FogStore::Rig]={U,QT,M,129,Steel};
    Mount[FogStore::Safe]={U,ST,M,125,Brass};
    const int QK=Quick?FogStore::Rig:INDEX_NONE;
    const int Source=Worn?PC->WearPick:VaultSelected?FogStore::Safe:InBag?FogStore::Pack:QK;
    if(!RigRank)Anchor[FogStore::Rig]=Anchor[FogStore::Safe]+FVector2D(3,13);
    TArray<int,TInlineAllocator<WearSlots>> Shown;
    if(FitSurface&&Anchor[Helmet]!=FVector2D::ZeroVector)for(int I=0;I<WearSlots;++I)
        if((Rig.Rank[I]||I==FogStore::Rig)&&Anchor[I]!=FVector2D::ZeroVector)Shown.Add(I);
    FogMarks::Separate(Anchor,Shown,{X+152,T+41},{U-18,T+395});
    for(int I:Shown)Buttons.Add({Anchor[I]-FVector2D(12,12),{24,24},EKeys::F9,I,false,true});
    int Hot=INDEX_NONE;
    double NearSq=14.*14.;
    for(int I=0;I<WearSlots;++I)
    {
        const auto& Boxed=Mount[I];
        if(Over(Boxed.X,Boxed.Y,Boxed.W,Boxed.H)){Hot=I;break;}
        if(!Shown.Contains(I)||PC->bFitDrag)continue;
        const double D2=(CursorPos-Anchor[I]).SizeSquared();
        if(D2<NearSq){Hot=I;NearSq=D2;}
    }
    if(Hot<0)Hot=Source;
    const bool Dropping=Dragging()&&Source>=0;
    auto Focused=[&](int I){return Source==I||(Hot==I&&(Dropping||!Shown.Contains(Source)));};
    auto Container=[](int I){return I==FogStore::Pack||I==FogStore::Rig||I==FogStore::Safe;};
    auto AccentFor=[&](int I)
    {
        if(Focused(I))return Warm;
        if(FamilySlot(I)==Slot&&InBag)return Moss;
        if(!Rig.Rank[I]&&I!=FogStore::Rig&&!(I==FogStore::Safe&&Legacy))return Ash;
        return Mount[I].Color;
    };
    FogMarks::FLeaders Links;
    const int Main=Shown.Contains(Source)?Source:Hot;
#if !UE_BUILD_SHIPPING
    LitEquipmentSlot=INDEX_NONE;
#endif
    for(int I:Shown)
    {
        const auto& Rec=Mount[I];
        const auto P=Anchor[I];
        const bool Focus=Main==I;
#if !UE_BUILD_SHIPPING
        if(Focus)LitEquipmentSlot=I;
#endif
        const auto Tone=Focus?Warm:Rec.Color;
        if(FamilySlot(I)==Primary)
        {
            const float End=FMath::Clamp(float(P.X),Rec.X+23.f,Rec.X+Rec.W-23.f);
            const float Knee=FMath::Min(Rec.Y-17.f,float(P.Y)+17.f);
            Links.Add({P,{P.X,Knee},{End,Rec.Y-12},{End,Rec.Y}},Tone,Focus);
            continue;
        }
        const bool RightSide=Container(I);
        const float Dest=RightSide?Rec.X:Rec.X+Rec.W;
        const float Mid=FMath::Clamp(float(P.Y),Rec.Y+17,Rec.Y+Rec.H-17);
        const float Sign=RightSide?1.f:-1.f;
        const float End=Dest-17*Sign;
        const float Fan=FMath::Clamp(float(FMath::Abs(End-P.X))*.23f,4.f,26.f);
        const FVector2D Neck(P.X+Fan*Sign,P.Y);
        if(I==FogStore::Safe)
            Links.Add({P,Neck,{Dest-7,T+391},{Dest-7,Mid},{Dest,Mid}},Tone,Focus);
        else Links.Add({P,Neck,{End,Mid},{Dest,Mid}},Tone,Focus);
    }
    FogInk::FFieldInk Stroke(*this,*Canvas);
    Links.Draw(Stroke);
    Stroke.Render();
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
                Meter(A+9,H+63,99,2,float(N-Wear)/N,Wear*2>N?Warm:Moss);
            }
            else if(I==SideSlot)Type(Rig.Details[I].Seated<0?FString(TEXT("无匣")):FString::Printf(TEXT("%d/12"),Rounds(Rig.Details[I].Seated)),A+72,H+14,37,14,Moss,Heavy,1);
            else Ticks(A+88,H+10,Level,Tint);
            Model(OutfitModel(I,Level,Rig.RifleStyle(),Rig.ViewStyle()),A+31,H+14,55);
            Type(Variant(I,Level),A+3,H+74,110,15,Paper,Heavy,.5f);

        }
        else
        {
            Panel(A+49,H+41,18,1,Rule);Panel(A+58,H+32,1,18,Rule);
            Type(I==SideSlot?PC->KeyName(EKeys::Nine):FString(TEXT("空槽")),A+3,H+72,110,14,Ash,Body,.5f);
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
        Type(FogAmount::Load(Bag->Kg(),Bag->MaxKg),U+17,T+289,180,15,Paper);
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
    PouchStrip(PC,Run,PouchX,QT+39,368);
    Join(U+106,PouchX-5,QT+76,RigTint);
    Meter(PouchX,QT+123,QuickWidth,2,float(Rig.Used())/PocketSpace,RigTint,PocketSpace);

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
            DrawGrid(PC,SafeBoard,SafeAt.X,SafeAt.Y,SafeSide,W.Vault.IndexOfByKey(PC->VaultPick),SafeTint,false);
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
        Type(W.SafeCount()?TEXT("Ctrl + 左键取回"):TEXT("拖入物资保护"),SX,ST+91,138,14,Ash);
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
            Type(TEXT("Ctrl + 左键取消保护"),VX+86,ST+78,186,15,Ash);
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
    Wash(Right,T,Wide,399,IsMag(K)?TabFill:Info?SelectedInk:SteelPlate,Shade,true);
    Panel(Right,T,Wide,2,Source>=0?Mount[Source].Color:Rule);
    const float C=Right+13;
    const bool Busy=W.Activity==EFogActivity::PackRounds;
    if(Busy)
    {
        const auto& Job=W.Pressing;
        const auto Home=Job.bBagTarget?FogStore::Pack:FogStore::Rig;
        Type(Home==FogStore::Rig&&!Rig.Rank[Home]?FString(TEXT("衣服口袋")):Variant(Home,Rig.Rank[Home]),
            C,T+22,223,15,Paper);
        const int Kind=Job.bUnload?Job.Mag.Kind:Job.Packets.Num()?Job.Packets[0].Kind:INDEX_NONE;
        if(Kind>=0&&Rounds(Kind))
        {
            const int Round=Family(Kind);
            InspectRound(Round,C+29,T+32,165,82.5f);
            Type(FString(Series(Round).Name)+TEXT("弹"),C,T+130,108,18,Ivory,Heavy);
            Type(Over(C+29,T+32,165,83)||bRoundGrab?TEXT("拖动旋转"):Round==1?TEXT("高穿透"):Round==2?TEXT("高伤害"):TEXT("均衡"),
                C+112,T+130,111,15,Paper,Body,1);
        }
        else Type(FogStore::Label(Job.Mag.Kind),C,T+92,223,20,Ivory,Heavy,.5f);
        PackingBar(Job,1.f-W.ActivityLeft/W.ActivityTime,C,T+154,223,171);
    }
    else if(HasItem)
    {
        const auto ParentSlot=VaultSelected?(SafeRank?Variant(FogStore::Safe,SafeRank):FString(TEXT("基地保险仓"))):
            Worn?FString(TEXT("穿戴    /    "))+FogStore::Name(Slot):Quick?
            (RigRank?Variant(FogStore::Rig,RigRank):FString(TEXT("衣服口袋"))):Variant(FogStore::Pack,PackRank);
        const FFogSpec Spec=Worn?Rig.Details[PC->WearPick]:Quick?FFogSpec::Magazine(Rig.LayersAt(PC->ReservePick)):
            InBag?Grid.Tiles[Pick].State:FFogSpec{};
        if(IsMag(K))MagazineCard(K,Spec,ParentSlot,C,T,InBag&&Grid.Tiles[Pick].bTurned);
        else
        {
            Type(ParentSlot,C,T+22,223,15,Paper);
            if(IsBox(K))
            {
                InspectRound(Family(K),C+13,T+38,197,98.5f);
            }
            else if(K>=0||Tier)Model(Worn?OutfitModel(Slot,Tier,Spec.Mod,Spec.Sight):FogService::CurrentModel(K,Spec),Right+71,T+34,108);
            else Glyph(Icon::Layers,Right+94,T+55,60,Faint);
            Type(Worn?(Tier?Variant(Slot,Tier):FString(TEXT("空槽"))):FogStore::Label(K),C,T+160,223,20,Ivory,Heavy,.5f);
            const auto Dim=Shape(K,VaultSelected?PC->VaultPick.bTurned:InBag&&Grid.Tiles[Pick].bTurned);
            if(K>=0)
            {
                const FString What=Gear?FString(FogStore::Name(Slot)):ToPocket?TEXT("快取"):Goods?TEXT("物资"):Drink||Heal||IsCare(K)?TEXT("补给"):TEXT("随身");
                Type(What+FString::Printf(TEXT("    %d×%d    %.2f kg"),Dim.X,Dim.Y,Mass(K)+Spec.MassDelta()),C,T+189,223,15,Ash,Body,.5f);
            }
            const FString Effect=Locked&&Worn?TEXT("行动中锁定    ·    失败保留"):
                Worn&&Slot==FogStore::Pack&&Tier>0?TEXT("放下时包含包内所有物资"):
                K>=0&&(Endurance(K)||((Slot==Primary||Slot==SideSlot)&&Gear))?FogStore::Status(K,Spec):
                Worn||Gear?FogStore::Effect(Slot,Rank):
                Goods||IsPart(K)?FogWorks::Uses(K):
                K>=Device&&K<FogStore::Gear?Fog::Recipe(K-Device).Effect:
                ToPocket?FogStore::Status(K,Spec):IsInsert(K)&&InBag?FogStore::Status(K,Grid.Tiles[Pick].State):
                IsCare(K)?Product(K).Effect:Heal?TEXT("处理单处伤情并恢复健康"):Drink?TEXT("补充水分和体力"):
                K==FogStore::Echo?TEXT("回声任务    携带记录撤离"):K==FogStore::Mail?TEXT("复线任务    可交接或放下"):
                K==FogStore::Belt?TEXT("随身弹量记录"):K>=0?TEXT("物品未识别"):TEXT("");
            Type(Effect,C,T+222,222,15,Info?Warm:Moss,Heavy,.5f);
            FString Note=K>=0?FogWorks::ShortGoal(PC->Voyage()->Ledger,&W,K):FString();
            if((Worn||InBag)&&Slot==Primary&&Rank>0)Note=Worn&&Rig.Rank[OtherPrimary]?
                TEXT("双击改装    /    3 切换"):TEXT("双击或按 L 改装");
            else if(Gear&&Slot==Vest)Note=FString::Printf(TEXT("前 %d    后 %d    双击改装"),Spec.Front.Left(),Spec.Back.Left());
            else if(IsBox(K))Note=FString::Printf(TEXT("每格 %d 发    /    拖动旋转"),LooseMax);
            else if(IsLens(K)||IsFitting(K))Note=TEXT("拖到主武器    /    L 改装");
            else if(IsPlate(K))Note=TEXT("拖到防弹衣    /    L 选前后板");
            else if(IsCast(K))Note=Quick?K==Wake?TEXT("侧键 1 / ")+PC->KeyName(EKeys::Five)+TEXT("   准备手雷"):TEXT("侧键 2 / ")+PC->KeyName(EKeys::Six)+TEXT("   准备闪光弹"):TEXT("移入胸挂或口袋后可用");
            else if(IsCare(K))Note=PC->KeyName(EKeys::B)+TEXT("   查看适用部位");
            else if(Goods&&Note.IsEmpty())Note=FString::Printf(TEXT("估值 %s    ·    持有 %d 件"),*Credit(Fog::Goods(K).Value),W.Count(K));
            else if(Info&&Note.IsEmpty())Note=Gear&&!Worn?FString(TEXT("当前    "))+Variant(Slot,Rig.Rank[Slot]):
                K>=0&&K<Owned&&Resale(K,Spec)>0?FString(TEXT("回收    "))+Credit(Resale(K,Spec)):FString(TEXT("不可出售"));
            else if(Note.IsEmpty()&&StoragePick&&Slot==FogStore::Pack&&W.bHasPack)
                Note=FString::Printf(TEXT("基础 %d    改造 %d    接力 %d    外挂 %d"),BaseSpace,PC->Voyage()->Ledger.Tier*3,
                    PC->Voyage()->Ledger.BonusSpace(),W.Module==Fog::Carrier?5:0);
            else if(Note.IsEmpty()&&!PC->bAway)Note=PC->bPointerHints?TEXT("Alt + 右键看图鉴"):TEXT("F2 查看图鉴");
            Type(Note,C,T+250,223,14,Ash,Body,.5f);
        }
        if(VaultSelected)Box(C,T+282,223,43,SafeRank?TEXT("Enter    放回背包"):TEXT("Enter    取消保护"),EKeys::Enter,true);
        else if(IsLens(K))Box(C,T+282,223,43,TEXT("Enter    查看瞄具"),EKeys::Enter,true);
        else if(IsFitting(K))Box(C,T+282,223,43,TEXT("Enter    枪械改装"),EKeys::Enter,true);
        else if(IsPlate(K))Box(C,T+282,223,43,TEXT("Enter    选择插槽"),EKeys::Enter,true);
        else if(CanUse)
        {
            const auto Verb=IsCare(K)?Product(K).Action:Worn?TEXT("收进背包"):Quick?TEXT("收进背包"):Gear?Rig.Rank[Slot]?TEXT("更换"):TEXT("穿戴"):
                ToPocket?TEXT("转至快取"):Goods?W.Protected==K?TEXT("取消保护"):TEXT("保护"):Drink?TEXT("饮用"):TEXT("使用");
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
            Type(I?TEXT("净水壶"):TEXT("急救包"),C+62,TopY+21,96,16,Count?Ivory:Ash,Heavy);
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
        if(!PC->bAway&&!Dragging())
            Type(PC->bPointerHints?TEXT("右键物品查看操作"):TEXT("选中物品查看详情"),C,T+284,223,15,Ash);
    }
    if(!Busy)
    {
        if(Dragging())
        {
            Panel(C,T+233,223,38,SteelPlate);
            Type(PC->GridDragHint(),C,T+252,223,15,Warm,Heavy,.5f);
        }
        DiscardAt={Right+44,T+340};
        if(CanDiscard)Box(DiscardAt.X,DiscardAt.Y,161,43,Worn&&Slot==FogStore::Pack?TEXT("Del   放下整包"):TEXT("Del   放下"),EKeys::Delete);
        else
        {
            Panel(DiscardAt.X,DiscardAt.Y,161,43,Shade);
            Type(TEXT("拖到这里放下"),Right+12,T+361,225,15,Ash,Body,.5f);
        }
        if(Dragging()&&OverDiscard(CursorPos))Panel(DiscardAt.X,DiscardAt.Y,161,43,Opacity(CanDiscard?Warm:Alert,.29f));
        Box(Right,T+412,122,40,Quick?TEXT("V  收纳"):TEXT("V  快取"),EKeys::V,(Quick&&W.bHasPack)||(InBag&&FogStore::PocketItem(K)));
        Box(Right+127,T+412,122,40,TEXT("O  整理"),EKeys::O);
    }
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
