#include "RidgeController.h"
#include "FogAmounts.h"
#include "FogDistrict.h"
#include "FogKeyHints.h"
#include "FogChartMarks.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogGoal.h"
#include "FogPoint.h"
#include "Components/StaticMeshComponent.h"
#include "FogInjuryView.h"
#include "FogWatch.h"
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
    if(IndexItem>=0&&!Run){DrawIndex(PC);return true;}
    if(PC->Page==EFogPage::Service&&!Run){ServiceDesk(PC,nullptr);return true;}
    if(!Run&&!PC->InFog()&&PC->Page!=EFogPage::Field)
    {
        Depot(PC);
        if(PC->AtFittingDesk())RenderItemMenu(PC);
        return true;
    }
    if(!Run)return false;
    if(!Run->bReady)
    {
        if(Run->bMapFault)
        {
            const auto* Voyage=PC->Voyage();
            const bool Pending=Voyage&&Voyage->CrossingReady();
            Panel(0,0,Width,Height,Carbon);
            Label(Pending?TEXT("跨区交接未完成"):TEXT("场景未能载入"),Width*.5f,Height*.5f-36,25,Ivory,true);
            Label(Pending?TEXT("物资仍在途中，回基地核对"):TEXT("回基地重试，仍无法进入请检查游戏文件"),Width*.5f,Height*.5f+3,18,Paper,true);
            ActionButton(Width*.5f-148,Height*.5f+39,296,50,TEXT("F6   返回行动基地"),EKeys::F6);
        }
        else Label(FString(Fog::FieldName(Run->R().MapId))+TEXT("    /    连接中"),Width*.5f,Height*.5f,22,Ivory,true);
        return true;
    }
    // Tint the scene first. Care controls, vital signs and timers must remain legible.
    const bool Playing=PC->LiveExpedition()&&!Run->R().Runners.IsEmpty()&&!Run->R().bEnded;
    const bool Reading=PC->Page!=EFogPage::Field||PC->RemedyOpen()||IndexItem>=0;
    if(Playing)FFogInjuryView::Local(Run).Draw(*this,*Canvas,Reading);
    if(IndexItem>=0)DrawIndex(PC);
    else switch(PC->Page)
    {
        case EFogPage::Field:
            if(PC->RemedyOpen()){FieldVitals(PC,Run);DrawRemedies(PC,Run);}
            else FogField(PC,Run);
            break;
        case EFogPage::Service:ServiceDesk(PC,Run);break;
        case EFogPage::Transfer:FogInventory(PC,Run);break;
        case EFogPage::Inventory:
        case EFogPage::Health:FieldKit(PC,Run);break;
        case EFogPage::Loadout:Outfit(PC);break;
        case EFogPage::FieldOrders:FieldOrders(PC,Run);break;
        case EFogPage::District:DistrictMap(PC,Run);break;
        default:FogMenu(PC,Run);break;
    }
    if(PC->Page==EFogPage::Inventory||PC->Page==EFogPage::Transfer)RenderItemMenu(PC);
    if(Playing)
    {
        if(Reading)
        {
            const auto& Rider=Run->Player();
            const int Exit=Rider.Exit;
            FString Status=Run->BoardingInterruption();
            const bool Moving=Exit>=0&&Run->GateReady(Exit,Rider);
            if(Moving)
            {
                const double Remaining=FogAmount::Tenths(Run->GateTime(Exit)-Rider.Waiting);
                Status=Run->PlaceName(Exit)+FString::Printf(TEXT("   撤离 %.1f 秒   ·   %s 取消"),Remaining,*PC->KeyName(EKeys::F));
            }
            else if(Status.IsEmpty())
            {
                const int At=Exit>=0?Exit:Run->Near(Rider);
                if(At>=Fog::West&&At<=Fog::Air)
                    Status=Run->PlaceName(At)+(Run->GateReady(At,Rider)?FString(TEXT("   ·   尚未登乘")):
                        TEXT("   ·   ")+Run->GateNote(At,Rider));
            }
            if(!Status.IsEmpty())
            {
                const float Span=FMath::Min(488.f,Width-32.f),X=(Width-Span)*.5f;
                Panel(X,Height-28,Span,28,Carbon);
                Type(Status,X+9,Height-15,Span-18,16,Moving?Moss:Warm,Heavy,.5f);
                if(Moving)Meter(X,Height-3,Span,3,Rider.Waiting/Run->GateTime(Exit),Moss);
            }
        }
        const float Exposure=Run->Player().Condition.Sim.S.Dazzle;
        // One smooth wash that clears with the actual clinical timer. Do not strobe.
        if(Exposure>.001f)Panel(0,0,Width,Height,FLinearColor(.78f,.80f,.77f,FMath::SmoothStep(0.f,1.25f,Exposure)));
    }
    return true;
}
void ARidgeHUD::FogField(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    auto& S=Run->R();
    auto& Me=Run->Player();
    auto* Ch=Me.Body.Get();
    const auto* Bag=Ch->Pack();
    const auto Here=Ch->FootPoint();
    const FVector Location=Here+FFogCircuit::Origin(S.EntryMap());
    const int FieldNow=Run->Circuit.Ready?FFogCircuit::Region(Location):S.MapId;
    const bool Touring=FieldNow!=S.MapId&&!S.BetweenWards(Here);
    const float CX=Width*.5f,CY=Height*.5f;
    if(Run->Sighting())
    {
        FieldVitals(PC,Run);
        const bool Safe=Ch->bRangeSafe;
        // The three fixed target lanes are independent of the player's sight setting.
        const auto Drop=Run->Near(Me);
        const FString Take=Drop>=Fog::FirstDrop&&PC->Page==EFogPage::Field?FogKeys::Prompt(PC,Run->PickupPrompt(Drop)):FString();
        // PickupPrompt compares against the previous frame while the head leans.
        // Clear only after it has had the chance to confirm this exact drop.
        if(Take.IsEmpty()||Run->PreviewSite!=Drop||Run->PreviewFrame!=GFrameCounter)Run->PreviewSite=INDEX_NONE;
        const int32 Supply=Run->SightingSupply();
        const FString Refill=!Take.IsEmpty()?Take:Drop>=Fog::FirstDrop?PC->KeyName(EKeys::F)+TEXT("  查看地面物品"):
            Supply==INDEX_NONE?FString():PC->KeyName(EKeys::F)+FString::Printf(TEXT("  补 %d 发到快取"),FogStore::Rounds(Supply));
        const FString PrimaryKey=Me.bEquipped?PC->KeyName(EKeys::Three)+TEXT("  主武器    "):FString();
        const FString Switch=PrimaryKey+PC->KeyName(EKeys::Zero)+TEXT("  切刀");
        Panel(27,19,476,104,Opacity(Carbon,.80f));
        Panel(27,19,3,104,Safe?Warm:Moss);
        Type(Safe?TEXT("非射区 · 转向钢靶"):TEXT("击中钢靶    10 / 25 / 50 米"),44,41,245,19,Safe?Warm:Ivory,Heavy);
        Type(FString::Printf(TEXT("命中 %d    /    射击 %d 发"),S.Hits,S.Sent),289,41,196,18,Moss,Heavy,1);
        Type(FString::Printf(TEXT("归零 %d 米    Page Up / Page Down 调整"),Run->LaneZero),44,72,301,15,Paper);
        Type(PC->KeyName(EKeys::Escape)+TEXT("  回舱再进清零"),349,72,136,15,Paper,Heavy,1);
        Type(Refill,44,101,251,16,Brass,Heavy);
        Type(Switch,300,101,185,15,Paper,Body,1);
        return;
    }
    const auto View=Ch->FieldEye();
    const bool Shoulder=Ch->ActionDistance>1.f;
    const bool FocusedView=Me.bEquipped&&Ch->bClose&&!Ch->bSingleAim;
    const float Edge=29.f,CentreBottom=Height-122.f;
    const bool Debug=PC->DebugField();
    const int32 Focus=S.bRouteMuted?INDEX_NONE:Run->Objective();
    const bool Scope=Me.Module==Fog::Scope;
    const bool Scanning=!Fog::Quiet(S)&&S.LastPing>=0&&S.Elapsed-S.LastPing<(Scope?14.f:8.f);
    const auto CanSee=[&](const FVector& Point,const AActor* Subject)
    {
        FHitResult O;
        return !GetWorld()->LineTraceSingleByChannel(O,View,Point,ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FogHud),false,Ch))
            ||O.GetActor()==Subject;
    };
    // World-anchored pavement marks distinguish the two East Street through lanes
    // from the centre return lane. Only draw on visible ground near the fork.
    if(!FocusedView&&!Ch->bClose&&!S.City()&&PC->Page==EFogPage::Field&&Me.Exit<0)
    {
        const FVector Fork=Run->Spot(Fog::East);
        if(S.MapId==0&&FVector::DistSquared2D(Here,Fork)<1800.*1800.&&FMath::Abs(Here.Z-Fork.Z)<130.)
        {
            for(int Lane:{-1,0,1})
            {
                const FVector Base=Fork+FVector(Lane?0.:-290.,Lane*920,4);
                const double Sign=Lane&&Here.X>Base.X?-1.:1.;
                const bool Return=Lane==0;
                const auto Color=Return?Warm:Moss;
                for(int I=0;I<3;++I)
                {
                    const FVector Tip=Base+FVector((I-1)*65.*Sign,0,0);
                    const auto P=Project(Tip);
                    if(P.Z<=0||P.X<75*Scale||P.X>(Width-75)*Scale||
                        P.Y<140*Scale||P.Y>(Height-128)*Scale||!CanSee(Tip,Run))continue;
                    for(double Side:{-1.,1.})
                    {
                        const auto Tail=Tip+FVector(-33.*Sign,Side*42.,0);
                        const auto Q=Project(Tail);
                        if(Q.Z<=0||!CanSee(Tail,Run))continue;
                if(FFogFieldFeed::NearSight((P.X+Q.X)*.5f/Scale,(P.Y+Q.Y)*.5f/Scale,Width,Height,
                    FMath::Abs(P.X-Q.X)*.5f/Scale+3,FMath::Abs(P.Y-Q.Y)*.5f/Scale+3))continue;
                        Ink(P.X/Scale,P.Y/Scale,Q.X/Scale,Q.Y/Scale,Opacity(Carbon,.75f),6);
                        Ink(P.X/Scale,P.Y/Scale,Q.X/Scale,Q.Y/Scale,Color,3);
                    }
                }
                const FVector SignAt=Base+FVector(Return?-180.:200.*Sign,0,Return?232.:96.);
                const auto Tag=Project(SignAt);
                const float TX=Tag.X/Scale,TY=Tag.Y/Scale;
                if(Tag.Z<=0||TX<100||TX>Width-100||TY<152||TY>Height-162||
                    FFogFieldFeed::NearSight(TX,TY,Width,Height,65,14)||
                    FVector::Dist2D(Here,SignAt)<210.||!CanSee(SignAt,Run)||
                    (Return&&Here.X>Fork.X))continue;
                const TCHAR* Caption=Return?TEXT("02   登乘返航"):Sign<0?TEXT("返回转运站"):
                    Lane<0?TEXT("E1   东街市场"):TEXT("E2   东街码头");
                Panel(TX-65,TY-14,130,28,Opacity(Carbon,.88f));
                Panel(TX-65,TY-14,3,28,Color);
                Type(Caption,TX-58,TY,116,16,Color,Heavy,.5f);
            }
        }
    }
    // A paired tick is only for a visible crewmate. Ordinary opponents rely
    // on their actual silhouette in the light and never get a HUD marker.
    if(Me.CrewId>=0)for(const auto& Mate:S.Runners)
    {
        FVector Mark;
        if(!Run->CrewMarker(Me,Mate,View,Mark)||(Shoulder&&!PC->ActionSight(Mate.Body.Get(),View)))continue;
        const auto P=Project(Mark);
        if(P.Z<=0||P.X<=0||P.Y<=0||P.X>=Width*Scale||P.Y>=Height*Scale)continue;
        const float X=P.X/Scale,Y=P.Y/Scale;
        for(int Side:{-1,1})
        {
            Ink(X+Side*7,Y-4,X,Y,Carbon,5.f);
            Ink(X+Side*7,Y-4,X,Y,Moss,2.5f);
        }
    }
    if(Debug)
    {
        for(const auto& T:S.Trails)
        {
            if(FocusedView&&T.Source==0)continue;
            if(Shoulder&&T.Source>0&&S.Runners.IsValidIndex(T.Source)&&
                !PC->ActionSight(S.Runners[T.Source].Body.Get(),View))continue;
            auto P=Project(T.From),Q=Project(T.To);
            if(P.Z<=0||Q.Z<=0)continue;
            FLinearColor C=T.Source==0?Moss:T.Source==S.Visitor?RareTint:Warm;
            C.A=FMath::Clamp(T.Fade*11,0.f,.85f);
            if(P.X>0&&P.X<Width*Scale&&P.Y>0&&P.Y<Height*Scale)
                Ink(P.X/Scale,P.Y/Scale,Q.X/Scale,Q.Y/Scale,C,T.bTagged?3.f:1.2f);
        }
        for(const auto& Rival:S.Runners)
        {
            if(!Rival.Id||!Rival.IsActive()||!Rival.Body.IsValid())continue;
            const auto Loc=Rival.Body->GetActorLocation();
            if(FVector::DistSquared(Here,Loc)>(S.bPractice?2650*2650:Ch->bClose?1700*1700:750*750))continue;
            const FVector TopPoint=Loc+FVector(0,0,Rival.Body->CameraZ*.55f+45);
            const auto Head=Project(TopPoint);
            if(Head.Z<=0||!CanSee(Loc,Rival.Body.Get())||!PC->ActionSight(Rival.Body.Get(),View))continue;
            const float X=Head.X/Scale,Y=Head.Y/Scale;
            if(X<60||X>Width-60||Y<93||Y>Height-66)continue;
            const bool Rare=S.Visitor==Rival.Id;
            const float Span=Rare?125:86;
            Panel(X-Span*.5f,Y-27,Span,25,Shade);
            Label(S.NameOf(Rival.Id),X,Y-23,15,Rare?RareTint:Ivory,true);
            if(Rival.RushUntil>S.Elapsed)
            {
                Panel(X-Span*.5f,Y+3,Span,22,Carbon);
                Label(TEXT("急行中"),X,Y+5,14,Steel,true);
            }
            Panel(X-Span*.5f,Y-2,Span,3,Rule);Panel(X-Span*.5f,Y-2,Span*Rival.Link*.01f,3,Rare?RareTint:Brass);
        }
    }
    if(Scanning||Debug)
    {
        for(const auto& C:S.Caches)
        {
            if(FocusedView||(!Debug&&!C.ChartedFor(Me)))continue;
            if(C.Contents.IsEmpty()&&!Run->MailAt(C.Serial)&&!(C.Equipment&Me.MissingGear()))continue;
            const float Distance=FVector::Dist2D(Here,C.Position);
            if(Distance<200&&Run->Near(Me)==C.Serial)continue;
            const bool Ping=Scanning&&Distance<(Scope?3600:2170);
            if(!Debug&&!Ping)continue;
            if(!Ping&&!Run->MailAt(C.Serial)&&Distance>(S.bPractice?1180:520)&&C.Serial!=Focus)continue;
            const FVector Above=C.Position+FVector(0,0,C.bSearched?145:107);
            const auto P=Project(Above);
            if(P.Z<=0||(!Ping&&!CanSee(Above,nullptr)))continue;
            const float X=P.X/Scale,Y=P.Y/Scale;
            if(X<35||X>Width-35||Y<95||Y>Height-154||FFogFieldFeed::NearSight(X,Y,Width,Height,26,34))continue;
            // Keep the action silhouette and central view clear of pickup labels.
            if(Shoulder&&(!CanSee(Above,nullptr)||FMath::Abs(X-CX)<73||((X-CX)*Ch->Pose.Lean<0&&Y>CY*.54f)))continue;
            const auto Tint=Run->MailAt(C.Serial)?Brass:C.bSearched?Moss:C.Serial==S.NextFocus?RareTint:Warm;
            if(Debug&&C.Serial==Focus&&Distance>300)continue;
            const float W=Distance<560?5:3;
            Panel(X-W-1,Y-W-1,2*W+2,2*W+2,Carbon);
            Panel(X-W,Y-W,2*W,2*W,Tint);
            if((Distance<650||Ping)&&!Ch->bClose)
            {
                const FString Msg=FString::Printf(TEXT("%.0f 米"),Distance*.01f);
                Panel(X-26,Y-33,52,21,Shade);Label(Msg,X,Y-30,14,Ivory,true);
            }
        }
    }
    if(Debug)
    {
        const float Kick=FMath::Clamp((Me.NextSignal-S.Elapsed)*5.f,0.f,1.f);
        const float D=Run->NextTurn.IsSet()?FVector::Dist2D(Here,Run->NextTurn.GetValue())*.01f:0.f;
        const float Ring=(Ch->bSingleAim?9:Ch->bClose?5:8)+Kick*(7+Ch->Pose.Single*6)+(Ch->GetCharacterMovement()->IsFalling()?10:0);
        if(S.Elapsed-S.LastTag<.16f)
        {
            for(float A:{-1.f,1.f})for(float B:{-1.f,1.f})Ink(CX+A*6,CY+B*6,CX+A*14,CY+B*14,Brass,2);
        }
        else if(Me.bEquipped&&!FocusedView)
        {
            for(float F:{1.f,-1.f}){Ink(CX+F*Ring,CY,CX+F*(Ring+5),CY,Ivory,1.5f);Ink(CX,CY+F*Ring,CX,CY+F*(Ring+5),Ivory,1.5f);}
        }
        if(!FocusedView)Panel(CX-1,CY-1,2,2,Ivory);
        const float Right=Width-Edge-292;
        const auto Fade=Opacity(Dark,.87f);
        Wash(0,0,Width,138,Fade,Ghost,true);
        Wash(0,Height-165,Width,165,Ghost,Fade,true);
        const float Remaining=Run->TimeLeft();
        const bool Quiet=Fog::Quiet(S);
        // Upper-left: the time limit and the room the player is actually in.
        Panel(Edge,25,3,53,Remaining<60?Alert:Paper);
        Type(Touring?(FieldNow<0?TEXT("连接通道"):Fog::FieldName(FieldNow)):Fog::DistrictAt(Here,S.MapId),Edge+15,38,156,23,Ivory,Heavy);
        Glyph(Icon::Clock,Edge+185,25,21,Ash);
        Type(Fog::Time(Remaining),Edge+214,36,82,26,Remaining<60?Alert:Ivory,Dial,1);
        Type((S.bPractice?FString(TEXT("演练")):Fog::Grade(S.Level))+
            FString::Printf(TEXT("      在场 %d      撤离 %d      淘汰 %d"),S.Active(),S.Escaped,Me.Tags),Edge+15,70,281,15,Paper);
        float Row=96;
        auto Event=[&](EFogGlyph I,const FString& BodyText,FLinearColor Tone)
        {
            Wash(Edge,Row,316,32,Veil,Opacity(Carbon,.49f));
            Glyph(I,Edge+9,Row+7,18,Tone);
            Type(BodyText,Edge+35,Row+16,274,15,Tone);
            Row+=36;
        };
        if(S.MapId==1)
        {
            const bool Wet=Ch->WadeDrag>.004f;
            Event(Icon::Tide,Fog::Basin::State(S.Elapsed)+(Wet?FString::Printf(TEXT("    涉水  -%d%%"),FMath::RoundToInt(100*Ch->WadeDrag)):FString()),Wet?Warm:Steel);
        }
        if(S.Decoder>=0&&S.EchoBy<0)
        {
            Event(Icon::Echo,S.Decode>=12?TEXT("回声舱已解锁"):FString::Printf(TEXT("回声解码     %.1f / 12 秒"),FMath::FloorToInt(S.Decode*10)*.1),Warm);
            Meter(Edge,Row-6,316,2,S.Decode/12.f,Brass);
        }
        if(S.bAnnounced&&S.SupplyWave<3)
        {
            const bool Inbound=S.CalledIn<=S.SupplyWave&&Run->Seats()>0;
            Event(Icon::Air,FString::Printf(TEXT("%s   %s   %s   M+6"),Inbound?TEXT("对手待进场"):TEXT("补给抵达"),
                FogWatch::Current(S).Title,*Fog::Time(S.SupplyAt-S.Elapsed)),Warm);
        }
        if(Quiet||Fog::WeatherChange(S)<10)
            Event(Icon::Cloud,(Quiet?TEXT("静默   扫描与广播暂停    "):TEXT("浓雾将至    "))+Fog::Time(Fog::WeatherChange(S)),Steel);

        if(Me.Worn.Rank[FogStore::Headset]>0&&S.Elapsed-Me.FootstepAt<.82f)
        {
            const auto StepAngle=FMath::FindDeltaAngleDegrees(Ch->AimHeading().Yaw,(Me.HeardFrom-Ch->FootPoint()).Rotation().Yaw);
            const TCHAR* Label=FMath::Abs(StepAngle)>135?TEXT("后方"):FMath::Abs(StepAngle)<45?
                TEXT("前方"):StepAngle<0?TEXT("左侧"):TEXT("右侧");
            const float U=CX+(StepAngle< -45&&StepAngle> -135?-163:StepAngle>45&&StepAngle<135?163:0);
            Panel(U-70,85,140,29,Veil);
            Type(FString(Label)+TEXT("   ·   脚步"),U-62,100,124,16,Paper,Body,.5f);
        }
        const FString GoalTitle=FogGoal::Title(S);
        const bool Parcel=FogGoal::Following(S,7);
        const bool DefaultJob=FogGoal::Contract(S)&&!S.bRouteMuted&&S.MarkNode<0&&S.Focus==0;
        Glyph(Parcel?Icon::Route:Icon::File,Right,24,22,Paper);
        Type(S.City()?Fog::FieldName(S.MapId):!GoalTitle.IsEmpty()?GoalTitle:
            S.bRouteMuted?FString(TEXT("自由行动")):S.MarkNode>=0?Run->PlaceName(S.MarkNode):
            DefaultJob?FString(TEXT("委托 · "))+Fog::ContractInfo(S.Contract,S.Chapter).Name:Track(S.Focus),Right+31,36,260,20,Ivory,Heavy);
        const auto& Call=S.Watch;
        const auto& Desk=FogWatch::Desk(S.MapId);
        const bool Optional=FogWatch::CanMark(S,PC->Voyage()->Ledger);
        Type(!GoalTitle.IsEmpty()?FogGoal::Next(*Run):DefaultJob?Run->OrderBrief():
            !S.City()&&S.MarkNode>=0?FString(TEXT("已标记 · "))+PC->KeyName(EKeys::U)+TEXT(" 切换任务"):
            !S.City()&&S.Focus!=0&&!S.bRouteMuted?FString(TEXT("前往 "))+Run->PlaceName(Run->Objective()):Call.bCopied?FString(TEXT("笔记已收好    /    "))+FogWatch::Note(S.MapId):
            Optional?FString(TEXT("可选    /    "))+Desk.Name:Run->HasLoad(Me)?FString(TEXT("已带回程物资 · 查看撤离口")):FString(TEXT("搜索物资    /    自选路线")),
            Right+1,68,291,16,Paper);
        if(FogWatch::Early(S)&&S.Elapsed-Call.PreviewAt>=FogWatch::PreviewSeconds)
            Event(Icon::Radio,FogWatch::Forecast(S),Warm);
        const bool HoverMap=Over(Right,89,292,39);
        Plate(Right,89,292,39,HoverMap?TabFill:Veil,6);
        KeyTag(Right+8,108,41,PC->KeyName(EKeys::M),HoverMap);
        Type(S.bRouteMuted?FString(TEXT("已取消追踪")):S.MarkNode>=0?FString(TEXT("地图标记")):Track(S.Focus),Right+55,108,153,16,Ivory);
        if(Run->NextTurn.IsSet())Type(FString::Printf(TEXT("%.0f 米"),D),Right+209,108,68,16,Moss,Heavy,1);
        Buttons.Add({{Right,89},{292,39},EKeys::M});
        if(Scanning||S.bPractice)
        {
            Panel(Right+60,137,232,170,Veil);
            FogMap(PC,Run,Right+63,140,226,164,false);
        }
        const float B=Height-122.f;
        Wash(0,B-8,387,130,Opacity(Carbon,.74f),Ghost);
        // Reserve the same baseline for health, cargo and the held tool.
        const auto Health=Me.Link<=40?Alert:Ivory;
        Glyph(Icon::Patch,Edge,B+3,23,Health);
        Type(FString::FromInt(FMath::CeilToInt(Me.Link)),Edge+31,B+14,60,27,Health,Dial);
        const auto& Jacket=Me.Worn.Details[FogStore::Vest];
        if(Me.Worn.Rank[FogStore::Vest]||Me.Worn.Rank[FogStore::Helmet])
        {
            const int Values[]={Me.Worn.Shell(FogStore::Helmet),Jacket.Front.Left(),Jacket.Back.Left()};
            const bool Worn[]={Me.Worn.Rank[FogStore::Helmet]>0,Jacket.Front.Rank>0,Jacket.Back.Rank>0};
            const TCHAR* Labels[]={TEXT("盔"),TEXT("前"),TEXT("后")};
            for(int I=0;I<3;++I)
            {
                Type(Labels[I],Edge+80+43*I,B+6,37,14,Ash,Body,.5f);
                Type(Worn[I]?LexToString(Values[I]):FString(TEXT("—")),Edge+80+43*I,B+22,37,15,!Worn[I]?Ash:Values[I]?Steel:Alert,Heavy,.5f);
            }
        }
        const int Patches=Bag->Pieces(ERidgeItem::Patch);
        if(Patches)
        {
            Glyph(Icon::Patch,Edge+215,B+6,19,Paper);
            Type(FString::Printf(TEXT("× %d"),Patches),Edge+239,B+14,41,16,Paper);
            KeyTag(Edge+277,B+14,39,PC->KeyName(EKeys::Four));
        }
        Meter(Edge,B+36,303,6,Me.Link*.01f,Health,10);
        Meter(Edge,B+48,303,3,Ch->Vitals->Status.Stamina*.01f,Moss);
        Glyph(Icon::Bolt,Edge,B+72,17,Moss);
        Type(FString::FromInt(FMath::CeilToInt(Ch->Vitals->Status.Stamina)),Edge+21,B+81,54,18,Paper,Dial);
        Glyph(Icon::Bag,Edge+93,B+70,20,Paper);
        Type(Me.bHasPack?FString::Printf(TEXT("%.1f kg     余 %d 格"),Bag->Kg(),Bag->Capacity-Bag->Occupied()):
            FString(TEXT("未装备背包")),Edge+124,B+81,204,16,Paper);
        Wash(Right-87,B-46,408,168,Ghost,Opacity(Carbon,.78f));
        {
            const bool Cooling=Me.RushReady>S.Elapsed;
            const bool On=Me.RushUntil>S.Elapsed;
            const bool Tired=Ch->Vitals->Status.Stamina<FFogRunner::RushCost||Ch->Vitals->bExhausted;
            const auto Tint=On?Moss:Cooling||Tired?Ash:Paper;
            Glyph(Icon::Bolt,Right,B-27,18,Tint);
            Type(On?FString::Printf(TEXT("急行   %.1f 秒"),FogAmount::Tenths(Me.RushUntil-S.Elapsed)):Cooling?TEXT("急行  ")+Fog::Time(Me.RushReady-S.Elapsed):
                Tired?FString(TEXT("体力不足")):PC->KeyName(EKeys::X)+TEXT("  急行"),Right+26,B-18,130,15,Tint);
        }
        if(Me.bEquipped)
        {
            Model(FogStore::OutfitModel(FogStore::Primary,Me.Worn.Rank[FogStore::Primary],Me.Worn.RifleStyle(),Me.Worn.ViewStyle()),Right-67,B-13,55,Me.MountedSupply(FogStore::Primary));
            Type(Quiet?FString(TEXT("静默")):Me.ToolReady<=S.Elapsed?PC->KeyName(EKeys::Y)+TEXT("  扫描"):Fog::Time(Me.ToolReady-S.Elapsed),Right+167,B-18,124,15,Paper,Body,1);
            Type(FogStore::Variant(FogStore::Primary,Me.Worn.Rank[0]),Right,B+15,79,19,Ivory,Heavy);
            const bool Seated=Me.bMagazine;
            const auto Count=Seated?FString::Printf(TEXT("%d/%d 发"),Me.Charge,Me.ActiveCapacity):FString(TEXT("未装匣"));
            Type(Count,Right+84,B+14,119,23,Me.Charge>3?Ivory:Warm,Heavy);
            KeyTag(Right+202,B+15,39,PC->KeyName(EKeys::R));Type(TEXT("换弹"),Right+246,B+15,44,15,Paper);
            Meter(Right,B+44,292,5,Seated?Me.Charge/float(Me.ActiveCapacity):0.f,Brass,Me.ActiveCapacity);
            Type(FString::Printf(TEXT("快取 %d 发"),Me.Bullets()),Right+203,B+55,88,13,Paper,Body,1);
            if(Seated)Type(Me.Charge>0?FString(FogStore::Series(Me.LoadedType).Name)+TEXT("弹"):TEXT("空匣"),Right+126,B-18,78,14,Me.Charge>0?Paper:Warm,Body,.5f);
            if(Me.Worn.Rank[FogStore::OtherPrimary])
            {
                KeyTag(Right-84,B+82,40,PC->KeyName(EKeys::Three));
                Type(TEXT("切换"),Right-39,B+82,37,14,Paper);
            }
        }
        else
        {
            Glyph(Icon::Person,Right,B+6,23,Paper);
            Type(TEXT("空手"),Right+34,B+17,75,19,Ivory,Heavy);
            Type(TEXT("未装备主武器"),Right+108,B+17,183,15,Paper,Body,1);
        }
        Box(Right,B+65,187,35,PC->KeyName(EKeys::Tab)+TEXT("    ")+Credit(Me.Value()),EKeys::Tab);
        Box(Right+197,B+65,95,35,PC->KeyName(EKeys::P)+TEXT("   暂停"),EKeys::P);
        DirectionCue(PC,Run);
        LineDisplay(PC,Run);
    }
    else
    {
        FieldVitals(PC,Run);
        if(PC->Page==EFogPage::Field&&S.bManualTrack&&!S.bRouteMuted&&!PC->RemedyOpen()&&!Run->bLabChoice)
            DirectionCue(PC,Run);
    }
    if(!FocusedView&&!Ch->bClose&&Me.Exit<0&&PC->Page==EFogPage::Field)
    {
        // The original school hints have no meaning once the player leaves
        // that district. Keep the sign tied to the physical road instead.
        const auto WorldAt=Here-Run->BayOrigin()+AFogRun::BayAt();
        const bool OnSouth=Run->bLeveeOpen&&WorldAt.X>=5370.&&WorldAt.X<=12800.&&
            FMath::Abs(WorldAt.Y-21100.)<322.;
        FString AreaText;
        if(Touring)AreaText=PC->KeyName(EKeys::M)+TEXT("  ")+(FieldNow<0?TEXT("六区路线"):Fog::FieldName(FieldNow))+
            TEXT("    /    出发区  ")+Fog::FieldName(S.EntryMap());
        else if(Run->bCourtOpen&&Fog::FStreet::BeyondCourt(S.MapId,Here))
        {
            const auto YardHere=Here+Fog::FStreet::CourtDelta(S.MapId);
            AreaText=(YardHere.Y>=3630.&&YardHere.Y<=6670.)?
                (PC->GetControlRotation().Vector().Y>0.?TEXT("后院校道   /   前往校区"):TEXT("后院校道   /   前往主楼")):
                Fog::FStreet::Sector(S.MapId,Here);
        }
        else if(Run->bWharfOpen&&Fog::FStreet::BeyondQuay(S.MapId,Here))
        {
            const auto Yards=Here+Fog::FStreet::QuayDelta(S.MapId);
            if(Yards.Y>=3630.&&Yards.Y<=7170.)AreaText=PC->GetControlRotation().Vector().Y>=0.?
                TEXT("西堤步道   /   前往主楼"):TEXT("西堤步道   /   前往虎口");
            else AreaText=Fog::FStreet::Sector(S.MapId,Here);
        }
        else if(OnSouth)
        {
            const bool Eastbound=PC->GetControlRotation().Vector().X>=0.;
            const int Metres=FMath::CeilToInt((Eastbound?12800.-WorldAt.X:WorldAt.X-5370.)*.01);
            AreaText=FString::Printf(TEXT("南货运线   /   %s  %d 米"),Eastbound?TEXT("远岬站"):TEXT("沉泵湾"),Metres);
        }
        else if(S.MapId==Fog::Campus)
        {
            if(Run->bLeveeOpen&&WorldAt.X<5370.)AreaText=WorldAt.X<-5370.?TEXT("检修堤"):WorldAt.Y<14600.?TEXT("北岭"):TEXT("沉泵湾");
            else AreaText=FString(Fog::FStreet::Sector(S.MapId,Here))+(Here.X>4230?TEXT("   /   M  5 货柜"):TEXT("   /   M  4 救济   6 招领"));
        }
        else if(Run->bLeveeOpen&&WorldAt.X>12800.&&FMath::Abs(WorldAt.Y-21100.)<3680.)
            AreaText=Fog::FStreet::Sector(Fog::Campus,WorldAt-AFogRun::CampusAt());
        if(!AreaText.IsEmpty())
        {
            Plate(31,100,314,34,Veil,5);
            Type(AreaText,42,117,294,16,Paper,Heavy);
        }
    }
    const bool OnLink=S.BetweenWards(Ch->FootPoint());
    if(OnLink&&!FocusedView&&!Ch->bClose&&Me.Exit<0&&PC->Page==EFogPage::Field)
    {
        Plate(31,100,311,34,Veil,5);
        FogMarks::Passage(*this,{49,117},false,true);
        Type(TEXT("西  主楼 1F    /    东  06 门禁台"),71,117,262,16,Moss,Heavy);
    }
    else if(!Touring&&S.MapId==Fog::Lab&&!FocusedView&&!Ch->bClose&&Me.Exit<0&&PC->Page==EFogPage::Field)
    {
        const FString Room=Fog::FStreet::Sector(S.MapId,Ch->FootPoint()-S.StreetBase());
        const TCHAR* GateHold=Run->LabGateBlocker();
        const FString Advice=!S.bLabAdmit?PC->KeyName(EKeys::M)+TEXT("  4   定位门禁台"):
            Me.Count(7)?FString(TEXT("黑匣在包   B 口可用")):PC->KeyName(EKeys::M)+TEXT("  5 档案   6 核心");
        const FString RouteHint=S.bLabAdmit&&GateHold?FString(GateHold):Room+TEXT("   /   ")+Advice;
        Plate(31,100,311,34,Veil,5);
        FogMarks::Passage(*this,{49,117},GateHold!=nullptr,true);
        Type(RouteHint,71,117,262,16,GateHold?Warm:Moss,Heavy);
    }
    if(Run->bLabChoice&&Run->AtLabAccess()&&PC->Page==EFogPage::Field)
    {
        const float X=CX-211,Y=Height*.61f;
        Plate(X,Y,422,118,Opacity(Carbon,.94f),6);
        Panel(X,Y,4,118,Warm);
        Type(TEXT("主楼 B1  实验室入口"),X+20,Y+18,219,18,Paper,Heavy);
        Type(FString::Printf(TEXT("随身货值  %d CR"),Me.Value()),X+241,Y+18,161,16,Warm,Dial,1);
        Type(PC->KeyName(EKeys::One)+TEXT("    标记撤离口"),X+20,Y+50,171,19,Moss,Heavy);
        const TCHAR* Blocker=Run->PassageBlocker();
        Type(PC->KeyName(EKeys::Two)+TEXT("    前往实验室"),X+207,Y+50,195,19,Blocker?Ash:Warm,Heavy);
        Type(TEXT("上楼到 A 或 B 口撤离"),X+20,Y+77,171,15,Paper);
        Type(Blocker?Blocker:TEXT("继续探索，保留物资和伤情"),X+207,Y+77,199,15,Blocker?Warm:Paper);
        const float RaidRemaining=Run->TimeLeft();
        Type(PC->KeyName(EKeys::F)+TEXT("  取消     ·     剩余 ")+Fog::Time(RaidRemaining)+TEXT("，换区不重置"),
            X+20,Y+101,382,14,RaidRemaining<90.f?Warm:Ash);
    }
    if(!Touring&&!OnLink&&S.MapId==Fog::Hall&&!Run->bLabChoice&&!FocusedView&&!Ch->bClose&&Me.Exit<0&&PC->Page==EFogPage::Field)
    {
        const FVector Foot=Ch->FootPoint()-S.StreetBase();
        const bool Stair=Fog::FStreet::WestFlight(Foot),Upper=Fog::FStreet::UpperHall(Foot);
        if(Stair||Upper||Fog::FStreet::InWell(Foot)||Focus==Fog::LabAccess||(FMath::Abs(Foot.Y)<1775&&Foot.X> -375&&Foot.X<5200))
        {
            const bool Low=FogMarks::Below(S.MapId,Foot);
            const bool Arrival=Fog::FStreet::InsideLabDoor(Foot);
            const TCHAR* Blocker=Arrival&&Run->AtLabAccess()?Run->PassageBlocker():nullptr;
            const FString LabelText=Upper?TEXT("2F   向西下楼回值班厅"):
                Stair?TEXT("西梯   1F 值班厅  /  2F 调度室"):
                Arrival?FString(Run->bWalkOpen?TEXT("B1   直行去实验室 · 可原路返回"):TEXT("B1  实验室入口")):
                Low?TEXT("B1   向东去实验室 · 向西回值班厅"):
                FString(Fog::FStreet::Sector(S.MapId,Foot))+(Focus==Fog::LabAccess?TEXT("    /    沿黄线下楼"):TEXT("    /    ")+PC->KeyName(EKeys::M)+TEXT(" 路线"));
            Plate(31,100,311,34,Veil,5);
            FogMarks::Passage(*this,{49,117},Blocker!=nullptr,true);
            Type(LabelText,71,117,262,16,Low?Warm:Paper,Heavy);
        }
    }
    if(PC->bCompass)
    {
        Vignette(CX,8,466,91,Opacity(Carbon,.81f));
        Vignette(CX,14,348,44,Opacity(Carbon,.28f));
        const float Heading=FRotator::ClampAxis(Ch->AimHeading().Yaw+90.f);
        static const TCHAR* Cardinal[]={TEXT("北"),TEXT("东北"),TEXT("东"),TEXT("东南"),TEXT("南"),TEXT("西南"),TEXT("西"),TEXT("西北")};
        for(int I=-9;I<=9;++I)
        {
            const int Index=FMath::RoundToInt(Heading/5.f)+I;
            const float X=CX+(Index*5.f-Heading)*4.85f;
            const int Az=(Index+72)%72;
            const bool Major=Az%9==0;
            const float FadeTick=1.f-.39f*FMath::Square(float(I)/9.f);
            const auto Hue=Az==0?Warm:Ivory;
            Panel(X,37,Major?2:1,Major?9:Az%3?3:6,Opacity(Hue,FadeTick*(Major?.97f:.74f)));
            if(Major)Type(Cardinal[Az/9],X-41,22,82,16,Opacity(Hue,FadeTick),Heavy,.5f);
        }
        Plate(CX-24,51,48,23,Opacity(Carbon,.74f),4);
        Ink(CX-5,51,CX,46,Brass,1.9f);
        Ink(CX+5,51,CX,46,Brass,1.9f);
        Type(FString::Printf(TEXT("%03d"),FMath::RoundToInt(Heading)%360),CX-24,62,48,20,Ivory,EFogFace::Watch,.5f);
    }
    const auto& Call=S.Watch;
    const auto& Desk=FogWatch::Desk(S.MapId);
    if(Call.bCalled&&S.Elapsed-Call.CalledAt<FogWatch::CallSeconds)
    {
        const float P=FocusedView?94.f:124.f;
        const float Start=FocusedView?Width-354:CX-224;
        const float Span=FocusedView?311.f:448.f;
        Plate(Start,P,Span,61,Opacity(Carbon,.94f),6);
        const float LeftOnAir=FMath::Clamp(1.f-float(S.Elapsed-Call.CalledAt)/FogWatch::CallSeconds,0.f,1.f);
        Panel(Start,P+59,(Span-6)*LeftOnAir,2,SeaGlass);
        if(!FocusedView)Glyph(Icon::Radio,Start+17,P+16,26,Brass);
        const float Pad=FocusedView?13.f:61.f;
        Type(FString(Desk.Label)+TEXT("    /    17:40"),Start+Pad,P+16,Span-Pad-104,15,Warm,Heavy);
        Type(Desk.Recording,Start+Pad,P+41,Span-Pad-15,FocusedView?16:19,Ivory,Heavy);
        Type(PC->KeyName(EKeys::U)+TEXT("   任务"),Start+Span-112,P+16,94,14,Paper,Body,1);
    }
    else if(FogWatch::Early(S)&&S.Elapsed-Call.PreviewAt<FogWatch::PreviewSeconds)
    {
        const float Start=FocusedView?Edge:CX-177;
        Plate(Start,124,354,43,Veil);
        Glyph(Icon::Radio,Start+18,135,21,Brass);
        Type(FString(TEXT("个人机   /   "))+FogWatch::Forecast(S),Start+51,146,290,18,Ivory,Heavy);
    }
    else if(!Debug&&!FocusedView&&Me.Exit<0&&S.HeardStation()&&S.Elapsed-S.RadioAt<5.f)
    {
        const float Age=S.Elapsed-S.RadioAt;
        const float Alpha=FMath::SmoothStep(0.f,.16f,Age)*(1.f-FMath::SmoothStep(4.5f,5.f,Age));
        const bool Trackable=S.bRadioMail&&!Me.bMail&&S.Line.LastPing>=0.f&&S.Elapsed-S.Line.LastPing<12.f;
        const float Span=Trackable?411.f:335.f;
        Wash(Edge,92,Span,37,Opacity(Carbon,.88f*Alpha),Opacity(Carbon,.63f*Alpha));
        Glyph(Icon::Radio,Edge+10,101,19,Opacity(Brass,Alpha));
        Type(S.RadioLog,Edge+38,110,287,16,Opacity(Ivory,Alpha));
        if(Trackable)Type(PC->KeyName(EKeys::Eight)+TEXT("  追踪"),Edge+332,110,68,15,Opacity(Warm,Alpha),Heavy,1);
    }
    // Keep live navigation in the compass lane. Short receipts occupy the
    // right margin only. Never cross a held magazine, exit timer or sight.
    if(!Debug&&!Run->bLabChoice&&PC->Page==EFogPage::Field)
    {
        const auto& Feed=Run->FieldFeed;
        const float RailX=Width-436;
        float RailY=19;
        bool HasCard=false;
        if(!PC->RemedyOpen()&&!S.bRouteMuted&&!Ch->bClose&&Me.Exit<0&&!S.City()&&S.MarkNode<0)
        {
            const FString GoalTitle=FogGoal::Title(S);
            const bool Parcel=FogGoal::Following(S,7);
            const bool Intro=GoalTitle.IsEmpty()&&!S.bManualTrack&&S.Elapsed<12.f&&FogGoal::Contract(S);
            HasCard=!GoalTitle.IsEmpty()||Intro;
            if(HasCard)
            {
                const float LeftEdge=RailX+85;
                const auto Tint=Parcel?Warm:SeaGlass;
                Plate(LeftEdge,RailY,322,68,Opacity(Carbon,.81f),5);
                Panel(LeftEdge,RailY,3,68,Tint);
                Glyph(Parcel?Icon::Route:Icon::File,LeftEdge+14,RailY+9,19,Tint);
                Type(Intro?FString(TEXT("委托 · "))+Fog::ContractInfo(S.Contract,S.Chapter).Name:GoalTitle,
                    LeftEdge+42,RailY+19,182,17,Tint,Heavy);
                Type(PC->KeyName(EKeys::U)+TEXT("  任务"),LeftEdge+232,RailY+19,75,15,Paper,Heavy,1);
                Type(Intro?Run->OrderBrief():FogGoal::Next(*Run),LeftEdge+15,RailY+48,293,17,Ivory);
                RailY+=73;
            }
        }
        // Inline progress already gives the next action. Keep unrelated events
        // and inventory receipts below it, never in front of a step or an optic.
        if((!Ch->bClose||Feed.bOrderLoss)&&Feed.ShowingOrder(S.Elapsed)&&(!HasCard||
            !(Feed.Order.EndsWith(FogGoal::Following(S,7)?Run->ParcelBrief():Run->OrderBrief()))))
        {
            Wash(RailX,RailY,407,38,Opacity(Carbon,.91f),Opacity(Carbon,.66f));
            Panel(RailX,RailY,3,38,Brass);
            Glyph(Icon::File,RailX+10,RailY+9,20,Brass);
            Type(Feed.Order,RailX+37,RailY+19,359,16,Ivory,Heavy);
            RailY+=43;
        }
        if(Me.Exit<0&&!PC->RemedyOpen())
        {
            const auto* Row=Feed.Latest(S.Elapsed);
            for(int I=0;I<2&&Row;++I)
            {
                if(!Row->bOut&&(Ch->bClose||Me.Condition.Obscured()))break;
                const float A=FMath::Min(1.f,float(Row->Until-S.Elapsed)*4.f);
                const float X=RailX+85;
                const auto Hue=Row->bOut?Warm:Moss;
                Wash(X,RailY,322,30,Opacity(Carbon,.78f*A),Opacity(Carbon,.60f*A));
                Panel(X,RailY,3,30,Opacity(Hue,A));
                const auto ItemText=Row->Action.IsEmpty()?Row->Name:Row->Action+TEXT(" · ")+Row->Name;
                Type(ItemText,X+11,RailY+15,184,16,Opacity(Hue,A),Heavy);
                const FString Net=Row->bOut?TEXT("合计 ")+Row->Amount():Row->Amount();
                Type(Net,X+198,RailY+15,113,16,Opacity(Paper,A),Body,1);
                RailY+=33;
                Row=Feed.Latest(S.Elapsed,Row);
            }
        }
    }
    const float B=CentreBottom;
    const FString Prompt=Run->Prompt();
    const bool CanHelp=!FocusedView&&!Ch->bClose&&PC->Page==EFogPage::Field&&
        Run->PreviewFrame!=GFrameCounter&&PC->bDepartureHints&&!Run->SharedRound&&!Run->Sighting()&&!PC->RemedyOpen();
    auto& Tips=PC->FirstSteps;
    if(CanHelp&&Prompt.IsEmpty()&&!(Tips.Learned&FFogFirst::Cross))
        Tips.Field(*this,*PC,*Run,OnLink||FFogCircuit::Region(Location)<0,B+1);
    else Tips.LastLine.Reset();
    if(Run->PreviewSite>=0&&Run->PreviewFrame==GFrameCounter&&Me.Exit<0&&Me.Activity==EFogActivity::None)
    {
        const auto* Site=Run->Node(Run->PreviewSite);
        const int Slot=Run->PreviewItem.Cell;
        if(Site&&Site->Inserts.IsValidIndex(Slot)&&Site->Inserts[Slot]->IsVisible())
        {
            const auto Target=Project(Site->Inserts[Slot]->Bounds.Origin);
            const float X=Target.X/Scale,Y=Target.Y/Scale;
            if(Target.Z>0&&X>22&&X<Width-22&&Y>38&&Y<B+16&&
                !FFogFieldFeed::NearSight(X,Y,Width,Height,17,8))
            {
                for(float Dir:{-1.f,1.f})
                {
                    const float Side=X+Dir*15.f;
                    Ink(Side,Y-6,Side,Y+6,Opacity(Carbon,.78f),4.f);
                    Ink(Side,Y-6,Side,Y+6,Warm,2.f);
                    for(float Tip:{Y-6,Y+6})Ink(Side,Tip,Side-Dir*4,Tip,Warm,2.f);
                }
            }
        }
    }
    if(Me.Exit>=0&&Me.Activity==EFogActivity::Mend)
    {
        Plate(CX-222,B-34,444,38,Veil,7);
        Type(Prompt,CX-211,B-16,337,16,Ivory,Heavy);
        Type(FString::Printf(TEXT("%.1f 秒"),FogAmount::Tenths(Me.ActivityLeft)),CX+129,B-16,81,17,Brass,Heavy,1);
        ActionTrack(CX-222,B+1,444,3,1.f-Me.ActivityLeft/FMath::Max(.01f,Me.ActivityTime),Brass);
    }
    const FString Stop=Run->BoardingInterruption();
    if(!Stop.IsEmpty()&&!Prompt.StartsWith(TEXT("F  "))&&Me.Activity==EFogActivity::None)
    {
        Plate(CX-224,B+40,448,46,Veil,8);
        Type(Stop,CX-214,B+63,428,17,Warm,Heavy,.5f);
    }
    else if(Me.Exit>=0&&!Run->GateReady(Me.Exit,Me))
    {
        Plate(CX-224,B+40,448,46,Veil,8);
        Type(Run->PlaceName(Me.Exit)+TEXT("   /   ")+Run->GateNote(Me.Exit,Me,true),CX-214,B+63,428,17,Warm,Heavy,.5f);
    }
    else if(Me.Exit>=0)
    {
        const float Need=Run->GateTime(Me.Exit);
        LedgerLeaf(CX-222,B+9,444,67,SeaInk,Moss,.10f);
        const FString Code=S.City()?FString(Me.Exit==Fog::West?TEXT("A"):TEXT("B")):
            FString::Printf(TEXT("%02d"),Me.Exit-Fog::West+1);
        FogMarks::Exit(*this,{CX-187,B+41},*Code,Moss,false,false,true);
        FString GateName=Run->PlaceName(Me.Exit);
        if(S.City())GateName.RemoveFromStart(Code+TEXT(" "));
        else GateName.RemoveFromEnd(TEXT(" ")+Code);
        GateName.TrimStartAndEndInline();
        const bool Street=S.MapId==Fog::Tiger||S.MapId==Fog::Hall;
        const TCHAR* Ride=Street&&Me.Exit==Fog::West?TEXT("   候船中"):
            (Street||S.MapId==Fog::Campus)?TEXT("   候车中"):
            S.MapId==Fog::Lab?(Me.Exit==Fog::East?TEXT("   候梯中"):TEXT("   接引中")):TEXT("   撤离中");
        Type(GateName+Ride,CX-159,B+29,243,20,Ivory,Heavy);
        Type(PC->KeyName(EKeys::F)+TEXT(" 取消   ·   离开候乘区也会取消"),CX-159,B+55,243,15,Paper);
        Type(FString::Printf(TEXT("%.1f 秒"),FogAmount::Tenths(Need-Me.Waiting)),CX+95,B+39,103,26,Moss,Heavy,1);
        Meter(CX-222,B+72,444,5,Me.Waiting/Need,Moss);
    }
    else if(Run->GripSite>=0)
    {
        Plate(CX-224,B+40,448,46,Veil,8);
        Type(FogKeys::Prompt(PC,Prompt),CX-214,B+62,428,17,Paper,Heavy,.5f);
        Meter(CX-224,B+82,448,4,FMath::Clamp(Run->GripTime/Run->GripDelay,0.f,1.f),Warm);
    }
    else if(!Prompt.IsEmpty()&&Prompt!=TEXT("已取空"))
    {
        if(Prompt.StartsWith(TEXT("F"))||Me.Activity==EFogActivity::Search||Me.Activity==EFogActivity::Transcribe)
        {
            FString Action=FogKeys::Prompt(PC,Prompt);
            // Use the existing interaction row. Never print a second use key.
            if(CanHelp&&Me.Activity==EFogActivity::None&&Me.Exit<0&&!Run->bLabChoice&&
                !(Tips.Learned&FFogFirst::Exit)&&!PC->Voyage()->Ledger.Returns)
            {
                const int Gate=Run->Near(Me);
                if(Gate>=Fog::West&&Gate<=Fog::Air&&Run->GateReady(Gate,Me))
                {
                    Action+=TEXT("   ·   留在范围内等候");
                    Tips.LastLine=Action;
                }
            }
            Box(CX-224,B+40,448,46,Action,EKeys::F,true);
        }
        else
        {
            Plate(CX-224,B+40,448,46,Veil,8);
            Type(FogKeys::Prompt(PC,Prompt),CX-214,B+63,428,17,Paper,Heavy,.5f);
        }
        if(Me.Activity!=EFogActivity::None&&Me.Activity!=EFogActivity::Toss)ActionTrack(CX-224,B+83,448,3,1-Me.ActivityLeft/FMath::Max(Me.ActivityTime,.001f),Brass);
    }
    else if(Ch->Transit.IsClimb())Meter(CX-80,B+64,160,3,Ch->TransitAlpha(),Paper);
    else if(!ShowLedge(Ch,B+40)&&Debug&&!PC->bCaptured&&!Ch->Transit.IsBusy())
    {
        Box(CX-136,B+43,144,38,TEXT("L    控制视角"),EKeys::L);
        Box(CX+16,B+43,119,38,TEXT("F1   操作"),EKeys::F1);
    }
}
