#include "FogService.h"
#include "FogExitRows.h"
#include "FogAmounts.h"
#include "RidgeController.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogGoal.h"
#include "FogSun.h"
#include "FogWatch.h"
#include "FogCareer.h"
#include "FogBasin.h"
#include "FogStyle.h"
#include "FogChartMarks.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"

void ARidgeHUD::DistrictMap(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const float X=(Width-1300)*.5f,Y=(Height-722)*.5f;
    const auto& S=Run->R();
    const auto& W=Run->Player();
    if(S.City()){StreetMap(PC,Run);return;}
    const float A=X+854;
    PaperWindow(X,Y,1300,722,TEXT("行动地图"),FString());
    Type(S.MapId==0?TEXT("出发区   /   北岭"):TEXT("出发区   /   沉泵湾"),X+258,Y+27,168,17,Paper);
    Type(FFogSun::Readout(Run->SolarHour),X+258,Y+52,168,15,Steel);
    const auto& Book=PC->Voyage()->Ledger;
    const auto Here=W.Body->FootPoint();
    const FString Goal=FogWorks::ShortGoal(Book,&W,INDEX_NONE,S.bPractice);
    const int Lead=FogWorks::NextLead(Book,S,W,Here);
    if(Lead>=0)
    {
        const float BX=X+430;
        const bool Bright=Over(BX,Y+11,383,55);
        Panel(BX,Y+11,383,55,Bright?TabFill:Shade);
        KeyTag(BX+11,Y+38,26,TEXT("V"),Bright);
        Type(Goal,BX+46,Y+27,331,15,Warm,Heavy);
        Type(FString::Printf(TEXT("下一候选  %02d  号箱    ·    余量未知"),Lead+1),BX+46,Y+50,328,14,Paper);
        Buttons.Add({{BX,Y+11},{383,55},EKeys::V});
    }
    else if(!Goal.IsEmpty())
    {
        Glyph(Icon::Module,X+483,Y+29,20,Warm);
        Type(Goal,X+511,Y+39,304,15,Warm,Heavy);
    }
    Glyph(Icon::Cloud,X+838,Y+26,24,Steel);
    Type((Fog::Quiet(S)?TEXT("静默结束    "):TEXT("浓雾到来    "))+Fog::Time(Fog::WeatherChange(S)),X+875,Y+39,195,16,Steel);
    Box(X+1110,Y+17,165,43,PC->KeyName(EKeys::M)+(PC->PanelReturn==EFogPage::FieldOrders?TEXT("    返回任务"):TEXT("    关闭地图")),EKeys::M);
    FogMap(PC,Run,X+22,Y+94,808,590,true);
    if(Run->Circuit.Ready&&FFogCircuit::Region(Here+FFogCircuit::Origin(S.EntryMap()))!=S.MapId)
        Type(TEXT("沿路返回出发区    /    地下通道在主楼"),X+22,Y+702,590,17,Paper);
    else
    {
        FogMarks::Legend(*this,X+22,Y+702,false);
        if(S.MapId==1)Type(Fog::Basin::State(S.Elapsed),X+554,Y+702,276,15,Steel,Heavy,1);
        else Type(TEXT("空心箱已搜索   /   四角标记中转箱"),X+557,Y+702,273,15,Paper,Body,1);
    }
    Type(S.bRouteMuted?TEXT("可选目标"):TEXT("追踪目标"),A,Y+114,101,22,Ivory,Heavy);
    Box(A+105,Y+94,182,36,S.bRouteMuted?TEXT("Backspace  恢复追踪"):TEXT("Backspace  取消追踪"),EKeys::BackSpace);
    Glyph(Icon::Clock,A+301,Y+101,24,Ash);
    Type(Fog::Time(Run->TimeLeft()),A+330,Y+113,91,29,Run->TimeLeft()<60?Alert:Ivory,Dial,1);
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
    for(int I=0;I<8;++I)
    {
        const float X0=A+215*(I%2),Y0=Y+134+36*(I/2);
        if((I==6&&!FogGoal::Contract(S))||(I==7&&S.Line.bGone))
            Type(I==6?TEXT("委托未接取"):TEXT("复线已结束"),X0,Y0+16,206,15,Ash,Body,.5f);
        else Box(X0,Y0,206,32,PC->KeyName(Keys[I])+TEXT("   ")+Track(I),Keys[I],!S.bRouteMuted&&S.MarkNode<0&&S.Focus==I);
    }
    const int Target=Run->Objective();
    const auto* Cache=S.Cache(Target);
    const FString Name=Cache&&Cache->bSupply?FString(TEXT("到站补给")):Run->PlaceName(Target);
    Plate(A,Y+281,421,55,Shade);
    Glyph(Icon::Target,A+12,Y+287,21,Moss);
    Type(S.bRouteMuted?FString(TEXT("已取消追踪")):(S.MarkNode<0?FString():FString(TEXT("标记    ")))+Name,A+42,Y+298,276,18,Moss,Heavy);
    if(!S.bRouteMuted)Type(FString::Printf(TEXT("%.0f 米"),.01*FVector::Dist2D(W.Body->FootPoint(),Run->Spot(Target))),A+319,Y+298,89,17,Moss,Heavy,1);
    const auto Manifest=S.MarkNode>=0&&!W.Visited.Contains(Target)?FogService::Listing(S,Target):FString();
    const bool ShowOrder=FogGoal::Following(S,6);
    const bool ShowParcel=FogGoal::Following(S,7);
    Type(S.bRouteMuted?FString(TEXT("选择目标可重新追踪")):ShowOrder||ShowParcel?FogGoal::Next(*Run):Manifest.IsEmpty()?Fog::Condition(S):FString(TEXT("常备    "))+Manifest+TEXT("    /    余量未知"),A+14,Y+322,392,15,Paper);
    const auto& D=FogWatch::Desk(S.MapId);
    const auto& L=PC->Voyage()->Ledger;
    const bool Mark=FogWatch::CanMark(S,L);
    const bool Filed=L.HasNote(FogWatch::Site(S.MapId));
    const bool Early=FogWatch::Early(S);
    Plate(A,Y+342,421,51,Mark&&Over(A,Y+342,421,51)?TabFill:Shade);
    Glyph(Icon::Radio,A+11,Y+349,18,Mark?Brass:Steel);
    Type(S.Watch.bCalled?FString(D.Label)+TEXT("   /   17:40"):Filed?FString(TEXT("泊灯号   /   已归档")):
        FString(TEXT("泊灯号   /   值班记录")),A+38,Y+358,201,15,Mark?Warm:Steel,Heavy);
    Type(Early?FogWatch::Forecast(S):Mark?TEXT("J   追踪   ·   可选"):S.Watch.bCopied?
        (S.bPractice?TEXT("演练笔记"):TEXT("撤离后归档")):TEXT(""),A+202,Y+358,207,15,Moss,Heavy,1);
    Type(S.Watch.bCalled||Filed?D.Recording:TEXT("听到回话再签。   —   班长"),A+12,Y+380,395,15,Paper);
    if(Mark)Buttons.Add({{A,Y+342},{421,51},EKeys::F8,D.Node});
    Type(TEXT("撤离口"),A,Y+410,145,20,Ivory,Heavy);
    Type(TEXT("选择一行可直接标记"),A+154,Y+411,267,14,Ash,Body,1);
    const float GateHeight=32.f;
    FFogExitRows ExitRows;
    for(int I=0;I<5;++I)
    {
        const int Gate=I+Fog::West;
        const float T=Y+432+I*GateHeight;
        const bool Open=Run->Open(Gate,W),Hover=Over(A,T,421,GateHeight-1);
        const auto Color=Run->GateReady(Gate,W)?Moss:Open?Brass:Ash;
        Panel(A,T,421,GateHeight-1,Hover?TabFill:Target==Gate?SelectedInk:Shade);
        Type(FString::Printf(TEXT("0%d"),I+1),A+9,T+18,23,18,Target==Gate?Brass:Color,Dial);
        Glyph(Open?Icon::Gate:Icon::BoxLock,A+38,T+8,20,Color);
        FString GateName=Fog::Site(Gate);
        GateName.RemoveFromEnd(FString::Printf(TEXT(" %02d"),I+1));
        Type(GateName,A+66,T+18,114,16,Target==Gate?Warm:Ivory,Heavy);
        ExitRows.Rows.Add({Run->GateNote(Gate,W),Color});
        Buttons.Add({{A,T},{421,GateHeight-1},EKeys::F8,Gate});
    }
    ExitRows.Draw(*this,A+184,Y+450,224,GateHeight);
    Glyph(Icon::Radio,A+7,Y+603,19,Steel);
    Type(TEXT("广播"),A+34,Y+613,46,15,Steel,Heavy);
    Type(S.HeardStation()?S.RadioLog:Fog::Quiet(S)?TEXT("浓雾静默"):TEXT("暂无消息"),
        A+82,Y+613,329,16,S.HeardStation()?Paper:Ash,Body,1);
    Plate(A,Y+635,421,69,SelectedInk);
    if(ShowOrder||ShowParcel)
    {
        Glyph(ShowOrder?Icon::File:Icon::Route,A+10,Y+646,21,ShowOrder?SeaGlass:Brass);
        const auto Status=S.bPractice?TEXT("演练不计进度"):ShowOrder?TEXT("达标后撤离交付"):FogGoal::Relay(S);
        Type(FogGoal::Title(S)+TEXT("    /    ")+Status,A+39,Y+657,370,16,ShowOrder?SeaGlass:Warm,Heavy);
        Type(ShowOrder?FString(Fog::ContractInfo(S.Contract,S.Chapter).Text):Fog::LineDetail(S,W),A+12,Y+685,397,15,Paper);
    }
    else
    {
        Glyph(Icon::File,A+10,Y+645,20,SeaGlass);
        Glyph(Icon::Route,A+10,Y+675,20,Brass);
        Type(FogGoal::Contract(S)?FString(TEXT("行动委托    /    "))+Fog::ContractInfo(S.Contract,S.Chapter).Name+TEXT(" · 达标后撤离"):
            FString(TEXT("行动委托    /    未接取 · 自由行动")),A+39,Y+655,370,16,SeaGlass,Heavy);
        Type(FString(TEXT("复线行动    /    "))+FogGoal::Relay(S),A+39,Y+685,370,16,Warm,Heavy);
    }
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
    const bool Quiet=Fog::Quiet(S);
    const int Nearby=Run->Near(W);
    const bool AtBox=Run->MailAt(Nearby);
    if(W.Body->bClose&&W.Exit<0)return;
    if(S.bFork&&!AtBox&&!S.bManualTrack&&!W.bMail&&W.Exit<0&&!L.bGone)
    {
        Wash(X,Y,295,117,Carbon,Shade);
        Panel(X,Y,3,117,Brass);
        const bool Stamp=W.Count(1)>0;
        Label(Stamp?TEXT("邮戳到手    /    选择路线"):TEXT("已收货    /    还缺车站邮戳"),X+13,Y+9,17,Ivory);
        Label(Stamp?FString(TEXT("再取一区    委托 + "))+Credit(800+240*S.Level):PC->KeyName(EKeys::Seven)+TEXT("    追踪委托所需物资"),X+13,Y+43,16,Warm);
        Label(PC->KeyName(EKeys::Two)+TEXT("    标记撤离口，携货登乘"),X+13,Y+79,16,Moss);
    }
    else if((FogGoal::Following(S,7)||AtBox||W.bMail||S.Elapsed-L.LastPing<3.f)&&W.Exit<0&&!L.bGone)
    {
        const bool Fast=L.Deadline>=S.Elapsed;
        const auto Accent=L.bVerified?Moss:Warm;
        const float H=W.bMail?136.f:87.f;
        Wash(X,Y,294,H,Carbon,Shade);
        Panel(X,Y,3,H,Accent);
        Label(FogGoal::Following(S,7)?FString(FogGoal::Relay(S)):FString(TEXT("复线 · "))+Fog::LineJob(L.Leg).Title,X+14,Y+9,17,Accent);
        const bool Ready=AtBox&&S.Cache(Nearby)&&S.Cache(Nearby)->bSearched;
        Label(Ready?FString(TEXT("橙箱    2 格    /    1.4 kg")):FogGoal::Following(S,7)?Fog::LineDetail(S,W):Run->ParcelBrief(),X+14,Y+43,17,Ivory);
        if(W.bMail)
        {
            Label(Fast?TEXT("速递   ")+Fog::Time(L.Deadline-S.Elapsed):TEXT("普通件"),X+14,Y+79,16,Fast?Warm:Ash);
            Label(Quiet?TEXT("广播暂停"):FString::Printf(TEXT("广播  %02d 秒"),FMath::Max(0,FMath::CeilToInt(L.NextPing-S.Elapsed))),X+169,Y+79,16,Quiet?Steel:Paper);
            const int Reward=Fog::LinePay(S)+(Fast?Fog::LineJob(L.Leg).Express:0);
            Label((L.bVerified?TEXT("带箱撤离    + "):TEXT("核验并撤离    + "))+Credit(Reward),X+14,Y+107,16,Accent);
        }
    }
    else if(W.bHasPack&&W.Exit<0&&!W.bMail&&!L.bGone&&!S.bPractice&&!Scanning&&!S.bRouteMuted&&!S.bManualTrack&&S.Elapsed<32.f)
    {
        Panel(X,Y,294,35,Shade);
        Label(PC->KeyName(EKeys::Eight)+TEXT("    复线 · 追踪橙箱    ")+FString(Fog::LineJob(L.Leg).Title),X+13,Y+7,16,Warm);
    }
    // Individual contents and transfer actions belong only to the search page.
    if(AtBox&&W.Activity==EFogActivity::None)
    {
        const FString ParcelAction=Run->HasCargoSpace(W)?PC->KeyName(EKeys::Eight)+TEXT("   接单   /   每 12 秒广播"):
            TEXT("需 2 格、1.4 kg    ")+PC->KeyName(EKeys::G)+TEXT("  整理");
        const auto* C=S.Cache(Nearby);
        if(C&&C->bSearched)
        {
            if(!PC->bCaptured)Box(X,Height-215,290,42,ParcelAction,Run->HasCargoSpace(W)?EKeys::Eight:EKeys::G,true);
            else
            {
                Panel(X,Height-215,290,42,Shade);
                Label(ParcelAction,X+14,Height-204,16,Warm);
            }
        }
    }
    if(W.bMail&&L.bCheckIn)
    {
        const bool Waiting=L.Leg==2&&S.Decode<12.f;
        const bool ReturnToDesk=L.Leg==2&&!Waiting&&!Run->AtDesk(W);
        const float F=Waiting?S.Decode/12:L.Charge/4;
        Panel(CX-142,Height*.5f+83,284,46,Carbon);
        const FString Progress=Waiting?FString::Printf(TEXT("回声解码     %.1f 秒"),FogAmount::Tenths(12.f-S.Decode)):
            ReturnToDesk?FString(TEXT("已解码，回到舱边 4 米内")):FString::Printf(TEXT("中转核验       %.1f 秒"),FogAmount::Tenths(4.f-L.Charge));
        Label(Progress,CX,Height*.5f+94,18,Ivory,true);
        Panel(CX-142,Height*.5f+127,284*F,3,Brass);
    }
    if(W.Exit>=0&&Run->GateReady(W.Exit,W))
    {
        FString Desc;
        const bool Delivery=S.Contract>=0&&Fog::Fulfilled(S.Contract,S.Chapter,W,S.Level,W.Exit);
        if(W.bMail&&S.Contract>=0)
        {
            Desc=L.bVerified?TEXT("中转箱已核验 · "):TEXT("中转箱仅保底 · ");
            Desc+=Delivery?TEXT("撤离可交委托"):TEXT("此处不交委托");
        }
        else if(W.bMail)Desc=L.bVerified?TEXT("核验通过 · 撤离交件"):TEXT("提前撤离 · 保底 280 CR，不推进复线");
        else if(S.Contract>=0)Desc=Delivery?
            FString(TEXT("撤离后交付 · "))+Fog::ContractInfo(S.Contract,S.Chapter).Name:FString(TEXT("本次不交付 · "))+Run->OrderBrief();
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
        Label(Patch?TEXT("重伤    /    4  使用急救包"):TEXT("缺少急救包    /    B  查看制作"),46,Height-158,16,Alert);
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
    if(PC->DebugField()&&S.Elapsed-S.RecentLoss<1.4f)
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
    if(PC->DebugField()&&S.Elapsed-S.RecentBreak<.97f)
    {
        Label(TEXT("对手已倒下"),X,Y-61,17,Warm,true);
        for(float D:{-1.f,1.f})Ink(X+D*54,Y-51,X+D*72,Y-51,Brass,2);
    }
    if(!Ch->bClose&&W.Exit<0&&!S.bRouteMuted&&Run->NextTurn.IsSet())
    {
        const FVector Bend=Run->NextTurn.GetValue();
        const auto Step=Bend+FVector(0,0,4);
        const float Turn=FMath::FindDeltaAngleDegrees(Yaw,float((Bend-Foot).Rotation().Yaw));
        const auto P=Project(Step);
        const float Ax=P.X/Scale,Ay=P.Y/Scale;
        const auto Eye=PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():Ch->FieldEye();
        const bool Visible=P.Z>0&&Ax>100&&Ax<Width-100&&Ay>130&&Ay<Height-129&&
            !GetWorld()->LineTraceTestByChannel(Eye,Step,ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FogCueView),false,Ch));
        const auto Tint=FogGoal::Following(S,7)?Warm:Moss;
        if(Visible)
        {
            // Leave the reticle clear while still pointing to the same floor position.
            const bool Centre=FFogFieldFeed::NearSight(Ax,Ay,Width,Height,14,20);
            const int OffsetY=Centre?FMath::CeilToInt(Y+84-Ay):0;
            for(int Offset:{OffsetY,OffsetY-8})
            {
                Ink(Ax-9,Ay+Offset-7,Ax,Ay+Offset,Carbon,5);
                Ink(Ax,Ay+Offset,Ax+9,Ay+Offset-7,Carbon,5);
                Ink(Ax-9,Ay+Offset-7,Ax,Ay+Offset,Tint,3);
                Ink(Ax,Ay+Offset,Ax+9,Ay+Offset-7,Tint,3);
            }
        }
        const bool Downstairs=S.MapId==Fog::Hall&&Run->Objective()==Fog::LabAccess;
        const bool Stairs=S.MapId==Fog::Hall&&(Fog::FStreet::InWell(Foot-S.StreetBase())||Fog::FStreet::InWell(Bend-S.StreetBase()))&&
            (Downstairs?Foot.X<S.StreetBase().X+3260.:Foot.X>=S.StreetBase().X+2500.);
        const auto* Gate=S.MapId==Fog::Lab&&S.MarkNode==Fog::AccessDesk?Run->LabGateBlocker():nullptr;
        const float Angle=FMath::Abs(Turn);
        if(Angle>40.f||Stairs||Gate||!Visible)
        {
            const float Metres=FVector::Dist2D(Foot,Bend)*.01f;
            FString HintText;
            if(Angle>40.f)HintText=Angle>142.f?TEXT("回头"):Turn>0?TEXT("向右转"):TEXT("向左转");
            else if(Stairs)HintText=Downstairs?TEXT("下楼至 B1"):TEXT("上楼至 1F");
            else if(!Visible&&Run->Hint.Num()>1&&FVector::Dist2D(Bend,Run->Hint[0])<2.)
            {
                const double NextYaw=(Run->Hint[1]-Run->Hint[0]).Rotation().Yaw;
                const double Corner=FMath::FindDeltaAngleDegrees((Bend-Foot).Rotation().Yaw,NextYaw);
                HintText=FString::Printf(TEXT("%.1f 米 %s"),Metres,FMath::Abs(Corner)<25.?TEXT("直行"):
                    FMath::Abs(Corner)>150.?TEXT("回头"):Corner>0?TEXT("后右转"):TEXT("后左转"));
            }
            else HintText=Gate?FString(Gate):FString::Printf(TEXT("前行  %.1f 米"),Metres);
            Plate(X-101,88,202,32,Veil,7);
            if(Angle>40.f)Glyph(Turn>0?Icon::Next:Icon::Prev,X+(Turn>0?73:-91),95,18,Tint);
            Type(HintText,X-72,104,144,16,Ivory,Heavy,.5f);
        }
    }
    if(PC->DebugField()&&!S.bRouteMuted&&!Ch->bClose&&W.Exit<0&&S.bFork&&!S.Line.bGone&&S.Line.CacheId==1&&Run->Objective()!=1&&Run->Near(W)<0)
    {
        const auto P=Project(Run->Spot(S.Line.CacheId)+FVector(0,0,135));
        if(P.Z>0&&P.X/Scale>280&&P.X/Scale<Width-333)
        {
            Panel(P.X/Scale-107,Y-128,214,31,Carbon);
            Label(TEXT("继续取货    /    橙箱 02"),P.X/Scale,Y-122,16,Warm,true);
        }
    }
}
