#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogBasin.h"
#include "FogStyle.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"

void ARidgeHUD::DistrictMap(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const float X=(Width-1252)*.5f,Y=(Height-700)*.5f;
    const auto& S=Run->R();
    const auto& W=Run->Player();
    PaperWindow(X,Y,1252,700,TEXT("区域地图"),S.MapId==0?TEXT("NORTH RIDGE    /    北岭转运站"):TEXT("TIDAL BASIN    /    沉泵湾"));
    const float Remaining=Fog::WeatherChange(S);
    Label((Fog::Quiet(S)?TEXT("静默结束    "):TEXT("浓雾到来    "))+Fog::Time(Remaining),X+777,Y+32,17,Steel);
    Box(X+1061,Y+20,158,42,TEXT("M    关闭地图"),EKeys::M);
    FogMap(PC,Run,X+27,Y+100,747,542,true);
    const float A=X+803;
    Label(TEXT("追踪目标"),A,Y+101,22,Ivory);
    Label(Fog::Time(Run->TimeLeft()),A+327,Y+103,20,Warm);
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
    for(int I=0;I<8;++I)
        Box(A+211*(I%2),Y+139+43*(I/2),202,38,FString::FromInt(I+1)+TEXT("     ")+Track(I),Keys[I],S.MarkNode<0&&S.Focus==I);
    const int32 Target=Run->Objective();
    const auto* Cache=S.Cache(Target);
    const FString Name=Cache&&Cache->bSupply?FString(TEXT("到站补给")):Fog::Site(Target);
    Label((S.MarkNode<0?FString():FString(TEXT("标记   ")))+Name+FString::Printf(TEXT("     %.0f m"),
        .01*FVector::Dist2D(W.Body->FootPoint(),Run->Spot(Target))),A,Y+325,19,Moss);
    Label(Fog::Condition(S),A,Y+366,16,Paper);
    Ink(A,Y+399,A+410,Y+399,Rule);
    for(int I=0;I<5;++I)
    {
        const int32 Gate=I+Fog::West;
        const float T=Y+415+I*35;
        const bool Open=Run->Open(Gate,W);
        const auto Color=Open?Moss:Ash;
        Panel(A,T+7,6,7,Color);
        Label(Fog::Site(Gate),A+17,T,17,Ivory);
        Label(Run->GateNote(Gate,W),A+173,T,16,Color);
        Buttons.Add({{A,T-4},{415,33},EKeys::F8,Gate});
    }
    Ink(A,Y+597,A+410,Y+597,Rule);
    Label(TEXT("08    ")+FString(Fog::LineJob(S.Line.Leg).Title)+TEXT("    /    ")+Fog::LineHint(S,W),A,Y+615,17,Warm);
    Label(Fog::LineDetail(S,W),A,Y+651,16,Paper);
    Label(TEXT("点击站点或箱子标记     绿线  路线     土黄  足迹     橙菱形  中转箱"),X+31,Y+658,16,Paper);
    if(S.MapId==1)Label(Fog::Basin::State(S.Elapsed),X+585,Y+658,16,Steel);
}
void ARidgeHUD::LineDisplay(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const auto& S=Run->R();const auto& W=Run->Player();
    const auto& L=S.Line;
    const auto X=Width-324.f;
    const bool Scanning=!Fog::Quiet(S)&&S.LastPing>=0&&S.Elapsed-S.LastPing<(W.Module==Fog::Scope?14.f:8.f);
    const float Y=Scanning||S.bPractice?325.f:152.f;
    const float CX=Width*.5f;
    const bool Quiet=Fog::Quiet(S);const float Until=Fog::WeatherChange(S);
    const float Row=102+(S.MapId==1?52:0)+(S.Decoder>=0&&S.EchoBy<0?52:0)+(S.bAnnounced&&S.SupplyWave<3?52:0);
    if(Quiet||Until<10)
    {
        Panel(33,Row,310,40,Shade);
        Panel(33,Row,3,40,Steel);
        Label((Quiet?TEXT("静默   扫描与广播暂停      "):TEXT("浓雾将至   暂停广播      "))+Fog::Time(Until),47,Row+9,16,Steel);
    }
    const int Nearby=Run->Near(W);
    const bool AtBox=Run->MailAt(Nearby);
    if(S.bFork&&!AtBox&&!S.bManualTrack&&!W.bMail&&W.Exit<0&&!L.bGone)
    {
        Wash(X,Y,295,117,Carbon,Shade);
        Panel(X,Y,3,117,Brass);
        const bool Stamp=W.Count(1)>0;
        Label(Stamp?TEXT("邮戳到手    /    选择路线"):TEXT("已收货    /    还缺车站邮戳"),X+13,Y+9,17,Ivory);
        Label(Stamp?FString(TEXT("再取一区    委托 + "))+Credit(800+240*S.Level):TEXT("7    追踪委托所需物资"),X+13,Y+43,16,Warm);
        Label(TEXT("2    现在撤离，保留已取物资"),X+13,Y+79,16,Moss);
    }
    else if((S.Focus==7||AtBox||W.bMail||S.Elapsed-L.LastPing<3.f)&&W.Exit<0&&!L.bGone)
    {
        const bool Fast=L.Deadline>=S.Elapsed;
        const auto Accent=L.bVerified?Moss:Warm;
        const float H=W.bMail?136.f:87.f;
        Wash(X,Y,294,H,Carbon,Shade);
        Panel(X,Y,3,H,Accent);
        Label(FString(TEXT("08   "))+Fog::LineJob(L.Leg).Title,X+14,Y+9,17,Accent);
        const bool Ready=AtBox&&S.Cache(Nearby)&&S.Cache(Nearby)->bSearched;
        Label(Ready?TEXT("橙箱    2 格    /    1.4 kg"):Fog::LineHint(S,W),X+14,Y+43,18,Ivory);
        if(W.bMail)
        {
            Label(Fast?TEXT("速递   ")+Fog::Time(L.Deadline-S.Elapsed):TEXT("普通件"),X+14,Y+79,16,Fast?Warm:Ash);
            Label(Quiet?TEXT("广播暂停"):FString::Printf(TEXT("广播  %02d 秒"),FMath::Max(0,FMath::CeilToInt(L.NextPing-S.Elapsed))),X+169,Y+79,16,Quiet?Steel:Paper);
            const int Reward=Fog::LinePay(S)+(Fast?Fog::LineJob(L.Leg).Express:0);
            Label((L.bVerified?TEXT("带箱撤离    + "):TEXT("核验并撤离    + "))+Credit(Reward),X+14,Y+107,16,Accent);
        }
    }
    else if(W.Exit<0&&!W.bMail&&!L.bGone&&!S.bPractice&&!Scanning&&S.Elapsed<32.f)
    {
        Panel(X,Y,294,35,Shade);
        Label(TEXT("8    追踪橙箱     /     ")+FString(Fog::LineJob(L.Leg).Title),X+13,Y+7,16,Warm);
    }
    // Only reveal stock after the lid has opened, and tally its present contents.
    // The same order and residual capacity are used by F, including repeated goods.
    const auto* Bin=S.Cache(Nearby);
    if(Bin&&Bin->bSearched&&Bin->ClaimedBy<0&&!Bin->Contents.IsEmpty()&&
        W.Exit<0&&W.Activity==EFogActivity::None&&!W.Body->bClose)
    {
        const auto* Bag=W.Body->Pack();
        int Space=Bag->Capacity-Bag->Occupied();
        float Mass=Bag->MaxKg-Bag->Kg();
        int Counts[Fog::Slots]={},CanCarry[Fog::Slots]={};
        int Order[Fog::Slots]={},Kinds=0,Taken=0;
        for(int Item:Bin->Contents)
        {
            if(!Counts[Item]++)Order[Kinds++]=Item;
            const auto& G=Fog::Goods(Item);
            if(G.Cells>Space||G.Kg>Mass+.0001f)continue;
            Space-=G.Cells;Mass-=G.Kg;
            ++CanCarry[Item];++Taken;
        }
        const int Visible=FMath::Min(Kinds,4);
        const float LeftX=33,TopY=Height-190.f-(76.f+Visible*52.f);
        const float Base=TopY+39;
        const bool All=Taken==Bin->Contents.Num();
        Panel(LeftX,TopY,310,76+Visible*52,Carbon);
        Panel(LeftX,TopY,3,36,AtBox?Brass:Moss);
        Label(Bin->bSupply?FString(TEXT("公共补给")):Fog::Site(Nearby),LeftX+14,TopY+8,17,AtBox?Warm:Moss);
        Label(Credit(Bin->Worth()),LeftX+206,TopY+8,17,Ivory);
        for(int J=0;J<Visible;++J)
        {
            const int Id=Order[J];
            const auto& Kind=Fog::Goods(Id);
            const float Y0=Base+J*52;
            Panel(LeftX+7,Y0,296,49,Shade);
            StockArt(Id,LeftX+10,Y0+2,45);
            Label(Kind.Title,LeftX+64,Y0+3,17,CanCarry[Id]?Ivory:Ash);
            Label(FString::Printf(TEXT("%d 格    %.1f kg"),Kind.Cells,Kind.Kg),LeftX+64,Y0+25,15,Ash);
            Label(TEXT("× ")+FString::FromInt(Counts[Id]),LeftX+157,Y0+4,16,Paper);
            Label(Credit(Kind.Value*Counts[Id]),LeftX+206,Y0+3,16,Id>=5?Warm:Paper);
            if(CanCarry[Id]<Counts[Id])Label(TEXT("余量不足"),LeftX+206,Y0+25,15,Warm);
            else if(Id==1&&S.Contract==0&&S.Chapter==0&&!W.Count(1))
                Label(TEXT("委托所需"),LeftX+206,Y0+25,15,Moss);
        }
        const auto Extra=Kinds>Visible?FString::Printf(TEXT("另 %d 种    "),Kinds-Visible):FString();
        Label(Extra+FString::Printf(TEXT("可装入 %d / %d 件      G  挑选"),Taken,Bin->Contents.Num()),
            LeftX+14,Base+52*Visible+5,16,All?Paper:Warm);
    }
    if(AtBox&&W.Activity==EFogActivity::None)
    {
        const auto* C=S.Cache(Nearby);
        if(C&&C->bSearched)
        {
            if(!PC->bCaptured)Box(X,Height-182,290,42,Run->HasCargoSpace(W)?TEXT("8    接单   /   每 12 秒广播"):TEXT("需 2 格、1.4 kg    G  整理"),Run->HasCargoSpace(W)?EKeys::Eight:EKeys::G,true);
            else
            {
                Panel(X,Height-182,290,42,Shade);
                Label(Run->HasCargoSpace(W)?TEXT("8   接单   /   每 12 秒广播"):TEXT("需 2 格、1.4 kg    G  整理"),X+14,Height-171,16,Warm);
            }
        }
    }
    if(W.bMail&&L.bCheckIn)
    {
        const bool Waiting=L.Leg==2&&S.Decode<12.f;
        const bool ReturnToDesk=L.Leg==2&&!Waiting&&!Run->AtDesk(W);
        const float F=Waiting?S.Decode/12:L.Charge/4;
        Panel(CX-142,Height*.5f+83,284,46,Carbon);
        const FString Progress=Waiting?FString::Printf(TEXT("回声解码     %.1f 秒"),12.f-S.Decode):
            ReturnToDesk?FString(TEXT("已解码，回到舱边 4 米内")):FString::Printf(TEXT("中转核验       %.1f 秒"),4.f-L.Charge);
        Label(Progress,CX,Height*.5f+94,18,Ivory,true);
        Panel(CX-142,Height*.5f+127,284*F,3,Brass);
    }
    if(W.Exit>=0)
    {
        FString Desc;
        if(W.bMail&&!L.bVerified)Desc=TEXT("提前撤离    /    保底 280 CR，不推进复线");
        else if(W.bMail&&L.bVerified)Desc=TEXT("核验通过    /    撤离交件");
        else if(S.Contract>=0)Desc=Fog::Fulfilled(S.Contract,S.Chapter,W,S.Level,W.Exit)?
            FString(TEXT("委托完成    /    "))+Fog::ContractInfo(S.Contract,S.Chapter).Name:TEXT("委托未达成，已拿到的物资仍会入库");
        if(S.bPractice)Desc=TEXT("无损演练    /    不改变正式进度");
        if(Desc.Len())
        {
            Panel(CX-210,Height-149,420,33,Carbon);
            Label(Desc,CX,Height-142,16,Warm,true);
        }
    }
    else if(S.Elapsed-W.LastHit>3&&W.Link<=52&&W.Activity==EFogActivity::None)
    {
        const bool Patch=W.Body->Pack()->Pieces(ERidgeItem::Patch)>0;
        Panel(33,Height-168,310,39,Carbon);
        Label(Patch?TEXT("连接不稳    /    H  使用修复贴"):TEXT("缺少修复贴    /    Tab  查看合成"),46,Height-158,16,Alert);
    }
}

