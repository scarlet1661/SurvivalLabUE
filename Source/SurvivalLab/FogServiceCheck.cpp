#include "RidgeController.h"
#include "FogFitNote.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogService.h"
#include "FogStyle.h"
#include "FogAmounts.h"
#include "FogAmmoReadout.h"
#include "FogRoom.h"
#include "FogWorkshop.h"
#include "FogStockModels.h"
#include "FogPointerCheck.h"
#include "Misc/CommandLine.h"
#include "Kismet/GameplayStatics.h"
#include "Algo/Count.h"

#if !UE_BUILD_SHIPPING
namespace FogProbe
{
    void FieldFit(ARidgeController& PC,ARidgeHUD& H,AFogRun& Run);
    void SidearmLocker(ARidgeController& PC,ARidgeHUD& H);
}
namespace
{
    // These checks exercise game-only ratings on the same equipment objects
    // as the live session. No production save is loaded.
    bool CheckLayers(ARidgeController& PC)
    {
        using namespace FogStore;
        const int Before=PC.Fails;
        auto Test=[&](bool OK,const TCHAR* Msg){PC.Require(OK,Msg);};
        {
            FFogLedger Ledger;
            FFogEquipment Kit;
            Kit.Rank[Pack]=1;
            FString Info;
            const int Cells=Ledger.BagSpace(1);
            for(int C=0;C<Cells;C+=2)Kit.Packed.Emplace(Lenses,C);
            const auto Split=Kit.Packed;
            Test(!Kit.PackTile(Ledger,{Plates,INDEX_NONE},Info)&&Info.Contains(TEXT("2×2 连续空格"))&&
                Info.Contains(TEXT("配装未变"))&&Kit.Packed==Split,TEXT("fragmented cells need a clear plate footprint"));
            Test(!Kit.PackTile(Ledger,{Lenses,0},Info)&&Info.Contains(TEXT("已占用"))&&Kit.Packed==Split&&
                Kit.PackTile(Ledger,{Lenses,1},Info),TEXT("occupied cell explains relocation and adjacent free slot works"));
            for(int C=0;C<Kit.Packed.Num();++C)Kit.Packed[C].Cell=C;
            Test(Kit.PackTile(Ledger,{Plates,INDEX_NONE},Info),TEXT("repacking the same contents creates a contiguous space"));
            Kit.Packed.Reset();
            for(int C=0;C<Cells-2;++C)Kit.Packed.Emplace(Lenses,C);
            Test(!Kit.PackTile(Ledger,{Plates,INDEX_NONE},Info)&&Info.Contains(TEXT("缺 2 格"))&&
                !Info.Contains(TEXT("连续"))&&Kit.Packed.Num()==Cells-2,TEXT("real cell deficit cannot be fixed by sorting"));
            Kit.Rank[Pack]=3;
            Kit.Packed.Reset();
            for(int C=0;C<Ledger.BagSpace(3)-1;++C)Kit.Packed.Emplace(Supply(0,60,true),C);
            const auto Loaded=Kit.Packed;
            Test(Kit.CanPack(Ledger)&&!Kit.PackTile(Ledger,{Supply(0,60,true),INDEX_NONE},Info)&&
                Info.Contains(TEXT("超重"))&&Info.Contains(TEXT("kg"))&&Kit.Packed==Loaded,TEXT("overweight restores pack and quantifies mass"));
        }
        Test(GuardClass(Plates)==2&&GuardClass(Plates+1)==3&&GuardClass(Plates+2)==4&&
            Endurance(Plates)==40&&Endurance(Plates+1)==80&&Endurance(Plates+2)==120,
            TEXT("three insert classes, capacities and inventory identities"));
        Test(Effective(Plates+2,0)==4&&Effective(Plates+2,59)==4&&Effective(Plates+2,60)==3&&
            Effective(Plates+2,90)==2&&Effective(Plates+2,120)==0,TEXT("wear thresholds include the exact boundary"));
        Test(Area(Plates)==4&&Area(Plates+1)==4&&Area(Plates+2)==4&&Mass(Plates+2)>Mass(Plates)&&
            Kind(Vest,1)!=Plates,TEXT("inserts have a physical size and weight"));
        FFogEquipment Plain,Kit;
        Kit.Rank[Vest]=1;Kit.Rank[Helmet]=1;
        Kit.Details[Vest].Front.Rank=1;
        Kit.Details[Vest].Back.Rank=2;
        const auto Initial=Kit;
        auto Hit=Impact(Kit,EFogZone::Front,0,1);
        Test(Hit.Damage==8&&Hit.Stopped==16&&!Hit.bThrough&&Kit.Details[Vest].Front.Wear==11&&
            Kit.Details[Vest].Back.Wear==0&&!Kit.Details[Helmet].Wear&&Kit.Details[Vest].Wear==5,
            TEXT("front hit spends only the front insert and carrier, with remaining damage"));
        auto Rear=Initial;
        Hit=Impact(Rear,EFogZone::Back,0,1);
        Test(Hit.Damage==4&&Hit.Stopped==20&&Rear.Details[Vest].Back.Wear==11&&!Rear.Details[Vest].Front.Wear&&
            Rear.Details[Vest].Wear==3&&!Rear.Details[Helmet].Wear,TEXT("back impact never spends the front piece"));
        auto Side=Initial;
        Hit=Impact(Side,EFogZone::Side,0,1);
        Test(Hit.Damage==17&&Hit.Stopped==7&&Side.Details[Vest].Wear==8&&!Side.Details[Vest].Front.Wear&&
            !Side.Details[Vest].Back.Wear&&!Side.Details[Helmet].Wear,TEXT("side only receives carrier coverage"));
        auto Top=Initial;
        Hit=Impact(Top,EFogZone::Head,0,1);
        Test(Hit.Damage==14&&Hit.Stopped==18&&Top.Shell(Helmet)==18&&Top.Details[Vest]==Initial.Details[Vest],
            TEXT("head wear and helmet damage stay separate"));
        auto Limb=Initial;
        Hit=Impact(Limb,EFogZone::Limb,0,1);
        Test(Hit.Damage==19&&!Hit.Stopped&&Limb.Details[Vest]==Initial.Details[Vest]&&!Limb.Details[Helmet].Wear,
            TEXT("limb hit cannot spend any protective gear"));
        auto Used=Initial;
        Used.Details[Vest].Front.Wear=40;Used.Details[Vest].Wear=25;
        Hit=Impact(Used,EFogZone::Front,0,1);
        Test(Hit.Damage==24&&!Hit.Stopped&&Used.Details[Vest].Front.Left()==0&&!Used.Details[Vest].Back.Wear,
            TEXT("a broken piece gives no protection and cannot borrow a different panel"));
        Used=Initial;Used.Details[Vest].Wear=25;
        Test(Impact(Used,EFogZone::Front,0,1).Damage==11&&Used.Details[Vest].Front.Left()==29,
            TEXT("the plate survives a failed fabric shell"));
        FFogEquipment Blue=Initial,Red=Initial;
        const auto BlueHit=Impact(Blue,EFogZone::Front,1,1),RedHit=Impact(Red,EFogZone::Front,2,1);
        Test(BlueHit.bThrough&&!RedHit.bThrough&&BlueHit.Damage>RedHit.Damage&&
            Impact(Plain,EFogZone::Front,1,1).Damage==19&&Impact(Plain,EFogZone::Front,2,1).Damage==31,
            TEXT("the two new families trade unprotected damage against penetration"));
        for(int I=0;I<80;++I)Impact(Kit,EFogZone::Front,2,3);
        Test(!Kit.Shell(Vest)&&Kit.Details[Vest].Front.Left()==0&&Kit.Details[Vest].Back.Left()==80&&
            Kit.Shell(Helmet)==32,TEXT("repeated wear saturates without overflow or regeneration"));
        Test(Supply(2,0)==Mag&&Supply(1,0,true)==INDEX_NONE&&Supply(3,4)==INDEX_NONE&&
            Supply(0,13)==INDEX_NONE&&Supply(-1,6)==INDEX_NONE,TEXT("empty and invalid supply ids are unambiguous"));
        TSet<int> Keys;
        bool Values=true;
        for(int F=0;F<3;++F)for(int A=1;A<=12;++A)for(bool Loose:{false,true})
        {
            const int K=Supply(F,A,Loose);
            Keys.Add(K);
            Values&=Family(K)==F&&Rounds(K)==A&&IsBox(K)==Loose&&IsMag(K)!=Loose&&
                Area(K)==(Loose?1:2)&&FogStore::Model(K)>=0&&FogStore::Model(K)<UE_ARRAY_COUNT(Dispatch::Names)&&
                (!Loose||!ShopCost(K)||ShopCost(K)>Resale(K));
        }
        for(int N=0;N<=12;++N)for(int F=0;F<Families;++F)
        {
            const int K=Supply(F,N);
            Values&=FogStore::Model(K)==FogStore::Model(Mag)&&MagazineStyle(K)==MagazineStyle(Mag)&&
                FogStore::Label(K)==FogStore::Label(Supply(0,N))&&
                (!N||!F||FogStore::Model(Supply(F,N,true))!=FogStore::Model(Box));
        }
        Test(Keys.Num()==72&&Values&&ShopCost(Supply(2,12))==0&&ShopCost(Supply(1,12))==0&&
            ShopCost(Supply(2,12,true))==0&&ShopCost(Supply(1,12,true))==0&&
            ShopCost(PlateKind(3))==0,TEXT("one physical magazine at every fill level, ammunition boxes distinct, no retail for top plate"));
        for(int F=0;F<Families;++F)for(int A=1;A<=WideSize;++A)
        {
            const int K=Supply(F,A,false,WideSize);Keys.Add(K);
            Values&=IsMag(K)&&!IsBox(K)&&Family(K)==F&&Rounds(K)==A&&Area(K)==2&&
                IsWide(K)&&ClipSize(K)==WideSize&&ShopCost(K)==0;
        }
        Test(Keys.Num()==132&&Values&&Supply(1,0,false,WideSize)==WideMag&&ShopCost(WideMag)==215&&
            Supply(1,21,false,WideSize)==INDEX_NONE,TEXT("extra capacities preserve all 60 amounts and empty shell identity"));
        for(int F=0;F<Families;++F)for(int A=0;A<=30;++A)
    {
        const int K=Rifle(F,A);Keys.Add(K);
        Values&=IsRifleMag(K)&&!IsWide(K)&&IsMag(K)&&!IsBox(K)&&Rounds(K)==A&&ClipSize(K)==30&&
            Family(K)==(A?F:0)&&Area(K)==2&&FogStore::Model(K)==FogStore::Model(RifleMag)&&MagazineStyle(K)==MagazineStyle(RifleFull)&&
            (A==0||(A==30&&!F)?ShopCost(K)>Resale(K):!ShopCost(K));
    }
    Test(Keys.Num()==223&&Values&&Rifle(0,31)==INDEX_NONE&&Rifle(-1)==INDEX_NONE&&Rifle(3)==INDEX_NONE&&
        Rifle(2,0)==RifleMag&&RifleMag>Whitecap&&Rifle(2)<Belt,TEXT("30 round rifle containers do not alias legacy magazines or utility items"));
    bool Packets=true;
    for(int F=0;F<3;++F)
    {
        for(int A=13;A<=60;++A)
        {
            const int K=Supply(F,A,true);
            Keys.Add(K);
            Packets&=K>=LargePacket&&K<Owned&&IsBox(K)&&!IsMag(K)&&Family(K)==F&&Rounds(K)==A&&
                PocketItem(K)&&Area(K)==1&&FogStore::Model(K)==FogStore::Model(Supply(F,12,true))&&
                FMath::IsNearlyEqual(Mass(K),.014f*A)&&Resale(K)==A*Resale(Supply(F,1,true));
        }
        for(int A=1;A<=60;++A)for(int B=1;B<=60;++B)
        {
            int To=Supply(F,A,true),From=Supply(F,B,true);
            const int Different=Supply((F+1)%3,B,true);
            int Wrong=Different;
            Packets&=!StackRounds(To,Wrong)&&Wrong==Different&&To==Supply(F,A,true)&&!StackRounds(To,To);
            Packets&=StackRounds(To,From)==FMath::Min(60-A,B)&&Rounds(To)==FMath::Min(60,A+B)&&
                Rounds(From)==FMath::Max(A+B-60,0)&&Family(To)==F&&
                (A+B>60?IsBox(From)&&Family(From)==F:From==INDEX_NONE);
        }
        int Reserve=Supply(F,60,true),Empty=RifleMag;
        int64 Layers=0;
        Packets&=Feed(Empty,Layers,Reserve,60)==30&&Empty==Rifle(F)&&Reserve==Supply(F,30,true);
        Empty=RifleMag;
        Packets&=Feed(Empty,Layers,Reserve,60)==30&&Empty==Rifle(F)&&Reserve==INDEX_NONE;
    }
    Test(Packets&&Keys.Num()==367&&Supply(1,61,true)==INDEX_NONE&&Supply(1,-1,true)==INDEX_NONE,
        TEXT("three loose families stack to sixty per cell without losses, aliasing, mixed stacks or larger magazines"));
    {
        FogAmmo::FStock Shelves;
        Shelves.Add(RifleMag);Shelves.Add(Mag);Shelves.Add(WideMag);
        Shelves.Add(Supply(1,60,true));Shelves.Add(Supply(0,5,true));
        Shelves.Add(Supply(2,20,false,20));
        int Mixed=Rifle(1,15),LooseRed=Supply(2,15,true);
        int64 Layers=0;
        Test(Feed(Mixed,Layers,LooseRed,15)==15&&FogAmmo::Magazine(Mixed)==TEXT("5.56 弹匣 30/30 发 · 下一发 陶红"),
            TEXT("full mixed rifle magazine identifies the next actual round"));
        auto Total=Shelves;
        Total.Add(Mixed);
        Test(Total.Empty==3&&Total.ByType[0].Magazines==0&&Total.ByType[0].Loose==5&&
            Total.ByType[1].Text()==TEXT("下一发匹配 0 匣   散装 60 发")&&
            Total.ByType[2].Magazines==2&&Shelves.ByType[2].Magazines==1,
            TEXT("locker and quick slots counted separately, no empty shells or buried rounds in first round totals"));
        bool SequenceOK=true;
        for(int N=0;N<15;++N)SequenceOK&=Unseat(Mixed,Layers)==2;
        auto Half=Shelves;Half.Add(Mixed);
        Test(SequenceOK&&Half.ByType[2].Magazines==1&&Half.ByType[1].Magazines==1&&
            Half.ByType[1].Loose==60&&FogAmmo::Magazine(Mixed)==TEXT("5.56 弹匣 15/30 发 · 下一发 霜蓝"),
            TEXT("unloading halfway changes only the top round count, not loose stack size"));
        Test(FogAmmo::Magazine(INDEX_NONE)==TEXT("未装弹匣")&&FogAmmo::Magazine(RifleMag)==TEXT("5.56 空匣 0/30 发")&&
            FogAmmo::Magazine(Mag)==TEXT("5.56 空匣 0/12 发")&&FogAmmo::Magazine(WideMag)==TEXT("5.56 空匣 0/20 发"),
            TEXT("absent and empty wells never invent a default round"));
    }
    for(int Phase=0;Phase<Families;++Phase)
    {
        int Shell=RifleMag;
        int64 Order=0;
        bool Good=true;
        for(int I=0;I<30;++I)
        {
            int Packet=Supply((Phase+I)%3,1,true);
            Good&=Feed(Shell,Order,Packet)==1&&Packet==INDEX_NONE&&Rounds(Shell)==I+1;
        }
        int Extra=Box;
        Good&=Order>MAX_int32&&ValidLayers(Shell,Order)&&!ValidLayers(Shell,-1)&&
            !ValidLayers(Shell,68630377364883LL)&&!Feed(Shell,Order,Extra)&&Extra==Box;
        for(int I=29;I>=0;--I)Good&=Unseat(Shell,Order)==(Phase+I)%3;
        Test(Good&&Shell==RifleMag&&!Order&&Unseat(Shell,Order)==INDEX_NONE,TEXT("all thirty layers unpack in exact reverse order without overflow"));
    }
    for(int KindId=0;KindId<Kinds;++KindId)
            if(FogStore::Model(KindId)<0||FogStore::Model(KindId)>=UE_ARRAY_COUNT(Dispatch::Names))Values=false;
        Test(Values,TEXT("every actual item references a real preview mesh"));
        FFogEquipment Style;
        Style.Rank[Primary]=2;Style.Rank[Safe]=3;
        const auto Old=Style.Appearance();
        const auto Kg=Style.Load();
        Style.Details[Primary].Mod=1;
        Test(Style.Appearance()!=Old&&(Style.Appearance()&0xffffff)==Old&&
            FMath::IsNearlyEqual(Style.Load(),Kg-.68f)&&FMath::RoundToInt(Kg*1000)==5150&&
            FMath::RoundToInt(Style.Load()*1000)==4470&&OutfitModel(0,2,1)==53&&OutfitModel(0,2,2)==56,
            TEXT("modified display and mass do not change the safe slot or base grade"));
        FFogLedger Scratch;
        FFogSpec Loaded=Initial.Details[Vest],Damaged;
        Damaged.Wear=12;
        Scratch.Deposit(Kind(Vest,1),Loaded);Scratch.Deposit(Kind(Vest,1),Damaged);Scratch.Deposit(Kind(Vest,1));
        Scratch.Arrange(true);
        const FString KeyBefore=Scratch.Key();
        const int Worn=FindPiece(Scratch.Shelves,Kind(Vest,1),Loaded);
        Test(Scratch.Placed()&&Worn>=0&&FindPiece(Scratch.Shelves,Kind(Vest,1),Damaged)>=0,
            TEXT("a sort retains all three differently conditioned coats"));
        if(Worn>=0)
        {
            Scratch.Shelves[Worn].State.Front.Wear=1;
            Test(Scratch.Valid()&&KeyBefore!=Scratch.Key(),TEXT("the warehouse checksum covers fitted durability"));
            Scratch.Shelves[Worn].State.Front.Wear=41;
            Test(!Scratch.Valid(),TEXT("wear outside item-specific range is rejected"));
        }
        Test(!Loaded.Valid(Kind(Pack,1))&&!Loaded.Valid(Plates)&&!Damaged.Valid(RifleFull)&&
            !Style.Details[Primary].Valid(Kind(Helmet,1)),TEXT("cross-slot properties cannot be accepted"));
        return PC.Fails==Before;
    }
}

