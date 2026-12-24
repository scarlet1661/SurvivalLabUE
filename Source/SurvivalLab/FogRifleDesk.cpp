#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRecord.h"
#include "FogRun.h"
#include "FogService.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

namespace
{
    bool InspectSubject(ARidgeController& PC,int32 Row,int32 Mount,FFogGunTarget& Seen)
    {
        using namespace FogStore;
        auto* V=PC.Voyage();
        if(!V||Mount==SideSlot)return false;
        auto* Run=PC.Fog();
        if(Run)
        {
            if((PC.Page!=EFogPage::Inventory&&PC.Page!=EFogPage::Transfer)||!Run->bReady||
                Run->R().bEnded||Run->R().Runners.IsEmpty())return false;
            const auto& W=Run->Player();
            if(Mount<0)
            {
                if(!W.bHasPack||!W.Layout.IsValidIndex(Row))return false;
                Seen.Piece=W.Layout[Row];Seen.bInPack=true;
                Seen.Shell=Seen.Piece.State.Seated;Seen.Order=Seen.Piece.State.SeatedLayers;
                Seen.Revision=0;
                return RifleGun(Seen.Piece.Kind)||Seen.Carrier();
            }
        }
        else if(!PC.AtFittingDesk())return false;
        if(Mount>=0&&(Run||Mount==Vest))
        {
            const auto& Fit=Run?Run->Player().Worn:V->Selected;
            if((Mount!=Vest&&Mount!=Primary&&Mount!=OtherPrimary)||Fit.Rank[Mount]<=0||(!Run&&Fit.Borrowed()))return false;
            Seen.Mount=Mount;Seen.Revision=Run?0:V->Ledger.Revision;
            Seen.Piece=FFogTile(Kind(Mount,Fit.Rank[Mount]),Mount,false,Fit.Details[Mount]);
            return true;
        }
        return V->InspectRifle(Row,Mount,Seen)&&!IsSidearm(Seen.Piece.Kind);
    }
}
bool ARidgeHUD::RifleTap(ARidgeController* PC,FVector2D Point,int32 Row,int32 Mount)
{
    FFogGunTarget Seen;
    if(!InspectSubject(*PC,Row,Mount,Seen)){LastRifleClick=-10.;return false;}
    const double Now=GetWorld()->GetRealTimeSeconds();
    const bool Again=LastRifleRevision==Seen.Revision&&LastRifleSlot==Mount&&LastRifle==Seen.Piece&&
        Now>=LastRifleClick&&Now-LastRifleClick<=.42&&(Point-LastRiflePoint).SizeSquared()<=144.;
    if(Again)
    {
        LastRifleClick=-10.;CancelDrag();
        return PC->OpenRifle(Row,Mount);
    }
    LastRifle=Seen.Piece;LastRifleRevision=Seen.Revision;LastRifleSlot=Mount;
    LastRiflePoint=Point;LastRifleClick=Now;
    return false;
}

bool ARidgeController::OpenRifle(int32 Row,int32 Mount)
{
    FFogGunTarget Target;
    if(!InspectSubject(*this,Row,Mount,Target))return false;
    if(Mount>=0&&(Fog()||Mount==FogStore::Vest))
    {
        if(Fog())WearPick=Mount;
        else {Choice=Mount;bEditOther=false;}
        OpenService(Target.Piece.Kind);
        return Page==EFogPage::Service;
    }
    ServiceReturn=Page;ServiceTier=UpgradeTo;
    ServiceSearch=Page==EFogPage::Transfer?SearchId:INDEX_NONE;
    ServiceRow=Mount>=0?Mount:Row;
    const float KeepYaw=FitYaw;
    ViewPage(EFogPage::Service);FitYaw=KeepYaw;
    GunTarget=Target;GunYaw=GunTilt=0.f;
    GunList(Target.Carrier()?int(Target.Piece.State.Front.Rank&&!Target.Piece.State.Back.Rank):FFogGunTarget::Well);
    ServiceNote.Reset();
    return true;
}

