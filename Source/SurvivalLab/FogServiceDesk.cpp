#include "RidgeCharacter.h"
#include "FogAmounts.h"
#include "RidgeController.h"
#include "FogService.h"
#include "FogAmmoReadout.h"
#include "FogCareer.h"
#include "FogRun.h"
#include "FogStyle.h"
#include "Algo/Count.h"

void ARidgeHUD::ServiceDesk(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    using namespace FogStore;
    using FogService::ETask;
    const auto* V=PC->Voyage();
    if(!V||(Run&&(!Run->bReady||Run->R().Runners.IsEmpty())))return;
    if(PC->GunOpen()){RifleDesk(PC);return;}
    const auto& L=V->Ledger;
    const auto* W=Run?&Run->Player():nullptr;
    const auto& GearSet=W?W->Worn:V->Selected;
    const auto& Items=W?W->Layout:L.Shelves;
    const bool SelectedPiece=Items.IsValidIndex(PC->ServiceTile)&&Items[PC->ServiceTile]==PC->ServicePiece;
    const int G=PC->ServicePage,C=PC->ServicePick;
    const int Mount=PC->ServiceMount;
    const auto Bore=PC->ServiceCalibre;
    const bool Big=Bore==ECalibre::Heavy;
    const int RoundKey=C+(Big?Families:0);
    const int Sample=StandardMag(Bore,C,Big?HeavySize:RifleSize);
    const int Slot=G==2&&PC->bOtherService?OtherPrimary:FogService::ItemForPage(G);
    const int Rank=Slot<0?0:GearSet.Rank[Slot];
    const int Item=Rank>0?Kind(Slot,Rank):INDEX_NONE;
    const auto Spec=Slot<0?FFogSpec{}:GearSet.Details[Slot];
    const bool OpticTab=G==2&&PC->bSightPage;
    const bool Back=PC->bRearPlate;
    const auto& Insert=Back?Spec.Back:Spec.Front;
    const auto SupplyTint=[](int J){return !J?Paper:J==1?Steel:RareTint;};
    const auto Qty=[&](int K)->int32
    {
        if(W)return IsInsert(K)?Algo::CountIf(Items,[&](const auto& Cell){return Cell.Kind==K;}):int(Algo::Count(W->Spares,K));
        return L.Count(K)-int(Algo::Count(GearSet.Pouches,K));
    };
    FogAmmo::FStock Stored,All;
    if(G==3)
    {
        Stored.Filter=Bore;
        if(W){for(const auto& Entry:W->Layout)Stored.Add(Entry.Kind);}
        else {for(const auto& Entry:V->LockerItems())Stored.Add(Entry.Kind);}
        All=Stored;
        for(int K:GearSet.Pouches)All.Add(K);
    }
    const int Used=GearSet.Used(),RackLimit=RigCells(GearSet.Rank[Rig]);
    auto Bill=[&](ETask Task){return FogService::Price(Task,Item,Spec,C).Label();};
    auto Display=[&](int K,const FFogSpec& State,float U,float H,float D)
    {
        if(K>=0)Model(FogService::CurrentModel(K,State),U,H,D,State.Seated);
    };
    auto WearLine=[&](int K,int Wear,float U,float H,float Span)
    {
        const int Cap=Endurance(K),Now=Cap-Wear;
        if(Cap<=0)return;
        const float Part=float(Now)/Cap;
        const auto Tone=Part<=0?Alert:Part<.5f?Warm:Moss;
        Type(Now?FString::Printf(TEXT("防护 %d 级"),Effective(K,Wear)):FString(TEXT("已损坏")),U,H,Span*.5f,16,Tone,Heavy);
        Type(FString::Printf(TEXT("%d / %d"),Now,Cap),U+Span*.5f,H,Span*.5f,18,Paper,Dial,1);
        Meter(U,H+17,Span,5,Part,Tone,8);
    };

    const float X=(Width-1298)*.5f,Y=(Height-706)*.5f,T=Y+94;
    const float A=X+20,M=X+263,R=X+839;
    const float MW=561,RW=439;
    PaperWindow(X,Y,1298,706,W?TEXT("装备整备"):TEXT("舰上枪匠"),W?TEXT("行动中    /    随身物资"):TEXT("泊灯号    /    整备台"));
    if(!W)Type(Credit(L.Credits),X+738,Y+40,313,22,Paper,Dial,1);
    else Type(FString::Printf(TEXT("总穿戴    %.2f kg"),GearSet.Load()),X+738,Y+40,313,19,Paper,Body,1);
    Box(X+1080,Y+17,198,44,TEXT("Esc    返回"),EKeys::Escape);

    // Each section is a real worn item. In a raid the ledger never supplies items.
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
    Type(TEXT("当前配装"),A,T+17,124,19,Paper,Heavy);
    for(int J=0;J<4;++J)
    {
        const float H=T+44+J*109;
        const int S=J==2&&PC->bOtherService?OtherPrimary:FogService::ItemForPage(J),Q=S<0?0:GearSet.Rank[S];
        const bool Active=J==G;
        const auto InkColor=Active?Warm:Paper;
        Wash(A,H,227,99,Active?SelectedInk:Over(A,H,227,99)?TabFill:SteelPlate,Active?SelectedInk:Shade);
        Panel(A,H,3,99,Active?Warm:Rule);
        KeyTag(A+13,H+23,23,LexToString(J+1),Active);
        Type(FogService::Section(J),A+46,H+24,164,19,InkColor,Heavy);
        if(J==3)Model(FogStore::Model(Rifle(W?W->LoadedType:C)),A+11,H+40,54);
        else if(Q)Model(OutfitModel(FamilySlot(S),Q,GearSet.Details[S].Mod,GearSet.Details[S].Sight),A+11,H+39,55);
        else Glyph(J==2?Icon::Module:Icon::Shield,A+20,H+52,28,Faint);
        const FString Name=J==3?FString::Printf(TEXT("快取  %d / %d 格"),Used,RackLimit):Q?Variant(S,Q):FString(TEXT("未穿戴"));
        Type(Name,A+75,H+65,141,16,Q||J==3?Paper:Ash);
        Buttons.Add({{A,H},{227,99},Keys[J]});
    }
    Panel(A,T+489,227,1,Rule);
    Glyph(Icon::Weight,A+3,T+504,21,Ash);
    Type(FString::Printf(TEXT("穿戴    %.2f kg"),GearSet.Load()),A+37,T+516,178,18,Ivory);
    if(W&&PC->Runner())
    {
        const int Next=FogService::Lead(Run->R(),*W,PC->Runner()->FootPoint(),G,G==3?RoundKey:C,OpticTab,Mount);
        if(Next>=0)
            Box(A,T+540,227,43,Next>=Fog::FirstDrop?FString(TEXT("M   标记到站补给")):
                FString::Printf(TEXT("M   标记 %02d 号货箱"),Next+1),EKeys::M);
        else Type(TEXT("暂无常备货箱"),A+2,T+559,222,15,Ash);
    }
    else Type(TEXT("上下键切换备选物品"),A+3,T+551,220,15,Ash);

    Wash(M,T,MW,477,Shade,Carbon,true);
    if(G==2)BenchCloth(M+12,T+104,MW-24,247);
    else if(G==1)BenchCloth(M+12,T+53,MW-24,302);
    else Vignette(M+MW*.5f,T+191,MW*.48f,157,Opacity(SeaGlass,.09f));
    const bool Preview=G==2&&Rank>0&&(OpticTab?Spec.Sight:Spec.Part(Mount))!=C;
    const auto& SeriesRow=Series(C);
    const FString Title=G==3?FString(SeriesRow.Name)+TEXT("弹"):Rank?Variant(Slot,Rank):FString(TEXT("未穿戴"))+FogService::Section(G);
    Type(Title,M+19,T+28,306,25,Ivory,Heavy);
    if(G==3)
    {
        Box(M+228,T+6,156,39,TEXT("5   5.56×45"),EKeys::Five,!Big);
        Box(M+389,T+6,157,39,TEXT("6   7.62×51"),EKeys::Six,Big);
    }
    else if(OpticTab&&!W)Box(M+338,T+6,203,39,PC->bTrySight?TEXT("空格    返回模型"):TEXT("空格    试镜"),EKeys::SpaceBar,PC->bTrySight);
    else if(Item>=0)Type(G==2?FString(Preview?TEXT("方案预览"):TEXT("已装配")):FString::Printf(TEXT("%.2f kg"),Mass(Item)+Spec.MassDelta()),
        M+325,T+29,216,17,Preview?Warm:Ash,Body,1);
    Panel(M+18,T+51,525,1,Rule);
    if(G==0)
    {
        if(Rank>0)
        {
            DeskModel(FogService::CurrentModel(Item,Spec),Spec,INDEX_NONE,M+12,T+58,220,220);
            Type(TEXT("衣身"),M+263,T+85,190,20,Paper,Heavy);
            WearLine(Item,Spec.Wear,M+263,T+120,264);
            Panel(M+263,T+163,264,1,Rule);
            Type(Back?TEXT("后背    /    后板"):TEXT("前胸    /    前板"),M+263,T+192,260,19,Warm,Heavy);
            if(Insert.Rank)WearLine(PlateKind(Insert.Rank),Insert.Wear,M+263,T+227,264);
            else Type(TEXT("仅衣身防护"),M+263,T+227,260,17,Ash);
            // One visible surface, one leader. The opposite plate stays selectable.
            const float Pin=M+127,TurnAt=T+283,To=M+(Back?415:145);
            Ink(Pin,T+198,Pin,TurnAt,Brass,1.5f);
            Ink(Pin,TurnAt,To,TurnAt,Brass,1.5f);
            Ink(To,TurnAt,To,T+304,Brass,1.5f);
            Panel(Pin-5,T+193,10,10,Paper);
            Panel(Pin-3,T+195,6,6,SteelPlate);
            Panel(To-3,T+301,6,6,Warm);
        }
        else
        {
            Glyph(Icon::Layers,M+235,T+88,92,Faint);
            Type(TEXT("先穿戴一件防弹衣，才能装入插板"),M+30,T+229,501,18,Paper,Body,.5f);
        }
        for(int I=0;I<2;++I)
        {
            const auto& Part=I?Spec.Back:Spec.Front;
            const bool Picked=I==int(Back);
            const float U=M+17+I*270,H=T+304;
            const int K=PlateKind(Part.Rank);
            Panel(U,H,257,157,Picked?SelectedInk:Over(U,H,257,157)?TabFill:SteelPlate);
            Panel(U,H,257,2,Picked?Warm:Rule);
            KeyTag(U+13,H+24,23,I?TEXT("G"):TEXT("F"),Picked);
            Type(I?TEXT("后板"):TEXT("前板"),U+48,H+25,117,19,Picked?Warm:Paper,Heavy);
            if(K>=0)
            {
                Display(K,{},U+9,H+40,77);
                Type(FogStore::Label(K),U+99,H+64,142,18,Ivory,Heavy);
                Type(FString::Printf(TEXT("%.2f kg"),Mass(K)),U+99,H+92,135,16,Ash);
                WearLine(K,Part.Wear,U+15,H+122,227);
            }
            else
            {
                Glyph(Icon::Layers,U+19,H+57,54,Faint);
                Type(Rank?TEXT("插槽空置"):TEXT("无衣身"),U+95,H+76,142,19,Paper,Heavy);
                Type(TEXT("无额外防护"),U+95,H+105,145,16,Ash);
            }
            Buttons.Add({{U,H},{257,157},I?EKeys::G:EKeys::F});
        }
        if(W)
        {
            const bool Both=Spec.Front.Rank&&Spec.Back.Rank;
            const bool CanMove=Rank>0&&Spec.Loaded()&&Spec.Front!=Spec.Back;
            Box(M+17,T+489,257,44,Both?TEXT("Y    对调前后板"):Spec.Front.Rank?
                TEXT("Y    移至后背"):TEXT("Y    移至前胸"),EKeys::Y,CanMove);
            Type(CanMove?TEXT("保留各自耐久，不占背包格"):TEXT("卸下需留出 2×2 空格"),M+287,T+511,257,16,Ash,Body,.5f);
        }
        else if(!Rank)
        {
            const int Best=V->BestRank(Vest);
            if(Best)Box(M,T+499,269,44,FString(TEXT("V    穿戴 "))+Variant(Vest,Best),EKeys::V,true);
            Box(M+281,T+499,280,44,FString(TEXT("T    购入轻型背心    "))+Credit(ShopCost(Kind(Vest,1))),EKeys::T);
        }
        else
        {
            for(int I=0;I<2;++I)
            {
                const float U=M+I*285;
                const bool Worn=(I?Insert.Wear:Spec.Wear)>0;
                if(Worn)
                {
                    const auto Task=I?Back?ETask::FixBack:ETask::FixFront:ETask::FixShell;
                    Box(U,T+490,276,40,I?Back?TEXT("Y   维护后板"):TEXT("Y   维护前板"):TEXT("R   维护衣身"),I?EKeys::Y:EKeys::R);
                    Type(Bill(Task),U+3,T+544,270,15,Warm,Body,.5f);
                }
                else Type(I?Insert.Rank?TEXT("插板完好"):TEXT("未加装插板"):TEXT("衣身完好"),U,T+515,276,17,Ash,Body,.5f);
            }
        }
        if(!W)for(int J=0;J<2;++J)
        {
            const int Code=Kind(Vest,J+2);
            Box(M+285*J,T+558,276,37,FString(J?TEXT("6    "):TEXT("5    "))+Variant(Vest,J+2)+TEXT("    ")+Credit(ShopCost(Code)),J?EKeys::Six:EKeys::Five);
        }
    }
    else if(G==1)
    {
        if(Rank>0)
        {
            Display(Item,Spec,M+134,T+56,293);
            WearLine(Item,Spec.Wear,M+59,T+377,443);
            Type(FString::Printf(TEXT("额定 %d 级    /    保护头部"),GuardClass(Item)),M+39,T+440,483,17,Ash,Body,.5f);
            if(!W&&Spec.Wear)
            {
                Box(M+12,T+488,245,44,TEXT("R    维护头盔"),EKeys::R);
                Type(Bill(ETask::FixShell),M+273,T+510,282,16,Warm);
            }
            if(!W)Box(M+12,T+541,245,41,TEXT("X    卸回储物柜"),EKeys::X);
        }
        else
        {
            Model(OutfitModel(Helmet,C+1),M+137,T+65,287);
            Type(TEXT("预览    /    ")+Variant(Helmet,C+1),M+25,T+387,511,22,Paper,Heavy,.5f);
            Type(TEXT("当前头部无防护"),M+26,T+440,509,17,Warm,Body,.5f);
        }
    }
    else if(G==2)
    {
        const int Tier=FMath::Max(Rank,1);
        auto After=Spec;
        if(OpticTab)After.Sight=C;
        else After.SetPart(Mount,C);
        const int Exhibit=OutfitModel(Primary,Tier,After.Mod,After.Sight);
        const FKey Sections[]={EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
        for(int N=0;N<Mounts;++N)
        {
            const float KeyX=M+12+135*N;
            const bool Active=!OpticTab&&N==Mount;
            Panel(KeyX,T+61,129,41,Active?SelectedInk:Over(KeyX,T+61,129,41)?TabFill:SteelPlate);
            KeyTag(KeyX+9,T+81,21,LexToString(5+N),Active);
            Type(SocketLabel(N),KeyX+41,T+82,76,16,Active?Warm:Ivory,Heavy);
            Panel(KeyX,T+101,129,2,Active?Warm:Spec.Part(N)?Moss:Rule);
            Buttons.Add({{KeyX,T+61},{129,41},Sections[N]});
        }
        const bool Trial=!W&&OpticTab&&PC->bTrySight;
        const int PreviewLoad=W?W->MountedSupply(Slot):GearSet.PlannedMagazine(Slot);
        if(Trial)TryView(Exhibit,C,M+66,T+108,429,241);
        else DeskModel(Exhibit,After,PreviewLoad,M+56.5f,T+107,448,240);
        Type(OpticTab?SightName(C):PieceLabel(Mount,C),M+17,T+368,269,24,Ivory,Heavy);
        Type(FString::Printf(TEXT("%.2f kg"),Mass(Kind(Primary,Tier))+After.MassDelta()),M+313,T+368,224,19,Paper,Body,1);
        Panel(M+19,T+392,523,1,Rule);
        const auto From=Balance(Tier,Spec),To=Balance(Tier,After);
        auto Score=[&](int I,const TCHAR* Key,float Before,float Value,bool Lower=false,bool Decimal=false)
        {
            const float U=M+17+(I%4)*135,V=T+406+42*(I/4);
            const int Now=FogAmount::Step(Value,Decimal),Diff=Now-FogAmount::Step(Before,Decimal);
            const auto DeltaTone=(Diff<0)==Lower?Moss:Warm;
            if(I%4)Panel(U-7,V-5,1,31,Rule);
            if(Diff!=0)Wash(U-3,V-8,127,38,Opacity(DeltaTone,.12f),Opacity(DeltaTone,.02f));
            Type(Key,U,V,119,14,Diff!=0?Paper:Ash);
            Type(FogAmount::Figure(Now,Decimal),
                U,V+19,60,20,Ivory,Dial);
            if(Diff!=0)
                Type(FogAmount::Change(Diff,Decimal),
                    U+59,V+19,60,15,DeltaTone,Dial,1);
        };
        Score(0,TEXT("人机工效"),From.Ergonomics,To.Ergonomics);
        Score(1,TEXT("垂直后坐"),From.Vertical,To.Vertical,true);
        Score(2,TEXT("水平后坐"),From.Horizontal,To.Horizontal,true);
        Score(3,TEXT("枪口稳定"),From.Stability,To.Stability);
        Score(4,TEXT("散布  MOA"),From.MOA,To.MOA,true,true);
        Score(5,TEXT("初速  m/s"),From.Velocity,To.Velocity);
        Score(6,TEXT("射速  RPM"),From.RPM(),To.RPM());
        Score(7,TEXT("威力"),From.Power,To.Power);
        Box(M,T+493,187,42,Slot==GearSet.PrimaryAt(1)?TEXT("Y   主武器  02"):TEXT("Y   主武器  01"),EKeys::Y,true);
        if(Rank>0)
        {
            Type(FString(TEXT("现装   "))+ (OpticTab?SightName(Spec.Sight):PieceLabel(Mount,Spec.Part(Mount))),
                M+196,T+515,358,18,Paper,Heavy,1);
            Type(W?TEXT("替换时旧件回到原格，卸下需背包空间"):Preview?TEXT("原配件将放回储物柜"):TEXT("在模型上左右移动鼠标查看细节"),
                M+5,T+564,548,16,Ash);
        }
        else if(!W)
        {
            const int Best=V->BestRank(Primary);
            if(Best)Box(M+196,T+493,360,42,FString(TEXT("V    穿戴 "))+Variant(Primary,Best),EKeys::V);
            Box(M+196,T+543,360,42,FString(TEXT("T    购入灰桥步枪    "))+Credit(ShopCost(Kind(Primary,1))),EKeys::T);
            Type(TEXT("预览样机"),M+6,T+565,155,16,Ash);
        }
        else Type(TEXT("空槽    /    预览样机"),M+192,T+515,361,17,Ash,Body,1);
    }
    else
    {
        const auto Tint=SupplyTint(C);
        BenchCloth(M+12,T+58,MW-24,181);
        if(!Big)MagazineSample(C,M+19,T+58,303,181);
        else
        {
            Model(FogStore::Model(Sample),M+100,T+58,129);
            AmmoTrack(Sample,FFogSpec{},M+35,T+183,277,47,false);
        }
        Panel(M+334,T+74,1,147,Opacity(Ash,.35f));
        InspectRound(C,M+341,T+82,203,109);
        Glyph(Icon::Mouse,M+379,T+197,17,Paper);
        Type(TEXT("拖动旋转"),M+401,T+206,102,15,bRoundGrab?Warm:Paper);
        Type(Big?TEXT("20 发重型匣   /   容量示例"):TEXT("30 发步枪匣   /   剖面样件"),M+12,T+262,316,17,Paper,Body,.5f);
        Type(FString(SeriesRow.Name)+TEXT("弹"),M+350,T+262,187,17,Tint,Body,.5f);
        Panel(M+18,T+289,525,1,Rule);
        Type(TEXT("伤害"),M+28,T+321,79,17,Ash);
        Type(LexToString(SeriesRow.Damage),M+111,T+321,128,27,Tint,Dial);
        Type(TEXT("穿透"),M+290,T+321,79,17,Ash);
        Type(LexToString(SeriesRow.Penetration),M+369,T+321,130,27,Tint,Dial);
        Type(GearSet.Rank[Rig]?TEXT("胸挂快取"):TEXT("衣服口袋"),M+24,T+377,216,18,Paper,Heavy);
        Type(FString::Printf(TEXT("%d / %d 格"),Used,RackLimit),M+383,T+377,152,17,Ash,Body,1);
        float At=M+19;
        const float Cell=FMath::Min(57.f,522.f/RackLimit);
        for(int I=0;I<RackLimit;++I)Panel(At+Cell*I,T+400,Cell-3,57,SteelPlate);
        for(int K:GearSet.Pouches)
        {
            const float Span=Area(K)*Cell;
            Panel(At,T+400,Span-3,57,TabFill);
            Panel(At,T+400,Span-3,2,IsBox(K)?SupplyTint(Family(K)):Rule);
            Model(FogStore::Model(K),At+2,T+404,46);
            if(IsMag(K)||IsBox(K))
            {
                const auto Count=IsMag(K)?FString::Printf(TEXT("%d/%d 发"),Rounds(K),ClipSize(K)):
                    FString::Printf(TEXT("%d 发"),Rounds(K));
                Panel(At,T+400,Span-3,17,Opacity(Shade,.88f));
                Type(ShortGauge(K),At+1,T+409,Span-7,13,Calibre(K)==Bore?Ivory:Ash,Body,.5f);
                Type(Count,At+2,T+445,Span-9,14,Ivory,Body,1);
            }
            At+=Span;
        }
        if(W)
        {
            Type(TEXT("当前   ")+FogAmmo::Magazine(W->MountedSupply(Primary)),M+9,T+506,530,18,Paper);
            if(W->NextSupply>=0&&W->Worn.Pouches.Contains(W->NextSupply))
                Type(TEXT("待换   ")+FogAmmo::Magazine(W->NextSupply),M+9,T+548,530,17,Warm);
        }
        else
        {
            Box(M,T+487,176,42,TEXT("Y   出击优先"),EKeys::Y);
            Box(M+185,T+487,187,42,TEXT("G   散装弹放快取"),EKeys::G);
            Box(M+381,T+487,180,42,TEXT("X   移回储物柜"),EKeys::X);
            Type(FString::Printf(TEXT("储物柜 · 空匣 ×%d"),Stored.Empty),M+6,T+561,185,16,Ash);
            const int First=GearSet.PlannedMagazine(Primary);
            if(GearSet.Rank[Primary])Type(TEXT("出击   ")+FogAmmo::Magazine(First),M+193,T+561,362,16,Moss,Body,1);
        }
    }

    Type(OpticTab?TEXT("瞄具"):G==2?SocketLabel(Mount):W?G==3?TEXT("随身弹种"):TEXT("背包备用件"):TEXT("储物柜与采购"),R,T+17,258,19,Paper,Heavy);
    if(G==2)
        Box(R+220,T-3,219,40,OpticTab?TEXT("D    返回配件"):TEXT("D    瞄具"),EKeys::D,true);
    else if(PC->ServiceCount>1)
        Box(R+252,T,187,35,FString::Printf(TEXT("Q   同款  %d / %d"),PC->ServiceIndex+1,PC->ServiceCount),EKeys::Q);
    else if(G!=2)Type(W?G==3?TEXT("背包 + 快取"):TEXT("件数"):G==3?TEXT("储物柜 + 快取"):TEXT("储物柜内"),R+316,T+18,110,15,Ash,Body,1);

    for(int J=0;J<3;++J)
    {
        const float H=T+44+J*99;
        const bool Picked=C==J;
        const int K=G==0?PlateKind(J+1):G==1?Kind(Helmet,J+1):G==2?Kind(Primary,FMath::Max(Rank,1)):LooseRoundsFor(J,12,Bore);
        FFogSpec State;
        if(G<=1)State=Picked&&SelectedPiece&&PC->ServicePiece.Kind==K?Items[PC->ServiceTile].State:BestPiece(Items,K);
        else if(G==2){State.Mod=J;State.Sight=Spec.Sight;}
        const auto Tint=G==3?SupplyTint(J):Picked?Warm:Paper;
        const auto Card=Picked?SelectedInk:Over(R,H,RW,90)?TabFill:Shade;
        Panel(R,H,RW,90,Card);
        Panel(R,H,3,90,Picked?Warm:Rule);
        if(OpticTab)Model(62+J,R+9,H+4,82);
        else if(G==2&&J)Model(FogStore::Model(Fitting(Mount,J)),R+9,H+4,82);
        else Display(K,State,R+9,H+4,82);
        Type(OpticTab?FString(SightName(J)):G==2?FString(PieceLabel(Mount,J)):G==3?FString(Series(J).Name):FogStore::Label(K),R+106,H+28,225,20,Tint,Heavy);
        if(G==3)
        {
            Type(All.ByType[J].Text(),R+187,H+28,235,16,Paper,Body,1);
            Type(FString::Printf(TEXT("伤害 %d    /    穿透 %d"),Series(J).Damage,Series(J).Penetration),R+106,H+62,307,16,Paper);
        }
        else if(OpticTab)
        {
            Type(SightDetail(J),R+106,H+62,314,16,Ash);
            const bool Mounted=Rank&&J==Spec.Sight;
            const auto Tag=Mounted?FString(TEXT("当前")):J?FString::Printf(TEXT("%s × %d"),W?TEXT("背包"):TEXT("储物柜"),Qty(LensKind(J))):FString(TEXT("随枪"));
            Type(Tag,R+293,H+28,125,16,Mounted?Moss:Paper,Body,1);
        }
        else if(G==2)
        {
            const bool Mounted=Rank&&J==Spec.Part(Mount);
            const auto Tag=Mounted?FString(TEXT("当前")):J?FString::Printf(TEXT("%s × %d"),W?TEXT("背包"):TEXT("储物柜"),Qty(Fitting(Mount,J))):FString(TEXT("随枪"));
            Type(Tag,R+291,H+28,127,16,Mounted?Moss:Paper,Body,1);
            Type(PieceEffect(Mount,J),R+106,H+62,314,15,Ash);
        }
        else
        {
            Type(FString::Printf(TEXT("× %d"),Qty(K)),R+300,H+28,120,19,Qty(K)?Moss:Ash,Body,1);
            Type(Qty(K)?FogStore::Status(K,State):FString::Printf(TEXT("额定 %d 级    /    耐久 %d"),GuardClass(K),Endurance(K)),
                R+106,H+62,232,16,Ash);
            Type(FString::Printf(TEXT("%.2f kg"),Mass(K)),R+336,H+62,85,15,Paper,Body,1);
        }
        Buttons.Add({{R,H},{RW,90},EKeys::F9,J});
    }
    const float H=T+347;
    if(G==0)
    {
        const int K=PlateKind(C+1);
        if(!W)
        {
            Type(FString(TEXT("制造    "))+Bill(ETask::Make),R,H+14,RW,16,Paper);
            Box(R,H+39,210,43,TEXT("C   制造一件"),EKeys::C);
            if(ShopCost(K))Box(R+220,H+39,219,43,FString(TEXT("B   购买    "))+Credit(ShopCost(K)),EKeys::B);
            else Type(TEXT("仅制造或行动搜获"),R+220,H+60,219,16,Steel,Body,.5f);
        }
        else Type(SelectedPiece?TEXT("替换时旧板回到原格"):C==2?TEXT("高危区到站补给、战利品或舰上制造"):
            C?TEXT("较高难度货箱、战利品或舰上采购"):TEXT("常备防护货箱、战利品或舰上采购"),R,H+57,RW,16,Paper);
        const bool Fits=Rank>0&&SelectedPiece;
        if(Fits)
        {
            const int New=Effective(K,Items[PC->ServiceTile].State.Wear);
            const int Old=Insert.Rank?Effective(PlateKind(Insert.Rank),Insert.Wear):0;
            const int DeltaKg=FogAmount::Step(Mass(K),true)-FogAmount::Step(Insert.Rank?Mass(PlateKind(Insert.Rank)):0.f,true);
            const FString Weight=DeltaKg?FogAmount::Change(DeltaKg,true)+TEXT(" kg"):FString(TEXT("不变"));
            Type(FString::Printf(TEXT("%s    %d 级  →  %d 级      穿戴  %s"),Back?TEXT("后板"):TEXT("前板"),Old,New,*Weight),R,H+122,RW,17,Moss);
        }
        else if(!Rank)Type(TEXT("未穿戴防弹衣"),R,H+122,RW,17,Ash);
        else if(Insert.Rank)Type(FString(Back?TEXT("后板    "):TEXT("前板    "))+FogStore::Label(PlateKind(Insert.Rank))+
            FString::Printf(TEXT("    %d / %d"),Insert.Left(),Insert.Max()),R,H+122,RW,17,Paper);
        else Type(W?TEXT("尚未装入    /    背包缺少该款插板"):TEXT("储物柜没有这款备用插板"),R,H+122,RW,16,Ash);
        Box(R,H+154,265,48,Back?TEXT("Enter    装入后板"):TEXT("Enter    装入前板"),EKeys::Enter,Fits);
        Box(R+275,H+154,164,48,TEXT("X   取下"),EKeys::X,Insert.Rank!=0);
    }
    else if(G==1)
    {
        const int K=Kind(Helmet,C+1);
        if(W)Type(SelectedPiece?TEXT("可换上背包中的头盔"):C?TEXT("高级头盔可从战利品或舰上升级获得"):TEXT("常备邮运箱、战利品或舰上采购"),R,H+28,RW,17,Ash);
        else if(ShopCost(K))Box(R,H,439,44,FString(TEXT("B    购买    "))+Credit(ShopCost(K)),EKeys::B);
        else Type(TEXT("工坊升级或行动搜获"),R,H+22,RW,17,Steel);
        if(SelectedPiece)
        {
            const int Old=Rank>0?Effective(Item,Spec.Wear):0;
            Type(FString::Printf(TEXT("头部    %d 级  →  %d 级"),Old,Effective(K,Items[PC->ServiceTile].State.Wear)),R,H+103,RW,19,Moss);
        }
        Box(R,H+154,RW,48,TEXT("Enter    穿戴所选头盔"),EKeys::Enter,SelectedPiece);
    }
    else if(G==2&&W)
    {
        const int Installed=OpticTab?Spec.Sight:Spec.Part(Mount);
        const int K=OpticTab?LensKind(C):Fitting(Mount,C);
        const bool Stocked=SelectedPiece&&PC->ServicePiece.Kind==K;
        const bool Ready=Rank>0&&Preview&&(!C||Stocked);
        const auto NameOf=[&](int Code)->FString
        {
            if(!Code)return OpticTab?TEXT("原装机瞄"):TEXT("原装部件");
            return FogStore::Label(OpticTab?LensKind(Code):Fitting(Mount,Code));
        };
        Type(Slot==GearSet.PrimaryAt(0)?TEXT("主武器 01"):TEXT("主武器 02"),R,H+17,145,17,Ash);
        Type(Rank>0?NameOf(Installed):FString(TEXT("空槽")),R+145,H+17,RW-145,18,Ivory,Heavy,1);
        Type(Rank<=0?TEXT("先在此处装备武器"):!Preview?TEXT("当前已装配"):!C?TEXT("拆下的配件会收进背包"):
            Stocked?TEXT("使用背包中的配件"):TEXT("背包中没有这件配件"),R,H+70,RW,17,Ready?Moss:Ash);
        Box(R,H+154,265,48,C?TEXT("Enter    装上配件"):TEXT("Enter    恢复原装"),EKeys::Enter,Ready);
        Box(R+275,H+154,164,48,TEXT("X    取下"),EKeys::X,Rank>0&&Installed>0);
    }
    else if(OpticTab)
    {
        if(C&&!W)
        {
            Type(FString(TEXT("制造   "))+Bill(ETask::MakeLens),R,H+14,RW,16,Paper);
            Box(R,H+40,210,43,TEXT("C    制造一件"),EKeys::C);
            Box(R+220,H+40,219,43,FString(TEXT("B    购买    "))+Credit(ShopCost(LensKind(C))),EKeys::B);
        }
        else if(C)Type(C==1?TEXT("邮务货箱、行动掉落"):TEXT("快递货箱、到站补给及行动掉落"),R,H+26,RW,16,Ash);
        else Type(TEXT("原装机瞄随枪保留"),R,H+26,RW,17,Paper);
        const bool Present=!C||SelectedPiece;
        if(Rank>0&&Spec.Sight!=C&&Present)
        {
            if(Spec.Sight)Type(TEXT("原瞄具放回储物柜"),R,H+119,RW,16,Ash);
            Box(R,H+154,RW,48,C?TEXT("Enter    装上瞄具"):TEXT("Enter    换回机瞄"),EKeys::Enter,true);
        }
        else Type(Rank<=0?TEXT("需穿戴自有步枪"):Spec.Sight==C?TEXT("当前已选用"):W?TEXT("背包内没有这款瞄具"):TEXT("储物柜没有这款瞄具"),
            R,H+173,RW,17,Present?Moss:Ash);
    }
    else if(G==2)
    {
        const int K=Fitting(Mount,C);
        const bool Ready=!C||SelectedPiece;
        const bool Order=!Ready&&Mount==FrontEnd;
        {
            if(C)Box(R,H+4,RW,45,FString(TEXT("B    购入配件    "))+Credit(ShopCost(K)),EKeys::B);
            if(Order)Type(FString(TEXT("也可委托制作    "))+Bill(ETask::Finish),R,H+83,RW,16,Warm);
            else Type(C?(Ready?TEXT("取用储物柜中的配件"):TEXT("储物柜暂无此件")):TEXT("保留随装备的原件"),R,H+87,RW,16,Ash);
            if(Rank>0&&Preview&&(Ready||Order))
                Box(R,H+154,RW,48,Order?TEXT("Enter    委托制作并装配"):C?TEXT("Enter    请枪匠装配"):TEXT("Enter    卸下并入库"),EKeys::Enter,true);
            else Type(Rank<=0?TEXT("请先穿戴自有装备"):Preview?TEXT("购入配件后可装配"):TEXT("当前已装配"),R,H+174,RW,17,Ready?Moss:Ash);
        }
    }
    else
    {
        if(!W)
        {
            if(C)
            {
                Box(R,H,215,42,FString(TEXT("C   制弹    "))+Credit(RepackFee(RoundKey)),EKeys::C);
                Type(TEXT("消耗同口径标准弹 12 发"),R+225,H+21,214,15,Paper,Body,.5f);
            }
            else
            {
                Box(R,H,215,42,FString(TEXT("B   满匣    "))+Credit(ShopCost(Sample)),EKeys::B);
                Box(R+225,H,214,42,FString(TEXT("T   12 发    "))+Credit(ShopCost(KeyPacket(RoundKey,12))),EKeys::T);
            }
            Box(R,H+53,215,42,FString(TEXT("O   空匣    "))+Credit(ShopCost(StandardMag(Bore,0,0))),EKeys::O);
            Box(R+225,H+53,214,42,TEXT("I   同口径装填"),EKeys::I);
            Type(TEXT("仅储物柜   ·   ")+Stored.ByType[C].Text(),R,H+124,RW,16,Ash);
        }
        else
        {
            Box(R,H+22,RW,42,TEXT("X   取消选择"),EKeys::X);
            Type(TEXT("按下一发选匣，返回后按 ")+PC->KeyName(EKeys::R)+TEXT(" 换弹"),R,H+108,RW,17,Paper);
        }
        Box(R,H+154,RW,48,W?TEXT("Enter    选择备用匣"):TEXT("Enter    备用匣加入快取"),EKeys::Enter,true);
    }
    if(!PC->ServiceNote.IsEmpty())
    {
        Panel(R,T+562,RW,32,SelectedInk);
        Type(PC->ServiceNote,R+10,T+578,RW-20,16,Warm,Heavy,.5f);
    }
}
