#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"
#include "FogChartMarks.h"
#include "FogWorkshop.h"
#include "Engine/Texture2D.h"

UTexture2D* ARidgeHUD::SiteImage(int32 Map,bool Floor)
{
    if(!Fog::DistrictRaid(Map))return nullptr;
    if(Map!=ImageSite||Floor!=bFloorImage)
    {
        constexpr const TCHAR* Sites[]={TEXT("Tiger"),TEXT("Hall"),TEXT("Lab"),TEXT("Campus")};
        static_assert(UE_ARRAY_COUNT(Sites)==Fog::FieldCount-Fog::Tiger);
        const FString Key=FString(TEXT("T_"))+Sites[Map-Fog::Tiger]+(Floor?TEXT("Plan"):TEXT("Card"));
        DistrictImage=LoadObject<UTexture2D>(nullptr,*(FString(TEXT("/Game/Ridge/Dispatch/"))+Key+TEXT(".")+Key));
        ImageSite=Map;
        bFloorImage=Floor;
        ensureMsgf(DistrictImage,TEXT("Missing district artwork %s"),*Key);
    }
    return DistrictImage.Get();
}

void ARidgeHUD::StreetCard(int Map,float X,float Y,float W,float H)
{
    if(W<=0||H<=0)return;
    auto* Photo=SiteImage(Map,false);
    if(!Photo){Panel(X,Y,W,H,FogStyle::Shade);return;}
    const float U=FMath::Min(1.f,W/H*9.f/16.f),V=FMath::Min(1.f,H/W*16.f/9.f);
    // Preserve the clock faces and entrance lintels in the wide contract strip.
    const float Bias=Map==Fog::Tiger?.07f:Map==Fog::Hall?.26f:Map==Fog::Lab?.33f:.46f;
    DrawTexture(Photo,Left+X*Scale,Top+Y*Scale,W*Scale,H*Scale,.5f-.5f*U,(1.f-V)*Bias,U,V,
                FLinearColor::White,BLEND_Opaque);
}

