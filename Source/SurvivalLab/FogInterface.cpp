#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogBasin.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"

#include "FogStyle.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"

void ARidgeHUD::EnterFog(ARidgeController* PC)
{
    using namespace FogStyle;
    if(GetNetMode()!=NM_Standalone)return;
    auto* V=PC->Voyage();
    const bool Waiting=V&&V->Suspended();
    const float X=Width*.5f-154;
    ActionButton(X,26,308,48,Waiting?TEXT("F6    继续行动"):TEXT("F6    返回行动基地"),EKeys::F6);
}
bool ARidgeHUD::DrawFog(ARidgeController* PC,ARidgeCharacter* Ch)
{
    using namespace FogStyle;
    auto* Run=PC->Fog();
    if(PC->bChangingWorld)
    {
        Panel(0,0,Width,Height,Carbon);
        Label(TEXT("FOGLINE     /     转场中"),Width*.5f,Height*.5f-15,24,Moss,true);return true;
    }
    if(!Run&&!PC->InFog()&&PC->Page!=EFogPage::Field){Depot(PC);return true;}
    if(!Run)return false;
    if(!Run->bReady)
    {
        Label(Run->bMapFault?TEXT("缺少场景资源    /    F6 返回"):Run->R().MapId==1?TEXT("沉泵湾    /    连接中"):TEXT("北岭转运站    /    连接中"),Width*.5f,Height*.5f,22,Ivory,true);
        return true;
    }
    switch(PC->Page)
    {
        case EFogPage::Field:FogField(PC,Run);break;
        case EFogPage::Transfer:
        case EFogPage::Inventory:FogInventory(PC,Run);break;
        case EFogPage::District:DistrictMap(PC,Run);break;
        default:FogMenu(PC,Run);break;
    }
    return true;
}
void ARidgeHUD::FogMap(ARidgeController* PC,AFogRun* Run,float X,float Y,float W,float H,bool Full)
{
    using namespace FogStyle;
    auto& S=Run->R();
    const auto& Me=Run->Player();
    const FVector Here=Me.Body->FootPoint();
    const FVector2D C(X+W*.5,Y+H*.5);
    const float K=FMath::Min(W/11420.f,H/8340.f);
    auto At=[&](const FVector& V){return C+FVector2D(V)*K;};
    auto Route=[&](const TArray<FVector>& Points,FLinearColor Color,bool bConnect)
    {
        if(Points.IsEmpty())return;
        auto Prev=bConnect?At(Here):At(Points[0]);
        for(const auto& V:Points)
        {
            const auto P=At(V);
            Ink(Prev.X,Prev.Y,P.X,P.Y,Color,Full?2.f:1.5f);
            Prev=P;
        }
    };
    Panel(X,Y,W,H,Shade);
    const auto Grid=FLinearColor(.108f,.109f,.089f,.68f);
    for(int I=-5;I<6;++I)Ink(C.X+I*1000*K,Y+3,C.X+I*1000*K,Y+H-3,Grid);
    for(int I=-3;I<4;++I)Ink(X+3,C.Y+I*1000*K,X+W-3,C.Y+I*1000*K,Grid);
    if(S.MapId==1)
    {
        for(int I=0;I<2;++I)
        {
            const float Bank=C.X+Fog::Basin::X(I)*K;
            const float Flow=Fog::Basin::Flow(I,S.Elapsed);
            const FLinearColor Tint(.04f,.18f+.14f*Flow,.24f+.20f*Flow,.52f+.45f*Flow);
            Panel(Bank-Fog::Basin::HalfWidth*K,C.Y-Fog::Basin::HalfLength*K,
                2*Fog::Basin::HalfWidth*K,2*Fog::Basin::HalfLength*K,Tint);
            for(int J=-1;J<=1;++J)
            {
                const float Half=Fog::Basin::HalfDeck(J)*K;
                Panel(Bank-Fog::Basin::Board*K,C.Y+J*Fog::Basin::OuterDeck*K-Half,
                    2*Fog::Basin::Board*K,2*Half,Paper);
            }
        }
    }
    for(const auto& Block:Run->Path.Blocks)
    {
        const auto Q=C+(Block.Centre-Block.Half)*K;
        const auto Size=Block.Half*(2*K);
        if(Size.X<2&&Size.Y<2&&!Full)continue;
        Panel(Q.X,Q.Y,FMath::Max(1.,Size.X),FMath::Max(1.,Size.Y),Block.bVault?FLinearColor(.284f,.203f,.116f):Rule);
    }
    for(int I=0;I<S.Caches.Num();++I)
    {
        const auto& Boxed=S.Caches[I];
        if(Boxed.Contents.IsEmpty()&&!Run->MailAt(Boxed.Serial))continue;
        const auto T=At(Boxed.Position);
        const float D=Full?7.f:2.5f;
        if(Full&&PC->Page==EFogPage::District)Buttons.Add({{T.X-10,T.Y-10},{20,20},EKeys::F8,Boxed.Serial});
        Panel(T.X-D*.5f,T.Y-D*.5f,D,D,Boxed.bSearched?Moss:Boxed.Serial==S.NextFocus?RareTint:Warm);
    }
    if(Full)
    {
        Route(S.Trail,Brass,false);
        Label(TEXT("N    ↑"),X+19,Y+14,15,Ivory);
        const float Bar=1000*K;
        Ink(X+18,Y+H-21,X+18+Bar,Y+H-21,Paper,2.f);
        Label(TEXT("10 m"),X+25+Bar,Y+H-32,15,Paper);
    }
    if(!S.bEnded)Route(Run->Hint,Moss,true);
    const bool Returned=S.bEnded&&Me.Outcome==EFogOutcome::Evacuated;
    const int32 Target=S.bEnded?S.ExitUsed:Run->Objective();
    static const TCHAR* Icons[]={TEXT("R"),TEXT("A"),TEXT("B"),TEXT("E"),TEXT(""),TEXT("01"),TEXT("02"),TEXT("03"),TEXT("04"),TEXT("05")};
    for(int32 I=Fog::Relay;I<=Fog::Air;++I)
    {
        if(I==39)continue;
        const auto P=At(Run->Spot(I));
        auto Color=I<Fog::West?Steel:Run->Open(I,Me)?Moss:Ash;
        if(I==Target)Color=Warm;
        const float Size=Full?26.f:7.f;
        Panel(P.X-Size*.5f,P.Y-Size*.5f,Size,Size,Color);
        if(Full&&PC->Page==EFogPage::District)Buttons.Add({{P.X-14,P.Y-14},{28,28},EKeys::F8,I});
        if(Full)Label(Icons[I-Fog::Relay],P.X,P.Y-9,16,Dark,true);
    }
    if(!S.bEnded)
    {
        if(!S.Line.bGone&&!Me.bMail)
        {
            const auto Z=At(Run->Spot(S.Line.CacheId>=0?S.Line.CacheId:Fog::Broadcast));
            const float R=Full?12:5;
            for(float D:{-1.f,1.f})for(float U:{-1.f,1.f})
                Ink(Z.X+D*R,Z.Y,Z.X,Z.Y+R*U,Brass,Full?3:1.4f);
        }
        auto T=At(Run->Spot(Target));const float Radius=Full?21.f:7.f;
        for(int I=0;I<20;++I)
        {
            const float A=PI*I*.1f,B=PI*(I+1)*.1f;
            Ink(T.X+FMath::Cos(A)*Radius,T.Y+FMath::Sin(A)*Radius,T.X+FMath::Cos(B)*Radius,T.Y+FMath::Sin(B)*Radius,Warm,Full?2.f:1.2f);
        }
    }
    // The exit number is the endpoint on a settled map. Keep the facing
    // arrow in the live map and on loss reports, away from that number.
    if(Returned)return;
    const auto Pos=At(Here);
    const double Theta=FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
    const FVector2D D(FMath::Cos(Theta),FMath::Sin(Theta)),Side(-D.Y,D.X);
    for(int I=0;I<(Full?12:8);++I)
    {
        const double Half=(I+1)*.52;
        const auto A=Pos+D*((Full?9:6)-I)+Side*Half,B=A-Side*(Half*2);
        Ink(A.X,A.Y,B.X,B.Y,Ivory,1.8f);
    }
}
void ARidgeHUD::FogField(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    auto& S=Run->R();
    auto& Me=Run->Player();
    auto* Ch=Me.Body.Get();
    const auto* Bag=Ch->Pack();
    const auto Here=Ch->FootPoint();
    const float CX=Width*.5f,CY=Height*.5f;
    const float Kick=FMath::Clamp((Me.NextSignal-S.Elapsed)*5.f,0.f,1.f);
    const float Rim=1.f-FMath::Clamp((S.Elapsed-Me.LastHit)*2.35f,0.f,1.f);
    if(Rim>0)
    {
        for(int I=0;I<20;++I)
        {
            const float D=6*I;
            const auto Tint=FLinearColor(1,.129f,.058f,Rim*(20-I)*.018f);
            Panel(D,0,6,Height,Tint);Panel(Width-D-6,0,6,Height,Tint);
            Panel(0,D,Width,6,Tint);Panel(0,Height-6-D,Width,6,Tint);
        }
    }
    if(Ch->View==ERidgeCamera::Front)
    {
        Box(27,Height-70,182,42,TEXT("N    切换视角"),EKeys::N);
        Box(224,Height-70,146,42,TEXT("P    暂停"),EKeys::P);
        return;
    }
    for(const auto& T:S.Trails)
    {
        auto P=Project(T.From),Q=Project(T.To);
        if(P.Z<=0||Q.Z<=0)continue;
        FLinearColor C=T.Source==0?Moss:T.Source==S.Visitor?RareTint:Warm;
        C.A=FMath::Clamp(T.Fade*11,0.f,.85f);
        if(P.X>0&&P.X<Width*Scale&&P.Y>0&&P.Y<Height*Scale)
            Ink(P.X/Scale,P.Y/Scale,Q.X/Scale,Q.Y/Scale,C,T.bTagged?3.f:1.2f);
    }
    const auto View=PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():Ch->GetActorLocation();
    const auto CanSee=[&](const FVector& Point,const AActor* Subject)
    {
        FHitResult O;
        return !GetWorld()->LineTraceSingleByChannel(O,View,Point,ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FogHud),false,Ch))
            ||O.GetActor()==Subject;
    };
    for(const auto& Rival:S.Runners)
    {
        if(!Rival.Id||!Rival.IsActive()||!Rival.Body.IsValid())continue;
        const auto Loc=Rival.Body->GetActorLocation();
        if(FVector::DistSquared(Here,Loc)>(S.bPractice?2650*2650:Ch->bClose?1700*1700:750*750))continue;
        const FVector TopPoint=Loc+FVector(0,0,Rival.Body->CameraZ*.55f+45);
        const auto Head=Project(TopPoint);
        if(Head.Z<=0||!CanSee(Loc,Rival.Body.Get()))continue;
        const float X=Head.X/Scale,Y=Head.Y/Scale;
        if(X<60||X>Width-60||Y<93||Y>Height-66)continue;
        const bool Rare=S.Visitor==Rival.Id;
        const float Span=Rare?125:86;
        Panel(X-Span*.5f,Y-27,Span,25,Shade);
        Label(S.NameOf(Rival.Id),X,Y-23,15,Rare?RareTint:Ivory,true);
        if(Rival.ScreenEnd>S.Elapsed)
        {
            Panel(X-Span*.5f,Y+3,Span,22,Carbon);
            Label(TEXT("隔离中"),X,Y+5,14,Steel,true);
        }
        Panel(X-Span*.5f,Y-2,Span,3,Rule);Panel(X-Span*.5f,Y-2,Span*Rival.Link*.01f,3,Rare?RareTint:Brass);
    }
    const int32 Focus=Run->Objective();
    const bool Scope=Me.Module==Fog::Scope;
    const bool Scanning=!Fog::Quiet(S)&&S.LastPing>=0&&S.Elapsed-S.LastPing<(Scope?14.f:8.f);
    for(const auto& C:S.Caches)
    {
        if(C.Contents.IsEmpty()&&!Run->MailAt(C.Serial))continue;
        const float Distance=FVector::Dist2D(Here,C.Position);
        if(Distance<200&&Run->Near(Me)==C.Serial)continue;
        const bool Ping=Scanning&&Distance<(Scope?3600:2170);
        if(!Ping&&!Run->MailAt(C.Serial)&&Distance>(S.bPractice?1180:520)&&C.Serial!=Focus)continue;
        const FVector Above=C.Position+FVector(0,0,C.bSearched?145:107);
        const auto P=Project(Above);
        if(P.Z<=0||(!Ping&&C.Serial!=Focus&&!CanSee(Above,nullptr)))continue;
        const float X=P.X/Scale,Y=P.Y/Scale;
        if(X<35||X>Width-35||Y<95||Y>Height-154)continue;
        const auto Tint=Run->MailAt(C.Serial)?Brass:C.bSearched?Moss:C.Serial==S.NextFocus?RareTint:Warm;
        const float W=Distance<560?7:5;
        Panel(X-W-1,Y-W-1,2*W+2,2*W+2,Carbon);
        Panel(X-W,Y-W,2*W,2*W,Tint);
        if(Distance<650||Ping)
        {
            const FString Msg=FString::Printf(TEXT("%.0f m"),Distance*.01f);
            Panel(X-26,Y-33,52,21,Shade);Label(Msg,X,Y-30,14,Ivory,true);
        }
    }
    const FVector Aim=Run->Spot(Focus);
    const auto Goal=Project(Aim+FVector(0,0,177));
    const float D=FVector::Dist2D(Here,Aim)*.01f;
    if(D>3)
    {
        const float A=FMath::FindDeltaAngleDegrees(float(Ch->AimHeading().Yaw),float((Aim-Here).Rotation().Yaw));
        const bool Inside=Goal.Z>0&&Goal.X/Scale>133&&Goal.X/Scale<Width-133;
        const float X=Inside?Goal.X/Scale:A>0?Width-135:135;
        const float Y=Inside?FMath::Clamp(float(Goal.Y/Scale)-52,132.f,Height-222):CY-38;
        const FString Txt=(Inside?FString():A>0?FString(TEXT(">   ")):FString(TEXT("<   ")))+(Run->MailAt(Focus)?FString(TEXT("中转箱")):S.Cache(Focus)&&S.Cache(Focus)->bSupply?FString(TEXT("到站补给")):Fog::Site(Focus))+FString::Printf(TEXT("    %.0f m"),D);
        Panel(X-110,Y,220,29,Shade);
        Label(Txt,X,Y+6,16,Moss,true);
        if(Inside){Ink(X-5,Y+32,X,Y+38,Moss,2);Ink(X,Y+38,X+5,Y+32,Moss,2);}
    }
    const float Ring=(Ch->bClose?5:8)+Kick*7+(Ch->GetCharacterMovement()->IsFalling()?10:0);
    if(Me.ScreenEnd>S.Elapsed)
    {
        const float Alpha=(Me.ScreenEnd-S.Elapsed)/2.4f;
        const float Pop=FMath::Clamp(1.f-(S.Elapsed-Me.LastBlocked)*4.f,0.f,1.f);
        for(float Side:{-1.f,1.f})for(int I=0;I<22;++I)
        {
            const float U=I*.084f-.924f,V=U+.084f,Radius=30+Pop*9;
            Ink(CX+Side*FMath::Cos(U)*Radius,CY+FMath::Sin(U)*Radius,CX+Side*FMath::Cos(V)*Radius,
                CY+FMath::Sin(V)*Radius,I<Alpha*22?(Pop>.4f?Ivory:Steel):Faint,2.f+Pop*2);
        }
        Panel(CX+52,CY-14,147,30,Carbon);
        Label(FString::Printf(TEXT("%s    %.1f s"),Pop>0?TEXT("已拦截"):TEXT("隔离中"),Me.ScreenEnd-S.Elapsed),CX+125,CY-8,16,Steel,true);
    }
    else if(S.Elapsed-S.LastTag<.16f)
    {
        for(float A:{-1.f,1.f})for(float B:{-1.f,1.f})Ink(CX+A*6,CY+B*6,CX+A*14,CY+B*14,Brass,2);
    }
    else
    {
        for(float F:{1.f,-1.f}){Ink(CX+F*Ring,CY,CX+F*(Ring+5),CY,Ivory,1.5f);Ink(CX,CY+F*Ring,CX,CY+F*(Ring+5),Ivory,1.5f);}
    }
    Panel(CX-1,CY-1,2,2,Ivory);
    const FLinearColor Edge(.004f,.005f,.004f,.92f),None(.004f,.005f,.004f,0.f);
    Wash(0,0,Width,154,Edge,None,true);
    Wash(0,Height-148,Width,148,None,Edge,true);
    const float Elapsed=Run->TimeLeft();
    const int Area=Fog::Area(Here);
    Label(Fog::District(Area,S.MapId),37,27,26,Ivory);
    Label(Fog::Time(Elapsed),195,25,28,Elapsed<60?Alert:Paper);
    Label((S.bPractice?FString(TEXT("演练")):Fog::Grade(S.Level))+
        FString::Printf(TEXT("      在场 %d      撤离 %d      淘汰 %d"),S.Active(),S.Escaped,Me.Tags),38,68,16,Ivory);
    if(S.MapId==1)
    {
        float TideY=102;
        if(S.Decoder>=0&&S.EchoBy<0)TideY+=52;
        if(S.bAnnounced&&S.SupplyWave<3)TideY+=52;
        const bool InWater=Ch->WadeDrag>.004f;
        Panel(33,TideY,310,37,Shade);
        Label(Fog::Basin::State(S.Elapsed),46,TideY+8,16,Steel);
        Label(InWater?FString::Printf(TEXT("涉水  -%d%%"),FMath::RoundToInt(100*Ch->WadeDrag)):
            TEXT("过桥避水"),226,TideY+8,16,InWater?Warm:Ivory);
    }
    // Positive X is east, positive Y is south in both action districts.
    const float Heading=FRotator::ClampAxis(Ch->AimHeading().Yaw+90.f);
    static const TCHAR* Cardinal[]={TEXT("北"),TEXT("东北"),TEXT("东"),TEXT("东南"),TEXT("南"),TEXT("西南"),TEXT("西"),TEXT("西北")};
    for(int Step=-9;Step<=9;++Step)
    {
        const int Index=FMath::RoundToInt(Heading/5.f)+Step;
        const float X=CX+(Index*5.f-Heading)*5.35f;
        const int Azimuth=(Index+72)%72;
        const bool Major=Azimuth%9==0;
        Ink(X,45,X,Major?59:Azimuth%3?50:53,Major?Paper:Ash,Major?2:1);
        if(Major)Label(Cardinal[Azimuth/9],X,17,17,Ivory,true);
    }
    Ink(CX-4,62,CX,56,Brass,2);Ink(CX+4,62,CX,56,Brass,2);
    Label(FString::Printf(TEXT("%03d"),FMath::RoundToInt(Heading)%360),CX,66,16,Paper,true);
    const bool HasTask=S.Contract>=0;
    const float MapX=Width-324;
    Label(HasTask?Fog::ContractInfo(S.Contract,S.Chapter).Name:TEXT("自由行动"),MapX,29,22,Ivory);
    Label(Fog::Status(S,Me),MapX,66,16,Paper);
    Box(MapX,101,293,38,TEXT("M     ")+(S.MarkNode>=0?FString(TEXT("地图标记")):Track(S.Focus))+FString::Printf(TEXT("     %.0f m"),D),EKeys::M);
    if(Scanning||S.bPractice)FogMap(PC,Run,Width-260,148,226,164,false);
    if(S.Decoder>=0&&S.EchoBy<0)
    {
        Panel(33,102,283,37,Shade);
        Label(S.Decode>=12?TEXT("回声舱已解锁"):FString::Printf(TEXT("回声解码     %.1f / 12 s"),S.Decode),47,109,17,Warm);
        Panel(33,138,283*S.Decode/12.f,3,Brass);
    }
    if(S.bAnnounced&&S.SupplyWave<3)
    {
        const bool Busy=S.Decoder>=0&&S.EchoBy<0;
        const float NoticeY=Busy?154.f:102.f;
        Panel(33,NoticeY,310,37,Shade);
        const bool Inbound=S.CalledIn<=S.SupplyWave&&Run->Seats()>0;
        Label(FString::Printf(TEXT("%s    %s    %s    M+6"),Inbound?TEXT("对手待进场"):TEXT("补给抵达"),Fog::District(Fog::Area(Run->SupplyLocation()),S.MapId),
            *Fog::Time(S.SupplyAt-S.Elapsed)),46,NoticeY+8,16,Warm);
    }
    const float B=Height-114;
    Label(FString::Printf(TEXT("连接  %03d        护盾  %02d"),FMath::CeilToInt(Me.Link),FMath::CeilToInt(Me.Shield)),38,B+9,19,Ivory);
    Label(FString::Printf(TEXT("H    × %d"),Bag->Pieces(ERidgeItem::Patch)),284,B+11,17,Paper);
    Panel(39,B+44,302,5,Rule);Panel(39,B+44,Me.Link*3.02f,5,Me.Link<=40?Alert:Paper);
    if(Me.Shield>0)Panel(39,B+37,Me.Shield*3.02f,3,Steel);
    Panel(39,B+56,302,3,Rule);Panel(39,B+56,Ch->Vitals->Status.Stamina*3.02f,3,Moss);
    Label(FString::Printf(TEXT("体力 %d        %.1f kg        余 %d 格"),FMath::CeilToInt(Ch->Vitals->Status.Stamina),Bag->Kg(),Bag->Capacity-Bag->Occupied()),37,B+70,16,Paper);
    const float RX=Width-313;
    const bool Cooling=Me.ScreenReady>S.Elapsed;
    const bool Protecting=Me.ScreenEnd>S.Elapsed;
    const FString Screen=Protecting?FString(TEXT("隔离中   /   暂停发信")):Cooling?
        TEXT("隔离恢复    ")+Fog::Time(Me.ScreenReady-S.Elapsed):TEXT("X    隔离    /    耗 3 格");
    Panel(RX-1,B-29,212,29,Shade);
    Label(Screen,RX+10,B-24,16,Protecting?Steel:Cooling||Me.Charge<3?Ash:Ivory);
    Label(FString::Printf(TEXT("%02d"),Me.Charge),RX,B,38,Me.Charge>3?Ivory:Warm);
    Label(TEXT("/ 12     R   补能"),RX+61,B+17,16,Paper);
    Label(Fog::Quiet(S)?FString(TEXT("静默")):Me.ToolReady<=S.Elapsed?TEXT("Y  扫描"):Fog::Time(Me.ToolReady-S.Elapsed),RX+210,B+17,16,Moss);
    for(int I=0;I<12;++I)Panel(RX+I*23,B+49,20,4,I<Me.Charge?Brass:Rule);
    Box(RX,B+64,181,34,TEXT("Tab    ")+Credit(Me.Value()),EKeys::Tab);
    Box(RX+192,B+64,86,34,TEXT("P   暂停"),EKeys::P);
    DirectionCue(PC,Run);
    LineDisplay(PC,Run);
    const FString Prompt=Run->Prompt();
    if(Me.Exit>=0)
    {
        const float Need=Run->GateTime(Me.Exit);
        Panel(CX-211,B+3,422,63,Carbon);
        Label(Fog::Site(Me.Exit)+FString::Printf(TEXT("    撤离中   %.1f s"),FMath::Max(.0f,Need-Me.Waiting)),CX,B+17,23,Moss,true);
        Panel(CX-211,B+61,422*Me.Waiting/Need,5,Moss);
    }
    else if(!Prompt.IsEmpty())
    {
        if(Prompt.StartsWith(TEXT("F"))||Me.Activity==EFogActivity::Search)
            Box(CX-233,B+30,466,48,Prompt,EKeys::F,true);
        else
        {
            Panel(CX-233,B+30,466,48,Carbon);
            Label(Prompt,CX,B+41,18,Paper,true);
        }
        if(Me.Activity!=EFogActivity::None)Panel(CX-233,B+75,466*(1-Me.ActivityLeft/Me.ActivityTime),3,Brass);
    }
    else if(Ch->Transit.IsClimb())
    {
        Panel(CX-80,B+52,160,3,Faint);
        Panel(CX-80,B+52,160*Ch->TransitAlpha(),3,Paper);
    }
    else if(!ShowLedge(Ch,B+32)&&!PC->bCaptured&&!Ch->Transit.IsBusy())Box(CX-209,B+31,418,40,TEXT("L    控制视角    /    F1    操作说明"),EKeys::L);
}
