#include "FogService.h"
#include "RidgeController.h"
#include "FogWorkshop.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogWatch.h"
#include "FogCareer.h"
#include "FogBasin.h"
#include "FogStyle.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"

void ARidgeHUD::DistrictMap(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    const float X=(Width-1300)*.5f,Y=(Height-722)*.5f;
    const auto& S=Run->R();
    const auto& W=Run->Player();
    const float A=X+854;
    PaperWindow(X,Y,1300,722,TEXT("行动地图"),FString());
    Type(S.MapId==0?TEXT("01   /   北岭转运站"):TEXT("02   /   沉泵湾"),X+258,Y+40,202,17,Ash);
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
    Box(X+1110,Y+17,165,43,TEXT("M    关闭地图"),EKeys::M);
    FogMap(PC,Run,X+22,Y+94,808,590,true);
    Glyph(Icon::Pin,X+24,Y+692,19,Brass);
    Type(TEXT("点击站点或箱子标记"),X+50,Y+702,162,15,Paper);
    Ink(X+227,Y+702,X+251,Y+702,Moss,3);
    Type(TEXT("路线"),X+260,Y+702,50,15,Paper);
    Ink(X+320,Y+702,X+344,Y+702,Warm,2);
    Type(TEXT("足迹"),X+353,Y+702,51,15,Paper);
    Glyph(Icon::Diamond,X+404,Y+692,19,Brass);
    Type(TEXT("中转箱"),X+431,Y+702,74,15,Paper);
    if(S.MapId==1)Type(Fog::Basin::State(S.Elapsed),X+514,Y+702,316,15,Steel,Heavy,1);
    else Type(TEXT("空心方块   /   已搜索"),X+521,Y+702,309,15,Ash,Body,1);
    Type(TEXT("追踪目标"),A,Y+114,243,22,Ivory,Heavy);
    Glyph(Icon::Clock,A+301,Y+101,24,Ash);
    Type(Fog::Time(Run->TimeLeft()),A+330,Y+113,91,29,Run->TimeLeft()<60?Alert:Ivory,Dial,1);
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight};
    for(int I=0;I<8;++I)
        Box(A+215*(I%2),Y+134+36*(I/2),206,32,FString::FromInt(I+1)+TEXT("   ")+Track(I),Keys[I],S.MarkNode<0&&S.Focus==I);
    const int Target=Run->Objective();
    const auto* Cache=S.Cache(Target);
    const FString Name=Cache&&Cache->bSupply?FString(TEXT("到站补给")):Fog::Site(Target);
    Plate(A,Y+281,421,55,Shade);
    Glyph(Icon::Target,A+12,Y+287,21,Moss);
    Type((S.MarkNode<0?FString():FString(TEXT("标记    ")))+Name,A+42,Y+298,276,18,Moss,Heavy);
    Type(FString::Printf(TEXT("%.0f m"),.01*FVector::Dist2D(W.Body->FootPoint(),Run->Spot(Target))),A+319,Y+298,89,17,Moss,Heavy,1);
    const auto Manifest=S.MarkNode>=0&&!W.Visited.Contains(Target)?FogService::Listing(S,Target):FString();
    Type(Manifest.IsEmpty()?Fog::Condition(S):FString(TEXT("常备    "))+Manifest+TEXT("    /    余量未知"),A+14,Y+322,392,15,Paper);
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
    for(int I=0;I<5;++I)
    {
        const int Gate=I+Fog::West;
        const float T=Y+432+I*37;
        const bool Open=Run->Open(Gate,W),Hover=Over(A,T,421,36);
        const auto Color=Open?Moss:Ash;
        Panel(A,T,421,36,Hover?TabFill:Target==Gate?SelectedInk:Shade);
        Type(FString::Printf(TEXT("0%d"),I+1),A+9,T+18,23,18,Target==Gate?Brass:Color,Dial);
        Glyph(Open?Icon::Gate:Icon::BoxLock,A+38,T+8,20,Color);
        Type(Fog::Site(Gate),A+66,T+18,144,16,Target==Gate?Warm:Ivory,Heavy);
        Type(Run->GateNote(Gate,W),A+211,T+18,197,15,Color,Body,1);
        Buttons.Add({{A,T},{421,36},EKeys::F8,Gate});
    }
    Plate(A,Y+635,421,69,SelectedInk);
    Glyph(Icon::Route,A+10,Y+646,21,Brass);
    Type(FString(Fog::LineJob(S.Line.Leg).Title)+TEXT("   /   ")+Fog::LineHint(S,W),A+39,Y+657,370,16,Warm,Heavy);
    Type(Fog::LineDetail(S,W),A+12,Y+685,397,15,Paper);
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
    else if(W.bHasPack&&W.Exit<0&&!W.bMail&&!L.bGone&&!S.bPractice&&!Scanning&&S.Elapsed<32.f)
    {
        Panel(X,Y,294,35,Shade);
        Label(TEXT("8    追踪橙箱     /     ")+FString(Fog::LineJob(L.Leg).Title),X+13,Y+7,16,Warm);
    }
    // The lid, contents, remaining weight and paid provisions determine what
    // F can actually collect. Empty personal gear never costs warehouse slots.
    const auto* Bin=S.Cache(Nearby);
    const int Found=Bin?Bin->Equipment&W.MissingGear():0;
    if(Bin&&Bin->bSearched&&Bin->ClaimedBy<0&&(!Bin->Contents.IsEmpty()||Found)&&
        W.Exit<0&&W.Activity==EFogActivity::None&&!W.Body->bClose)
    {
        const auto* Bag=W.Body->Pack();
        FFogGrid Layout(FogStore::BagWidth,Bag->Capacity);
        Run->FitBag(W,Layout);
        int Space=Bag->Capacity-Bag->Occupied();
        float Mass=Bag->MaxKg-Bag->Kg();
        if(Found&Fog::FieldPack)
        {
            const auto& Ledger=PC->Voyage()->Ledger;
            const int Patches=(S.Kit==1?3:1)+(S.Outfit==Fog::Spare?1:0)+Ledger.SparePatch();
            const int Tier=Bin->Rank(FogStore::Pack);
            Layout=FFogGrid(FogStore::BagWidth,FogStore::PackSize(Tier)+Ledger.Tier*3+Ledger.BonusSpace()+(S.Outfit==Fog::Carrier?5:0));
            Layout.Insert(FogStore::Water);
            if(W.bEquipped)Layout.Insert(FogStore::Belt);
            for(int I=0;I<Patches;++I)Layout.Insert(FogStore::Patch);
            Space=Layout.Capacity-Bag->Occupied()-
                URidgePack::Cells(ERidgeItem::Canteen)-Patches*URidgePack::Cells(ERidgeItem::Patch);
            Mass=FogStore::LoadKg(Tier)+Ledger.Tier*2+(S.Outfit==Fog::Carrier?3:0)-Bag->Kg()-
                URidgePack::Mass(ERidgeItem::Canteen)-Patches*URidgePack::Mass(ERidgeItem::Patch);
        }
        if((Found&Fog::LinkUnit)&&Space>=URidgePack::Cells(ERidgeItem::Scanner)&&Mass+.0001f>=URidgePack::Mass(ERidgeItem::Scanner)&&Layout.Insert(FogStore::Belt))
        {
            Space-=URidgePack::Cells(ERidgeItem::Scanner);Mass-=URidgePack::Mass(ERidgeItem::Scanner);
        }
        int Counts[Fog::Slots]={},CanCarry[Fog::Slots]={};
        int Order[Fog::Slots]={},Kinds=0,Taken=0;
        for(int Item:Bin->Contents)
        {
            if(!Counts[Item]++)Order[Kinds++]=Item;
            const auto& G=Fog::Goods(Item);
            if(G.Cells>Space||G.Kg>Mass+.0001f||!Layout.Insert(Item))continue;
            Space-=G.Cells;Mass-=G.Kg;
            ++CanCarry[Item];++Taken;
        }
        const float Edge=29,Bottom=Height-182;
        const int Visible=FMath::Min(Kinds,4);
        const float TopY=Bottom-83-Visible*47-(Found?35:0);
        const float Base=TopY+40+(Found?35:0);
        Plate(Edge,TopY,316,Bottom-TopY,Opacity(Carbon,.93f),9);
        Glyph(Icon::Crate,Edge+12,TopY+10,20,Paper);
        Type(Bin->bSupply?FString(TEXT("公共补给")):Fog::Site(Nearby),Edge+41,TopY+20,147,17,Ivory,Heavy);
        Type(Credit(Bin->Worth()),Edge+185,TopY+20,118,19,Paper,Dial,1);
        if(Found)
        {
            Panel(Edge+6,TopY+40,304,32,SelectedInk);
            Glyph(Found==Fog::LinkUnit?Icon::Pulse:Icon::Bag,Edge+14,TopY+47,18,Warm);
            Type(Found==Fog::FieldSet?TEXT("步枪  +  背包"):Found==Fog::FieldPack?TEXT("背包"):Found==Fog::LinkUnit?TEXT("步枪"):TEXT("个人装备"),
                Edge+41,TopY+56,171,16,Warm,Heavy);
            Type(TEXT("可装备"),Edge+218,TopY+56,82,14,Warm,Body,1);
        }
        for(int J=0;J<Visible;++J)
        {
            const int Id=Order[J];
            const auto& Kind=Fog::Goods(Id);
            const float Row=Base+J*47;
            Panel(Edge+6,Row,304,45,Shade);
            StockArt(Id,Edge+9,Row+1,43);
            Type(Kind.Title,Edge+62,Row+13,119,16,CanCarry[Id]?Ivory:Ash,Heavy);
            Type(FString::Printf(TEXT("%d 格   %.1f kg"),Kind.Cells,Kind.Kg),Edge+62,Row+33,124,14,Ash);
            Type(TEXT("× ")+FString::FromInt(Counts[Id]),Edge+170,Row+13,52,15,Paper);
            Type(Credit(Kind.Value*Counts[Id]),Edge+213,Row+13,87,17,Id>=5?Warm:Paper,Dial,1);
            if(CanCarry[Id]<Counts[Id])Type(TEXT("余量不足"),Edge+201,Row+33,99,14,Warm,Body,1);
            else if(Id==1&&S.Contract==0&&S.Chapter==0&&!W.Count(1))Type(TEXT("委托所需"),Edge+200,Row+33,100,14,Moss,Body,1);
        }
        Type(FString::Printf(TEXT("可装 %d / %d 件"),Taken,Bin->Contents.Num())+
            (Kinds>Visible?FString::Printf(TEXT("    另 %d 种"),Kinds-Visible):FString()),Edge+13,Bottom-22,186,15,Taken==Bin->Contents.Num()?Paper:Warm);
        Box(Edge+205,Bottom-38,99,31,TEXT("G   挑选"),EKeys::G);
    }
    if(AtBox&&W.Activity==EFogActivity::None)
    {
        const auto* C=S.Cache(Nearby);
        if(C&&C->bSearched)
        {
            if(!PC->bCaptured)Box(X,Height-215,290,42,Run->HasCargoSpace(W)?TEXT("8    接单   /   每 12 秒广播"):TEXT("需 2 格、1.4 kg    G  整理"),Run->HasCargoSpace(W)?EKeys::Eight:EKeys::G,true);
            else
            {
                Panel(X,Height-215,290,42,Shade);
                Label(Run->HasCargoSpace(W)?TEXT("8   接单   /   每 12 秒广播"):TEXT("需 2 格、1.4 kg    G  整理"),X+14,Height-204,16,Warm);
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
        Label(TEXT("对手已倒下"),X,Y-61,17,Warm,true);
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
    if(!Ch->bClose&&W.Exit<0&&S.bFork&&!S.Line.bGone&&S.Line.CacheId==1&&Run->Objective()!=1&&Run->Near(W)<0)
    {
        const auto P=Project(Run->Spot(S.Line.CacheId)+FVector(0,0,135));
        if(P.Z>0&&P.X/Scale>280&&P.X/Scale<Width-333)
        {
            Panel(P.X/Scale-107,Y-128,214,31,Carbon);
            Label(TEXT("继续取货    /    橙箱 02"),P.X/Scale,Y-122,16,Warm,true);
        }
    }
}
