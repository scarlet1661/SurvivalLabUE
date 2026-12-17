#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "FogService.h"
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
    const auto& L=V->Ledger;
    const auto* W=Run?&Run->Player():nullptr;
    const auto& GearSet=W?W->Worn:V->Selected;
    const auto& Items=W?W->Layout:L.Shelves;
    const int G=PC->ServicePage,C=PC->ServicePick;
    const int Mount=PC->ServiceMount,Capacity=PC->bLongService?WideSize:12;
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
    auto Stock=[&](int FamilyId,bool Loose)
    {
        int N=0;
        const int Size=Loose?12:Capacity;
        for(int J=1;J<=Size;++J)N+=Qty(Supply(FamilyId,J,Loose,Size))*(Loose?J:1);
        return N;
    };
    const int Used=GearSet.Used(),RackLimit=RigCells(GearSet.Rank[Rig]);
    auto Bill=[&](ETask Task){return FogService::Price(Task,Item,Spec,C).Label();};
    auto Display=[&](int K,const FFogSpec& State,float U,float H,float D)
    {
        if(K>=0)Model(FogService::CurrentModel(K,State),U,H,D);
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
    PaperWindow(X,Y,1298,706,W?TEXT("装备整备"):TEXT("舰上枪匠"),W?TEXT("行动暂停    /    随身物资"):TEXT("泊灯号    /    整备台"));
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
        if(J==3)Model(FogStore::Model(Supply(W?W->LoadedType:C,12)),A+11,H+40,54);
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
        const int Next=FogService::Lead(Run->R(),*W,PC->Runner()->FootPoint(),G,C,OpticTab);
        if(Next>=0)
            Box(A,T+540,227,43,Next>=Fog::FirstDrop?FString(TEXT("M   标记到站补给")):
                FString::Printf(TEXT("M   标记 %02d 号货箱"),Next+1),EKeys::M);
        else Type(TEXT("暂无常备货箱"),A+2,T+559,222,15,Ash);
    }
    else Type(TEXT("上下键切换备选物品"),A+3,T+551,220,15,Ash);

    Wash(M,T,MW,477,Shade,Carbon,true);
    for(int P=0;P<20;++P)for(int J=0;J<11;++J)
        Panel(M+22+P*27,T+65+J*23,1.6f,1.6f,Rule);
    const bool Preview=G==2&&Rank>0&&(OpticTab?Spec.Sight:Spec.Part(Mount))!=C;
    const auto& SeriesRow=Series(C);
    const FString Title=G==3?FString(SeriesRow.Name)+TEXT("弹"):Rank?Variant(Slot,Rank):FString(TEXT("未穿戴"))+FogService::Section(G);
    Type(Title,M+19,T+28,306,25,Ivory,Heavy);
    if(OpticTab&&!W)Box(M+338,T+6,203,39,PC->bTrySight?TEXT("空格    返回模型"):TEXT("空格    试镜"),EKeys::SpaceBar,PC->bTrySight);
    else if(Item>=0)Type(G==2?FString(Preview?TEXT("方案预览"):TEXT("已装配")):FString::Printf(TEXT("%.2f kg"),Mass(Item)+Spec.MassDelta()),
        M+325,T+29,216,17,Preview?Warm:Ash,Body,1);
    Panel(M+18,T+51,525,1,Rule);
    if(G==0)
    {
        if(Rank>0)
        {
            Display(Item,Spec,M+13,T+59,215);
            Type(TEXT("衣身"),M+263,T+97,190,20,Paper,Heavy);
            WearLine(Item,Spec.Wear,M+263,T+139,264);
            Type(TEXT("前胸、后背与侧身"),M+263,T+198,258,16,Ash);
            for(int I=0;I<2;++I)
            {
                const float U=M+17+I*270;
                const bool Picked=I==int(Back);
                const auto Tone=Picked?Brass:Rule;
                const float Pin=M+(I?178:92),To=U+128,Mid=T+(I?271:282);
                Ink(Pin,T+221,Pin,Mid,Tone,1.5f);
                Ink(Pin,Mid,To,Mid,Tone,1.5f);
                Ink(To,Mid,To,T+304,Tone,1.5f);
                Panel(Pin-3,T+218,6,6,Tone);
            }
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
            Type(TEXT("换板用原格对换    /    单独卸下需要 2×2 空格"),M+14,T+519,533,16,Ash,Body,.5f);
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
            if(!W)Box(M+12,T+541,245,41,TEXT("X    卸回仓库"),EKeys::X);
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
        const int PreviewLoad=W?W->MountedSupply(Slot):Full;
        if(Trial)TryView(Exhibit,C,M+66,T+108,429,241);
        else DeskModel(Exhibit,After,PreviewLoad,M+18,T+100,525,268);
        Type(OpticTab?SightName(C):PieceLabel(Mount,C),M+17,T+368,269,24,Ivory,Heavy);
        Type(FString::Printf(TEXT("%.2f kg"),Mass(Kind(Primary,Tier))+After.MassDelta()),M+313,T+368,224,19,Paper,Body,1);
        Panel(M+19,T+392,523,1,Rule);
        const auto From=Balance(Tier,Spec),To=Balance(Tier,After);
        auto Score=[&](int I,const TCHAR* Key,float Before,float Value,bool Lower=false,bool Decimal=false)
        {
            const float U=M+17+(I%4)*135,V=T+406+42*(I/4);
            const float Diff=Value-Before;
            const auto DeltaTone=(Diff<0)==Lower?Moss:Warm;
            Type(Key,U,V,123,14,Ash);
            Type(Decimal?FString::Printf(TEXT("%.2f"),Value):LexToString(FMath::RoundToInt(Value)),
                U,V+19,60,20,Ivory,Dial);
            if(FMath::Abs(Diff)>.004f)
                Type(Decimal?FString::Printf(TEXT("%+.2f"),Diff):FString::Printf(TEXT("%+d"),FMath::RoundToInt(Diff)),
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
            Type(W?TEXT("行动中可预览，回舰后由枪匠更换"):Preview?TEXT("替换后，原有配件回到仓库"):TEXT("在模型上左右移动鼠标查看细节"),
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
        Model(FogStore::Model(Supply(C,Capacity,false,Capacity)),M+28,T+59,197);
        Model(FogStore::Model(Supply(C,12,true)),M+300,T+65,180);
        Box(M+14,T+239,236,40,PC->bLongService?TEXT("5   大容量   /   20"):TEXT("5   标准   /   12"),EKeys::Five,PC->bLongService);
        Type(TEXT("盒装弹药"),M+297,T+262,193,17,Paper,Body,.5f);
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
            Panel(At,T+400,Span-3,2,SupplyTint(Family(K)));
            Model(FogStore::Model(K),At+2,T+404,46);
            Type(LexToString(Rounds(K)),At+Span-32,T+445,25,15,Ivory,Dial,1);
            At+=Span;
        }
        if(W)
        {
            Type(FString::Printf(TEXT("当前    %s    %d / %d"),Series(W->LoadedType).Name,W->Charge,W->ActiveCapacity),M+9,T+510,282,18,Paper);
            if(W->NextSupply>=0)Type(FString(TEXT("下次    "))+FogStore::Label(W->NextSupply),M+246,T+510,300,17,Warm,Body,1);
        }
        else
        {
            Box(M,T+487,176,42,TEXT("Y   出击优先"),EKeys::Y);
            Box(M+185,T+487,187,42,TEXT("G   盒装放快取"),EKeys::G);
            Box(M+381,T+487,180,42,TEXT("X   移回仓库"),EKeys::X);
            Type(FString::Printf(TEXT("仓库空匣    %d"),Qty(PC->bLongService?WideMag:Mag)),M+6,T+561,191,16,Ash);
            int First=INDEX_NONE;
            for(int K:GearSet.Pouches)if(IsMag(K)&&Rounds(K)){First=K;break;}
            if(First>=0)Type(FString(TEXT("出击优先    "))+FogStore::Label(First),M+211,T+561,344,16,Moss,Body,1);
        }
    }

    Type(OpticTab?TEXT("瞄具"):G==2?SocketLabel(Mount):W?G==3?TEXT("随身弹种"):TEXT("背包备用件"):TEXT("仓库与采购"),R,T+17,258,19,Paper,Heavy);
    if(G==2)
        Box(R+220,T-3,219,40,OpticTab?TEXT("D    返回配件"):TEXT("D    瞄具"),EKeys::D,true);
    else if(PC->ServiceCount>1)
        Box(R+252,T,187,35,FString::Printf(TEXT("Q   同款  %d / %d"),PC->ServiceIndex+1,PC->ServiceCount),EKeys::Q);
    else if(G!=2)Type(W?G==3?TEXT("背包 + 快取"):TEXT("件数"):G==3?TEXT("库存含快取"):TEXT("仓库格内"),R+316,T+18,110,15,Ash,Body,1);

    for(int J=0;J<3;++J)
    {
        const float H=T+44+J*99;
        const bool Picked=C==J;
        const int K=G==0?PlateKind(J+1):G==1?Kind(Helmet,J+1):G==2?Kind(Primary,FMath::Max(Rank,1)):Supply(J,Capacity,false,Capacity);
        FFogSpec State;
        if(G<=1)State=Picked&&Items.IsValidIndex(PC->ServiceTile)?Items[PC->ServiceTile].State:BestPiece(Items,K);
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
            int Clips=Stock(J,false),Loose=Stock(J,true);
            for(int QuickItem:GearSet.Pouches)if(Family(QuickItem)==J&&Rounds(QuickItem))
            {
                if(IsMag(QuickItem)){if(ClipSize(QuickItem)==Capacity)++Clips;}
                else Loose+=Rounds(QuickItem);
            }
            Type(FString::Printf(TEXT("%d 匣    盒装 %d 发"),Clips,Loose),R+232,H+28,190,16,Paper,Body,1);
            Type(FString::Printf(TEXT("伤害 %d    /    穿透 %d"),Series(J).Damage,Series(J).Penetration),R+106,H+62,307,16,Paper);
        }
        else if(OpticTab)
        {
            Type(SightDetail(J),R+106,H+62,314,16,Ash);
            const bool Mounted=Rank&&J==Spec.Sight;
            const auto Tag=Mounted?FString(TEXT("当前")):J?FString::Printf(TEXT("%s × %d"),W?TEXT("背包"):TEXT("仓库"),Qty(LensKind(J))):FString(TEXT("随枪"));
            Type(Tag,R+293,H+28,125,16,Mounted?Moss:Paper,Body,1);
        }
        else if(G==2)
        {
            const bool Mounted=Rank&&J==Spec.Part(Mount);
            const auto Tag=Mounted?FString(TEXT("当前")):J?FString::Printf(TEXT("%s × %d"),W?TEXT("背包"):TEXT("仓库"),Qty(Fitting(Mount,J))):FString(TEXT("随枪"));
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
        else Type(PC->ServiceTile>=0?TEXT("替换时旧板回到原格"):C==2?TEXT("高危区到站补给、战利品或舰上制造"):
            C?TEXT("较高难度货箱、战利品或舰上采购"):TEXT("常备防护货箱、战利品或舰上采购"),R,H+57,RW,16,Paper);
        const bool Fits=Rank>0&&PC->ServiceTile>=0;
        if(Fits)
        {
            const int New=Effective(K,Items[PC->ServiceTile].State.Wear);
            const int Old=Insert.Rank?Effective(PlateKind(Insert.Rank),Insert.Wear):0;
            Type(FString::Printf(TEXT("%s    %d 级  →  %d 级      穿戴  %+.2f kg"),Back?TEXT("后板"):TEXT("前板"),Old,New,
                Mass(K)-(Insert.Rank?Mass(PlateKind(Insert.Rank)):0.f)),R,H+122,RW,17,Moss);
        }
        else if(!Rank)Type(TEXT("未穿戴防弹衣"),R,H+122,RW,17,Ash);
        else if(Insert.Rank)Type(FString(Back?TEXT("后板    "):TEXT("前板    "))+FogStore::Label(PlateKind(Insert.Rank))+
            FString::Printf(TEXT("    %d / %d"),Insert.Left(),Insert.Max()),R,H+122,RW,17,Paper);
        else Type(W?TEXT("尚未装入    /    背包缺少该款插板"):TEXT("仓库内没有该款备用插板"),R,H+122,RW,16,Ash);
        Box(R,H+154,265,48,Back?TEXT("Enter    装入后板"):TEXT("Enter    装入前板"),EKeys::Enter,Fits);
        Box(R+275,H+154,164,48,TEXT("X   取下"),EKeys::X,Insert.Rank!=0);
    }
    else if(G==1)
    {
        const int K=Kind(Helmet,C+1);
        if(W)Type(PC->ServiceTile>=0?TEXT("可换上背包中的头盔"):C?TEXT("高级头盔可从战利品或舰上升级获得"):TEXT("常备邮运箱、战利品或舰上采购"),R,H+28,RW,17,Ash);
        else if(ShopCost(K))Box(R,H,439,44,FString(TEXT("B    购买    "))+Credit(ShopCost(K)),EKeys::B);
        else Type(TEXT("工坊升级或行动搜获"),R,H+22,RW,17,Steel);
        if(PC->ServiceTile>=0)
        {
            const int Old=Rank>0?Effective(Item,Spec.Wear):0;
            Type(FString::Printf(TEXT("头部    %d 级  →  %d 级"),Old,Effective(K,Items[PC->ServiceTile].State.Wear)),R,H+103,RW,19,Moss);
        }
        Box(R,H+154,RW,48,TEXT("Enter    穿戴所选头盔"),EKeys::Enter,PC->ServiceTile>=0);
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
        const bool Present=!C||PC->ServiceTile>=0;
        if(W)Type(TEXT("行动中仅预览，回舰后由枪匠更换"),R,H+168,RW,17,Ash);
        else if(Rank>0&&Spec.Sight!=C&&Present)
        {
            if(Spec.Sight)Type(TEXT("原瞄具放回仓库"),R,H+119,RW,16,Ash);
            Box(R,H+154,RW,48,C?TEXT("Enter    装上瞄具"):TEXT("Enter    换回机瞄"),EKeys::Enter,true);
        }
        else Type(Rank<=0?TEXT("需穿戴自有步枪"):Spec.Sight==C?TEXT("当前已选用"):W?TEXT("背包内没有这款瞄具"):TEXT("仓库格内没有这款瞄具"),
            R,H+173,RW,17,Present?Moss:Ash);
    }
    else if(G==2)
    {
        const int K=Fitting(Mount,C);
        const bool Ready=!C||PC->ServiceTile>=0;
        const bool Order=!Ready&&Mount==FrontEnd;
        if(W)Type(TEXT("回到泊灯号后可找枪匠更换"),R,H+34,RW,17,Ash);
        else
        {
            if(C)Box(R,H+4,RW,45,FString(TEXT("B    购入配件    "))+Credit(ShopCost(K)),EKeys::B);
            if(Order)Type(FString(TEXT("也可委托制作    "))+Bill(ETask::Finish),R,H+83,RW,16,Warm);
            else Type(C?(Ready?TEXT("使用仓库中的一件库存"):TEXT("仓库暂无此件")):TEXT("保留随装备的原件"),R,H+87,RW,16,Ash);
            if(Rank>0&&Preview&&(Ready||Order))
                Box(R,H+154,RW,48,Order?TEXT("Enter    委托制作并装配"):C?TEXT("Enter    请枪匠装配"):TEXT("Enter    卸下并入库"),EKeys::Enter,true);
            else Type(Rank<=0?TEXT("请先穿戴自有装备"):Preview?TEXT("购入配件后可装配"):TEXT("当前已装配"),R,H+174,RW,17,Ready?Moss:Ash);
        }
    }
    else
    {
        if(!W)
        {
            if(C)Type(TEXT("特殊弹药来自委托和行动搜获"),R,H+21,RW,17,Ash);
            else
            {
                if(Capacity==12)Box(R,H,215,42,FString(TEXT("B   满匣    "))+Credit(ShopCost(Full)),EKeys::B);
                else Type(TEXT("大容量仅售空匣"),R,H+21,215,16,Ash);
                Box(R+225,H,214,42,FString(TEXT("T   弹盒    "))+Credit(ShopCost(FogStore::Box)),EKeys::T);
            }
            Box(R,H+53,215,42,FString(TEXT("O   空匣    "))+Credit(ShopCost(PC->bLongService?WideMag:Mag)),EKeys::O);
            Box(R+225,H+53,214,42,TEXT("I   同类补匣"),EKeys::I);
            Type(FString::Printf(TEXT("未分配    %d 匣   /   盒装 %d 发"),Stock(C,false),Stock(C,true)),R,H+124,RW,16,Ash);
        }
        else
        {
            Box(R,H+22,213,42,TEXT("I   快取补匣"),EKeys::I);
            Box(R+223,H+22,216,42,TEXT("X   取消选择"),EKeys::X);
            Type(TEXT("选择快取区备用匣，回到行动按 R 切换"),R,H+108,RW,17,Paper);
        }
        Box(R,H+154,RW,48,W?TEXT("Enter    选择备用匣"):TEXT("Enter    备用匣加入快取"),EKeys::Enter,true);
    }
    if(!PC->ServiceNote.IsEmpty())
    {
        Panel(R,T+562,RW,32,SelectedInk);
        Type(PC->ServiceNote,R+10,T+578,RW-20,16,Warm,Heavy,.5f);
    }
}
