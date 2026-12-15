#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"

namespace FogStyle
{
    const FLinearColor White(.94f,.941f,.874f),Smoke(.50f,.615f,.617f),Low(.201f,.294f,.312f),
      Carbon(.009f,.019f,.028f,.963f),Shade(.016f,.032f,.045f,.91f),Clear(.006f,.011f,.017f,.62f),
      Paper(.83f,.842f,.76f),Orange(1.f,.316f,.062f),Warm(1.f,.615f,.224f),Sea(.133f,.885f,.674f),
      GlacierTint(.47f,.81f,1.f),Violet(.75f,.57f,1.f),Dark(.008f,.015f,.022f),Alert(.98f,.216f,.117f);
    FString Format(int32 Q){return FString::FormatAsNumber(Q);}
    FString Credit(int32 Q){return Format(Q)+TEXT(" CR");}
    FString Loadout(int32 I){return I==0?TEXT("轻装巡查"):I==1?TEXT("修复支援"):TEXT("护盾套装");}
    FString Track(int32 I)
    {
        static const TCHAR* Texts[]={TEXT("附近补给"),TEXT("就近撤离"),TEXT("北线中继"),TEXT("南线联运"),TEXT("回声档案"),TEXT("空投物资")};
        return Texts[FMath::Clamp(I,0,5)];
    }
}
using namespace FogStyle;
void ARidgeHUD::ActionButton(float X,float Y,float W,float H,const FString& Text,FKey Key)
{
    const bool Hover=CursorPos.X>=X&&CursorPos.Y>=Y&&CursorPos.X<=X+W&&CursorPos.Y<=Y+H;
    Panel(X,Y,W,H,Hover?Warm:Orange);
    Label(Text,X+18,Y+(H-24)*.5f,21,Dark);
    const float A=X+W-22,B=Y+H*.5f;
    Ink(A-14,B,A+2,B,Dark,2);Ink(A-5,B-7,A+2,B,Dark,2);Ink(A-5,B+7,A+2,B,Dark,2);
    Buttons.Add({{X,Y},{W,H},Key});
}
void ARidgeHUD::EnterFog(ARidgeController* PC)
{
    if(GetNetMode()!=NM_Standalone)return;
    auto* V=PC->Voyage();
    const bool Waiting=V&&V->Suspended();
    const float X=Width*.5f-154;
    ActionButton(X,26,308,48,Waiting?TEXT("F6    继续行动"):TEXT("F6    返回行动基地"),EKeys::F6);
}
bool ARidgeHUD::DrawFog(ARidgeController* PC,ARidgeCharacter* Ch)
{
    auto* Run=PC->Fog();
    if(PC->bChangingWorld)
    {
        Panel(0,0,Width,Height,Carbon);
        Label(TEXT("FOGLINE     /     转场中"),Width*.5f,Height*.5f-15,24,Sea,true);return true;
    }
    if(PC->Page==EFogPage::Depot||PC->Page==EFogPage::Warehouse){Depot(PC);return true;}
    if(!Run)return false;
    if(!Run->bReady)
    {
        Label(Run->bMapFault?TEXT("缺少场景资源    /    F6 返回"):TEXT("北岭转运站    /    连接中"),Width*.5f,Height*.5f,22,White,true);
        return true;
    }
    switch(PC->Page)
    {
        case EFogPage::Field:FogField(PC,Run);break;
        case EFogPage::Inventory:FogInventory(PC,Run);break;
        case EFogPage::District:
        {
            const float X=(Width-1216)*.5f,Y=(Height-666)*.5f;
            Panel(0,0,Width,Height,Clear);
            Panel(X,Y,1216,666,Carbon);
            Panel(X,Y,6,93,Orange);
            Label(TEXT("区域地图"),X+31,Y+21,31,White);
            Label(TEXT("NORTH  RIDGE    /    09"),X+208,Y+35,16,Smoke);
            Box(X+1026,Y+19,159,43,TEXT("M   关闭地图"),EKeys::M);
            FogMap(PC,Run,X+30,Y+90,768,548,true);
            const auto& S=Run->R();
            const float A=X+829;
            Label(TEXT("追踪目标"),A,Y+87,22,Sea);
            const FKey Shortcuts[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
            for(int I=0;I<6;++I)Box(A+181*(I%2),Y+128+45*(I/2),174,39,FString::FromInt(I+1)+TEXT("    ")+Track(I),Shortcuts[I],S.Focus==I);
            const int32 Dest=Run->Objective();
            Label(TEXT("距离  ")+Fog::Site(Dest)+FString::Printf(TEXT("    %.0f m"),.01*FVector::Dist2D(Ch->FootPoint(),Run->Spot(Dest))),A,Y+276,19,Warm);
            Label(TEXT("开放状态"),A,Y+330,22,White);
            for(int I=0;I<5;++I)
            {
                const int32 Gate=I+Fog::West;
                const auto Tint=Run->Open(Gate,Run->Player())?Sea:Smoke;
                Label(Fog::Site(Gate),A,Y+378+I*36,17,White);
                Label(Run->GateNote(Gate,Run->Player()),A+158,Y+378+I*36,17,Tint);
            }
            Label(TEXT("青色为建议路线    /    橙色为足迹"),A,Y+574,16,Smoke);
            Label(TEXT("方向键选择目标    ·    Enter 确认"),A,Y+602,16,White);
            break;
        }
        default:FogMenu(PC,Run);break;
    }
    return true;
}
void ARidgeHUD::Depot(ARidgeController* PC)
{
    auto* V=PC->Voyage();
    const auto& L=V->Ledger;
    const bool Home=PC->Page==EFogPage::Depot;
    const float W=FMath::Min(Width-92,1520.f),X=(Width-W)*.5f,Y=(Height-656)*.5f;
    Panel(0,0,Width,Height,Home?FLinearColor(.012f,.022f,.031f,.27f):Clear);
    if(Home)
    {
        const bool Dormant=V->Suspended();
        const FString Title=Dormant?TEXT("本局已暂存"):TEXT("北岭转运站");
        const float A=X+W-395;
        Panel(X,Y,402,656,Carbon);Panel(X,Y,402,5,Orange);
        Label(TEXT("FOGLINE"),X+27,Y+28,51,White);
        Label(TEXT("雾线撤离     /     行动基地"),X+28,Y+96,22,Sea);
        Ink(X+28,Y+145,X+371,Y+145,Low);
        Label(TEXT("NR    09      /      TRANSFER"),X+28,Y+174,15,Smoke);
        Label(Title,X+28,Y+199,37,White);
        for(int I=0;I<3;++I)Panel(X+28+I*116,Y+265,111,6,I<=V->Level?Orange:Low);
        Label(TEXT("地图难度"),X+28,Y+290,17,Smoke);
        Label(TEXT("0")+FString::FromInt(V->Level+1)+TEXT("    ")+Fog::Grade(V->Level),X+28,Y+318,27,White);
        if(!Dormant)
        {
            Box(X+234,Y+300,64,45,TEXT("<"),EKeys::Left);Box(X+308,Y+300,63,45,TEXT(">"),EKeys::Right);
        }
        Label(FString::Printf(TEXT("%d 名对手      夜渡出现率  %d%%"),Fog::Skill(V->Level).Count,Fog::VisitorChance(V->Level)),X+28,Y+367,18,Warm);
        Label(V->Level==0?TEXT("对手搜索较慢，留意中庭和出口。"):V->Level==1?TEXT("对手会更快换路，主动修复连接。"):TEXT("对手善于连续变向，带走高价物资。"),X+28,Y+398,16,Smoke);
        Ink(X+28,Y+447,X+371,Y+447,Low);
        if(Dormant)
        {
            Label(TEXT("行动剩余    ")+Fog::Time(V->Round.Limit-V->Round.Elapsed),X+28,Y+479,23,Sea);
            Label(TEXT("仅本次启动内可继续，退出游戏后失效。"),X+28,Y+524,16,Smoke);
        }
        else
        {
            Box(X+28,Y+472,343,46,V->bPractice?TEXT("G     无损练习    /    切换正式局"):TEXT("G     正式行动    /    切换练习局"),EKeys::G,V->bPractice);
            Label(V->bPractice?TEXT("练习不花费物资，战利品不入库。"):TEXT("撤离成功方可入库，失败将丢失携带品。"),X+28,Y+534,16,Smoke);
        }
        Box(X+28,Y+588,343,42,TEXT("F6     进入基地训练场"),EKeys::F6);
        Panel(A,Y,395,656,Carbon);Panel(A,Y,395,5,Sea);
        Label(TEXT("DEPOT     /     个人仓库"),A+26,Y+34,17,Smoke);
        Label(Credit(L.Credits),A+26,Y+66,39,White);
        Label(FString::Printf(TEXT("撤离  %d / %d     ·     库存  %d 件"),L.Returns,L.Expeditions,L.Quantity()),A+27,Y+126,18,Sea);
        if(!Dormant)Box(A+27,Y+175,342,44,TEXT("Tab    整理仓库与扩容"),EKeys::Tab);
        else Label(TEXT("行动结束后可整理仓库"),A+27,Y+185,17,Smoke);
        Ink(A+27,Y+245,A+368,Y+245,Low);
        Label(TEXT("本次携行"),A+27,Y+271,17,Smoke);
        Label(Loadout(V->Kit),A+27,Y+300,28,White);
        if(!Dormant)
        {
            Box(A+228,Y+286,68,46,TEXT("<"),EKeys::Up);Box(A+303,Y+286,65,46,TEXT(">"),EKeys::Down);
        }
        Label(V->Kit==0?TEXT("修复贴 ×1     /     水袋 ×1"):V->Kit==1?TEXT("修复贴 ×3     /     水袋 ×1"):TEXT("初始护盾 40     /     修复贴 ×1"),A+27,Y+349,17,White);
        Label(FString::Printf(TEXT("背包  %d 格     ·     最大负重  %d kg"),20+3*L.Tier,17+L.Tier*2),A+27,Y+387,17,Smoke);
        Label(L.Locker?TEXT("保险仓已启用    /    可保护 1 件"):TEXT("可在仓库解锁保险仓"),A+27,Y+419,17,Smoke);
        Ink(A+27,Y+468,A+368,Y+468,Low);
        Label(Dormant?TEXT("继续时不重复扣费。"):TEXT("出击费用      ")+Credit(V->Fee()),A+27,Y+501,19,Warm);
        ActionButton(A+27,Y+561,341,65,Dormant?TEXT("Enter    继续行动"):TEXT("Enter    出击"),EKeys::Enter);
        const float Mid=Width*.5f;
        Panel(Mid-158,Y+592,316,61,Shade);
        Label(TEXT("SILVER   H"),Mid,Y+599,25,White,true);
        Label(TEXT("FIELD   OPERATOR      /      01"),Mid,Y+632,13,Sea,true);
        if(!V->Report.IsEmpty()&&PC->MessageEnd<=GetWorld()->GetTimeSeconds())
        {
            Panel(Mid-222,Y+4,444,41,Carbon);Label(V->Report,Mid,Y+15,16,Warm,true);
        }
        return;
    }
    const float A=(Width-1048)*.5f;
    Panel(A,Y,1048,656,Carbon);Panel(A,Y,1048,4,Sea);
    Label(TEXT("个人仓库"),A+30,Y+28,32,White);Label(Credit(L.Credits),A+651,Y+33,25,Sea);
    Box(A+871,Y+23,147,43,TEXT("Tab    返回"),EKeys::Tab);
    Label(TEXT("品类                                      单价                件数             合计"),A+36,Y+99,16,Smoke);
    for(int I=0;I<Fog::Slots;++I)
    {
        const float T=Y+135+I*47;
        const auto& Item=Fog::Goods(I);
        const auto Tint=L.Stock[I]?White:Smoke;
        Box(A+28,T,577,43,TEXT(""),EKeys::F9,I==PC->Choice);Buttons.Last().Index=I;
        Label(Item.Short,A+44,T+12,17,I>=6?Warm:Sea);Label(Item.Title,A+96,T+10,19,Tint);
        Label(Format(Item.Value),A+264,T+12,17,Tint);
        Label(Format(L.Stock[I]),A+379,T+12,17,Tint);
        Label(Credit(Item.Value*L.Stock[I]),A+470,T+12,17,Tint);
    }
    Box(A+28,Y+543,266,48,TEXT("Enter    出售选中物品 1 件"),EKeys::Enter,true);
    Box(A+301,Y+543,304,48,TEXT("Y    全部出售   ")+Credit(L.Value()),EKeys::Y);
    const float B=A+649;
    Label(TEXT("携行改装"),B,Y+99,22,White);
    Label(FString::Printf(TEXT("背包   Lv.%d      %d 格   /   %d kg"),L.Tier,L.Tier*3+20,L.Tier*2+17),B,Y+153,20,Sea);
    Label(TEXT("每次扩容增加 3 格与 2 kg 上限。"),B,Y+190,16,Smoke);
    Box(B,Y+230,363,44,L.Tier<3?TEXT("U    扩容   ")+Credit(1600+1100*L.Tier):TEXT("已完成全部扩容"),EKeys::U);
    Label(TEXT("保险仓"),B,Y+313,22,White);
    Label(TEXT("行动中保护 1 件物资，失败也能带回。"),B,Y+357,16,Smoke);
    Box(B,Y+401,363,44,L.Locker?TEXT("保险仓已解锁"):TEXT("I    解锁保险仓    2,500 CR"),EKeys::I,L.Locker!=0);
    Label(FString::Printf(TEXT("已回收档案   %d / 3"),FMath::Min(L.Archive,3)),B,Y+495,20,White);
    Label(TEXT("最佳单局收益    ")+Credit(L.Best),B,Y+539,18,Smoke);
    if(!V->Report.IsEmpty())Label(V->Report,A+33,Y+611,17,Warm);

}

void ARidgeHUD::FogMap(ARidgeController* PC,AFogRun* Run,float X,float Y,float W,float H,bool Full)
{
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
    const auto Wash=FLinearColor(.057f,.103f,.112f,.75f);
    for(int I=-5;I<6;++I)Ink(C.X+I*1000*K,Y+3,C.X+I*1000*K,Y+H-3,Wash);
    for(int I=-3;I<4;++I)Ink(X+3,C.Y+I*1000*K,X+W-3,C.Y+I*1000*K,Wash);
    for(const auto& Block:Run->Path.Blocks)
    {
        const auto Q=C+(Block.Centre-Block.Half)*K;
        const auto Size=Block.Half*(2*K);
        if(Size.X<2&&Size.Y<2&&!Full)continue;
        Panel(Q.X,Q.Y,FMath::Max(1.,Size.X),FMath::Max(1.,Size.Y),Block.bVault?FLinearColor(.284f,.203f,.116f):Low);
    }
    for(int I=0;I<S.Caches.Num();++I)
    {
        const auto& Boxed=S.Caches[I];
        if(Boxed.Contents.IsEmpty())continue;
        const auto T=At(Boxed.Position);
        const float D=Full?6.f:2.5f;
        Panel(T.X-D*.5f,T.Y-D*.5f,D,D,Boxed.bSearched?Sea:Boxed.Serial==S.NextFocus?Violet:Warm);
    }
    if(Full)
    {
        Route(S.Trail,Orange,false);
        Label(TEXT("N    ↑"),X+19,Y+14,15,White);
    }
    if(!S.bEnded)Route(Run->Hint,Sea,true);
    const int32 Target=Run->Objective();
    static const TCHAR* Icons[]={TEXT("R"),TEXT("A"),TEXT("B"),TEXT("E"),TEXT(""),TEXT("01"),TEXT("02"),TEXT("03"),TEXT("04"),TEXT("05")};
    for(int32 I=Fog::Relay;I<=Fog::Air;++I)
    {
        if(I==39)continue;
        const auto P=At(Run->Spot(I));
        auto Color=I<Fog::West?GlacierTint:Run->Open(I,Me)?Sea:Smoke;
        if(I==Target)Color=Warm;
        const float Size=Full?26.f:7.f;
        Panel(P.X-Size*.5f,P.Y-Size*.5f,Size,Size,Color);
        if(Full)Label(Icons[I-Fog::Relay],P.X,P.Y-9,16,Dark,true);
    }
    if(!S.bEnded)
    {
        auto T=At(Run->Spot(Target));const float Radius=Full?21.f:7.f;
        for(int I=0;I<20;++I)
        {
            const float A=PI*I*.1f,B=PI*(I+1)*.1f;
            Ink(T.X+FMath::Cos(A)*Radius,T.Y+FMath::Sin(A)*Radius,T.X+FMath::Cos(B)*Radius,T.Y+FMath::Sin(B)*Radius,Warm,Full?2.f:1.2f);
        }
    }
    const auto Pos=At(Here);
    const double Theta=FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
    const FVector2D D(FMath::Cos(Theta),FMath::Sin(Theta)),Side(-D.Y,D.X);
    for(int I=0;I<(Full?12:8);++I)
    {
        const double Half=(I+1)*.52;
        const auto A=Pos+D*((Full?9:6)-I)+Side*Half,B=A-Side*(Half*2);
        Ink(A.X,A.Y,B.X,B.Y,White,1.8f);
    }
}
void ARidgeHUD::FogField(ARidgeController* PC,AFogRun* Run)
{
    auto& S=Run->R();
    auto& Me=Run->Player();
    const auto* Ch=Me.Body.Get();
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
        FLinearColor C=T.Source==0?Sea:T.Source==S.Visitor?Violet:Warm;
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
        if(FVector::DistSquared(Here,Loc)>2650*2650)continue;
        const FVector TopPoint=Loc+FVector(0,0,Rival.Body->CameraZ*.55f+45);
        const auto Head=Project(TopPoint);
        if(Head.Z<=0||!CanSee(Loc,Rival.Body.Get()))continue;
        const float X=Head.X/Scale,Y=Head.Y/Scale;
        if(X<60||X>Width-60||Y<93||Y>Height-66)continue;
        const bool Rare=S.Visitor==Rival.Id;
        const float Span=Rare?125:86;
        Panel(X-Span*.5f,Y-27,Span,25,Shade);
        Label(S.NameOf(Rival.Id),X,Y-23,15,Rare?Violet:White,true);
        Panel(X-Span*.5f,Y-2,Span,3,Low);Panel(X-Span*.5f,Y-2,Span*Rival.Link*.01f,3,Rare?Violet:Orange);
    }
    const int32 Focus=Run->Objective();
    const bool Scanning=S.Elapsed-S.LastPing<8.f;
    for(const auto& C:S.Caches)
    {
        if(C.Contents.IsEmpty())continue;
        const float Distance=FVector::Dist2D(Here,C.Position);
        const bool Ping=Scanning&&Distance<2170;
        if(!Ping&&Distance>1180&&C.Serial!=Focus)continue;
        const FVector Above=C.Position+FVector(0,0,C.bSearched?145:107);
        const auto P=Project(Above);
        if(P.Z<=0||(!Ping&&C.Serial!=Focus&&!CanSee(Above,nullptr)))continue;
        const float X=P.X/Scale,Y=P.Y/Scale;
        if(X<35||X>Width-35||Y<95||Y>Height-154)continue;
        const auto Tint=C.bSearched?Sea:C.Serial==S.NextFocus?Violet:Warm;
        const float W=Distance<560?7:5;
        Panel(X-W-1,Y-W-1,2*W+2,2*W+2,Carbon);
        Panel(X-W,Y-W,2*W,2*W,Tint);
        if(Distance<650||Ping)
        {
            const FString Msg=FString::Printf(TEXT("%.0f m"),Distance*.01f);
            Panel(X-26,Y-33,52,21,Shade);Label(Msg,X,Y-30,14,White,true);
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
        const FString Txt=(Inside?FString():A>0?FString(TEXT(">   ")):FString(TEXT("<   ")))+Fog::Site(Focus)+FString::Printf(TEXT("    %.0f m"),D);
        Panel(X-110,Y,220,29,Shade);
        Label(Txt,X,Y+6,16,Sea,true);
        if(Inside){Ink(X-5,Y+32,X,Y+38,Sea,2);Ink(X,Y+38,X+5,Y+32,Sea,2);}
    }
    const float Ring=(Ch->bClose?5:8)+Kick*7+(Ch->GetCharacterMovement()->IsFalling()?10:0);
    if(S.Elapsed-S.LastTag<.16f)
    {
        for(float A:{-1.f,1.f})for(float B:{-1.f,1.f})Ink(CX+A*6,CY+B*6,CX+A*14,CY+B*14,Orange,2);
    }
    else
    {
        for(float F:{1.f,-1.f}){Ink(CX+F*Ring,CY,CX+F*(Ring+5),CY,White,1.5f);Ink(CX,CY+F*Ring,CX,CY+F*(Ring+5),White,1.5f);}
    }
    Panel(CX-1,CY-1,2,2,White);
    Panel(25,24,299,99,Shade);Panel(25,24,4,99,Orange);
    Label(S.bPractice?TEXT("北岭  /  练习"):TEXT("北岭  /  ")+Fog::Grade(S.Level),44,37,19,White);
    Label(Fog::Time(Run->TimeLeft()),219,34,24,Run->TimeLeft()<60?Alert:Sea);
    Label(Track(S.Focus)+FString::Printf(TEXT("    %.0f m"),D),44,69,17,Warm);
    Label(FString::Printf(TEXT("在场 %d      撤离 %d      淘汰 %d"),S.Active(),S.Escaped,Me.Tags),44,97,14,Smoke);
    if(S.Decoder>=0&&S.EchoBy<0)
    {
        Panel(25,132,299,39,Shade);
        Label(S.Decode>=12?TEXT("回声舱已解锁"):FString::Printf(TEXT("回声解码     %02.1f / 12 s"),S.Decode),43,139,16,Violet);
        Panel(25,168,299*S.Decode/12,3,Violet);
    }
    FogMap(PC,Run,Width-274,25,246,177,false);
    Box(Width-274,202,246,35,TEXT("M     查看地图与委托"),EKeys::M);
    const float B=Height-118;
    Panel(25,B,315,94,Shade);
    Label(FString::Printf(TEXT("连接  %03d      护盾  %02d"),FMath::CeilToInt(Me.Link),FMath::CeilToInt(Me.Shield)),43,B+11,18,White);
    Label(FString::Printf(TEXT("H    × %d"),Bag->Pieces(ERidgeItem::Patch)),260,B+13,16,Smoke);
    Panel(44,B+40,275,6,Low);Panel(44,B+40,Me.Link*2.75f,6,Me.Link<=40?Orange:Sea);
    if(Me.Shield>0)Panel(44,B+33,Me.Shield*2.75f,3,GlacierTint);
    Panel(44,B+53,275,3,Low);Panel(44,B+53,Ch->Vitals->Status.Stamina*2.75f,3,Paper);
    Label(FString::Printf(TEXT("体力  %d     /    %.1f kg     /     %d 格可用"),FMath::CeilToInt(Ch->Vitals->Status.Stamina),Bag->Kg(),Bag->Capacity-Bag->Occupied()),43,B+65,15,Smoke);
    Panel(Width-313,B,285,94,Shade);
    Label(FString::Printf(TEXT("%02d"),Me.Charge),Width-296,B+9,41,Me.Charge>3?White:Orange);
    Label(TEXT("/ 12     R   补充"),Width-228,B+21,16,Smoke);
    Label(Me.ToolReady<=S.Elapsed?TEXT("Y  扫描"):Fog::Time(Me.ToolReady-S.Elapsed),Width-97,B+21,16,Sea);
    Box(Width-301,B+55,172,30,TEXT("Tab   ")+Credit(Me.Value()),EKeys::Tab);
    Box(Width-124,B+55,85,30,TEXT("P   暂停"),EKeys::P);
    const FString Prompt=Run->Prompt();
    if(Me.Exit>=0)
    {
        const float Need=Run->GateTime(Me.Exit);
        Panel(CX-211,B+1,422,64,Carbon);
        Label(Fog::Site(Me.Exit)+FString::Printf(TEXT("    撤离中   %.1f s"),FMath::Max(.0f,Need-Me.Waiting)),CX,B+13,23,Sea,true);
        Panel(CX-211,B+59,422*Me.Waiting/Need,6,Sea);
    }
    else if(!Prompt.IsEmpty())
    {
        Box(CX-225,B+27,450,48,Prompt,EKeys::F,true);
        if(Me.Activity!=EFogActivity::None)Panel(CX-225,B+73,450*(1-Me.ActivityLeft/Me.ActivityTime),4,Orange);
    }
    else if(!PC->bCaptured)Box(CX-209,B+31,418,40,TEXT("L    控制视角    /    F1    操作说明"),EKeys::L);
}

void ARidgeHUD::FogInventory(ARidgeController* PC,AFogRun* Run)
{
    auto& Who=Run->Player();
    auto* Ch=Who.Body.Get();
    auto* Bag=Ch->Pack();
    const float X=(Width-1098)*.5f,Y=(Height-653)*.5f;
    Panel(0,0,Width,Height,Clear);Panel(X,Y,1098,653,Carbon);
    Panel(X,Y,1098,4,Sea);
    Label(TEXT("行动背包"),X+34,Y+26,32,White);
    Label(FString::Printf(TEXT("  %d / %d 格     ·     %.1f / %.0f kg"),Bag->Occupied(),Bag->Capacity,Bag->Kg(),Bag->MaxKg),X+223,Y+36,19,Smoke);
    Box(X+916,Y+23,150,43,TEXT("Tab    关闭"),EKeys::Tab);
    const float A=X+33,B=X+673;
    Label(TEXT("物资名称"),A,Y+101,17,Smoke);
    Label(TEXT("件数          占格          估值"),A+272,Y+101,17,Smoke);
    for(int I=0;I<Fog::Slots;++I)
    {
        const int Quantity=Who.Count(I);
        const auto& Item=Fog::Goods(I);
        const float TopEdge=Y+132+I*44;
        const auto Tone=Quantity?White:Smoke;
        Box(A,TopEdge,576,40,TEXT(""),EKeys::F9,PC->Choice==I);
        Buttons.Last().Index=I;
        Label(Item.Short,A+12,TopEdge+10,17,I>=6?Warm:Sea);
        Label(Item.Title,A+66,TopEdge+10,18,Tone);
        if(Who.Protected==I)Label(TEXT("保"),A+206,TopEdge+10,17,Warm);
        Label(FString::FromInt(Quantity),A+282,TopEdge+10,17,Tone);
        Label(FString::FromInt(Item.Cells*Quantity),A+366,TopEdge+10,17,Tone);
        Label(Credit(Quantity*Item.Value),A+438,TopEdge+10,17,Tone);
    }
    for(int I=0;I<Bag->Capacity;++I)Panel(A+I*19,Y+506,16,7,
        I<Bag->Occupied()-Bag->CargoCells?GlacierTint:I<Bag->Occupied()?Sea:Low);
    Box(A,Y+543,276,46,Who.Protected==PC->Choice?TEXT("Enter    取消保护"):TEXT("Enter    保护一件"),EKeys::Enter,true);
    Box(A+285,Y+543,291,46,TEXT("Del    放下一件"),EKeys::Delete);
    Label(TEXT("方向键选择    /    保护物品可在行动失败时带回"),A,Y+605,15,Smoke);
    Ink(B-33,Y+94,B-33,Y+612,Low);
    Label(TEXT("SILVER H    /    状态"),B,Y+101,18,Sea);
    Label(Credit(Who.Value()),B,Y+144,37,White);
    Label(TEXT("本次已收取的物资价值"),B,Y+196,16,Smoke);
    const float Numbers[]={Who.Link,Who.Shield,Ch->Vitals->Status.Stamina,Ch->Vitals->Status.Hydration};
    const TCHAR* Names[]={TEXT("连接"),TEXT("护盾"),TEXT("体力"),TEXT("水分")};
    for(int I=0;I<4;++I)
    {
        const float T=Y+255+I*41;
        Label(Names[I],B,T,17,White);
        Panel(B+72,T+8,232,6,Low);Panel(B+72,T+8,Numbers[I]*2.32f,6,I==1?GlacierTint:Sea);
        Label(FString::FromInt(FMath::RoundToInt(Numbers[I])),B+330,T,16,Smoke);
    }
    Box(B,Y+448,174,44,FString::Printf(TEXT("H   修复贴  ×%d"),Bag->Pieces(ERidgeItem::Patch)),EKeys::H);
    Box(B+186,Y+448,178,44,FString::Printf(TEXT("T   水袋  ×%d"),Bag->Pieces(ERidgeItem::Canteen)),EKeys::T);
    Label(Who.bEcho?TEXT("回声匣    已携带"):TEXT("回声匣    未携带"),B,Y+534,18,Who.bEcho?Violet:Smoke);
    Label(Who.Order==2?TEXT("南线联运    已完成"):Who.Order==1?TEXT("南线联运    等待回执 B"):TEXT("南线联运    未登记"),B,Y+573,18,Who.Order?Sea:Smoke);
}
void ARidgeHUD::FogMenu(ARidgeController* PC,AFogRun* Run)
{
    const auto& S=Run->R();
    const auto& Who=Run->Player();
    Panel(0,0,Width,Height,Clear);
    if(PC->Page==EFogPage::Resolve)
    {
        const float X=(Width-1122)*.5f,Y=(Height-603)*.5f;
        const bool Win=Who.Outcome==EFogOutcome::Evacuated;
        auto Accent=Win?Sea:Orange;
        Panel(X,Y,1122,603,Carbon);
        Panel(X,Y,1122,4,Accent);
        Label(TEXT("FOGLINE    /    北岭转运站    09"),X+33,Y+29,17,Smoke);
        Label(Win?TEXT("成功撤离"):Who.Outcome==EFogOutcome::Expired?TEXT("行动超时"):Who.Outcome==EFogOutcome::Abandoned?TEXT("放弃行动"):TEXT("连接中断"),X+32,Y+70,40,Accent);
        Label(Win?Fog::Site(S.ExitUsed):TEXT("本局结束"),X+33,Y+138,20,White);
        Label(FString::Printf(TEXT("用时  %s      距离  %.0f m      淘汰  %d"),*Fog::Time(S.Elapsed),S.Trip,Who.Tags),X+34,Y+185,18,Smoke);
        Ink(X+33,Y+228,X+472,Y+228,Low);
        Label(TEXT("本局物资"),X+34,Y+252,19,Smoke);Label(Credit(Who.Value()),X+241,Y+252,22,White);
        Label(TEXT("入库物资"),X+34,Y+293,19,Smoke);
        Label(FString::Printf(TEXT("%d 件"),S.bPractice?0:Win?Who.Cargo.Num():Who.Protected>=0?1:0),X+241,Y+293,22,White);
        Label(TEXT("行动奖励"),X+34,Y+334,19,Smoke);Label(Credit(S.Bonus),X+241,Y+334,22,Warm);
        Label(TEXT("仓库余额"),X+34,Y+375,19,Smoke);Label(Credit(PC->Voyage()->Ledger.Credits),X+241,Y+375,22,Sea);
        Label(!S.bSaved?PC->Voyage()->Report:S.bPractice?TEXT("练习局，仓库与余额保持不变。"):TEXT("已保存结算结果。"),X+34,Y+440,17,Smoke);
        ActionButton(X+34,Y+510,274,52,S.bSaved?TEXT("Enter    返回基地"):TEXT("Enter    重试保存"),EKeys::Enter);
        if(S.bSaved)Box(X+321,Y+510,154,52,TEXT("F6   训练场"),EKeys::F6);
        FogMap(PC,Run,X+524,Y+44,558,401,true);
        Label(TEXT("最后动态"),X+524,Y+461,15,Smoke);
        for(int I=0;I<FMath::Min(S.Events.Num(),3);++I)Label(S.Events[I],X+524,Y+489+I*26,16,I==0?Accent:White);
        return;
    }
    const float X=(Width-620)*.5f,Y=(Height-568)*.5f;
    Panel(X,Y,620,568,Carbon);Panel(X,Y,620,4,Orange);
    if(PC->Page==EFogPage::Confirm)
    {
        Label(TEXT("放弃这次行动？"),X+43,Y+74,32,Orange);
        Label(S.bPractice?TEXT("练习进度会结束。"):TEXT("本局会按失败结算，只保留保险仓的物资。"),X+43,Y+170,19,White);
        Label(TEXT("也可返回菜单，按 F6 暂存并回训练场。"),X+43,Y+218,17,Smoke);
        Box(X+43,Y+371,530,52,TEXT("Esc    返回暂停菜单"),EKeys::Escape,true);
        Box(X+43,Y+449,530,52,TEXT("Enter    确认放弃"),EKeys::Enter);
    }
    else if(PC->Page==EFogPage::Instructions)
    {
        Label(TEXT("行动指南"),X+36,Y+27,29,White);
        const TCHAR* Keys[]={TEXT("WASD  /  Caps"),TEXT("Shift  /  Z  /  空格"),TEXT("Q  E  /  Alt + A  D"),TEXT("按住中键  /  Alt + H"),TEXT("L  /  N  /  方向键"),TEXT("左键 或 J  /  右键 或 K"),TEXT("R  /  H  /  T"),TEXT("F  /  Y"),TEXT("Tab  /  M  /  P"),TEXT("F6")};
        const TCHAR* Tasks[]={TEXT("移动、冲刺，也可双击 W"),TEXT("蹲伏或滑行、趴下、跳跃或长按翻越"),TEXT("探身、跨步，趴下时探身加空格侧闪"),TEXT("自由观察、交换持用手"),TEXT("锁定或释放视角、切换镜头、转向"),TEXT("发射信号、聚焦"),TEXT("补充电量、恢复连接、喝水"),TEXT("搜索后再按一次收取、扫描物资"),TEXT("背包、路线地图、暂停"),TEXT("暂存并返回训练场，本次运行内有效")};
        for(int I=0;I<10;++I)
        {
            Label(Keys[I],X+37,Y+96+I*38,17,Sea);Label(Tasks[I],X+273,Y+96+I*38,17,White);
        }
        Box(X+36,Y+493,548,46,TEXT("Enter    返回行动"),EKeys::Enter,true);
    }
    else
    {
        Label(TEXT("行动暂停"),X+38,Y+34,31,White);
        Label(TEXT("剩余   ")+Fog::Time(Run->TimeLeft()),X+436,Y+45,17,Smoke);
        ActionButton(X+38,Y+106,544,56,TEXT("Enter    继续行动"),EKeys::Enter);
        Box(X+38,Y+178,544,47,TEXT("F6    暂存本局并回训练场"),EKeys::F6,true);
        Box(X+38,Y+240,544,47,TEXT("F1    操作指南"),EKeys::F1);
        Label(FString::Printf(TEXT("视角灵敏度     %.1f"),PC->Sensitivity),X+47,Y+329,19,White);
        Label(FString::Printf(TEXT("音量             %.0f %%"),PC->Volume*100),X+47,Y+391,19,White);
        Box(X+394,Y+318,83,44,TEXT("-"),EKeys::Left);Box(X+495,Y+318,83,44,TEXT("+"),EKeys::Right);
        Box(X+394,Y+378,83,44,TEXT("-"),EKeys::Down);Box(X+495,Y+378,83,44,TEXT("+"),EKeys::Up);
        Box(X+38,Y+479,544,48,TEXT("Home    放弃行动…"),EKeys::Home);
    }
}
