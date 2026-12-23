#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogStyle.h"

void ARidgeHUD::StreetCard(int Map,float X,float Y,float W,float H)
{
    using namespace FogStyle;
    Panel(X,Y,W,H,Carbon);
    const float K=W/368.f;
    auto Block=[&](float A,float B,float C,float D,FLinearColor Color){Panel(X+A*K,Y+B*H/233.f,C*K,D*H/233.f,Color);};
    const auto Road=Opacity(Steel,.24f);
    for(int I=0;I<9;++I)
    {
        Block(13+I*39,12,33,49,Road);
        Block(11+I*39,175,32,51,Road);
    }
    for(float A:{17.f,102.f,218.f,336.f})Block(A,61,9,111,Road);
    for(float B:{64.f,111.f,162.f})Block(0,B,368,8,Road);
    if(Map==Fog::Campus)
    {
        Block(78,69,92,35,Opacity(Moss,.48f));
        Block(86,129,83,31,Opacity(Road,.86f));
        Block(128,129,1,31,Opacity(Paper,.6f));
        for(int I=0;I<3;++I)for(int J=0;J<2;++J)Block(232+I*34,75+J*62,26,11,Opacity(Warm,.56f));
        Type(TEXT("06"),X+114*K,Y+86*H/233,24*K,14,Ivory,Dial,.5f);
        Type(TEXT("18"),X+265*K,Y+96*H/233,24*K,14,Warm,Dial,.5f);
    }
    else if(Map==Fog::Lab)
    {
        Block(103,60,6,115,Opacity(Moss,.91f));
        Block(250,60,6,115,Opacity(Brass,.84f));
        for(int I=0;I<5;++I)for(float B:{73.f,128.f})Block(132+I*23,B,9,25,Opacity(Ash,.61f));
        Type(TEXT("06"),X+78*K,Y+90*H/233,24*K,14,Moss,Dial,.5f);
        Type(TEXT("18"),X+263*K,Y+90*H/233,24*K,14,Warm,Dial,.5f);
    }
    else if(Map==Fog::Hall)
    {
        Block(102,77,152,73,Opacity(Brass,.36f));
        Block(108,108,127,12,Carbon);
        for(int I=0;I<8;++I)Block(175+I*3,109,1,10,Ivory);
        Type(TEXT("B1"),X+209*K,Y+114*H/233,38*K,14,Warm,Dial,.5f);
    }
    else
    {
        Block(52,83,37,23,Opacity(Brass,.42f));
        Block(126,77,79,25,Opacity(Alert,.27f));
        for(int I=0;I<4;++I)Block(239+I*23,130,17,19,Opacity(Warm,.34f));
    }
    Block(27,112,94,2,Moss);Block(118,112,3,4,Moss);
    Block(121,114,102,2,Paper);Block(221,115,3,51,Warm);Block(222,164,121,2,Warm);
    for(int I=0;I<2;++I)
    {
        const float U=X+(I?337:24)*K,V=Y+(I?166:112)*H/233;
        Panel(U-11,V-11,22,22,I?Warm:Moss);
        Type(I?TEXT("B"):TEXT("A"),U-11,V,22,16,Dark,Dial,.5f);
    }
}