void ARidgeController::GunList(int32 Socket)
{
    GunSocket=Socket;GunChoice=INDEX_NONE;GunStock.Reset();
    if(GunTarget.Carrier())bRearPlate=Socket==1;
    auto Collect=[&](const TArray<FFogTile>& Items)
    {
        for(const auto& Cell:Items)if(GunTarget.Matches(Socket,Cell.Kind)&&Cell.State.Valid(Cell.Kind))GunStock.Add(Cell);
    };
    if(GunTarget.bInPack)
    {
        if(auto* Run=Fog();Run&&Run->bReady&&!Run->R().Runners.IsEmpty())Collect(Run->Player().Layout);
    }
    else if(const auto* V=Voyage())Collect(V->LockerItems());
    GunStock.Sort([](const FFogTile& A,const FFogTile& B){return A.Cell<B.Cell;});
}

void ARidgeController::MoveRifle(FVector2D Point)
{
    if(!GunOpen()||!bGunDrag)return;
    const auto Move=Point-GunGrab;
    GunYaw=FMath::UnwindDegrees(float(GunOrigin.X+Move.X*.50));
    GunTilt=FMath::Clamp(float(GunOrigin.Y-Move.Y*.45),-74.f,74.f);
}

bool ARidgeController::GunInput(FKey KeyCode,int32 Hit)
{
    using namespace FogStore;
    auto* V=Voyage();
    if(!GunOpen()||!V)return false;
    if(KeyCode==EKeys::RightMouseButton||KeyCode==EKeys::Escape||KeyCode==EKeys::Tab||KeyCode==EKeys::L)
    {
        const bool Cancel=KeyCode==EKeys::RightMouseButton||KeyCode==EKeys::Escape;
        if(Cancel&&bGunDrag)
        {GunYaw=GunOrigin.X;GunTilt=GunOrigin.Y;bGunDrag=false;return true;}
        if(Cancel&&GunChoice>=0)
        {GunChoice=INDEX_NONE;ServiceNote.Reset();return true;}
        const auto Piece=GunTarget.Piece;
        if(GunTarget.bInPack)
        {
            auto* Run=Fog();
            if(!Run||!Run->bReady||Run->R().bEnded||Run->R().Runners.IsEmpty()){ViewPage(EFogPage::Field);return true;}
            auto& W=Run->Player();
            auto* Bin=ServiceReturn==EFogPage::Transfer?Run->R().Cache(ServiceSearch):nullptr;
            ViewPage(Bin&&Bin->Readable(W)&&Run->Near(W)==ServiceSearch?EFogPage::Transfer:EFogPage::Inventory);
            const int Row=W.Layout.IndexOfByKey(Piece);
            PickRow(Row>=0?Piece.Kind:INDEX_NONE);BagPick=Row;
            return true;
        }
        const int Mount=GunTarget.Mount;
        const int Where=Mount<0?V->Ledger.Shelves.IndexOfByKey(GunTarget.Piece):FamilySlot(Mount);
        const float Keep=FitYaw;
        ViewPage(ServiceReturn);
        FitYaw=Keep;UpgradeTo=ServiceTier;bEditOther=Mount==OtherPrimary;
        Choice=Where;ReservePick=INDEX_NONE;
        if(Mount<0)ShelfMark=Where>=0?Piece:FFogTile{};
        SyncFitting();
        return true;
    }
    if(KeyCode==EKeys::Home){GunYaw=GunTilt=0;bGunDrag=false;return true;}
    if(GunTarget.Carrier()&&(KeyCode==EKeys::F||KeyCode==EKeys::G))
    {GunList(KeyCode==EKeys::G?1:0);ServiceNote.Reset();return true;}
    if(KeyCode==EKeys::F8&&Hit>=0&&Hit<(GunTarget.Carrier()?2:FFogGunTarget::Count))
    {GunList(Hit);ServiceNote.Reset();return true;}
    if(KeyCode==EKeys::F9&&(GunStock.IsValidIndex(Hit)||Hit==INDEX_NONE))
    {GunChoice=Hit;ServiceNote.Reset();return true;}
    const bool Prev=KeyCode==EKeys::Up||KeyCode==EKeys::MouseScrollUp;
    if(Prev||KeyCode==EKeys::Down||KeyCode==EKeys::MouseScrollDown)
    {
        GunChoice=FMath::Clamp(GunChoice+(Prev?-1:1),INDEX_NONE,GunStock.Num()-1);
        ServiceNote.Reset();return true;
    }
    const bool Remove=KeyCode==EKeys::Delete||KeyCode==EKeys::X;
    const bool Reverse=KeyCode==EKeys::Y&&GunTarget.Carrier()&&GunChoice<0;
    if(!Reverse&&!Remove&&KeyCode!=EKeys::Enter)return true;
    const int Current=GunTarget.Installed(GunSocket);
    if(!Reverse&&(Remove?Current<0:!GunStock.IsValidIndex(GunChoice)))return true;
    const int Sound=Reverse?GunTarget.Piece.Kind:Remove?Current:GunStock[GunChoice].Kind;
    const int At=Reverse?FFogGunTarget::Count:GunSocket;
    const auto* Part=Remove||Reverse?nullptr:&GunStock[GunChoice];
    if(GunTarget.bInPack)
    {
        if(auto* Run=Fog();Run&&FogService::RefitPack(*Run,GunTarget,At,Part,ServiceNote))GunList(GunSocket);
        return true;
    }
    if(Fog())return true;
    if(V->RefitRifle(GunTarget,At,Part))
    {
        GunList(GunSocket);
        if(auto* Ch=Runner())Ch->ItemCue(Sound,true);
    }
    ServiceNote=V->Report;
    return true;
}