void ARidgeHUD::StreetPlan(ARidgeController* PC,AFogRun* Run,float X,float Y,float W,float H,bool Full)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const auto& Me=Run->Player();
    const auto Base=S.StreetBase();
    const auto Here=Me.Body->FootPoint()-Base;
    if(S.BetweenWards(Me.Body->FootPoint()))
    {
        const double East=(Me.Body->FootPoint()-S.StreetBase(Fog::Hall)).X;
        Panel(X,Y,W,H,Shade);
        const float U=W/6650.f,Middle=Y+H*.5f;
        auto AtX=[&](double E){return X+W*.5f+float(E-7875.)*U;};
        Panel(AtX(5180),Middle-235*U,5390*U,470*U,SteelPlate);
        for(int I=0;I<6;I++)Panel(AtX(5930+I*38),Middle-235*U,1.3f,470*U,Warm);
        for(int End:{5180,10570})FogMarks::Passage(*this,{AtX(End),Middle},false,Full);
        ChartArrow({AtX(East),Middle+float(Here.Y)*U},Me.Body->AimHeading().Yaw,Full,S.bEnded);
        if(Full)
        {
            Type(TEXT("主楼  /  上行"),X+23,Middle-69,200,18,Paper,Heavy);
            Type(TEXT("缓冲间"),X+W*.5-60,Middle+67,120,17,Moss,Heavy,.5f);
            Type(TEXT("实验室  /  06"),X+W-220,Middle-69,193,18,Paper,Heavy,1);
        }
        return;
    }
    auto Relative=[&](const TArray<FVector>& Points)
    {
        TArray<FVector> LocalPath;
        for(const auto& Point:Points)LocalPath.Add(Point-Base);
        return LocalPath;
    };
    const int Goal=S.bEnded?S.ExitUsed:S.bRouteMuted?INDEX_NONE:Run->Objective();
    const bool Live=Full&&!S.bEnded;
    if(Run->bCourtOpen&&Fog::FStreet::BeyondCourt(S.MapId,Here))
    {
        Panel(X,Y,W,H,Shade);
        const float Unit=FMath::Min(W/21100.f,H/19300.f);
        auto Yard=[&](double E,double N){return FVector2D(X+W*.5f+(E-1200.)*Unit,Y+H*.5f+(N-5150.)*Unit);};
        for(int I=0;I<2;++I)
        {
            const auto Corner=Yard(I?-7700.:-5100.,I?6620.:-3680.);
            Panel(Corner.X,Corner.Y,15200*Unit,7360*Unit,SteelPlate);
            const auto Point=Yard(I?4050.:2000.,I?8880.:900.);
            Panel(Point.X-3,Point.Y-3,6,6,Warm);
            if(Full)Type(I?TEXT("校区   /   北货场"):TEXT("主楼   /   档案室"),Point.X-225,Point.Y,212,17,Ivory,Heavy,1);
        }
        const auto Verge=Yard(6652,3680);
        Panel(Verge.X-3,Verge.Y,7,2940*Unit,Moss);
        if(Full)Type(TEXT("后院校道"),Verge.X-205,Y+H*.5f,186,18,Moss,Heavy,1);
        const auto P=Here+Fog::FStreet::CourtDelta(S.MapId);
        ChartArrow(Yard(P.X,P.Y),Me.Body->AimHeading().Yaw,Full,S.bEnded);
        return;
    }
    if(Run->bWharfOpen&&Fog::FStreet::BeyondQuay(S.MapId,Here))
    {
        // Both shores on one north-up sheet. The far pier is a landmark, not a second extraction.
        Panel(X,Y,W,H,Shade);
        const float Unit=FMath::Min(W/20800.f,H/19800.f);
        auto Quay=[&](FVector2D Q){return FVector2D(X+W*.5f,Y+H*.5f)+(Q-FVector2D(2500,5400))*Unit;};
        for(int Bank=0;Bank<2;++Bank)
        {
            const auto Edge=Quay({-5100.,Bank*10800.-3680.});
            Panel(Edge.X,Edge.Y,15200*Unit,7360*Unit,SteelPlate);
            const auto Pier=Quay({-4530.,Bank*10800.-2320.});
            const auto Door=Quay({Bank?-2240.:-4350.,Bank?7120.:3680.});
            const auto Centre=Quay({Bank?1100.:-2740.,Bank?10800.:0.});
            if(Full)
            {
                Type(Bank?TEXT("主楼渡口"):TEXT("货站栈桥"),Pier.X+8,Pier.Y,167,17,Warm,Heavy);
                Type(Bank?TEXT("主楼   /   值班厅"):TEXT("虎口   /   海关钟楼"),Centre.X+18,Centre.Y,224,18,Ivory,Heavy);
            }
            for(auto Marker:{Pier,Centre,Door})Panel(Marker.X-3,Marker.Y-3,6,6,Marker==Pier?Warm:Moss);
        }
        const FVector2D Path[]={{-4350,3680},{-4350,4260},{-3360,5510},{-2240,6470},{-2240,7120}};
        for(int J=1;J<UE_ARRAY_COUNT(Path);++J)
        {
            const auto From=Quay(Path[J-1]),To=Quay(Path[J]);
            Ink(From.X,From.Y,To.X,To.Y,Moss,Full?7.f:2.f);
        }
        if(Full)Type(TEXT("西堤步道"),X+W*.5f-55,Y+H*.5f,212,19,Moss,Heavy);
        ChartArrow(Quay(FVector2D(Here+Fog::FStreet::QuayDelta(S.MapId))),Me.Body->AimHeading().Yaw,Full,S.bEnded);
        return;
    }
    if(FogMarks::Below(S.MapId,Here))
    {
        // The stairwell lies directly underneath other 1F rooms. Switch the
        // projection, including trail, navigation, beacons and hit targets.
        const float Unit=FMath::Min(W/3410.f,H/1630.f);
        const FVector2D Centre(X+W*.5-3835.*Unit,Y+H*.5);
        auto Project=[&](double E){return Centre+FVector2D(E*Unit,0.);};
        const auto TopStep=Project(2500),Door=Project(Fog::FStreet::Lower().X);
        const float Depth=235*Unit;
        Panel(X,Y,W,H,Shade);
        Panel(TopStep.X,TopStep.Y-Depth,2670*Unit,2*Depth,SteelPlate);
        for(int D:{-1,1})
            Ink(TopStep.X,TopStep.Y+Depth*D,Project(5170).X,TopStep.Y+Depth*D,Ash,Full?2.f:1.f);
        for(int N=0;N<20;N+=Full?1:4)
            Panel(TopStep.X+N*38*Unit,TopStep.Y-Depth,Full?2:1,2*Depth,Opacity(Paper,.55f));
        TArray<FVector> Track;
        for(int I=S.Trail.Num()-1;I>=0&&Fog::FStreet::InWell(S.Trail[I]-Base);--I)Track.Add(S.Trail[I]-Base);
        ChartPath(Track,Centre,Unit,Here,false,Full);
        if(!S.bEnded)
        {
            Track.Reset();
            for(const auto& Way:Relative(Run->Hint))
            {
                if(!Fog::FStreet::InWell(Way))break;
                Track.Add(Way);
            }
            ChartPath(Track,Centre,Unit,Here,true,Full);
        }
        const bool Lab=Goal==Fog::LabAccess;
        auto Symbol=[&](FVector2D P,bool Blocked,bool Target)
        {
            const auto Q=P-FVector2D(0,Depth+(Full?37:12));
            Ink(P.X,P.Y,Q.X,Q.Y,Ash,1.5f);
            FogMarks::Passage(*this,Q,Blocked,Full,P.X<Door.X);
            if(Target)ChartBeacon(Q,Full,false);
            return Q;
        };
        const auto West=Symbol(TopStep,false,Goal>=0&&!Lab);
        const auto East=Symbol(Door,Run->PassageBlocker()!=nullptr,Lab);
        if(Live)Buttons.Add({East-FVector2D(17,17),{34,34},EKeys::F8,Fog::LabAccess});
        if(Full)
        {
            Type(TEXT("B1    /    地下连廊"),X+22,Y+36,340,23,Ivory,Heavy);
            Type(TEXT("西    1F 值班厅"),West.X+32,West.Y,246,18,Warm,Heavy);
            Type(TEXT("东    实验室入口"),East.X-275,East.Y,243,18,Warm,Heavy,1);
            Type(TEXT("上楼后到 A 或 B 口撤离"),X+28,Y+H-117,W*.5f-33,17,Paper);
            Type(TEXT("进入实验室后继续行动"),X+W*.5,Y+H-117,W*.5f-28,17,Paper,Body,1);
            ChartMargin(Run,X,Y+57,W,41,Y+H-52,Unit);
        }
        else Type(TEXT("B1"),X+4,Y+13,43,15,Ivory,Heavy);
        ChartArrow(Centre+FVector2D(Here)*Unit,Me.Body->AimHeading().Yaw,Full,S.bEnded);
        return;
    }
    const float K=FMath::Min(W/16000.f,H/8100.f);
    const FVector2D Origin(X+W*.5f-2500*K,Y+H*.5f);
    auto At=[&](FVector P){return Origin+FVector2D(P)*K;};
    const float L=Origin.X-5500*K,T=Origin.Y-4050*K,U=16000*K,V=8100*K;
    Panel(X,Y,W,H,Shade);
    auto* Survey=SiteImage(S.MapId,true);
    if(Survey)
    {
        DrawTexture(Survey,Left+L*Scale,Top+T*Scale,U*Scale,V*Scale,0,0,1,1,
                    Full?FLinearColor(.38f,.58f,.63f):FLinearColor(.27f,.42f,.45f),BLEND_Opaque);
        Panel(L,T,U,V,Opacity(SteelPlate,Full?.29f:.42f));
    }
    if(Full)
    {
        for(int I=-5;I<11;++I)Panel(Origin.X+I*1000*K,T,.9f,V,Opacity(Paper,.135f));
        for(int I=-4;I<=4;++I)Panel(L,Origin.Y+I*1000*K,U,.9f,Opacity(Paper,.135f));
    }
    if(S.MapId==Fog::Tiger)
        Panel(Origin.X+860*K,Origin.Y-1830*K,2980*K,1090*K,Opacity(Alert,.22f));
    // Project the same obstacles that the crew navigate. Do not use a survey of another level.
    for(const auto& B:Run->Path.Blocks)
    {
        if(B.Half.X<52&&B.Half.Y<52)continue;
        const auto TL=Origin+K*(B.Centre-B.Half);
        Panel(TL.X,TL.Y,FMath::Max(1.,2*K*B.Half.X),FMath::Max(1.,2*K*B.Half.Y),B.bVault?Opacity(Brass,.53f):Opacity(SteelPlate,Survey?.49f:.81f));
    }
    const auto Steps=At(FVector(2500,0,0));
    const auto Checkpoint=At(FVector(320,0,0));
    if(Full&&S.City())
    {
        // Reserve only public or already discovered markers. A closed crate's
        // contents must never influence what the player can see on the map.
        TArray<FBox2D,TInlineAllocator<48>> Occupied;
        auto Reserve=[&](FVector2D P,double Radius)
        {
            const FVector2D Extent(Radius,Radius);
            Occupied.Emplace(P-Extent,P+Extent);
        };
        for(const auto& Bin:S.Caches)
            if(Bin.Serial<Fog::FirstDrop&&Bin.ChartedFor(Me))Reserve(At(Bin.Position-Base),6);
        Reserve(At(Here),14);
        for(int Gate:{Fog::West,Fog::East})Reserve(At(Run->Spot(Gate)-Base),15);
        if(S.MapId==Fog::Hall)Reserve(Steps,24);
        if(S.MapId==Fog::Lab)Reserve(Checkpoint,20);
        if(Goal>=0)Reserve(At(Run->Spot(Goal)-Base),24);
        // A route can cross a word even if both endpoints are far from it.
        auto Crosses=[&](const TArray<FVector>& Path,bool Planned,FVector2D P,FVector2D Extent)
        {
            if(Path.IsEmpty())return false;
            FVector2D Prev=At(Planned?Here:Path[0]-Base);
            for(const FVector& Point:Path)
            {
                const auto Next=At(Point-Base),D=(Next-Prev)*.5,M=(Prev+Next)*.5-P;
                Prev=Next;
                if(FMath::Abs(M.X)>Extent.X+FMath::Abs(D.X)||FMath::Abs(M.Y)>Extent.Y+FMath::Abs(D.Y))continue;
                if(FMath::Abs(M.X*D.Y-M.Y*D.X)<=Extent.X*FMath::Abs(D.Y)+Extent.Y*FMath::Abs(D.X))return true;
            }
            return false;
        };
        auto Name=[&](float A,float B,const TCHAR* Caption,FLinearColor Color)
        {
            const auto Centre=At({A,B,0});
            const float Half=FMath::Clamp(FCString::Strlen(Caption)*7.5f+9,29.f,64.f);
            const FVector2D Extent(Half+2,14);
            const FVector2D Choices[]={{0,0},{0,-23},{0,23},{-22,0},{22,0},
                {-24,-23},{24,-23},{-24,23},{24,23},{0,-40},{0,40},{-43,0},{43,0},
                {-36,-36},{36,-36},{-36,36},{36,36},{0,-56},{0,56},{-58,0},{58,0},
                {-25,-56},{25,-56},{-25,56},{25,56},{-56,-25},{56,-25},{-56,25},{56,25}};
            for(auto Delta:Choices)
            {
                const auto P=Centre+Delta;
                if(P.X-Half<L||P.X+Half>L+U||P.Y-12<T||P.Y+12>T+V)continue;
                const FBox2D Bounds(P-Extent,P+Extent);
                if(Occupied.ContainsByPredicate([&](const FBox2D& Area){return Area.Intersect(Bounds);}))continue;
                if((!S.bEnded&&Crosses(Run->Hint,true,P,Extent+FVector2D(6,6)))||Crosses(S.Trail,false,P,Extent+FVector2D(2,2)))continue;
                Occupied.Add(Bounds);
                Plate(P.X-Half,P.Y-12,Half*2,24,Veil,4);
                Type(Caption,P.X-Half+2,P.Y,Half*2-4,15,Color,Heavy,.5f);
                break;
            }
        };
        if(S.MapId==Fog::Campus)
        {
            Name(-1370,-755,TEXT("06 救济点"),Moss);
            Name(783,-1630,TEXT("08 失物招领"),Moss);
            Name(-500,1920,TEXT("操场"),Ivory);
            Name(4460,-594,TEXT("远岬站"),Warm);
            Name(6650,-2350,TEXT("18 玉米货柜"),Warm);
            if(Run->bCourtOpen)Name(8840,-3360,TEXT("校道 · 主楼"),Moss);
        }
        else if(S.MapId==Fog::Lab)
        {
            Name(-3420,-1550,TEXT("返回通道"),Moss);
            Name(-552,-650,TEXT("06 号门"),Run->LabGateBlocker()?Warm:Moss);
            Name(2230,-1720,TEXT("10 档案机房"),Ivory);
            Name(2940,1680,TEXT("资料室"),Ivory);
            Name(7010,-554,TEXT("核心区"),Warm);
        }
        else if(S.MapId==Fog::Hall)
        {
            if(Run->bWharfOpen)Name(-2240,-3400,TEXT("西堤 · 虎口"),Moss);
            if(Run->bCourtOpen)Name(6800,3310,TEXT("校道 · 校区"),Moss);
            Name(-1580,-579,TEXT("主楼正门"),Ivory);
            Name(1270,-976,TEXT("1F 值班厅"),Ivory);
            Name(1270,976,TEXT("1F 档案室"),Ivory);
            Name(2600,-715,TEXT("楼梯下到 B1"),Warm);
        }
        else
        {
            if(Run->bWharfOpen)Name(-4350,3370,TEXT("西堤 · 主楼"),Moss);
            Name(-2750,-1190,TEXT("海关钟楼"),Ivory);
            Name(-1180,1380,TEXT("接头窗口"),Ivory);
            Name(2350,-1310,TEXT("监管仓库"),Alert);
            Name(5860,1410,TEXT("货运站"),Ivory);
        }
    }
    // A visit below 1F interrupts the surface trail. Never join both
    // ends across a hidden floor or paint the basement through the roof.
    if(S.MapId==Fog::Hall&&S.Trail.ContainsByPredicate([&](const FVector& Q){return FogMarks::Below(Fog::Hall,Q-Base);}))
    {
        TArray<FVector> Segment;
        for(const auto& Point:Relative(S.Trail))
        {
            if(!FogMarks::Below(S.MapId,Point)){Segment.Add(Point);continue;}
            if(!Segment.IsEmpty()){ChartPath(Segment,Origin,K,Here,false,Full);Segment.Reset();}
        }
        ChartPath(Segment,Origin,K,Here,false,Full);
    }
    else ChartPath(Relative(S.Trail),Origin,K,Here,false,Full);
    if(!S.bEnded)
    {
        if(S.MapId==Fog::Hall&&Goal==Fog::LabAccess)
        {
            TArray<FVector> Approach;
            for(const auto& Point:Relative(Run->Hint))
            {
                if(Fog::FStreet::InWell(Point)){Approach.Add(FVector(2500,0,0));break;}
                Approach.Add(Point);
            }
            ChartPath(Approach,Origin,K,Here,true,Full);
        }
        else ChartPath(Relative(Run->Hint),Origin,K,Here,true,Full);
    }
    int Hover=-1;
    for(const auto& C:S.Caches)
    {
        if(!C.ChartedFor(Me)||C.Serial>=Fog::FirstDrop)continue;
        const auto P=At(C.Position-Base);
        const float R=Full?4.f:1.9f;
        Panel(P.X-R-1.7f,P.Y-R-1.7f,R*2+3.4f,R*2+3.4f,Dark);
        Panel(P.X-R,P.Y-R,R*2,R*2,C.Serial==Goal?Brass:Me.Visited.Contains(C.Serial)?Moss:Paper);
        if(C.bSearched&&(!C.bLabDisplay||Me.Visited.Contains(C.Serial)))Panel(P.X-R+1,P.Y-R+1,R*2-2,R*2-2,Carbon);
        if(Live)
        {
            Buttons.Add({P-FVector2D(9,9),{18,18},EKeys::F8,C.Serial});
            if(Over(P.X-9,P.Y-9,18,18))Hover=C.Serial;
        }
    }
    const auto P=At(Here);
    auto Follow=[&](FVector2D Anchor)
    {
        if(!Full||(Anchor-P).SizeSquared()>FMath::Square(34.))return Anchor;
        const auto Shifted=Anchor+FVector2D(0,Anchor.Y<T+73||((Anchor.Y<T+V-73)&&Anchor.Y>P.Y)?42.:-42.);
        Ink(Anchor.X,Anchor.Y,Shifted.X,Shifted.Y,Paper,1.5f);
        return Shifted;
    };
    if(S.MapId==Fog::Hall)
    {
        for(int N=0;N<8;++N)Panel(Steps.X+N*94*K,Steps.Y-163*K,1.8f,326*K,Warm);
        const auto Point=Follow(Steps);
        FogMarks::Passage(*this,Point,false,Full);
        if(Goal==Fog::LabAccess)ChartBeacon(Point,Full,false);
        if(Live)Buttons.Add({Point-FVector2D(16,16),{32,32},EKeys::F8,Fog::LabAccess});
    }
    if(S.MapId==Fog::Lab)
        FogMarks::Passage(*this,Follow(Checkpoint),Run->LabGateBlocker()!=nullptr,Full,Here.X>320);
    for(int Gate:{Fog::West,Fog::East})
    {
        const auto Point=Follow(At(Run->Spot(Gate)-Base));
        const bool Open=Run->Open(Gate,Me);
        FogMarks::Exit(*this,Point,Gate==Fog::West?TEXT("A"):TEXT("B"),
            Run->GateReady(Gate,Me)?Moss:Open?Brass:Ash,!Open,Me.Exit==Gate&&Me.Waiting>0,Full);
        if(Gate==Goal)ChartBeacon(Point,Full,S.bEnded);
        if(Live)Buttons.Add({Point-FVector2D(16,16),{32,32},EKeys::F8,Gate});
    }
    if(Goal>=0&&Goal!=Fog::LabAccess&&Goal!=Fog::West&&Goal!=Fog::East)
        ChartBeacon(At(Run->Spot(Goal)-Base),Full,S.bEnded);
    if(!S.bEnded||Me.Outcome!=EFogOutcome::Evacuated)
        ChartArrow(P,Me.Body->AimHeading().Yaw,Full,S.bEnded);
    if(!Full)return;
    ChartMargin(Run,L,Y,U,T-Y,T+V,K);
    if(Hover>=0)
    {
        const auto HPos=At(Run->Spot(Hover)-Base);
        const float A=FMath::Clamp(float(HPos.X-87),X,X+W-174);
        Plate(A,HPos.Y-49,174,34,Carbon,5);
        Type(Run->PlaceName(Hover),A+9,HPos.Y-32,156,16,Paper,Heavy,.5f);
    }
}

