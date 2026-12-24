#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"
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
    const auto Here=Me.Body->FootPoint();
    const int Goal=S.bEnded?S.ExitUsed:Run->Objective();
    const float K=FMath::Min(W/16000.f,H/8100.f);
    const FVector2D Origin(X+W*.5f-2500*K,Y+H*.5f);
    auto At=[&](FVector P){return Origin+FVector2D(P)*K;};
    const bool Live=Full&&!S.bEnded;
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
    if(Full&&S.City())
    {
        // Keep type clear of real, visible markers. Do not consult unopened
        // contents or uncharted drops when positioning landmark names.
        auto Name=[&](float A,float B,const TCHAR* Caption,FLinearColor Color)
        {
            const auto Centre=At({A,B,0});
            const float Half=FMath::Clamp(FCString::Strlen(Caption)*7.5f+9,29.f,47.f);
            const FVector2D Choices[]={{0,0},{0,-22},{0,22},{-22,0},{22,0},
                {-24,-20},{24,-20},{-24,20},{24,20},{0,-38},{0,38},{-43,0},{43,0}};
            for(auto Delta:Choices)
            {
                const auto P=Centre+Delta;
                if(P.X-Half<L||P.X+Half>L+U||P.Y-12<T||P.Y+12>T+V)continue;
                bool Covered=false;
                for(const auto& Bin:S.Caches)
                {
                    if(Bin.Serial>=Fog::FirstDrop||!Bin.ChartedFor(Me))continue;
                    const auto Q=At(Bin.Position);
                    if(FMath::Abs(Q.X-P.X)<Half+8&&FMath::Abs(Q.Y-P.Y)<20){Covered=true;break;}
                }
                if(Covered)continue;
                Plate(P.X-Half,P.Y-12,Half*2,24,Veil,4);
                Type(Caption,P.X-Half+2,P.Y,Half*2-4,15,Color,Heavy,.5f);
                break;
            }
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
            Name(-552,-650,TEXT("06 门禁"),S.bLabAdmit?Moss:Warm);
            Name(2230,-1720,TEXT("档案机房"),Ivory);
            Name(2940,1680,TEXT("资料室"),Ivory);
            Name(7010,-554,TEXT("核心区"),Warm);
        }
        else if(S.MapId==Fog::Hall)
        {
            Name(-1580,-579,TEXT("主楼正门"),Ivory);
            Name(1270,-553,TEXT("1F  值班"),Ivory);
            Name(1270,553,TEXT("1F  档案"),Ivory);
            Name(3680,-471,TEXT("B1 入口"),Warm);
        }
        else
        {
            Name(-2750,-1190,TEXT("钟楼"),Ivory);
            Name(-1180,1380,TEXT("接头窗"),Ivory);
            Name(2350,-1310,TEXT("监管封存"),Alert);
            Name(5860,1410,TEXT("货运站"),Ivory);
        }
    }
    ChartPath(S.Trail,Origin,K,Here,false,Full);
    if(!S.bEnded)ChartPath(Run->Hint,Origin,K,Here,true,Full);
    int Hover=-1;
    for(const auto& C:S.Caches)
    {
        if(!C.ChartedFor(Me)||C.Serial>=Fog::FirstDrop)continue;
        const auto P=At(C.Position);
        const float R=Full?4.f:1.9f;
        Panel(P.X-R-1.7f,P.Y-R-1.7f,R*2+3.4f,R*2+3.4f,Dark);
        Panel(P.X-R,P.Y-R,R*2,R*2,C.Serial==Goal?Brass:Me.Visited.Contains(C.Serial)?Moss:Paper);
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
    const auto P=At(Here);
    if(Goal>=0)ChartBeacon(At(Run->Spot(Goal)),Full,S.bEnded);
    if(!S.bEnded||Me.Outcome!=EFogOutcome::Evacuated)
        ChartArrow(P,Me.Body->AimHeading().Yaw,Full,S.bEnded);
    if(!Full)return;
    ChartMargin(Run,L,Y,U,T-Y,T+V,K);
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
    Type(FString::Printf(TEXT("%02d   /   %s"),S.MapId+1,Fog::FieldName(S.MapId)),X+256,Y+27,228,18,Ivory,Heavy);
    Type(Fog::FStreet::Sector(S.MapId,Run->Player().Body->FootPoint()),X+256,Y+52,315,16,Steel);
    Glyph(Icon::Clock,X+952,Y+26,24,Paper);
    Type(Fog::Time(Run->TimeLeft()),X+983,Y+38,88,25,Run->TimeLeft()<60?Alert:Moss,Dial,1);
    Box(X+1110,Y+17,162,42,TEXT("Enter   继续"),EKeys::Enter);
    StreetPlan(PC,Run,X+22,Y+95,859,514,true);
    Type(TEXT("点击箱子或出口标记     ·     空心为已搜索"),X+22,Y+654,423,16,Paper);
    for(int I=0;I<2;++I)
    {
        const float U=X+561+152*I;
        Ink(U,Y+654,U+27,Y+654,I?Warm:Moss,3);
        Type(I?TEXT("已走过"):TEXT("导航"),U+39,Y+654,85,16,Paper);
    }
    const int Goal=Run->Objective();
    LedgerLeaf(A,Y+95,365,123,SeaInk,Moss,.084f);
    Glyph(Icon::Pin,A+14,Y+103,22,Moss);
    Type(TEXT("正在追踪"),A+43,Y+114,248,16,Moss,Heavy);
    Type(Run->PlaceName(Goal),A+17,Y+150,331,24,Ivory,Heavy);
    Type(Fog::Condition(S),A+17,Y+191,331,16,Paper);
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