void ARidgeController::ServiceBench()
{
    using namespace FogStore;
    using FogService::ETask;
    auto* V=Voyage();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    const auto& L=V->Ledger;
    auto* Ch=Runner();
    const auto* Cmd=FCommandLine::Get();
    if(FParse::Param(Cmd,TEXT("RidgeFigures")))
    {
        using namespace FogAmount;
        using FogService::FBill;
        Require(Name(TEXT("   "))==TEXT("物资")&&Name(TEXT(""),TEXT("撤离点"))==TEXT("撤离点"),TEXT("缺名和空白名不产生空段"));
        int Longest=0;FString LongestLabel;
        for(int K=0;K<Owned;++K)
        {
            const FString Item=FogStore::Label(K);
            if(Item.Len()>LongestLabel.Len()){LongestLabel=Item;Longest=K;}
        }
        const FString Pair=FBill{Longest,1,Longest,60,150}.Label();
        Require(!LongestLabel.IsEmpty()&&Pair==LongestLabel+TEXT(" ×1    ")+LongestLabel+TEXT(" ×60    150 CR"),TEXT("最长物品名及数量、金额依次显示"));
        Require(FBill{}.Label()==TEXT("免费")&&FBill{-1,0,-1,0,1}.Label()==TEXT("1 CR"),TEXT("无材料和只收款没有前导分隔"));
        Require(FBill{-1,0,Longest,1,0}.Label()==LongestLabel+TEXT(" ×1"),TEXT("只列第二项材料"));
        Require(FogStyle::Credit(-1000)==TEXT("-1,000 CR")&&FogStyle::Credit(0)==TEXT("0 CR")&&
            FogStyle::Credit(MIN_int32)==TEXT("-2,147,483,648 CR"),TEXT("带符号金额和最低整数"));
        Require(Load(0,21)==TEXT("0.00 / 21 kg")&&Load(21,21)==TEXT("21.00 / 21 kg"),TEXT("空包和满载"));
        Require(Load(21.01f,21)==TEXT("21.01 / 21 kg")&&Load(21.001f,21)==TEXT("> 21 kg")&&
            Load(21.00005f,21)==TEXT("21.00 / 21 kg")&&Load(1,1.25f)==TEXT("1.00 / 1.25 kg"),TEXT("超重与可拾取范围分开"));
        Require(Pending(-.005f)==0&&Pending(.01f)==1&&Pending(.998f)==99&&Pending(1.f)==99,TEXT("未完成检查不提前显示满进度"));
        Require(Tenths(0)==0.&&Tenths(.001f)==.1&&Tenths(1.f)==1.&&FMath::IsNearlyEqual(Tenths(1.001f),1.1),TEXT("余时不足一位仍可读"));
        Require(Change(Step(12.4f,false)-Step(12.f,false),false).IsEmpty()&&Change(Step(12.6f,false)-Step(12.4f,false),false)==TEXT("+1"),
            TEXT("按显示指标计算增量，避免正零"));
        Require(Change(-1,true)==TEXT("-0.01")&&Change(100,true)==TEXT("+1.00")&&Figure(128,true)==TEXT("1.28"),TEXT("小数增减保留符号和小数位"));
        UE_LOG(LogTemp,Display,TEXT("FIGURES count=%d max=%d label=%s pair=%s"),Owned,LongestLabel.Len(),*LongestLabel,*Pair);
        EndBench();return;
    }
    const bool Render=!FParse::Param(Cmd,TEXT("RidgeNoFrames"));
    const bool Basin=FParse::Param(Cmd,TEXT("RidgeKitBasin"));
    const int Jacket=Kind(Vest,1),Cap=Kind(Helmet,1),Unit=Kind(Primary,1);
    const int Blue=Rifle(1),Red=Rifle(2,12);
    auto Done=[&](bool OK,const FString& Why)
    {
        Require(OK,Why);
        if(!OK)
        {
            UE_LOG(LogTemp,Display,TEXT("SERVICE_FAIL stage=%d page=%d tab=%d opt=%d tile=%d rev=%d cr=%d feedback=%s report=%s"),
                Stage,int(Page),ServicePage,ServicePick,ServiceTile,L.Revision,L.Credits,*ServiceNote,*V->Report);
            EndBench();
        }
        return OK;
    };
    auto Tap=[&](FKey K){BenchTaps.Add(K);};
    auto Click=[&](FKey K,int Row=INDEX_NONE)
    {
        if(!Render){if(K==EKeys::F9)PickRow(Row);else Tap(K);return true;}
        if(H)for(const auto& Button:H->Buttons)
        {
            if(Button.bNav||Button.Key!=K||Button.Index!=Row)continue;
            const auto P=Button.P+Button.Size*.5;
            return H->DispatchClick(H->Left+P.X*H->Scale,H->Top+P.Y*H->Scale);
        }
        return false;
    };
    auto Photo=[&](const TCHAR* Name){if(Render)TakeFrame(FString(TEXT("service-"))+Name);};
    const bool FieldFit=FParse::Param(Cmd,TEXT("RidgeFieldFit"));
    const bool PistolFit=FParse::Param(Cmd,TEXT("RidgePistolFit"));
    auto Fitted=[&]()
    {
        const auto& Outfit=V->Selected;
        const auto& First=Outfit.Details[Primary];
        const auto& Other=Outfit.Details[OtherPrimary];
        const auto& VestState=Outfit.Details[Vest];
        const auto& Short=Outfit.Details[SideSlot];
        if(PistolFit)UE_LOG(LogTemp,Display,TEXT("SIDE_FIT_RESULT equipped=%d shell=%d/%d layers=%lld count=%d/%d saved=%d,%d,%d,%d rifle=%d,%d,%d,%d mags=%d/%d reserve=%d layers=%lld guard=%d,%d,%d vest=%d,%d,%d loose=%d,%d,%d,%d,%d,%d"),
            Outfit.Rank[SideSlot],Short.Seated,Supply(2,2),Short.SeatedLayers,L.Wearing.Count(Sidearms+int(Basin)),L.Count(Sidearms+int(Basin)),
            L.SaveFormat(),int(L.Placed()),L.Returns,L.Expeditions,Outfit.Rank[Primary],Outfit.Rank[OtherPrimary],First.Sight,First.Mod,
            Outfit.MainShell,Red,Outfit.ReserveShell,Outfit.ReserveLayers,First.Guard,First.Grip,Other.Sight,VestState.Front.Wear,VestState.Back.Wear,VestState.Wear,
            L.Count(Plates),L.PreferredPiece(Plates).Wear,L.Count(LensKind(1)),L.Count(LensKind(2)),L.Count(Fitting(Fore,2)),L.Count(Fitting(Palm,1)));
        if(PistolFit&&(!(Outfit.Rank[SideSlot]==(Basin?2:1)&&Short.Seated==Supply(2,2)&&!Short.SeatedLayers)||
            L.Wearing.Count(Sidearms+int(Basin))!=1||L.Count(Sidearms+int(Basin))!=1))return false;
        return L.SaveFormat()==14&&L.Placed()&&L.Returns==1&&L.Expeditions==1&&
            Outfit.Rank[Primary]==1&&Outfit.Rank[OtherPrimary]==3&&First.Sight==2&&First.Mod==2&&
            Outfit.ReserveShell==(Basin?Rifle(1,3):INDEX_NONE)&&Outfit.ReserveLayers==(Basin?1:0)&&
            Other.Seated==FFogSpec::UnsetWell&&Outfit.MainShell==Red&&
            First.Guard==2&&First.Grip==1&&Other.Sight==1&&!Other.HasFittings()&&
            VestState.Front.Rank==3&&VestState.Front.Wear==7&&VestState.Back.Rank==2&&VestState.Back.Wear==11&&
            VestState.Wear==8&&L.Count(Plates)==1&&L.PreferredPiece(Plates).Wear==11&&
            !L.Count(LensKind(1))&&!L.Count(LensKind(2))&&!L.Count(Fitting(Fore,2))&&!L.Count(Fitting(Palm,1));
    };
    auto Returned=[&]()
    {
        const auto Armor=L.PreferredPiece(Jacket);
        return L.SaveFormat()==14&&L.Placed()&&!L.Waiting()&&L.Returns==1&&L.Expeditions==1&&
            L.Count(Jacket)==1&&Armor.Wear>0&&Armor.Front.Rank==1&&Armor.Front.Wear==11&&
            Armor.Back.Rank==2&&Armor.Back.Wear==11&&L.Count(Plates)==0&&L.Count(Plates+1)==0&&
            L.Count(Cap)==1&&L.PreferredPiece(Cap).Wear==14&&L.Count(Unit)==1&&L.PreferredPiece(Unit).Mod==2&&
            L.Count(Blue)==1&&L.Count(Red)==1&&L.Count(RifleFull)==3;
    };
    if(FParse::Param(Cmd,TEXT("RidgeGale"))||FParse::Param(Cmd,TEXT("RidgeGaleUpgrade")))
    {
#include "FogGaleCheck.inl"
    }
    if(FParse::Param(Cmd,TEXT("RidgeBoreSeed"))||FParse::Param(Cmd,TEXT("RidgeBoreRead"))||
       FParse::Param(Cmd,TEXT("RidgeBoreTest"))||FParse::Param(Cmd,TEXT("RidgeBoreDesk"))||FParse::Param(Cmd,TEXT("RidgeBoreField")))
    {
#include "FogBoreCheck.inl"
    }
    if(FParse::Param(Cmd,TEXT("RidgePreset")))
    {
#include "FogPresetCheck.inl"
    }
    if(!V->SlotName(0).StartsWith(TEXT("Test_Fog_Service_"))||V->bWriteBlocked)
    {Done(false,TEXT("only a writable playtest slot"));return;}
    if(!InFog())
    {
        auto& Fit=V->Selected;
        const auto& Coat=Fit.Details[Vest];
        if(FParse::Param(Cmd,TEXT("RidgeDropCheck")))
        {
            using namespace FogProbe;
            if(!Done(H&&Render,TEXT("inventory drag test needs a real viewport")))return;
            FFogSpec Used,Spare;
            Used.Wear=7;Spare.Wear=15;
            const int Plate=PlateKind(2);
            const auto Verified=[&]()
            {
                return Coat.Front.Rank==2&&Coat.Front.Wear==7&&Coat.Back.Rank==1&&Coat.Back.Wear==0&&
                    L.HasPiece(Plate,Spare)&&L.HasPiece(Plates,{})&&L.Placed()&&V->FitReady();
            };
            if(FParse::Param(Cmd,TEXT("RidgeServiceRead")))
            {
                if(Done(Verified()&&L.Count(Rifle(0,1))==1&&L.Count(Supply(0,4,true))==1,
                    TEXT("replacement, spare plate and interrupted single stroke survive restart")))EndBench();
                return;
            }
            auto Pixel=[&](FVector2D P){return FVector2D(H->Left,H->Top)+P*H->Scale;};
            auto Card=[&](int Slot)
            {
                for(const auto& B:H->Buttons)if(!B.bPin&&B.Key==EKeys::F9&&B.Index==Slot)return Pixel(B.P+B.Size*.5);
                return FVector2D(-100,-100);
            };
            auto StartDrag=[&](int Slot,bool Release)
            {
                const auto Index=FindPiece(H->Board.Tiles,Plate,Used);
                if(Index<0)return false;
                const int At=H->Board.Tiles[Index].Cell;
                const auto A=Pixel(H->BoardAt+FVector2D(At%H->Board.Width+.4,At/H->Board.Width+.4)*H->CellSide);
                const auto B=Card(Slot);
                return B.X>=0&&ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A)&&
                    (!Release||ProbePointer(GetWorld(),B,EProbe::Up,A));
            };
            if(Stage==0)
            {
                auto Seed=L;Seed.Expeditions=Seed.Returns=1;
                if(!Done(L.Revision==0&&Seed.Deposit(Plates)&&Seed.Deposit(Plates)&&Seed.Deposit(Plate,Spare)&&
                    Seed.Deposit(Plate,Used)&&Seed.Deposit(RifleMag)&&Seed.Deposit(Supply(0,5,true))&&
                    V->Commit(Seed)&&V->Choose(Vest,1)&&V->Choose(Primary,1)&&
                    FogService::Submit(*V,ETask::SetFront,Vest,0,FindPiece(L.Shelves,Plates,{}),L.Revision)&&
                    FogService::Submit(*V,ETask::SetBack,Vest,0,FindPiece(L.Shelves,Plates,{}),L.Revision),
                    TEXT("seed occupied front and back with two same-rank spare plates in different condition")))return;
                V->Expected=L.Revision;
                Tap(EKeys::Tab);Advance();return;
            }
            if(Stage==1)
            {
                FString Issue;
                const auto Stamp=L.Key(),MessageBefore=V->Report;
                const int Row=FindPiece(L.Shelves,Plate,Used);
                if(!Done(Row>=0&&!FogService::Submit(*V,ETask::SetFront,Vest,1,Row,L.Revision-1,&Issue)&&!Issue.IsEmpty()&&
                    FogService::Submit(*V,ETask::SetFront,Vest,1,Row,L.Revision,&Issue)&&Issue.IsEmpty()&&
                    L.Key()==Stamp&&V->Report==MessageBefore&&Coat.Front.Rank==1&&StartDrag(Primary,true),
                    TEXT("dry run checks for stale stock without a save or message, then reject plate over rifle")))return;
                Advance();return;
            }
            if(Stage==2)
            {
                if(!Done(!H->Dragging()&&L.Revision==V->Expected&&L.HasPiece(Plate,Used)&&
                    V->Report.Contains(TEXT("防弹衣"))&&StartDrag(Vest,false),TEXT("wrong slot keeps both spares, hover over vest")))return;
                Advance();return;
            }
            if(Stage==3)
            {
                if(!Done(H->Dragging()&&L.Revision==V->Expected&&Coat.Front.Rank==1,TEXT("plate hover is not a transaction")))return;
                Photo(TEXT("swap"));Advance();return;
            }
            if(Stage==4)
            {
                H->CancelDrag();
                const auto P=Card(Vest);
                if(!Done(ProbePointer(GetWorld(),P,EProbe::Up,P),TEXT("cancel and release without a transfer")))return;
                Advance();return;
            }
            if(Stage==5)
            {
                if(!Done(!H->Dragging()&&L.Revision==V->Expected&&Coat.Front.Rank==1&&StartDrag(Vest,true),
                    TEXT("cancelled preview left both old plates in place, release a new drag")))return;
                Advance();return;
            }
            if(!Done(Verified()&&L.Revision==V->Expected+1,TEXT("one save, exact spare on front and old plate back in locker")))return;
            const int MagRow=FindPiece(L.Shelves,RifleMag,{}),AmmoRow=FindPiece(L.Shelves,Supply(0,5,true),{});
            if(!Done(MagRow>=0&&AmmoRow>=0&&V->BeginDeskPack(L.Shelves[MagRow],true,L.Shelves[AmmoRow],true),
                TEXT("begin loading a known stack of five")))return;
            if(!Done(V->SetDeskRounds(1)&&V->ConfirmDeskPack()&&
                V->Report.Contains(TEXT("1 / 30"))&&V->Report.Contains(TEXT("余 4 发"))&&
                L.Count(Rifle(0,1))==1&&L.Count(Supply(0,4,true))==1,TEXT("confirm one round immediately, receipt reports actual counts")))return;
            EndBench();return;
        }
        if(FParse::Param(Cmd,TEXT("RidgeServiceRead")))
        {
            if(PistolFit&&Stage>=130)return;
            if(PistolFit&&Stage>=120)
            {
                if(!H){Done(false,TEXT("offscreen locker viewport required"));return;}
                FogProbe::SidearmLocker(*this,*H);return;
            }
            const auto* File=V->Slot>=0?Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(V->Slot),0)):nullptr;
            if(FieldFit)
            {
                if(!Done(Page==EFogPage::Depot&&File&&Fitted()&&V->FitReady(),TEXT("field attachments and damaged plates survive cold restart")))return;
                if(PistolFit)
                {
                    if(!Done(Fitted(),TEXT("wearable pistol and both rifles survive restart")))return;
                    const int ShortKind=Sidearms+int(Basin),Spare=Supply(2,2);
                    const int Starting=L.Count(Spare);
                    const auto Stamp=L.Key();
                    FFogGunTarget Port,Trial;
                    FFogTile Long(Rifle(1,3),0),Glass(LensKind(1),0);
                    if(!Done(V->InspectRifle(INDEX_NONE,SideSlot,Port)&&Port.Shell==Spare&&
                        !Port.Preview(FFogGunTarget::Well,&Long,Trial)&&!Port.Preview(FFogGunTarget::Glass,&Glass,Trial)&&
                        !Port.Preview(FFogGunTarget::Well,&Glass,Trial)&&Stamp==L.Key(),TEXT("pistol accepts only short magazines")))return;
                    const auto Old=Port;
                    if(!Done(V->RefitRifle(Port,FFogGunTarget::Well,nullptr)&&Fit.Details[SideSlot].Plain()&&
                        L.Count(Spare)==Starting+1&&L.Count(ShortKind)==1&&Fit.MainShell==Red&&
                        Fit.ReserveShell==(Basin?Rifle(1,3):INDEX_NONE)&&Fit.ReserveLayers==(Basin?1:0),
                        TEXT("unseating the worn pistol leaves both primary feeds intact")))return;
                    auto Stale=Old;
                    if(!Done(!V->RefitRifle(Stale,FFogGunTarget::Well,nullptr)&&L.Count(Spare)==Starting+1&&
                        V->Choose(SideSlot,0)&&!Fit.Rank[SideSlot]&&!L.Wearing.Count(ShortKind),TEXT("old handle cannot duplicate the spare, the pistol stows once")))return;
                    const int Row=L.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==ShortKind;});
                    const auto* Stock=L.Shelves.FindByPredicate([&](const auto& T){return T.Kind==Spare&&T.State.Plain();});
                    if(!Done(Stock&&V->InspectRifle(Row,INDEX_NONE,Port),TEXT("pistol and loose spare both available in locker")))return;
                    const auto Item=*Stock;
                    if(!Done(V->RefitRifle(Port,FFogGunTarget::Well,&Item)&&L.Count(Spare)==Starting&&
                        Port.Piece.State.Seated==Spare&&V->Choose(SideSlot,1+int(Basin),L.Shelves.IndexOfByKey(Port.Piece)),
                        TEXT("refit the shelf pistol and return it to the belt")))return;
                    V->bLoaded=false;V->Load();
                    if(!Done(!V->bWriteBlocked&&Fitted()&&V->FitReady(),TEXT("all three magazines persist after the locker round trip")))return;
                    ViewPage(EFogPage::Loadout);SyncFitting();Advance(120);return;
                }
                EndBench();return;
            }
            if(!Done(Page==EFogPage::Depot&&File&&Returned(),TEXT("cold process reads every separate worn part")))return;
            if(File->Format<9)
            {
                if(!Done(Fit.Empty()&&!L.Wearing.Num(),TEXT("legacy outfit stays in storage")))return;
            }
            else
            {
                if(!Done(Fit.Rank[Vest]==1&&Fit.Rank[Helmet]==1&&Fit.Rank[Primary]==1&&Coat.Front.Wear==11&&
                    Coat.Back.Wear==11&&Fit.Details[Helmet].Wear==14&&Fit.RifleStyle()==2&&V->FitReady(),
                    TEXT("cold process restores actual damaged equipment, plates and weapon without choosing again")))return;
                if(!Done(V->Choose(Helmet,0)&&!Fit.Rank[Helmet]&&L.Shelves.ContainsByPredicate([Cap](const auto& T)
                    {return T.Kind==Cap&&T.State.Wear==14;})&&L.Count(Cap)==1,TEXT("manual unequip transfers one worn helmet to a real shelf")))return;
                V->bLoaded=false;V->Load();
                if(!Done(!V->bWriteBlocked&&!Fit.Rank[Helmet]&&Fit.Rank[Vest]==1&&Coat.Front.Wear==11&&
                    L.Count(Cap)==1,TEXT("manual removal is durable across a profile reload")))return;
            }
            if(!Done(V->Choose(Vest,1)&&V->Choose(Helmet,1)&&V->Choose(Primary,1)&&V->Sort()&&
                Coat.Front.Wear==11&&Coat.Back.Wear==11&&Fit.Details[Helmet].Wear==14&&Fit.RifleStyle()==2,
                TEXT("sorting, reselecting and wearing do not reset any condition")))return;
            const int Before=L.Credits,Count=L.Count(1);
            if(!Done(FogService::Submit(*V,ETask::FixBack,Vest,0,-1,L.Revision)&&L.Credits==Before-42&&
                L.Count(1)==Count-1&&Coat.Front.Wear==11&&!Coat.Back.Wear&&Coat.Wear>0,
                TEXT("single part maintenance consumes exactly the listed material and money")))return;
            const auto KeyNow=L.Key();
            if(!Done(!FogService::Submit(*V,ETask::FixBack,Vest,0,-1,L.Revision)&&KeyNow==L.Key()&&
                !FogService::Submit(*V,ETask::SetFront,Vest,0,-1,L.Revision-1)&&KeyNow==L.Key(),
                TEXT("repeated and stale work never charge twice")))return;
            if(!Done(FogService::Submit(*V,ETask::FixShell,Helmet,0,-1,L.Revision)&&!Fit.Details[Helmet].Wear&&
                Coat.Front.Wear==11&&Coat.Wear>0,TEXT("restoring a helmet does not restore the vest")))return;
            const int Mark=L.Revision;
            if(!Done(FogService::Submit(*V,ETask::SetFront,Vest,0,-1,Mark)&&L.Revision==Mark+1&&
                L.Count(Plates)==1&&L.PreferredPiece(Plates).Wear==11&&!Coat.Front.Rank&&Coat.Back.Rank==2&&
                !V->Trade(Jacket),TEXT("unmounted front is a single worn object, occupied carrier cannot be sold")))return;
            auto Twins=L;
            if(!Done(Twins.Deposit(Unit,Fit.Details[Primary])&&Twins.Deposit(Fitting(Tail,1))&&Twins.Deposit(Fitting(Tail,2))&&
                Twins.Deposit(Fitting(Fore,2))&&Twins.Deposit(Fitting(Palm,1))&&Twins.Deposit(LensKind(1))&&
                V->Commit(Twins)&&V->Choose(OtherPrimary,1)&&Fit.Details[Primary]==Fit.Details[OtherPrimary],
                TEXT("two identical originals are reserved on separate hangers")))return;
            const auto First=Fit.Details[Primary];
            for(int M:{Tail,Fore,Palm})
            {
                const int N=M==Fore?2:1;
                const int Part=Fitting(M,N);
                const auto Prior=L.Key();
                const int Spot=FindPiece(L.Shelves,Part,{});
                if(!Done(Spot>=0&&!FogService::Submit(*V,FogService::FitTask(M),OtherPrimary,3-N,Spot,L.Revision)&&
                   L.Key()==Prior&&FogService::Submit(*V,FogService::FitTask(M),OtherPrimary,N,Spot,L.Revision)&&
                   Fit.Details[OtherPrimary].Part(M)==N&&!L.Count(Part)&&Fit.Details[Primary]==First&&
                   L.HasPiece(Unit,First)&&Fit.OwnsPair(L),TEXT("wrong variant is rejected and correct part binds only to second copy")))return;
            }
            const auto& Second=Fit.Details[OtherPrimary];
            const auto NextStats=Balance(1,Second);
            if(!Done(NextStats.Control==105&&NextStats.Pace==110&&NextStats.Focus==139&&
                FogService::Submit(*V,ETask::SetSight,OtherPrimary,1,FindPiece(L.Shelves,LensKind(1),{}),L.Revision)&&
                Second.Sight==1&&Fit.Details[Primary]==First&&Fit.OwnsPair(L),TEXT("aggregate scores and second view remain distinct")))return;
            auto Filled=L;
            auto UsedSpace=[](const FFogLedger& Check){int Total=0;for(const auto& T:Check.Shelves)Total+=Area(T.Kind);return Total;};
            Filled.Stock[0]+=Filled.Capacity()-UsedSpace(Filled);
            Filled.Arrange();
            if(!Done(Filled.Placed()&&!Filled.Waiting()&&V->Commit(Filled),TEXT("load a physically full warehouse for the swap fixture")))return;
            const auto Stamp=L.Key();
            const int Which=FindPiece(L.Shelves,Plates,L.PreferredPiece(Plates));
            if(!Done(!FogService::Submit(*V,ETask::SetBack,Vest,0,-1,L.Revision)&&Stamp==L.Key()&&Coat.Back.Rank==2,
                TEXT("removing a plate with no free space preserves the warehouse and both slots")))return;
            if(!Done(V->Report.Contains(TEXT("后背"))&&V->Report.Contains(TEXT("储物柜缺 4 格"))&&V->Report.Contains(TEXT("配装未变")),
                TEXT("full locker explains rear insert footprint without suggesting sorting")))return;
            if(!Done(Which>=0&&FogService::Submit(*V,ETask::SetBack,Vest,0,Which,L.Revision)&&
                UsedSpace(L)==L.Capacity()&&!L.Waiting()&&L.Count(Plates+1)==1&&L.Count(Plates)==0&&
                Coat.Back.Wear==11&&Coat.Back.Rank==1&&L.Shelves[Which].Kind==Plates+1,
                TEXT("a full warehouse can exchange the two pieces at the same cell")))return;
            const auto NoRoom=L.Key();
            const int SwapIn=FindPiece(L.Shelves,Fitting(Tail,2),{});
            if(!Done(SwapIn>=0&&!FogService::Submit(*V,ETask::SetTail,OtherPrimary,0,-1,L.Revision)&&
                NoRoom==L.Key()&&Second.Butt==1&&Fit.Details[Primary]==First&&!L.Count(Fitting(Tail,1)),
                TEXT("full shelves refuse removal and do not lose a mounted part")))return;
            if(!Done(FogService::Submit(*V,ETask::SetTail,OtherPrimary,2,SwapIn,L.Revision)&&
                L.Shelves[SwapIn].Kind==Fitting(Tail,1)&&Second.Butt==2&&Second.Guard==2&&Second.Grip==1&&
                L.Count(Fitting(Tail,1))==1&&!L.Count(Fitting(Tail,2))&&Fit.Details[Primary]==First&&
                Fit.OwnsPair(L)&&UsedSpace(L)==L.Capacity(),TEXT("full swap gives exactly one old item back to the source cell")))return;
            EndBench();return;
        }
        if(Stage==0)
        {
            if(!Done(Page==EFogPage::Depot&&L.Revision==0&&V->Slot<0&&Fit.Empty(),TEXT("new player remains empty until they choose gear")))return;
            if(!CheckLayers(*this)){EndBench();return;}
            auto Seed=L;Seed.Credits=8000;
            Seed.Stock[0]=3;Seed.Stock[1]=3;
            Seed.Parts={2,2,1,1};
            auto* Sample=NewObject<UFogVoyage>(V->GetOuter());
            Sample->bLoaded=true;
            FFogSpec Loaded;Loaded.Front.Rank=1;Loaded.Front.Wear=9;
            auto& Shelf=Sample->Ledger;Shelf.Deposit(Jacket,Loaded);Shelf.Arrange();
            FFogLedger Trial;FString Why;
            const auto Cut=FogWorks::Plan(Shelf,FogWorks::Salvage+Jacket);
            if(!Done(!FogWorks::Preview(*Sample,Cut,Trial,Why),TEXT("salvage cannot destroy an insert hidden in a spare coat")))return;
            FFogSpec Other;Other.Wear=5;
            Shelf.Deposit(Jacket,Other);Shelf.Arrange();
            Sample->Selected.Rank[Vest]=1;Sample->Selected.Details[Vest]=Loaded;
            if(!Done(FogWorks::Preview(*Sample,Cut,Trial,Why)&&Trial.Count(Jacket)==1&&Trial.HasPiece(Jacket,Loaded)&&
                !Trial.HasPiece(Jacket,Other),TEXT("only an eligible spare of the same kind can be recycled")))return;
            if(!Done(V->Commit(Seed)&&V->Choose(Pack,1)&&V->Choose(Rig,1)&&V->AddSupply(RifleFull),
                TEXT("isolate materials, reserve a normal magazine and prepare a bag and rig")))return;
            V->Contract=-1;V->bPractice=false;V->MapId=int(Basin);V->Kit=0;V->Level=0;V->Module=-1;
            const auto PresetStamp=L.Key();
            FogKey(EKeys::R);FogKey(EKeys::Enter);
            if(!Done(Page==EFogPage::Presets&&V->Module==-1&&V->Report.Contains(Fog::Recipe(0).Name)&&
                V->Report.Contains(TEXT("缺 1 件"))&&V->Report.Contains(TEXT("预设未变"))&&L.Key()==PresetStamp,
                TEXT("empty preset names the missing device without charging or equipping it")))return;
            FogKey(EKeys::R);
            Tap(EKeys::E);Advance();return;
        }
        if(Stage==1)
        {
            if(!Done(Page==EFogPage::Loadout&&Choice==Primary&&Click(EKeys::K),TEXT("primary card opens the shared service desk with its gunsmith button")))return;
            Advance();return;
        }
        if(Stage==2)
        {
            if(!Done(Page==EFogPage::Service&&Click(EKeys::One),TEXT("service navigation has a physical carrier card")))return;
            Advance();return;
        }
        if(Stage==3)
        {
            if(!Done(!Fit.Rank[Vest]&&ServicePage==0&&Click(EKeys::V),TEXT("wear an actual owned coat before inserting anything")))return;
            Advance();return;
        }
        if(Stage==4)
        {
            const auto StockStamp=L.Key();
            if(!Done(ServiceTile<0&&ServiceKey(EKeys::Enter)&&ServiceNote.Contains(TEXT("前胸"))&&
                ServiceNote.Contains(Label(Plates))&&ServiceNote.Contains(TEXT("配装未变"))&&L.Key()==StockStamp,
                TEXT("missing front plate names the actual piece, preserving inventory and armor")))return;
            Photo(TEXT("missing-plate"));Advance(104);return;
        }
        if(Stage==104)
        {
            if(!Done(Fit.Rank[Vest]==1&&!Coat.Loaded()&&Click(EKeys::C),TEXT("manufacture first insert via real service button")))return;
            Advance(5);return;
        }
        if(Stage==5)
        {
            if(!Done(L.Credits==7975&&L.Count(0)==2&&L.Count(1)==2&&L.Count(Plates)==1&&ServiceTile>=0&&
                Click(EKeys::Enter),TEXT("only paid plate enters the warehouse then attaches to the front")))return;
            Advance();return;
        }
        if(Stage==6)
        {
            if(!Done(Coat.Front.Left()==40&&!Coat.Back.Rank&&!L.Count(Plates)&&L.Credits==7975&&Click(EKeys::G),
                TEXT("installation consumes one item, no service charge, back is independent")))return;
            Advance();return;
        }
        if(Stage==7)
        {
            if(!Done(bRearPlate&&Click(EKeys::F9,1),TEXT("second card changes the preview without buying")))return;
            Advance();return;
        }
        if(Stage==8)
        {
            if(!Done(ServicePick==1&&!L.Count(Plates+1)&&Click(EKeys::B),TEXT("buy a medium insert from the equipment desk")))return;
            Advance();return;
        }
        if(Stage==9)
        {
            if(!Done(L.Count(Plates+1)==1&&L.Credits==7315&&Click(EKeys::Enter),TEXT("select and mount the newly delivered piece")))return;
            Advance();return;
        }
        if(Stage==10)
        {
            if(!Done(Coat.Front.Left()==40&&Coat.Back.Left()==80&&!L.Count(Plates+1)&&L.HasPiece(Jacket,Coat)&&L.Placed(),
                TEXT("front 40, rear 80, no loose copies, exact warehouse coat")))return;
            Photo(TEXT("both"));Advance();return;
        }
        if(Stage==11){Tap(EKeys::Two);Tap(EKeys::B);Tap(EKeys::Enter);Advance();return;}
        if(Stage==12)
        {
            if(!Done(Fit.Shell(Helmet)==32&&L.Credits==6825&&Click(EKeys::Three),
                TEXT("headwear is a purchase followed by voluntary equip")))return;
            Advance();return;
        }
        if(Stage==13){Tap(EKeys::V);Tap(EKeys::Up);Advance();return;}
        if(Stage==14)
        {
            if(!Done(ServicePage==2&&Fit.Rank[Primary]==1&&ServicePick==2&&!Fit.RifleStyle()&&L.Credits==6825,
                TEXT("preview does not spend or mutate a rifle")))return;
            Photo(TEXT("preview"));Advance();return;
        }
        if(Stage==15)
        {
            if(!Done(Click(EKeys::Enter),TEXT("confirm the selected game modification")))return;
            Advance();return;
        }
        if(Stage==16)
        {
            if(!Done(Fit.RifleStyle()==2&&L.Credits==6635&&!L.Count(Regulator)&&!L.Count(Optics)&&
                L.PreferredPiece(Unit).Mod==2&&Ch->WornCode==Fit.Appearance(),TEXT("rendered character and warehouse share the modified object")))return;
            const int Before=L.Revision;
            if(!Done(!V->Trade(Unit,FindPiece(L.Shelves,Unit,Fit.Details[Primary]))&&V->Report==TEXT("请先由枪匠取下改件，再出售。")&&
                L.Revision==Before&&Fit.RifleStyle()==2,TEXT("a modified piece cannot be sold as a standard one")))return;
            if(!Done(!FogService::Submit(*V,ETask::Finish,Primary,2,-1,Before)&&L.Revision==Before&&L.Credits==6635,
                TEXT("unchanged scheme cannot be billed twice")))return;
            if(!Done(!V->Buy(WideMag)&&!V->Buy(Blue)&&!V->Buy(Supply(2,12,true))&&L.Revision==Before&&L.Count(Blue)==0,
                TEXT("special goods have no retail path, including a loose pack")))return;
            auto Recovered=L;
            if(!Done(Recovered.Deposit(Blue)&&Recovered.Deposit(Supply(2,12,true))&&V->Commit(Recovered),
                TEXT("issue one sealed and one boxed find from a completed expedition")))return;
            SelectService(2,2);
            Tap(EKeys::Four);Tap(EKeys::Down);Tap(EKeys::B);Tap(EKeys::Enter);Tap(EKeys::Y);Advance();return;
        }
        if(Stage==17)
        {
            if(!Done(ServicePage==3&&ServicePick==1&&Fit.Pouches==TArray<int32>{Blue,RifleFull}&&L.Count(Blue)==1&&L.Credits==6635,
                TEXT("priority changes quick slot order only, other loaded families survive")))return;
            Tap(EKeys::Down);Tap(EKeys::T);Tap(EKeys::O);Tap(EKeys::I);Tap(EKeys::Enter);Advance();return;
        }
        if(Stage==18)
        {
            if(!Done(Fit.Pouches==TArray<int32>{Blue,RifleFull,Red}&&!L.Count(RifleMag)&&L.Count(Red)==1&&
                !L.Count(Supply(2,12,true))&&L.Credits==6530&&V->FitReady(),
                TEXT("boxed alternative family, empty magazine, refill and issue all balance")))return;
            FogAmmo::FStock Stored;
            for(const auto& Tile:V->LockerItems())Stored.Add(Tile.Kind);
            auto WithRack=Stored;
            for(int K:Fit.Pouches)WithRack.Add(K);
            if(!Done(!Stored.ByType[2].Magazines&&WithRack.ByType[2].Magazines==1&&
                WithRack.ByType[0].Loose==24&&WithRack.ByType[0].Magazines==3&&Fit.PlannedMagazine(Primary)==Blue,
                TEXT("actual service shows rack once and plans the same departure magazine")))return;
            Photo(TEXT("ammo"));Advance();return;
        }
        if(Stage==19)
        {
            const int Before=L.Revision;
            for(int F:{1,2})
            {
                bool ForSale=false;
                for(int Count=1;Count<=60;++Count)
                    ForSale|=ShopCost(Supply(F,Count,true))>0||(Count<=30&&ShopCost(Rifle(F,Count))>0)||
                        (Count<=12&&ShopCost(Supply(F,Count))>0);
                if(!Done(!ForSale,FString::Printf(TEXT("family %d has no retail packet, short or long loaded magazine"),F)))return;
                if(!Done(!V->Buy(Rifle(F))&&!V->Buy(Supply(F,6,true))&&Before==L.Revision&&L.Credits==6530,
                    TEXT("no bypass for blue or red contract and expedition rewards")))return;
            }
            SelectService(3,0);Tap(EKeys::T);Advance(190);return;
        }
        if(Stage==190)
        {
            if(!Done(L.Count(FogStore::Box)==1&&L.Credits==6440&&ShopCost(RifleFull)==330,
                TEXT("buy one standard 12-round packet for 90, full standard magazine costs 330")))return;
            SelectService(2,1);Tap(EKeys::B);Advance(191);return;
        }
        if(Stage==191)
        {
            if(!Done(L.Count(Fitting(FrontEnd,1))==1&&L.Credits==5980&&Fit.RifleStyle()==2,
                TEXT("purchase a separate 460 CR fitting without changing the equipped weapon")))return;
            SelectService(0,0);Tap(EKeys::Five);Tap(EKeys::Six);Advance(192);return;
        }
        if(Stage==192)
        {
            if(!Done(L.Count(Kind(Vest,2))==1&&L.Count(Kind(Vest,3))==1&&L.Credits==2580&&Fit.Rank[Vest]==1&&V->FitReady(),
                TEXT("1250 and 2150 CR carriers enter the locker without displacing the fitted jacket")))return;
            Tap(EKeys::Escape);Advance(20);return;
        }
        if(Stage==20)
        {
            if(!Done(Page==EFogPage::Loadout&&V->FitReady(),TEXT("return to the original menu with a deployable outfit")))return;
            PickRow(Vest);Advance(22);return;
        }
        if(Stage==22)
        {
            if(!Done(Page==EFogPage::Loadout&&Choice==Vest&&Fit.Details[Vest].Front.Left()==40&&
                Fit.Details[Vest].Back.Left()==80,TEXT("slot inspection uses the fitted jacket")))return;
            Photo(TEXT("fit"));Advance(21);return;
        }
        if(Stage==21){Tap(EKeys::E);Tap(EKeys::Enter);Advance();return;}
        return;
    }
    auto* Run=Fog();if(!Run||!Run->bReady)return;
    auto& S=Run->R();auto& W=Run->Player();
    if(PistolFit&&FParse::Param(Cmd,TEXT("RidgeServiceRead")))
    {
        if(!Ch)return;
        const auto& HeldPistol=W.Worn.Details[SideSlot];
        if(Stage==0)
        {
            if(Elapsed<.64f)return;
            if(!Done(!S.bPractice&&S.MapId==int(Basin)&&!W.bEquipped&&
                !W.Worn.Rank[Primary]&&!W.Worn.Rank[OtherPrimary]&&W.Worn.Rank[SideSlot]==1+int(Basin)&&
                HeldPistol.Seated==Supply(2,2)&&Ch->SideFrame&&Ch->Pose.Pistol&&!Ch->bSideOut,
                TEXT("solo return starts without either primary and retains the sidearm on the belt")))return;
            const int ShortId=Sidearms+int(Basin);
            int Found=0,Spare=0,FullShorts=0,Drawer=0;
            for(const auto& C:S.Caches)
            {
                const int Count=C.StockCount(ShortId);
                // A guaranteed loose pistol was added to the separate armory.
                // It must not mask a missing route case or its spare magazine.
                if(Count&&C.RoomSlot>=0)
                {
                    if(!Done(C.bSearched&&Count==1&&FCString::Strcmp(FogRoom::Source(C.RoomSlot),TEXT("武器库抽屉"))==0&&
                        C.StockCount(Supply(0,6))==0,TEXT("one exposed sidearm in its own armory drawer")))return;
                    Drawer+=Count;
                }
                else Found+=Count;
                FullShorts+=C.StockCount(Full);
                if(Count&&C.RoomSlot<0)Spare+=C.StockCount(Supply(0,6));
            }
            if(!Done(Found==1&&Spare>=1,TEXT("route offers one sidearm and a compatible spare magazine")))return;
            if(!Done(Drawer==1&&Found+Drawer==2,TEXT("exactly two independent sources for the route pistol")))return;
            if(!Done(FullShorts==3,TEXT("three full short magazines on the fresh solo return route")))return;
            Photo(TEXT("solo-key"));
            Inject(EKeys::Nine,true);Advance();return;
        }
        if(Stage==1)
        {
            if(Elapsed<.75f)return;
            Inject(EKeys::Nine,false);
            if(!Done(Ch->UsingSidearm()&&Ch->Pose.SideDraw>.99f&&Ch->bSideMag,TEXT("solo sidearm can be drawn")))return;
            Inject(EKeys::RightMouseButton,true);Advance();return;
        }
        if(Stage==2)
        {
            if(Elapsed<.9f)return;
            const int Before=S.Sent;
            if(!Done(Ch->Pose.Focus>.93f&&!Run->Pulse(0)&&S.Sent==Before+1&&HeldPistol.Seated==Supply(2,1),
                TEXT("solo sights and single fire work without rifle state")))return;
            Photo(TEXT("solo"));Advance();return;
        }
        if(Stage==3)
        {
            if(Elapsed<.42f)return;
            Run->EndRound(EFogOutcome::Evacuated);Advance();return;
        }
        if(Stage==4)
        {
            if(!Done(S.bEnded&&S.bSaved&&!Ch->bSideOut&&!Ch->bFreeLook&&!Ch->bSingleAim&&!Ch->bClose&&
                L.Returns==2&&V->Selected.Attached(SideSlot)==Supply(2,1)&&!V->Selected.Rank[Primary]&&
                !V->Selected.Rank[OtherPrimary],TEXT("solo evacuation returns a one-round pistol without a stuck aim")))return;
            V->bLoaded=false;V->Load();
            const auto* First=L.Shelves.FindByPredicate([&](const FFogTile& T)
                {return T.Kind==Unit&&T.State.Sight==2&&T.State.Guard==2&&T.State.Grip==1;});
            const auto* SpareGun=L.Shelves.FindByPredicate([](const FFogTile& T)
                {return T.Kind==Kind(Primary,3)&&T.State.Sight==1&&!T.State.HasFittings();});
            if(!Done(First&&SpareGun&&!V->bWriteBlocked&&V->FitReady()&&V->Selected.Attached(SideSlot)==Supply(2,1)&&L.Returns==2,
                TEXT("reopening the solo ledger keeps the belt and both returned rifles")))return;
            EndBench();
        }
        return;
    }
    const auto& Suit=W.Worn.Details[Vest];
    const auto& Head=W.Worn.Details[Helmet];
    if(Stage==0)
    {
        if(Elapsed<.54f)return;
        if(!Done(!S.bPractice&&S.MapId==int(Basin)&&W.bHasPack&&W.bEquipped&&W.Worn.RifleStyle()==2&&
            W.bMagazine&&W.LoadedType==1&&W.Charge==30&&W.Worn.Pouches==TArray<int32>{RifleFull,Red}&&
            !L.Count(Red)&&!L.Count(Blue)&&!L.Count(Jacket)&&!L.Count(Cap)&&
            Suit.Front.Left()==40&&Suit.Back.Left()==80&&Head.Wear==0&&Ch->WornCode==W.Worn.Appearance(),
            TEXT("paid action starts with materialized outfit, chosen family and two independent slots")))return;
        for(int Rank=0;Rank<=2;++Rank)
        {
            FFogRound Route;Route.Level=Rank;Route.Line.CacheId=0;
            const auto SupplyList=FogService::Listing(Route,Fog::FirstDrop);
            const auto ExpressList=FogService::Listing(Route,19);
            if(!Done(SupplyList.Contains(Label(PlateKind(Rank+1)))&&SupplyList.Contains(TEXT("霜蓝"))&&
                ExpressList.Contains(Label(PlateKind(Rank?2:1)))&&ExpressList.Contains(TEXT("霜蓝")),
                TEXT("blue ammunition and the correct plate tier appear on express and aerial manifests")))return;
        }
        bool ArmorFound=false,AmmoFound=false,BlueFound=false;
        for(const auto& Bin:S.Caches)
        {
            ArmorFound|=Bin.Extras.Contains(Plates)&&Bin.Extras.Contains(Jacket);
            AmmoFound|=Bin.Extras.Contains(Supply(2,12,true))&&Bin.Extras.Contains(RifleMag);
            BlueFound|=Bin.Extras.Contains(Rifle(1,15));
        }
        for(int Part=Tail;Part<=FrontEnd;++Part)for(int Option=1;Option<=2;++Option)
        {
            const int K=Fitting(Part,Option);
            const int Where=FogService::Lead(S,W,Ch->FootPoint(),2,Option,false,Part);
            int Copies=0;
            for(const auto& EntryBox:S.Caches)Copies+=EntryBox.StockCount(K);
            if(!Done(Copies==1&&Where>0&&Where!=S.Line.CacheId&&S.Cache(Where)&&S.Cache(Where)->HasExtra(K,{})&&
                FogService::Listing(S,Where).Contains(FogStore::Label(K)),
                TEXT("one real loose attachment matches its service marker and public manifest")))return;
        }
        if(!Done(ArmorFound&&AmmoFound&&BlueFound&&S.Cache(0)&&S.Cache(0)->StockCount(RifleFull)==2,
            TEXT("distinct optional stocks and finite entry load available in this district")))return;
        const int Before=L.Revision;
        if(!Done(!FogService::Submit(*V,ETask::Make,Vest,0,-1,Before)&&L.Revision==Before,
            TEXT("no service desk production from a deployed run")))return;
        if(Basin)
        {
            Hotkey(EKeys::X);
            if(!Done(W.RushUntil>S.Elapsed&&W.Charge==30,TEXT("same hit sequence while moving away without any shield")))return;
        }
        Run->Tag(0,1,EFogZone::Front,0,1);
        if(!Done(Suit.Wear==5&&Suit.Front.Left()==29&&Suit.Back.Left()==80&&!Head.Wear&&W.Link==92&&
            W.LastDamage==8&&W.LastStopped==16&&W.LastFamily==0,TEXT("front-only hit through production event updates health report")))return;
        Run->Tag(0,1,EFogZone::Back,0,1);
        if(!Done(Suit.Front.Left()==29&&Suit.Back.Left()==69&&!Head.Wear&&W.LastZone==int(EFogZone::Back),
            TEXT("rear-only hit through production event leaves front intact")))return;
        Run->Tag(0,1,EFogZone::Head,0,1);
        if(!Done(Suit.Front.Left()==29&&Suit.Back.Left()==69&&Head.Wear==14&&W.LastZone==int(EFogZone::Head),
            TEXT("helmet takes separate wear in a live fixture")))return;
        Tap(EKeys::B);Advance();return;
    }
    if(Stage==1)
    {
        if(!Done(Page==EFogPage::Health&&!UGameplayStatics::IsGamePaused(this),TEXT("health reflects hit zones during live inspection")))return;
        Photo(TEXT("hit"));Tap(EKeys::Tab);Advance();return;
    }
    if(Stage==2)
    {
        if(!Done(Page==EFogPage::Inventory&&Click(EKeys::L),TEXT("inventory opens in-raid service desk in one click")))return;
        Advance();return;
    }
    if(Stage==3)
    {
        if(!Done(Page==EFogPage::Service&&!bRearPlate&&!ServicePage&&W.Link<100&&!UGameplayStatics::IsGamePaused(this),
            TEXT("real front control and wounded avatar during live inspection")))return;
        Photo(TEXT("damaged"));Advance(30);return;
    }
    if(Stage==30)
    {
        const int Station=FogService::Lead(S,W,Ch->FootPoint(),0,0);
        if(!Done(Station>=0&&Station<Fog::Relay&&S.Cache(Station)&&S.Cache(Station)->Extras.Contains(Plates)&&
            !W.Visited.Contains(Station)&&Click(EKeys::M),TEXT("the marked sourcing guide points at an actual ordinary plate location")))return;
        V->Expected=Station;Advance(31);return;
    }
    if(Stage==31)
    {
        if(!Done(Page==EFogPage::District&&S.MarkNode==V->Expected&&Run->Objective()==V->Expected&&
            !FogService::Listing(S,S.MarkNode).IsEmpty()&&!UGameplayStatics::IsGamePaused(this),TEXT("map carries the selected public manifest through the normal tracing path")))return;
        auto Depleted=S;
        auto* Bin=Depleted.Cache(S.MarkNode);
        Bin->Extras.Reset();Bin->Contents.Reset();Bin->Equipment=0;Bin->bSearched=true;Depleted.MarkNode=-1;
        if(!Done(FogService::Lead(Depleted,W,Ch->FootPoint(),0,0)==V->Expected&&
            FogService::Lead(S,W,Ch->FootPoint(),0,0)!=V->Expected,TEXT("rival inventory changes are hidden while next lead cycles")))return;
        Photo(TEXT("map"));Tap(EKeys::M);Tap(EKeys::Tab);Tap(EKeys::L);Advance(4);return;
    }
    if(Stage==4)
    {
        if(!Done(Click(EKeys::X),TEXT("unmount the front insert from the actual in-raid control")))return;
        Advance();return;
    }
    if(Stage==5)
    {
        if(!Done(!Suit.Front.Rank&&Suit.Back.Left()==69&&W.Spares.Contains(Plates)&&ServiceTile>=0&&
            W.Layout.IsValidIndex(ServiceTile)&&W.Layout[ServiceTile].State.Wear==11&&W.Layout[ServiceTile].Kind==Plates,
            TEXT("loose front plate has one 2x2 tile with its previous wear")))return;
        Tap(EKeys::Escape);Advance();return;
    }
    if(Stage==6)
    {
        if(!Done(Page==EFogPage::Inventory&&Run->SortBag(W),TEXT("sorting real bag after removal preserves all contents")))return;
        const int At=FindPiece(W.Layout,Plates,BestPiece(W.Layout,Plates));
        if(!Done(At>=0&&W.Layout[At].State.Wear==11,TEXT("damaged plate remains in the selected ordinary tile")))return;
        PickRow(Plates);BagPick=At;
        Advance();return;
    }
    if(Stage==7){Photo(TEXT("loose"));Tap(EKeys::Enter);Advance();return;}
    if(Stage==8)
    {
        if(!Done(Page==EFogPage::Service&&ServicePage==0&&ServiceTile>=0&&Click(EKeys::Enter),
            TEXT("use selected bag tile, not another copy")))return;
        Advance();return;
    }
    if(Stage==9)
    {
        if(!Done(Suit.Front.Left()==29&&Suit.Back.Left()==69&&!W.Spares.Contains(Plates),
            TEXT("reinstalling cannot repair or duplicate a plate")))return;
        const auto Prior=W;
        auto* Bag=Ch->Pack();
        W.Spares.Add(PlateKind(3));Run->ApplyCargo(W);
        FFogGrid Grid(BagWidth,Bag->Capacity);
        if(!Done(Run->FitBag(W,Grid),TEXT("room for a single swap target before filling unused spaces")))return;
        const int Empty=Bag->Capacity-Grid.Used();
        for(int I=0;I<Empty;++I)W.Spares.Add(Supply(2,1,true));
        Run->ApplyCargo(W);
        int At=FindPiece(W.Layout,PlateKind(3),{});
        const auto Old=W.Layout;
        FString Feedback;
        if(!Done(At>=0&&!FogService::Refit(*Run,Primary,FFogGunTarget::Glass,&Old[At],Feedback)&&
            Feedback.Contains(TEXT("瞄具槽"))&&Feedback.Contains(TEXT("不匹配"))&&Feedback.Contains(TEXT("配装未变"))&&W.Layout==Old,
            TEXT("a plate cannot enter the sight socket and feedback identifies that socket")))return;
        if(!Done(At>=0&&!FogService::InField(*Run,false,INDEX_NONE,Feedback)&&Feedback.Contains(TEXT("前胸"))&&Feedback.Contains(TEXT("背包"))&&W.Layout==Old&&Suit.Front.Left()==29,
            TEXT("full bag refuses removal, retaining all cells and equipped state")))return;
        if(!Done(FogService::InField(*Run,false,At,Feedback)&&Suit.Front.Left()==120&&
            W.Layout[At].Kind==Plates&&W.Layout[At].State.Wear==11&&W.Layout[At].Cell==Old[At].Cell&&
            FogService::InField(*Run,false,At,Feedback)&&W.Layout==Old&&Suit.Front.Left()==29,
            TEXT("full bag allows a reversible exact-cell exchange at normal carry mass")))return;
        W=Prior;Run->ApplyCargo(W);
        const FFogSpec Wearing=Suit;
        if(!Done(Run->ChangeWear(Jacket,INDEX_NONE,true)&&!W.Worn.Rank[Vest]&&FindPiece(W.Layout,Jacket,Wearing)>=0&&
            !FogService::Refit(*Run,Vest,0,&Old[At],Feedback)&&Feedback.Contains(TEXT("穿上防弹衣"))&&
            !FogService::ReversePlates(*Run,Feedback)&&FindPiece(W.Layout,Jacket,Wearing)>=0&&
            Run->ChangeWear(Jacket,INDEX_NONE,false,FindPiece(W.Layout,Jacket,Wearing))&&Suit==Wearing,
            TEXT("an unworn carrier refuses fitting and returns with both damaged inserts intact")))return;
        Tap(EKeys::Four);Advance();return;
    }
    if(Stage==10)
    {
        if(!Done(ServicePage==3&&ServicePick==1&&Click(EKeys::F9,2),TEXT("select a different available family in the field")))return;
        Advance();return;
    }
    if(Stage==11)
    {
        if(!Done(Click(EKeys::Enter),TEXT("set a pending choice without immediately changing rounds")))return;
        Advance();return;
    }
    if(Stage==12)
    {
        if(!Done(W.LoadedType==1&&W.Charge==30&&W.NextSupply==Red&&W.Worn.Pouches.Contains(Red),
            TEXT("selection is not a free change and reserves nothing twice")))return;
        if(!Done(FogAmmo::Magazine(W.MountedSupply(Primary)).Contains(TEXT("下一发 霜蓝"))&&
            FogAmmo::Magazine(W.NextSupply).Contains(TEXT("下一发 陶红")),TEXT("current and pending magazine are distinct")))return;
        Photo(TEXT("choose"));Tap(EKeys::Tab);Tap(EKeys::Tab);Tap(EKeys::R);Advance();return;
    }
    if(Stage==13)
    {
        if(Elapsed<1.62f)return;
        if(!Done(Page==EFogPage::Field&&W.LoadedType==2&&W.Charge==12&&W.ActiveCapacity==30&&W.Worn.Pouches.Contains(Blue)&&
            !W.Worn.Pouches.Contains(Red)&&W.NextSupply==INDEX_NONE&&W.Activity==EFogActivity::None,
            TEXT("same-fill family switch completes through the normal timed action")))return;
        if(!Done(FogAmmo::Magazine(W.MountedSupply(Primary))==TEXT("5.56 弹匣 12/30 发 · 下一发 陶红"),
            TEXT("real reload updates magazine count, capacity and the first type")))return;
        const auto Old=Suit;
        const auto Guard=Head;
        if(!Done(!FogService::InField(*Run,true,999,ServiceNote)&&Suit==Old&&Head==Guard,
            TEXT("a stale physical row rejects without damage or loss")))return;
        auto* Store=S.Cache(0);
        if(!Done(Store&&!Store->StockCount(Jacket),TEXT("entry fixture has no second jacket before swap test")))return;
        Ch->SetActorLocation(Run->Spot(0)+FVector(-124,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Store->bSearched=true;Store->AddExtra(Jacket,{});
        Advance(40);return;
    }
    if(Stage==40)
    {
        if(!Done(Run->Near(W)==0&&S.Cache(0)->StockCount(Jacket)==1,TEXT("same tier plain copy is at the physical nearby box")))return;
        ViewPage(EFogPage::Transfer);PickRow(Jacket);Advance();return;
    }
    auto ExchangeJacket=[&]()
    {
        using namespace FogProbe;
        // The previous transfer selected the equipped object. Select the
        // actual incoming copy again, just as the pointer path does.
        if(!Render){PickRow(Jacket);Tap(EKeys::Enter);return true;}
        const auto* T=H->SearchBoard.Tiles.FindByPredicate([&](const auto& It){return It.Kind==Jacket;});
        if(!T)return false;
        for(const auto& B:H->Buttons)if(B.Key==EKeys::BackSpace&&B.Index==Vest)
        {
            auto Pixels=[&](FVector2D At){return At*H->Scale+FVector2D(H->Left,H->Top);};
            const int Width=H->SearchBoard.Width;
            const FVector2D From=Pixels(H->SearchAt+FVector2D(T->Cell%Width+.5,T->Cell/Width+.5)*H->SearchSide);
            const FVector2D To=Pixels(B.P+B.Size*.5);
            return ProbePointer(GetWorld(),From,EProbe::Down,From)&&ProbePointer(GetWorld(),To,EProbe::Move,From)&&
                ProbePointer(GetWorld(),To,EProbe::Up,To);
        }
        return false;
    };
    if(Stage==41)
    {
        if(!Done(Page==EFogPage::Transfer&&Choice==Jacket&&ExchangeJacket(),
            TEXT("transfer has a working swap control for the same type with different details")))return;
        Advance();return;
    }
    if(Stage==42)
    {
        const auto* Bin=S.Cache(0);
        if(!Done(Suit.Plain()&&W.Worn.Rank[Vest]==1&&Bin->StockCount(Jacket)==1&&
            Bin->Rating.Details[Vest].Front.Left()==29&&Bin->Rating.Details[Vest].Back.Left()==69&&
            Bin->Rating.Details[Vest].Wear==8&&Choice==Jacket,TEXT("old worn pieces follow their container, never the slot")))return;
        Photo(TEXT("exchange"));Advance();return;
    }
    if(Stage==43)
    {
        if(!Done(ExchangeJacket(),TEXT("drag the old piece from its new cell to put it back on")))return;
        Advance();return;
    }
    if(Stage==44)
    {
        if(!Done(Suit.Front.Left()==29&&Suit.Back.Left()==69&&Suit.Wear==8&&Head.Wear==14&&
            S.Cache(0)->StockCount(Jacket)==1&&S.Cache(0)->Rating.Details[Vest].Plain(),
            TEXT("both same-tier swaps conserve exact plate wear and quantity")))return;
        if(FieldFit){Advance(50);return;}
        ViewPage(EFogPage::Field);Advance(45);return;
    }
    if(FieldFit&&Stage>=50)
    {
        if(!H){Done(false,TEXT("field fit needs rendered inventory"));return;}
        FogProbe::FieldFit(*this,*H,*Run);return;
    }
    if(Stage==45)
    {
        Run->EndRound(EFogOutcome::Evacuated);Advance(14);return;
    }
    if(Stage==14)
    {
        const auto Stamp=L.Key();
        if(!Done(S.bEnded&&S.bSaved&&(FieldFit?Fitted():Returned())&&Run->Settle()&&Stamp==L.Key(),
            TEXT("controlled evacuation posts one paid receipt with every instance accounted for")))return;
        EndBench();return;
    }
}
#endif