void ARidgeHUD::RifleDesk(ARidgeController* PC)
{
    using namespace FogStyle;
    using namespace FogStore;
    using Target=FFogGunTarget;
    const auto& Gun=PC->GunTarget;
    const auto& Stock=PC->GunStock;
    const int Slot=PC->GunSocket,Pick=PC->GunChoice;
    const int Grade=GradeOf(Gun.Piece.Kind);
    const auto& Actual=Gun.Piece.State;
    Target Look=Gun;
    const bool Trial=Stock.IsValidIndex(Pick)&&Gun.Preview(Slot,&Stock[Pick],Look);
    const auto& After=Look.Piece.State;
    const int Old=Gun.Installed(Slot),Sample=Look.Installed(Slot);
    const float X=(Width-1298)*.5f,Y=(Height-706)*.5f,L=X+21,T=Y+94,R=L+870,W=386;
    const bool PackItem=Gun.bInPack,Armor=Gun.Carrier();
    auto AtCell=[PackItem](int Cell)
    {
        const int Columns=PackItem?BagWidth:DepotWidth;
        return FString::Printf(TEXT("%c%02d"),'A'+Cell%Columns,Cell/Columns+1);
    };
    auto Socket=[](int S)->const TCHAR*
    {return S==Target::Well?TEXT("弹匣"):S==Target::Glass?TEXT("瞄具"):SocketLabel(S);};
    auto NameOf=[](int S,int Item)->FString
    {
        if(S==Target::Well)return Item<0?FString(TEXT("未装弹匣")):
            FogStore::Label(Item);
        if(S==Target::Glass)return FString(SightName(Item<0?0:Item-Lenses+1));
        return FString(PieceLabel(S,Item<0?0:1+(Item-Fittings)%2));
    };
    auto Location=Gun.Mount<0?FString(PackItem?TEXT("背包    /    "):TEXT("储物柜    /    "))+AtCell(Gun.Piece.Cell):
        PC->Voyage()->Selected.PrimaryAt(0)==Gun.Mount?FString(TEXT("主武器    /    01")):FString(TEXT("主武器    /    02"));
    PaperWindow(X,Y,1298,706,Armor?TEXT("插板管理"):TEXT("枪械改装"),Location);
    Type(FogStore::Label(Gun.Piece.Kind),L+459,Y+38,225,25,Ivory,Heavy,1);
    const float Kg=Mass(Gun.Piece.Kind)+After.MassDelta()+
        (After.Seated<0&&Look.Shell>=0?Mass(Look.Shell):0.f);
    Type(FString::Printf(TEXT("%.2f kg"),Kg),L+698,Y+40,112,20,Paper,Dial,1);
    Box(X+1080,Y+17,198,44,PC->GunChoice>=0?TEXT("Esc    取消预览"):TEXT("Esc    返回"),EKeys::Escape);

    if(Armor)
    {
        constexpr float Span=848;
        Wash(L,T,Span,590,Shade,SteelPlate);
        const auto& Focus=Slot?After.Back:After.Front;
        DeskModel(FogService::CurrentModel(Gun.Piece.Kind,After),After,INDEX_NONE,L+18,T+45,395,395);
        Type(TEXT("衣身"),L+31,T+36,100,18,Paper,Heavy);
        Type(FString::Printf(TEXT("耐久 %d / %d"),Endurance(Gun.Piece.Kind)-After.Wear,Endurance(Gun.Piece.Kind)),
            L+150,T+36,210,18,Paper,Body,1);
        for(int I=0;I<2;++I)
        {
            const bool On=Slot==I;
            const auto& Was=I?Actual.Back:Actual.Front;
            const auto& Plate=I?After.Back:After.Front;
            const float U=L+422,V=T+40+I*186;
            Panel(U,V,399,168,On?SelectedInk:Over(U,V,399,168)?TabFill:Shade);
            Panel(U,V,4,168,On?Brass:Rule);
            Type(I?TEXT("G    后背"):TEXT("F    前胸"),U+22,V+28,190,19,On?Warm:Paper,Heavy);
            if(On&&Trial)Type(TEXT("预览"),U+264,V+28,109,16,Warm,Heavy,1);
            if(Plate.Rank)Model(FogStore::Model(PlateKind(Plate.Rank)),U+21,V+48,95);
            else Glyph(Icon::Layers,U+50,V+77,40,Ash);
            Type(Plate.Rank?FogStore::Label(PlateKind(Plate.Rank)):FString(TEXT("空插槽")),U+135,V+73,242,23,Ivory,Heavy);
            Type(Plate.Rank?FString::Printf(TEXT("耐久 %d / %d"),Plate.Left(),Plate.Max()):FString(TEXT("仅衣身防护")),
                U+135,V+107,242,17,Paper);
            if(On&&Trial)Type(FString::Printf(TEXT("耐久变化    %+d"),Plate.Left()-Was.Left()),U+135,V+137,233,16,Warm);
            Buttons.Add({{U,V},{399,168},EKeys::F8,I});
        }
        Panel(L+26,T+440,795,1,Rule);
        Type(Slot?TEXT("后背"):TEXT("前胸"),L+32,T+482,85,19,Warm,Heavy);
        Type(Focus.Rank?FString::Printf(TEXT("插板防护 %d 级"),Effective(PlateKind(Focus.Rank),Focus.Wear)):FString(TEXT("未装插板")),L+124,T+482,270,19,Ivory);
        if(!Trial&&Actual.Front!=Actual.Back)Box(L+422,T+459,399,47,TEXT("Y    对调前后插板"),EKeys::Y);
        Type(PC->ServiceNote.IsEmpty()?(Trial?TEXT("预览中，按 Enter 确认"):TEXT("选择前胸或后背，再选择插板")):PC->ServiceNote,
            L+31,T+551,784,18,Trial?Warm:Paper);
    }
    else
    {
    // Project the part anchors through the same orthographic capture as the
    // live rifle. They stay attached when the weapon is turned or refitted.
    constexpr float Span=848,Depth=Span*600/1120;
    BenchCloth(L,T,Span,Depth);
    if(PC->bGunDrag&&CursorPos.X>=0)PC->MoveRifle(CursorPos);
    const int GunId=OutfitModel(Primary,Grade,After.Mod,After.Sight);
    DeskModel(GunId,After,Look.Shell,L,T,Span,Depth);
    Buttons.Add({{L,T+71},{Span,Depth-142},EKeys::F10});
    const int Layout[]={Tail,Target::Glass,FrontEnd,Palm,Target::Well,Fore};
    const FVector Spots[]={{-23.,0.,8.},{-2.,0.,-4.},{23.,0.,6.},{44.,0.,7.},{.6,0.,After.Sight?14.5:11.},{8.65,0.,Look.Shell>=0?-9.:.6}};
    constexpr float Card=212,High=67;
    const float Axis[]={10,318,626,90,318,546};
    auto Wire=[&](FVector2D A,FVector2D B,FLinearColor Ink,float Size)
    {
        DrawLine(Left+A.X*Scale,Top+A.Y*Scale,Left+B.X*Scale,Top+B.Y*Scale,Ink,Size*Scale);
    };
    for(int Pass=0;Pass<2;++Pass)for(int I=0;I<6;++I)
    {
        const int S=Layout[I],K=Look.Installed(S);
        const bool Chosen=Slot==S,Above=I<3;
        const float U=L+Axis[I],V=Above?T+5:T+Depth-High-5;
        const bool Hot=Over(U,V,Card,High),On=Chosen||Hot;
        if(On!=(Pass>0))continue;
        const auto Accent=Chosen?Warm:Hot?Ivory:Steel;
        if(BenchProp&&BenchLens&&DeskId==GunId)
        {
            const FVector WorldPin=BenchProp->GetComponentTransform().TransformPosition(Spots[S]);
            const FVector ViewPin=BenchLens->GetComponentTransform().InverseTransformPosition(WorldPin);
            const FVector2D Pin(L+Span*.5+ViewPin.Y*Span/100.,T+Depth*.5-ViewPin.Z*Span/100.);
            const FVector2D Edge(U+Card*.5,Above?V+High:V);
            const FVector2D Elbow(Edge.X,Edge.Y+(Above?17.:-17.));
            const auto Hue=On?Accent:FLinearColor(.177f,.257f,.255f);
            if(On){Wire(Edge,Elbow,Carbon,4.f);Wire(Elbow,Pin,Carbon,4.f);}
            Wire(Edge,Elbow,Hue,On?2.f:1.f);Wire(Elbow,Pin,Hue,On?2.f:1.f);
            if(On)
            {
                const float R0=9.f+.65f*FMath::Sin(GetWorld()->GetRealTimeSeconds()*4.0);
                Vignette(Pin.X,Pin.Y,19,19,Opacity(Carbon,.95f));
                FVector2D Last=Pin+FVector2D(R0,0);
                for(int N=1;N<=20;++N)
                {
                    const float A=N*PI*.1f;
                    const FVector2D Next=Pin+FVector2D(FMath::Cos(A)*R0,FMath::Sin(A)*R0);
                    Wire(Last,Next,Hue,1.6f);
                    Last=Next;
                }
            }
            const float Dot=On?6:4;
            Panel(Pin.X-Dot/2-1,Pin.Y-Dot/2-1,Dot+2,Dot+2,Carbon);
            Panel(Pin.X-Dot/2,Pin.Y-Dot/2,Dot,Dot,Hue);
        }
        Wash(U,V,Card,High,Chosen?SelectedInk:Hot?TabFill:SteelPlate,Chosen?SelectedInk:Shade);
        if(On)Panel(U,V,3,High,Accent);
        Panel(U,V+(Above?High-2:0),Card,2,On?Accent:Rule);
        if(K>=0)Model(FogStore::Model(K),U+3,V+5,57);
        else Glyph(S==Target::Glass?Icon::Target:S==Target::Well?Icon::Layers:Icon::Tune,U+16,V+20,27,On?Accent:Ash);
        Type(Socket(S),U+64,V+19,90,15,On?Accent:Ash);
        if(Trial&&Chosen)Type(TEXT("预览"),U+150,V+19,50,14,Warm,Heavy,1);
        Type(NameOf(S,K),U+64,V+44,Card-72,17,On?Ivory:Paper,Heavy);
        Buttons.Add({{U,V},{Card,High},EKeys::F8,S});
    }
    const auto Before=Balance(Grade,Actual),Now=Balance(Grade,After);
    auto Stat=[&](int I,const TCHAR* Tag,double Base,double Value,bool Higher=true,bool Decimal=false)
    {
        const float U=L+I*142.f,V=T+Depth+37;
        if(I)Panel(U-12,V-11,1,55,Rule);
        const float Delta=Value-Base;
        const auto DeltaTint=(Delta>0)==Higher?Moss:Alert;
        const bool Changed=FMath::Abs(Delta)>.002f;
        if(Changed)Wash(U-5,V-16,123,59,Opacity(DeltaTint,.102f),Opacity(DeltaTint,.012f),true);
        Type(Tag,U,V,125,16,Changed?Paper:Ash);
        Type(Decimal?FString::Printf(TEXT("%.2f"),Value):FString::FromInt(FMath::RoundToInt(Value)),U,V+30,74,26,Ivory,Dial);
        if(Changed)
            Type(Decimal?FString::Printf(TEXT("%+.2f"),Delta):FString::Printf(TEXT("%+d"),FMath::RoundToInt(Delta)),
                U+64,V+32,61,17,DeltaTint,Dial);
    };
    Stat(0,TEXT("人机工效"),Before.Ergonomics,Now.Ergonomics);
    Stat(1,TEXT("垂直后坐"),Before.Vertical,Now.Vertical,false);
    Stat(2,TEXT("水平后坐"),Before.Horizontal,Now.Horizontal,false);
    Stat(3,TEXT("枪口稳定"),Before.Stability,Now.Stability);
    Stat(4,TEXT("精度   MOA"),Before.MOA,Now.MOA,false,true);
    Stat(5,TEXT("射速   RPM"),Before.RPM(),Now.RPM());
    Panel(L,T+Depth+92,Span,1,Rule);
    Glyph(Icon::Mouse,L,T+Depth+111,20,Ash);
    Type(TEXT("拖动旋转   /   Home 复位"),L+31,T+Depth+121,300,16,Paper);
    Type(PC->ServiceNote.IsEmpty()?(Trial?TEXT("正在预览，尚未装入"):TEXT("选择枪上部件查看装配")):PC->ServiceNote,
        L+308,T+Depth+121,Span-310,17,Trial?Warm:Paper,Body,1);

    }
    Panel(R-13,T,1,589,Rule);
    Type(Armor?(Slot?TEXT("后插板"):TEXT("前插板")):Socket(Slot),R,T+15,155,23,Ivory,Heavy);
    Type(Trial?TEXT("装配预览"):TEXT("当前装配"),R+157,T+15,W-157,16,Trial?Warm:Moss,Heavy,1);
    Wash(R,T+40,W,125,Trial?SelectedInk:SteelPlate,Shade);
    if(Sample>=0)Model(FogStore::Model(Sample),R+5,T+46,110);
    else Glyph(Slot==Target::Well?Icon::Layers:Icon::Tune,R+32,T+78,48,Ash);
    Type(Armor?(Sample>=0?FogStore::Label(Sample):FString(TEXT("空插槽"))):NameOf(Slot,Sample),R+123,T+64,W-131,22,Ivory,Heavy);
    if(Armor)
    {
        const auto& Plate=Slot?After.Back:After.Front;
        Type(Plate.Rank?FString::Printf(TEXT("耐久 %d / %d"),Plate.Left(),Plate.Max()):FString(TEXT("选择下方插板")),R+123,T+107,W-131,16,Paper);
    }
    else if(IsMag(Sample))
    {
        const int Read=AmmoTrack(Sample,FFogSpec::Magazine(Look.Order),R+123,T+88,W-134,44,true);
        int Peek=Sample;
        int64 AmmoOrder=Look.Order;
        for(int I=0;I<Read;++I)Unseat(Peek,AmmoOrder);
        const auto Info=Read>0?FString::Printf(TEXT("第 %d 发    %s"),Read+1,Series(Family(Peek)).Name):
            Rounds(Sample)>0?FString(TEXT("下一发    "))+Series(Family(Sample)).Name:FString(TEXT("空匣"));
        Type(Info,R+123,T+147,W-131,15,Paper);
    }
    else
    {
        const auto Hint=Slot==Target::Well?PackItem?TEXT("背包内可直接换匣"):Gun.Shell==FFogSpec::UnsetWell?
            TEXT("出发时优先使用快取匣"):TEXT("空仓出发，不占用快取匣"):
            Slot==Target::Glass?SightDetail(After.Sight):PieceEffect(Slot,After.Part(Slot));
        Type(Hint,R+123,T+107,W-131,16,Paper);
    }
    Type(Slot==Target::Well?TEXT("适配弹匣"):PackItem?TEXT("背包可用"):TEXT("储物柜可用"),R,T+193,182,19,Ivory,Heavy);
    const int N=Stock.Num(),Start=FMath::Clamp(Pick-2,0,FMath::Max(N-5,0));
    const TCHAR* Unit=Slot==Target::Well?TEXT("匣"):TEXT("件");
    Type(N>5?FString::Printf(TEXT("滚轮    %d - %d  /  %d %s"),Start+1,Start+5,N,Unit):FString::Printf(TEXT("%d %s"),N,Unit),
        R+158,T+193,W-158,16,Ash,Body,1);
    if(!N)
    {
        Panel(R,T+217,W,158,Shade);
        Glyph(Icon::Crate,R+W*.5-15,T+245,30,Ash);
        Type(PackItem?TEXT("背包无适配物品"):TEXT("储物柜无适配物品"),R,T+302,W,18,Paper,Heavy,.5f);
        Type(PackItem?TEXT("请先拾取适配物品"):Armor?TEXT("先将插板存入储物柜"):Slot==Target::Well?TEXT("可拖入适配弹匣"):TEXT("可在舰上枪匠处补给"),R,T+334,W,16,Ash,Body,.5f);
    }
    for(int I=Start;I<FMath::Min(N,Start+5);++I)
    {
        const auto& Source=Stock[I];
        const int K=Source.Kind;
        const float A=T+216+(I-Start)*55;
        const bool Selected=I==Pick;
        const auto ShadeIn=Selected?SelectedInk:Over(R,A,W,51)?TabFill:SteelPlate;
        Panel(R,A,W,51,ShadeIn);Panel(R,A,3,51,Selected?Brass:Rule);
        Model(FogStore::Model(K),R+6,A+1,49);
        Type(Armor?FogStore::Label(K):NameOf(Slot,K),R+59,A+26,151,17,Selected?Warm:Ivory,Heavy);
        if(IsMag(K))AmmoTrack(K,Source.State,R+205,A+7,102,37);
        else if(Armor)Type(FString::Printf(TEXT("耐久 %d"),Endurance(K)-Source.State.Wear),R+198,A+27,100,15,Paper,Body,1);
        else Type(FString::Printf(TEXT("%.2f kg"),Mass(K)),R+198,A+27,100,15,Ash,Body,1);
        Type(AtCell(Source.Cell),R+312,A+26,59,16,Selected?Warm:Paper,Dial,1);
        Buttons.Add({{R,A},{W,51},EKeys::F9,I});
    }
    if(Trial)
    {
        Type(FString(TEXT("现装    "))+(Armor?(Old>=0?FogStore::Label(Old):FString(TEXT("空插槽"))):NameOf(Slot,Old)),R,T+511,W-121,16,Paper);
        Type(TEXT("取消预览"),R+W-110,T+511,108,16,Over(R+W-112,T+492,112,38)?Ivory:Warm,Heavy,1);
        Buttons.Add({{R+W-112,T+492},{112,38},EKeys::F9,INDEX_NONE});
    }
    else if(Old>=0)Type(PackItem?TEXT("卸下后放回背包"):TEXT("卸下后放回储物柜"),R,T+511,W,16,Ash);
    auto Act=[&](float U,float D,FKey KeyCode,const FString& Title,bool Enabled)
    {
        if(Enabled)Box(U,T+540,D,49,Title,KeyCode,KeyCode==EKeys::Enter);
        else
        {
            Panel(U,T+540,D,49,Shade);
            Type(Title,U,T+564,D,17,Ash,Heavy,.5f);
        }
    };
    Act(R,190,EKeys::Delete,PackItem?TEXT("Del    卸回背包"):TEXT("Del    卸回储物柜"),Old>=0);
    Act(R+199,W-199,EKeys::Enter,Old>=0?TEXT("Enter    替换"):TEXT("Enter    装入"),Trial);
}