void ARidgeHUD::StreetMap(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const bool Orders=PC->Page==EFogPage::FieldOrders;
    const float X=(Width-1296)*.5f,Y=(Height-712)*.5f,A=X+906;
    PaperWindow(X,Y,1296,712,Orders?TEXT("行动路线"):TEXT("行动地图"),FString());
    const FVector Foot=Run->Player().Body->FootPoint();
    const int Place=Run->Circuit.Ready?FFogCircuit::Region(Foot+FFogCircuit::Origin(S.EntryMap())):S.MapId;
    const bool Across=Place!=S.MapId&&!S.BetweenWards(Foot);
    if(Across)Type(Place<0?TEXT("连接通道"):Fog::FieldName(Place),X+256,Y+27,228,18,Ivory,Heavy);
    else if(Run->bCourtOpen&&Fog::FStreet::BeyondCourt(S.MapId,Run->Player().Body->FootPoint()))
        Type(TEXT("主楼   /   校区"),X+256,Y+27,228,18,Ivory,Heavy);
    else if(Run->bWharfOpen&&Fog::FStreet::BeyondQuay(S.MapId,Run->Player().Body->FootPoint()))
        Type(TEXT("虎口   /   主楼"),X+256,Y+27,228,18,Ivory,Heavy);
    else Type(FString::Printf(TEXT("%02d   /   %s"),S.MapId+1,Fog::FieldName(S.MapId)),X+256,Y+27,228,18,Ivory,Heavy);
    Type(Across?TEXT("六区路线"):S.BetweenWards(Run->Player().Body->FootPoint())?TEXT("B1  /  换气缓冲间"):Fog::FStreet::Sector(S.MapId,Run->Player().Body->FootPoint()-S.StreetBase()),X+256,Y+52,224,16,Steel);
    Box(X+494,Y+17,199,42,S.bRouteMuted?TEXT("Backspace  恢复追踪"):TEXT("Backspace  取消追踪"),EKeys::BackSpace);
    Glyph(Icon::Clock,X+952,Y+26,24,Paper);
    Type(Fog::Time(Run->TimeLeft()),X+983,Y+38,88,25,Run->TimeLeft()<60?Alert:Moss,Dial,1);
    if(Orders)Box(X+706,Y+17,186,42,PC->KeyName(EKeys::M)+TEXT("   查看地图"),EKeys::M);
    if(!Orders&&PC->PanelReturn==EFogPage::FieldOrders)
        Box(X+1110,Y+17,162,42,TEXT("Esc   返回任务"),EKeys::Escape);
    else Box(X+1110,Y+17,162,42,TEXT("Enter   继续"),EKeys::Enter);
    FogMap(PC,Run,X+22,Y+95,859,514,true);
    const bool Below=FogMarks::Below(S.MapId,Run->Player().Body->FootPoint()-S.StreetBase());
    if(Across)Type(TEXT("沿路返回出发区    /    地下通道在主楼"),X+22,Y+642,530,17,Paper);
    else
    {
        FogMarks::Legend(*this,X+22,Y+642,true);
        Type(Below?TEXT("地面撤离口在 1F"):TEXT("点击标记导航    /    空心箱已搜索"),X+22,Y+677,498,16,Paper);
    }
    const auto& Book=PC->Voyage()->Ledger;
    const int Marker=Book.Recipe>=0&&!Across?FogWorks::NextLead(Book,S,Run->Player(),Foot):INDEX_NONE;
    if(Marker>=0)
    {
        const auto Hint=FString::Printf(TEXT("V   备料   /   %02d   余量未知"),Marker+1);
        Box(X+548,Y+660,322,39,Hint,EKeys::V,S.MarkNode==Marker||S.BeyondLabGate==Marker);
    }
    const float LegendY=Marker>=0?Y+635:Y+654;
    for(int I=0;I<2;++I)
    {
        const float U=X+590+145*I;
        Ink(U,LegendY,U+27,LegendY,I?Warm:Moss,I?2:3);
        if(!I)for(int Sign:{-1,1})Ink(U+14,LegendY-5+10*(Sign>0),U+21,LegendY,Ivory,2);
        Type(I?TEXT("已走过"):TEXT("导航"),U+39,LegendY,85,16,Paper);
    }
    const int Goal=S.bRouteMuted?INDEX_NONE:Run->Objective();
    LedgerLeaf(A,Y+95,365,123,SeaInk,Moss,.084f);
    Glyph(Icon::Pin,A+14,Y+103,22,Moss);
    Type(S.bRouteMuted?TEXT("已取消追踪"):TEXT("正在追踪"),A+43,Y+114,248,16,Moss,Heavy);
    Type(Run->PlaceName(S.bRouteMuted?Run->Objective():Goal),A+17,Y+150,331,24,Ivory,Heavy);
    const bool Waiting=S.MapId==Fog::Lab&&Goal==Fog::AccessDesk&&S.BeyondLabGate>=0;
    const bool ChangeLevel=S.MapId==Fog::Hall&&!S.bRouteMuted&&Below!=(Goal==Fog::LabAccess);
    Type(Waiting?FString(TEXT("核验后前往  "))+Run->PlaceName(S.BeyondLabGate):
        ChangeLevel?FString(Below?TEXT("走楼梯上到 1F"):TEXT("走楼梯下到 B1")):Fog::Condition(S),A+17,Y+191,331,16,Paper);
    for(int I=0;I<2;++I)
    {
        const int Gate=Fog::West+I;
        const float T=Y+238+123*I;
        const auto Accent=Run->GateReady(Gate,Run->Player())?Moss:Run->Open(Gate,Run->Player())?Brass:Ash;
        const bool Hover=Over(A,T,365,110);
        const bool Selected=Goal==Gate;
        const float Light=Highlight(A,T,Hover);
        LedgerLeaf(A,T,365,110,Selected?TabFill:Shade,Accent,(Selected?.14f:.042f)+Light*.12f);
        KeyTag(A+18,T+26,26,I?TEXT("2"):TEXT("1"),Hover||Selected);
        Type(Run->PlaceName(Gate),A+59,T+26,190,18,Selected?Accent:Ivory,Heavy);
        Type(Below?FString(TEXT("1F")):FString::Printf(TEXT("%.0f 米"),.01*FVector::Dist2D(Run->Player().Body->FootPoint(),Run->Spot(Gate))),A+254,T+26,96,18,Accent,Heavy,1);
        Type(Fog::FStreet::Advice(S.MapId,I!=0),A+17,T+61,332,15,Paper);
        Type(Run->GateNote(Gate,Run->Player()),A+17,T+87,322,15,Accent);
        Buttons.Add({{A,T},{365,110},I?EKeys::Two:EKeys::One});
    }
    if(S.MapId==Fog::Campus)
    {
        Box(A,Y+500,108,46,TEXT("3  物资"),EKeys::Three);
        Box(A+116,Y+500,117,46,TEXT("4   救济点"),EKeys::Four,Goal==Fog::AidHall);
        Box(A+241,Y+500,124,46,TEXT("5  货柜"),EKeys::Five,Goal==Fog::Maize);
        Box(A,Y+560,148,43,TEXT("6   失物招领"),EKeys::Six,Goal==Fog::LostAndFound);
        Type(Run->Player().Visited.Contains(Fog::LostAndFound)?TEXT("半张复写回执"):TEXT("06 救济点有药品和水"),A+162,Y+583,202,16,Moss,Heavy);
        Type(Run->Player().Visited.Contains(Fog::Maize)?TEXT("玉米入库单内夹着退出申请。"):TEXT("远岬站 18 玉米货柜 · 从西侧进入"),A,Y+639,361,16,Paper);
    }
    else if(S.MapId==Fog::Lab)
    {
        Box(A,Y+500,115,46,TEXT("3  物资"),EKeys::Three);
        Box(A+123,Y+500,116,46,TEXT("4  门禁台"),EKeys::Four,Goal==Fog::AccessDesk);
        Box(A+248,Y+500,117,46,TEXT("5  档案机房"),EKeys::Five,Goal==Fog::RecordsCase||(Waiting&&S.BeyondLabGate==Fog::RecordsCase));
        Box(A,Y+562,170,46,TEXT("6   核心机柜"),EKeys::Six,Goal==Fog::CoreCase||(Waiting&&S.BeyondLabGate==Fog::CoreCase));
        if(!Run->LabGateBlocker())
        {
            Type(Run->Player().Count(7)?TEXT("黑匣已在背包内"):TEXT("18 核心机柜 · 黑匣"),A+185,Y+586,179,17,Warm,Heavy);
            Type(TEXT("10 档案机房有保温片 · A 口无需黑匣"),A,Y+639,361,16,Paper);
        }
        else
        {
            Type(Run->LabGateBlocker(),A+185,Y+586,179,17,Warm,Heavy);
            Type(S.bLabAdmit?TEXT("门开后向东进入档案走廊"):TEXT("完成搜索后，06 号门会自动开启"),A,Y+628,361,16,Paper);
        }
    }
    else if(S.MapId==Fog::Hall)
    {
        Box(A,Y+500,153,46,TEXT("3   寻找物资"),EKeys::Three);
        Box(A+164,Y+500,201,46,TEXT("4   B1 实验室入口"),EKeys::Four,Goal==Fog::LabAccess);
        const bool Down=Below;
        Type(Down?TEXT("B1   在实验室入口按 ")+PC->KeyName(EKeys::F)+TEXT(" 选去向"):TEXT("1F   穿过值班厅下到 B1"),A,Y+591,360,19,Warm,Heavy);
        Type(Down?TEXT("去实验室会保留物资和伤情，上楼可撤离"):TEXT("B1 通往实验室 · 撤离请走地面 A 或 B 口"),A,Y+627,361,16,Paper);
    }
    else Box(A,Y+500,365,46,TEXT("3   寻找物资"),EKeys::Three);
    if(S.MapId==Fog::Tiger)
    {
        Type(TEXT("监管仓库暂停通行"),A,Y+593,345,18,Warm,Heavy);
        Type(TEXT("海关钟楼往西北到 A · 货运站往东南到 B"),A,Y+629,350,16,Paper);
    }
}