void ARidgeHUD::DirectionCue(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const auto& S=Run->R();const auto& W=Run->Player();
    const auto* Ch=W.Body.Get();
    const FVector Foot=Ch->FootPoint();
    const float X=Width*.5f,Y=Height*.5f;
    const float Yaw=PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraRotation().Yaw:Ch->AimHeading().Yaw;
    if(S.Elapsed-S.RecentLoss<1.4f)
    {
        const float Alpha=FMath::Clamp(1.f-(S.Elapsed-S.RecentLoss)/1.4f,0.f,1.f);
        const double A=FMath::DegreesToRadians((S.LossAt-Foot).Rotation().Yaw-Yaw);
        const auto C=FLinearColor(1,.21f,.048f,.93f*Alpha);
        for(int I=-9;I<9;++I)
        {
            const double U=A+I*.043,V=U+.043;
            Ink(X+88*FMath::Sin(U),Y-88*FMath::Cos(U),X+88*FMath::Sin(V),Y-88*FMath::Cos(V),C,2+5*(1-FMath::Abs(I)/9.f));
        }
    }
    if(S.Elapsed-S.RecentBreak<.97f)
    {
        Label(TEXT("对手离线"),X,Y-61,17,Warm,true);
        for(float D:{-1.f,1.f})Ink(X+D*54,Y-51,X+D*72,Y-51,Brass,2);
    }
    if(!Ch->bClose&&W.Exit<0&&Run->Hint.Num()>1)
    {
        const FVector Bend=Run->Hint[0];
        const float D=FVector::Dist2D(Foot,Bend)*.01f;
        const auto World=Project(Bend+FVector(0,0,48));
        if(D>1.5f&&World.Z>0&&World.X/Scale>158&&World.X/Scale<Width-330&&World.Y/Scale>155&&World.Y/Scale<Height-180)
        {
            const float Ax=World.X/Scale,Ay=World.Y/Scale;
            if(FMath::Abs(Ax-X)>72||FMath::Abs(Ay-Y)>90)
            {
                const auto Tint=S.Focus==7?Warm:Moss;
                Ink(Ax-8,Ay-6,Ax,Ay+1,Tint,3);
                Ink(Ax,Ay+1,Ax+8,Ay-6,Tint,3);
                Ink(Ax-8,Ay-13,Ax,Ay-6,Tint,2);
                Ink(Ax,Ay-6,Ax+8,Ay-13,Tint,2);
            }
        }
    }
    if(!Ch->bClose&&W.Exit<0&&S.bFork&&!S.Line.bGone&&S.Line.CacheId==1)
    {
        const auto P=Project(Run->Spot(S.Line.CacheId)+FVector(0,0,135));
        if(P.Z>0&&P.X/Scale>280&&P.X/Scale<Width-333)
        {
            Panel(P.X/Scale-107,Y-128,214,31,Carbon);
            Label(TEXT("继续取货    /    橙箱 02"),P.X/Scale,Y-122,16,Warm,true);
        }
    }
}