void ARidgeHUD::StreetPlan(ARidgeController* PC,AFogRun* Run,float X,float Y,float W,float H,bool Full)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const auto& Me=Run->Player();
    const auto Here=Me.Body->FootPoint();
    const int Goal=S.bEnded?S.ExitUsed:Run->Objective();
    const float K=FMath::Min(W/16000.f,H/8100.f);
    const FVector2D Origin(X+W*.5f-2500*K,Y+H*.5f);
    auto At=[&](FVector P){return Origin+FVector2D(P)*K;};
    const bool Live=Full&&!S.bEnded;
    Panel(X,Y,W,H,Carbon);
    const auto Road=Opacity(Steel,.20f);
    for(int I=-5;I<11;++I)Panel(Origin.X+I*1000*K,Y,1,H,Opacity(Rule,.3f));
    for(int I=-3;I<4;++I)Panel(X,Origin.Y+I*1000*K,W,1,Opacity(Rule,.3f));
    if(S.MapId==Fog::Tiger)
    {
        for(int Lane:{-2360,0,2430})Panel(Origin.X-4900*K,Origin.Y+(Lane-293)*K,14720*K,586*K,Road);
        Panel(Origin.X+860*K,Origin.Y-1830*K,2980*K,1090*K,Opacity(Alert,.26f));
    }
    // Project the same obstacles that the crew navigate. Do not use a survey of another level.
    for(const auto& B:Run->Path.Blocks)
    {
        if(B.Half.X<52&&B.Half.Y<52)continue;
        const auto TL=Origin+K*(B.Centre-B.Half);
        Panel(TL.X,TL.Y,FMath::Max(1.,2*K*B.Half.X),FMath::Max(1.,2*K*B.Half.Y),Opacity(B.bVault?Brass:Steel,.58f));
    }
    if(Full&&S.City())
    {
        auto Name=[&](float A,float B,const TCHAR* Caption,FLinearColor Color)
        {
            const auto P=At({A,B,0});
            Plate(P.X-46,P.Y-12,92,24,Veil,4);
            Type(Caption,P.X-44,P.Y,88,15,Color,Heavy,.5f);
        };
        if(S.MapId==Fog::Campus)
        {
            Name(-1370,-755,TEXT("救济点"),Moss);
            Name(783,-1630,TEXT("招领处"),Moss);
            Name(-500,1920,TEXT("操场"),Ivory);
            Name(4460,-594,TEXT("远岬货场"),Warm);
            Name(6650,-1840,TEXT("玉米货柜"),Warm);
        }
        else if(S.MapId==Fog::Lab)
        {
            Name(-3420,-1550,TEXT("返回通道"),Moss);
            Name(-920,-473,TEXT("06 门禁"),S.bLabAdmit?Moss:Warm);
            Name(2230,-1720,TEXT("档案机房"),Ivory);
            Name(2940,1680,TEXT("资料室"),Ivory);
            Name(7010,-554,TEXT("核心区"),Warm);
        }
        else if(S.MapId==Fog::Hall)
        {
            Name(-1580,-579,TEXT("主楼正门"),Ivory);
            Name(1270,-553,TEXT("1F  值班"),Ivory);
            Name(1270,553,TEXT("1F  档案"),Ivory);
            Name(3870,-448,TEXT("B1 入口"),Warm);
        }
        else
        {
            Name(-2750,-1190,TEXT("钟楼"),Ivory);
            Name(-1180,1380,TEXT("接头窗"),Ivory);
            Name(2350,-1310,TEXT("监管封存"),Alert);
            Name(5860,1410,TEXT("货运站"),Ivory);
        }
    }
    auto DrawWalk=[&](const TArray<FVector>& Points,bool Planned)
    {
        auto A=At(Planned?Here:Points.Num()?Points[0]:Here);
        for(const FVector& P:Points)
        {
            const auto B=At(P);
            if(!Planned&&(A-B).SizeSquared()<1.)continue;
            Ink(A.X,A.Y,B.X,B.Y,Planned?Moss:Warm,Full?(Planned?3:2):1.3f);
            A=B;
        }
    };
    DrawWalk(S.Trail,false);
    if(!S.bEnded)DrawWalk(Run->Hint,true);
    int Hover=-1;
    for(const auto& C:S.Caches)
    {
        if(!C.ChartedFor(Me)||C.Serial>=Fog::FirstDrop)continue;
        const auto P=At(C.Position);
        const float R=Full?5.f:1.5f;
        if(C.Serial==Goal)Panel(P.X-R-3,P.Y-R-3,R*2+6,R*2+6,Brass);
        Panel(P.X-R,P.Y-R,R*2,R*2,Me.Visited.Contains(C.Serial)?Ash:Paper);
        if(C.bSearched)Panel(P.X-R+1,P.Y-R+1,R*2-2,R*2-2,Carbon);
        if(Live)
        {
            Buttons.Add({P-FVector2D(9,9),{18,18},EKeys::F8,C.Serial});
            if(Over(P.X-9,P.Y-9,18,18))Hover=C.Serial;
        }
    }
    if(S.MapId==Fog::Hall)
    {
        auto Low=At(Fog::FStreet::Lower());
        auto Step=At({2500,0,0});
        for(int N=0;N<8;++N)Panel(Step.X+N*94*K,Step.Y-163*K,1.8f,326*K,Warm);
        const float Radius=Full?8.f:3.f;
        if(Goal==Fog::LabAccess)Panel(Low.X-Radius-3,Low.Y-Radius-3,2*Radius+6,2*Radius+6,Paper);
        Panel(Low.X-Radius,Low.Y-Radius,2*Radius,2*Radius,Warm);
        if(Live)Buttons.Add({Low-FVector2D(16,16),{32,32},EKeys::F8,Fog::LabAccess});
    }
    for(int Gate:{Fog::West,Fog::East})
    {
        const auto P=At(Run->Spot(Gate));
        const float R=Full?13:4;
        if(Gate==Goal)Panel(P.X-R-3,P.Y-R-3,R*2+6,R*2+6,Ivory);
        Panel(P.X-R,P.Y-R,R*2,R*2,Gate==Fog::East?Warm:Moss);
        if(Full)Type(Gate==Fog::West?TEXT("A"):TEXT("B"),P.X-R,P.Y,R*2,17,Carbon,Dial,.5f);
        if(Live)Buttons.Add({P-FVector2D(16,16),{32,32},EKeys::F8,Gate});
    }
    const auto P=At(Here);const float R=Full?6:3;
    const auto D=FVector2D(FRotator(0,Me.Body->AimHeading().Yaw,0).Vector());
    Ink(P.X,P.Y,P.X+3*R*D.X,P.Y+3*R*D.Y,Ivory,R*.7f);
    Panel(P.X-R,P.Y-R,2*R,2*R,Carbon);
    Panel(P.X-R+1,P.Y-R+1,2*R-2,2*R-2,Moss);
    if(!Full)return;
    Type(TEXT("N"),X+14,Y+19,20,16,Paper,Dial);
    Ink(X+14,Y+H-18,X+14+K*1000,Y+H-18,Paper,2);
    Type(TEXT("10 m"),X+22+K*1000,Y+H-18,64,14,Paper);
    if(Hover>=0)
    {
        const auto HPos=At(Run->Spot(Hover));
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
    Type(Fog::FieldName(S.MapId),X+230,Y+32,134,23,Ivory,Heavy);
    Type(Fog::FStreet::Sector(S.MapId,Run->Player().Body->FootPoint()),X+333,Y+32,201,18,Paper);
    Type(Fog::Time(Run->TimeLeft()),X+923,Y+32,148,25,Moss,Dial,1);
    Box(X+1110,Y+14,162,39,TEXT("Enter   继续"),EKeys::Enter);
    StreetPlan(PC,Run,X+22,Y+95,859,514,true);
    Type(TEXT("点击箱子或出口标记     ·     空心为已搜索"),X+22,Y+654,423,16,Paper);
    for(int I=0;I<2;++I)
    {
        const float U=X+561+152*I;
        Ink(U,Y+654,U+27,Y+654,I?Warm:Moss,3);
        Type(I?TEXT("已走过"):TEXT("导航"),U+39,Y+654,85,16,Paper);
    }
    const int Goal=Run->Objective();
    Type(TEXT("正在追踪"),A,Y+110,324,16,Ash);
    Type(Run->PlaceName(Goal),A,Y+152,333,24,Ivory,Heavy);
    Type(Run->HasLoad(Run->Player())?TEXT("已携带物资，可以撤离"):TEXT("先搜箱取货，再到出口停留"),A,Y+190,359,17,Moss);
    for(int I=0;I<2;++I)
    {
        const int Gate=Fog::West+I;
        const float T=Y+238+123*I;
        const auto Accent=I?Warm:Moss;
        const bool Hover=Over(A,T,365,110);
        Plate(A,T,365,110,Hover?TabFill:Shade,5);
        Panel(A,T,3,110,Accent);
        KeyTag(A+18,T+26,26,I?TEXT("2"):TEXT("1"),Hover);
        Type(Run->PlaceName(Gate),A+59,T+26,220,18,Ivory,Heavy);
        Type(FString::Printf(TEXT("%.0f m"),.01*FVector::Dist2D(Run->Player().Body->FootPoint(),Run->Spot(Gate))),A+254,T+26,96,18,Accent,Dial,1);
        Type(Fog::FStreet::Advice(S.MapId,I!=0),A+17,T+61,332,15,Paper);
        Type(Run->GateNote(Gate,Run->Player()),A+17,T+87,322,15,Accent);
        Buttons.Add({{A,T},{365,110},I?EKeys::Two:EKeys::One});
    }
    if(S.MapId==Fog::Campus)
    {
        Box(A,Y+500,108,46,TEXT("3  物资"),EKeys::Three);
        Box(A+116,Y+500,117,46,TEXT("4  救济"),EKeys::Four,Goal==Fog::AidHall);
        Box(A+241,Y+500,124,46,TEXT("5  货柜"),EKeys::Five,Goal==Fog::Maize);
        Box(A,Y+560,148,43,TEXT("6   招领处"),EKeys::Six,Goal==Fog::LostAndFound);
        Type(Run->Player().Visited.Contains(Fog::LostAndFound)?TEXT("半张复写回执"):TEXT("06 号有药品和水"),A+162,Y+583,202,16,Moss,Heavy);
        Type(Run->Player().Visited.Contains(Fog::Maize)?TEXT("玉米入库单内夹着退出申请。"):TEXT("18 号柜开口朝西，沿黄线进箱取货。"),A,Y+639,361,16,Paper);
    }
    else if(S.MapId==Fog::Lab)
    {
        Box(A,Y+500,115,46,TEXT("3  物资"),EKeys::Three);
        Box(A+123,Y+500,116,46,TEXT("4  门禁"),EKeys::Four,Goal==Fog::AccessDesk);
        if(S.LabTravel>=1.f)
        {
            Box(A+248,Y+500,117,46,TEXT("5  档案"),EKeys::Five,Goal==Fog::RecordsCase);
            Box(A,Y+562,170,46,TEXT("6   核心机柜"),EKeys::Six,Goal==Fog::CoreCase);
            Type(Run->Player().Count(7)?TEXT("黑匣已在背包内"):TEXT("18 号柜 · 黑匣"),A+185,Y+586,179,17,Warm,Heavy);
            Type(TEXT("10 号柜有保温片。回 A 口无需黑匣。"),A,Y+639,361,16,Paper);
        }
        else
        {
            Type(TEXT("06 号门   /   受限区域"),A,Y+590,345,19,Warm,Heavy);
            Type(TEXT("完整搜完门禁台，再到资料室和核心区。"),A,Y+628,361,16,Paper);
        }
    }
    else if(S.MapId==Fog::Hall)
    {
        Box(A,Y+500,153,46,TEXT("3   寻找物资"),EKeys::Three);
        Box(A+164,Y+500,201,46,TEXT("4   实验室入口"),EKeys::Four,Goal==Fog::LabAccess);
        const bool Down=Run->Player().Body->FootPoint().Z< -120;
        Type(Down?TEXT("B1   在尽头按 F 选择去向"):TEXT("1F   穿过值班厅可下楼"),A,Y+591,360,19,Warm,Heavy);
        Type(Down?TEXT("折返须到地面撤离，深入会带上随身物资。"):TEXT("地下可带货前往实验室，回程请选 A 或 B。"),A,Y+627,361,16,Paper);
    }
    else Box(A,Y+500,365,46,TEXT("3   寻找物资"),EKeys::Three);
    if(S.MapId==Fog::Tiger)
    {
        Type(TEXT("封存库暂停通行"),A,Y+593,345,18,Warm,Heavy);
        Type(TEXT("走钟楼后街或南侧货道都能回船。"),A,Y+629,350,16,Paper);
    }
}
