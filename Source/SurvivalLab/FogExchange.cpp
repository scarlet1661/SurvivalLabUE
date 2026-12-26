#include "FogRoom.h"
#include "FogAmounts.h"
#include "FogFieldFocus.h"
#include "FogWatch.h"
#include "Engine/World.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"

namespace
{
    // Cargo includes sealed cases in the safe as well as loose tiles in the pack.
    bool PackedRecorder(const FFogRunner& W)
    {
        return W.bHasPack&&W.Count(7)>0&&W.Layout.ContainsByPredicate([](const FFogTile& Tile){return Tile.Kind==7;});
    }
    // station_hardware.terminal gives each service desk a separate 61 x 125 x 198
    // blocker. Its face is the interaction surface. Keep other walls opaque.
    bool TerminalFace(int32 Site,const FVector& Anchor,const FHitResult& Hit)
    {
        if(Site<Fog::Relay||Site>Fog::Echo)return false;
        const auto* Shell=Cast<ARidgeBarrier>(Hit.GetActor());
        if(!Shell||Hit.GetComponent()!=Shell->Shape.Get())return false;
        const auto& B=Shell->Shape->Bounds;
        return B.Origin.Equals(Anchor+FVector(0,0,99),1.)&&B.BoxExtent.Equals(FVector(30.5,62.5,99),1.);
    }
}

int32 AFogRun::Near(const FFogRunner& Who,bool bIncludeExits,bool Inspect)const
{
    if(!Who.Body.IsValid())return -1;
    const FVector Feet=Who.Body->FootPoint();
    int32 Result=-1,FootDrop=INDEX_NONE;double Best=DBL_MAX,FootDistance=DBL_MAX;
    const int Pinned=Who.Id==0&&Local&&Local->Page==EFogPage::Transfer?Local->SearchId:INDEX_NONE;
    // Look at a case to choose it over another at your heels. Use head
    // yaw so looking down at the handle or free-looking both work. AI
    // and an already open transfer keep their existing target rules.
    const bool Looking=Who.Id==0&&Pinned<0;
    const auto View=Looking?Who.Body->AimHeading():FRotator::ZeroRotator;
    for(const auto& Pair:Points)
    {
        const int32 I=Pair.Key;
        if(Who.Id!=0&&R().MapId==Fog::Lab&&I==Fog::AccessDesk&&!R().bLabAdmit)continue;
        if(Pair.Value->IsHidden()||(Pinned>=0&&I!=Pinned))continue;
        const bool Exit=I>=Fog::West&&I<=Fog::Air;
        if(I==Fog::Shuttle||(Exit&&!bIncludeExits))continue;
        const auto* Remains=(I>=Fog::FirstDrop||Pair.Value->DisplayShelf)?R().Cache(I):nullptr;
        const bool Display=Remains&&Remains->bLabDisplay;
        if((I>=Fog::FirstDrop||Display)&&I!=Pinned)
        {
            if(!Remains||(Remains->FallenId<0&&Remains->Contents.IsEmpty()&&!Remains->Equipment&&Remains->Extras.IsEmpty()&&!MailAt(I)))continue;
        }
        if(Display&&Pair.Value->LabFixture.IsValid()&&
           (Feet-Remains->Position).Dot(Pair.Value->GetActorForwardVector())<-18.)continue;
        if(Remains&&Remains->Exposed()&&!MailAt(I)&&Looking&&!SharedRound&&Local&&Local->Page==EFogPage::Field)
        {
            double PickScore=0.;
            if(AimPiece(*Pair.Value,*Remains,PickScore)>=0&&
                (PickScore<Best||(PickScore==Best&&I<Result)))
            {Best=PickScore;Result=I;}
            // On the training deck F also issues ammunition. A nearby drop
            // that is not under the reticle must still open for inspection.
            if(!Sighting())
            {
                // A discarded pack may be below the camera's downward limit.
                // G can inspect it when there is no other target. Never let
                // this fallback award the first item on an unaimed F press.
                const double Distance=FVector::Dist2D(Feet,Remains->Position);
                if(Inspect&&Remains->RoomSlot<0&&Distance<=32.&&Distance<FootDistance&&
                    FMath::Abs(Feet.Z-Remains->Position.Z)<32.&&
                    !GetWorld()->LineTraceTestByChannel(Who.Body->FieldEye(),Remains->Position+FVector(0,0,8),
                        ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FogGroundBag),false,Who.Body.Get())))
                {FootDrop=I;FootDistance=Distance;}
                continue;
            }
            if(Result==I)continue;
        }
        if(Remains&&Remains->RoomSlot>=0)
        {
            double RoomScore=0.;
            if(FogRoom::Target(Who,*Pair.Value,*Remains,Feet,View,Looking,RoomScore))
            {
                if(Who.Id>0&&Who.Target==I)return I;
                if(RoomScore<Best){Best=RoomScore;Result=I;}
            }
            continue;
        }
        const bool Body=Remains&&Remains->FallenId>=0;
        if(Body&&Pair.Value->Falling&&Pair.Value->FallAge<.65f)continue;
        FVector At=Pair.Value->GetActorLocation();
        const double Range=FVector::Dist2D(Feet,At);
        if(Exit?!OnBoardingPad(I,Who):(Range>181.||FMath::Abs(At.Z-Feet.Z)>84))continue;
        const double Score=Looking?FogFieldFocus::Rank(Feet,View,At):Range;
        if(Score>Best||(Score==Best&&I>=Result))continue;
        if(!Exit)
        {
            // Stop a prompt from reaching through a solid partition.
            FHitResult Occlusion;
            if(GetWorld()->LineTraceSingleByChannel(Occlusion,Feet+FVector(0,0,Body?63:90),At+FVector(0,0,Body?19:94),
                ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FogReach),false,Who.Body.Get()))&&
                Occlusion.GetActor()!=Pair.Value.Get()&&Occlusion.GetActor()!=Pair.Value->CaseWall.Get()&&
                !TerminalFace(I,At,Occlusion)&&
                (Looking||Pinned>=0||FVector::Dist2D(Occlusion.ImpactPoint,At)>(Body?10.:82.)))continue;
        }
        Best=Score;Result=I;
    }
    if(Looking&&Result>=0&&!SharedRound&&!Sighting()&&CanReachWatch()&&
        !R().Watch.bCopied&&Voyage&&!Voyage->Ledger.HasNote(FogWatch::Site(R().MapId)))
    {
        const auto Dial=FogWatch::Desk(R().MapId).Dial();
        if(FVector::Dist2D(Feet,Dial)<=88.&&FogFieldFocus::Rank(Feet,View,Dial)<Best)return INDEX_NONE;
    }
    return Result>=0?Result:FootDrop;
}
static bool TimedService(int32 Gate){return Gate==Fog::Train||Gate==Fog::Air;}
static float DepartureTime(const FFogRound& S,int32 Gate)
{
    return Gate==Fog::Train?S.TrainAt+60.f:S.AirAt+38.f;
}
int32 AFogRun::NearestGate(const FFogRunner& Who)const
{
    int32 Best=Fog::West;float Score=FLT_MAX;
    for(int32 I=Fog::West;I<=Fog::Air;++I)
    {
        if(!Open(I,Who))continue;
        const float Cost=FVector::Dist2D(Who.Body->GetActorLocation(),Spot(I))/370.f+GateTime(I);
        if(TimedService(I)&&R().Elapsed+Cost>=DepartureTime(R(),I))continue;
        if(Cost<Score){Score=Cost;Best=I;}
    }
    return Best;
}
float AFogRun::GateTime(int32 Gate)const
{
    if(R().City())return Gate==Fog::East?4.f:7.f;
    return Gate==Fog::Air?3.f:Gate==Fog::North||Gate==Fog::Train?4.f:7.f;
}
bool AFogRun::Open(int32 Gate,const FFogRunner& Who)const
{
    const auto& S=R();
    if(S.MapId==Fog::Lab&&Gate==Fog::East)return !LabGateBlocker()&&PackedRecorder(Who)&&Node(Gate);
    if(S.City())return (Gate==Fog::West||Gate==Fog::East)&&Node(Gate);
    switch(Gate)
    {
        case Fog::West:return CanLeaveHome(Who);
        case Fog::East:return true;
        case Fog::North:return S.RelayBy>=0;
        case Fog::Train:return Who.Order==2&&S.TrainAt>=0&&S.Elapsed>=S.TrainAt&&S.Elapsed<DepartureTime(S,Gate);
        case Fog::Air:return Who.bEcho&&S.AirAt>=0&&S.Elapsed>=S.AirAt&&S.Elapsed<DepartureTime(S,Gate);
    }
    return false;
}
// A service being open does not guarantee that this runner can finish boarding.
// The match and the vehicle both close *before* the dwell update on their final tick.
static float BoardingLeft(const AFogRun& Run,int32 Gate,const FFogRunner& W)
{
    return FMath::Max(0.f,Run.GateTime(Gate)-(W.Exit==Gate?W.Waiting:0.f));
}
bool AFogRun::OnBoardingPad(int32 Gate,const FFogRunner& Who)const
{
    return Who.Body.IsValid()&&OnBoardingPad(Gate,*Who.Body.Get());
}
bool AFogRun::OnBoardingPad(int32 Gate,const ARidgeCharacter& Body)const
{
    const auto* Point=Node(Gate);
    if(Gate<Fog::West||Gate>Fog::Air||!Point||Point->IsHidden())return false;
    const FVector Feet=Body.FootPoint(),At=Point->GetActorLocation(),Offset=Feet-At;
    if(FMath::Abs(Offset.Z)>45.)return false;
    const double Out=Gate==Fog::West?-Offset.X:Gate==Fog::North?-Offset.Y:Gate==Fog::Train?Offset.Y:Offset.X;
    // Only a confirmed passenger may walk through the opening and remain
    // checked in. Standing in the car or reaching its back never starts a trip.
    const bool Inside=!R().City()&&!SharedRound&&Gate<=Fog::East&&
        Player().Body.Get()==&Body&&Player().Exit==Gate&&Player().Waiting>0.f&&
        DoorGap[Gate-Fog::West]>=46.f&&Out>0.&&Out<304.&&FMath::Abs(Offset.Y)<=96.;
    if(!Inside&&(Offset.SizeSquared2D()>168.*168.||(Gate!=Fog::Air&&Out>(R().City()?39.5:81.5))))return false;

    // Keep the line of travel wide enough for this stance. The movement component
    // still owns walkability; carried patients can be grounded with movement disabled.
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FogBoarding),false,&Body);
    for(const auto& Other:R().Runners)if(Other.Body.IsValid())Query.AddIgnoredActor(Other.Body.Get());
    FCollisionResponseParams Blockers;
    Blockers.CollisionResponse.SetResponse(ECC_Pawn,ECR_Ignore);
    const auto* Motion=Body.GetCharacterMovement();
    const auto* Capsule=Body.GetCapsuleComponent();
    const float Half=Capsule->GetScaledCapsuleHalfHeight();
    const float Radius=Capsule->GetScaledCapsuleRadius();
    const FVector Rise(0,0,Half);
    // Visibility-only glazing can block a pickup even when it has no pawn response.
    if(Gate==Fog::Air&&GetWorld()->LineTraceTestByChannel(Feet+Rise,At+Rise,ECC_Visibility,Query))return false;
    const auto Hull=FCollisionShape::MakeCapsule(Radius-.5f,FMath::Max(Radius,Half-5.f));
    if(GetWorld()->SweepTestByChannel(Feet+Rise,At+Rise,FQuat::Identity,ECC_Pawn,Hull,Query,Blockers))return false;
    // A straight, clear sweep alone can cross a pit or an unsupported ledge.
    // Sample the walking surface at intervals of at most one capsule width.
    const int Steps=FMath::Max(1,FMath::CeilToInt(Offset.Size2D()/(Radius*2.)));
    for(int I=0;I<=Steps;++I)
    {
        const FVector Sample=Feet-Offset*(double(I)/Steps);
        const FVector Height(0,0,12.);
        FHitResult Floor;
        if(!GetWorld()->LineTraceSingleByChannel(Floor,Sample+Height,Sample-Height,ECC_Pawn,Query,Blockers)||
            !Motion->IsWalkable(Floor))return false;
    }
    return true;
}
FString AFogRun::BoardingInterruption()const
{
    return !R().bEnded&&R().Elapsed<BoardingStopUntil?BoardingStop:FString();
}
bool AFogRun::GateReady(int32 Gate,const FFogRunner& W)const
{
    if(!Open(Gate,W)||!HasLoad(W))return false;
    const float Need=BoardingLeft(*this,Gate,W);
    return TimeLeft()>Need&&(!TimedService(Gate)||DepartureTime(R(),Gate)-R().Elapsed>Need);
}
FString AFogRun::GateNote(int32 Gate,const FFogRunner& Who,bool Nearby)const
{
    const auto& S=R();
    if(Gate<Fog::West||Gate>Fog::Air||(S.City()&&(!Node(Gate)||Gate>Fog::East)))return TEXT("不在此区");
    const float Need=BoardingLeft(*this,Gate,Who);
    const int Seconds=FMath::CeilToInt(Need);
    if(TimeLeft()<=Need)return TEXT("来不及完成撤离");
    if(S.MapId==Fog::Lab&&Gate==Fog::East)
    {
        if(const TCHAR* Reason=LabGateBlocker())return Reason;
        if(!PackedRecorder(Who))return TEXT("把核心区黑匣装进背包");
    }
    if(TimedService(Gate))
    {
        const bool Train=Gate==Fog::Train;
        const float Arrival=Train?S.TrainAt:S.AirAt;
        const float Remaining=DepartureTime(S,Gate)-S.Elapsed;
        // Do not promise the permanent east gate if even its dwell cannot fit.
        auto Alternative=[&](const TCHAR* Reason)
        {
            if(TimeLeft()<=GateTime(Fog::East))return FString(Reason);
            return FString(Reason)+TEXT(" · 可选 02 东门");
        };
        if(Arrival>=0.f&&Remaining<=0.f)return Alternative(Train?TEXT("已离站"):TEXT("已离场"));
        if(Arrival>=0.f&&Remaining<=Need)return Alternative(TEXT("来不及登乘"));
        const float Delay=Arrival>=0.f?Arrival-S.Elapsed:Train?24.f:14.f;
        if(TimeLeft()<=Delay+Need)return Alternative(TEXT("来不及等候"));
        if(!Train)
        {
            if(!Who.bEcho)
                return S.EchoReportedTaken()?Alternative(TEXT("匣已被取走")):FString(TEXT("去 E 回声舱解码取匣"));
            if(Arrival<0.f)return Nearby?TEXT("F  呼叫空运 · 14 秒后抵达"):TEXT("到坪内呼叫空运");
        }
        if(!Train||Who.Order==2)
        {
            if(Arrival<0.f)return TEXT("列车尚未安排");
            if(Delay>0.f)return FString::Printf(TEXT("%d 秒后%s"),FMath::CeilToInt(Delay),Train?TEXT("到站"):TEXT("抵达"));
            const double Dwell=FogAmount::Tenths(Need),Window=FogAmount::Tenths(Remaining);
            return Window>Dwell?FString::Printf(TEXT("余 %.1f 秒 · 需 %.1f 秒"),Window,Dwell):
                FString::Printf(TEXT("立即登乘 · 需 %.1f 秒"),Dwell);
        }
    }
    if(!Open(Gate,Who))
    {
        if(Gate==Fog::North)return TEXT("去 R 开启中继台");
        if(Gate==Fog::Train||(Gate==Fog::West&&S.Freight==1))
            return Who.Order==0?TEXT("先登记南线货单 A"):TEXT("去编组站签回执 B");
        if(Gate==Fog::West)
        {
            if(S.Freight==0)return Who.CountAreas()?TEXT("再去另一区取货"):TEXT("在两区各取一件物资");
            if(!Who.bRelayRead)return TEXT("到 R 登记中继 · ≤8 kg");
            return FString::Printf(TEXT("卸重至 8 kg · 现 %.1f kg"),Who.KgTenths()*.1);
        }
        return TEXT("未开放");
    }
    if(!HasLoad(Who))
    {
        if(Nearby&&!Who.bHasPack)return TEXT("先穿背包，再装入物资");
        return TEXT("把本局拾取的物资装进背包");
    }
    if(Who.Exit==Gate)return FString::Printf(TEXT("撤离中 · 还需 %d 秒"),Seconds);
    const bool Emergency=!S.City()&&Gate==Fog::West&&!S.bIntroduction&&TimeLeft()<=90.f;
    return FString::Printf(TEXT("%s · 登乘 %d 秒"),Emergency?TEXT("应急放行"):TEXT("可撤离"),Seconds);
}
int32 AFogRun::Objective()const
{
    auto& S=R();
    const auto& Me=Player();
    if(S.MarkNode>=0)
    {
        const auto* Marker=S.Cache(S.MarkNode);
        if(!Marker||Marker->ChartedFor(Me)||(Local&&Local->DebugField()))return S.MarkNode;
    }
    switch(S.Focus)
    {
        case 1:return NearestGate(Me);
        case 7:return LineTarget(Me);
        case 2:return Me.bRelayRead?Fog::North:Fog::Relay;
        case 3:if(Me.Order==2&&S.TrainAt>=0&&S.Elapsed>S.TrainAt+56)return NearestGate(Me);
            return Me.Order==0?Fog::Dispatch:Me.Order==1?Fog::Receipt:Fog::Train;
        case 4:if((Me.bEcho&&S.AirAt>=0&&S.Elapsed>S.AirAt+35)||(!Me.bEcho&&S.EchoReportedTaken()))return HasLoad(Me)?NearestGate(Me):Assignment();
            return Me.bEcho?Fog::Air:Fog::Echo;
        case 6:return Assignment();
        case 5:
            if(S.bAnnounced&&S.SupplyWave<3)return Fog::Forecast;
            for(int Index=S.Caches.Num()-1;Index>=0;--Index)
                if(S.Caches[Index].bSupply&&S.Caches[Index].Contents.Num())return S.Caches[Index].Serial;
            break;
    }
    double D=DBL_MAX;int32 Best=-1;
    for(const auto& C:S.Caches)
    {
        if(S.MapId==Fog::Lab&&S.LabTravel<1.f&&C.Position.X>S.StreetBase().X+320)continue;
        if(!C.ChartedFor(Me)||C.ClaimedBy>0||(C.Contents.IsEmpty()&&!(C.Equipment&Me.MissingGear())))continue;
        if(!Me.bHasPack&&!(C.Equipment&Fog::FieldPack))continue;
        const double Dist=FVector::DistSquared2D(Me.Body->GetActorLocation(),C.Position);
        if(Dist<D){D=Dist;Best=C.Serial;}
    }
    return Best>=0?Best:NearestGate(Me);
}
FString AFogRun::Prompt()const
{
    const auto& Ch=Player();
    if(Ch.Activity==EFogActivity::Toss)
    {
        const auto& Job=Ch.Toss;
        if(Job.bFlying||Job.bReleased)return {};
        const FString Fire=Local?Local->KeyName(EKeys::LeftMouseButton):TEXT("左键");
        const FString Aim=Local?Local->KeyName(EKeys::RightMouseButton):TEXT("右键");
        return (Job.bStarted?TEXT("松开")+Fire+TEXT("投出"):TEXT("按住")+Fire+TEXT("拔环"))+
            (Job.bLow?TEXT("    松开")+Aim+TEXT("高抛"):TEXT("    按住")+Aim+TEXT("低抛"))+TEXT("    F 收回");
    }
    if(bLabChoice)return {};
    if(GripSite>=0)return GripJoint.IsNone()?TEXT("按住 V 抓紧箱子    /    松开取消"):TEXT("按住 V 抓紧行动员    /    松开取消");
    if(Hauling())return Tethers.FindChecked(0).TowBone.IsNone()?TEXT("拖动补给箱    /    松开 V 放下"):TEXT("拖动行动员    /    松开 V 放下");
    if(Ch.Activity==EFogActivity::Transcribe)return R().MapId?TEXT("拓印回执     F  取消"):TEXT("抄录频段     F  取消");
    if(Ch.Activity==EFogActivity::Search)return TEXT("正在搜索");
    if(Ch.Activity==EFogActivity::Mend)
        return FString::Printf(TEXT("本人 · %s   /   %s · %s ×1"),
            Ch.Condition.Obscured()?TEXT("伤情待查"):FFogBodyState::Name(Ch.DressingSite),
            Ch.bFromPocket?TEXT("快取"):TEXT("背包"),*FogStore::Label(Ch.DressingItem));
    if(Ch.Activity==EFogActivity::SwitchPrimary)return TEXT("切换主武器");
    if(Ch.Chambering())return TEXT("拉栓上膛");
    if(Ch.Activity==EFogActivity::Charge)return TEXT("更换弹匣");
    if(Ch.Activity==EFogActivity::PackRounds)return Ch.Pressing.Prompt();
    const int32 Id=Near(Ch);
    PreviewSite=INDEX_NONE;
    if(PassageFocused())return TEXT("F   选择去向    /    B1 实验室入口");
    if(const auto* Bin=R().Cache(Id);!SharedRound&&Bin&&Bin->Exposed()&&!MailAt(Id))
        return PickupPrompt(Id);
    FVector GripAt;FName GripBone;
    const int Tow=FindGrip(GripAt,GripBone);
    if(Tow>=0&&(Tow==Id||(Id<0&&!CanReachWatch())))
    {
        if(Tow!=Id)return GripBone.IsNone()?TEXT("按住 V 拖动箱子"):TEXT("按住 V 拖动行动员");
        if(!GripBone.IsNone())return TEXT("F   搜身    /    按住 V 拖动行动员");
        const auto* Bin=R().Cache(Id);
        if(!Bin||!Bin->bSearched||Bin->ClaimedBy>=0)
        {
            const auto* P=Node(Id);
            if(P&&P->Fixture!=EFogFixture::Freight)
                return FString(TEXT("F   搜索 "))+P->FixtureName()+TEXT("    /    按住 V 拖动");
            return TEXT("F   搜索    /    按住 V 拖动箱子");
        }
    }
    if(Id<0)
    {
        if(int Control=FacingGateControl();Control>=0)return GateControlText(Control);
        if(FacingReceiver())
        {
            const auto& Relay=R().Districts.FindChecked(Fog::Tiger);
            if(Relay.bReceiverBroken)return TEXT("货场电台已损坏");
            return Relay.bReceiverOn?TEXT("F   关闭货场电台"):TEXT("F   接通货场电台");
        }
        if(const int Bay=FacingShopDoor();Bay>=0)
        {
            const auto& Gate=ShopDoors[Bay];
            if(Gate.Moving)return Gate.Holding?TEXT("松开 F   停住门"):TEXT("F   反向");
            return Gate.Opening?TEXT("F   开门"):TEXT("F   关门");
        }
        const int Door=FacingFreightDoor();
        if(Door>=0)
            return FreightDoors[Door].Fold?TEXT("F   展开货柜门"):TEXT("F   半掩货柜门");
        return WatchPrompt();
    }
    if(auto* Case=R().Cache(Id))
    {
        if(Case->ClaimedBy>0)return TEXT("其他行动员正在搜索");
        if(R().MapId==Fog::Lab&&Id==Fog::AccessDesk)
        {
            if(!R().bLabAdmit)return TEXT("F   搜索 06 门禁台");
            return TEXT("F   查看 06 门禁台");
        }
        const bool ParcelHere=MailAt(Id);
        const auto Place=Case->FallenId>=0?FString(TEXT("行动员遗留装备")):ParcelHere?FString(TEXT("中转箱")):
            Case->RoomSlot>=0?FString(FogRoom::Source(Case->RoomSlot)):
            Case->bSupply?FString(TEXT("到站补给")):Id>=Fog::FirstDrop?FString(TEXT("地面物资")):
            Node(Id)&&Node(Id)->Fixture!=EFogFixture::Freight?FString(Node(Id)->FixtureName()):PlaceName(Id);
        // Near already enforces reach and line of sight. Never infer a
        // sealed case's contents or identify the person who searched it.
        if(Case->bSearched&&!Case->bLabDisplay&&Case->FallenId<0&&Case->RoomSlot<0&&(Id<Fog::FirstDrop||Case->bSupply))
        {
            const int Types=Case->Picks().Num()+int(ParcelHere);
            const FString Status=Types?FString::Printf(TEXT("剩 %d 种"),Types):TEXT("已取空");
            if(Tow==Id)return TEXT("F   查看   /   ")+Status+TEXT("      按住 V 拖动箱子");
            return TEXT("F   查看   /   ")+Place+TEXT("   ·   ")+Status;
        }
        return (Case->bSearched?TEXT("F    查看    /    "):TEXT("F    搜索    /    "))+Place;
    }
    if(Ch.bMail&&!R().Line.bVerified&&Id==Fog::NextDesk(R(),Ch))
    {
        if(R().Line.bCheckIn)return {};
        return Id==Fog::Dispatch?TEXT("F    南线 A 登记     /    前往 B 站"):Id==Fog::Receipt?
            TEXT("F    提交回执并核验"):Id==Fog::Echo?TEXT("F    同步回声记录"):TEXT("F    给中继台接电");
    }
    if(Id==Fog::Relay)return R().RelayBy<0?TEXT("F    开启中继台"):!Ch.bRelayRead?TEXT("F    确认北线中继"):TEXT("北线已登记");
    if(Id==Fog::Dispatch)return Ch.Order==0?TEXT("F    登记南线货单 A"):Ch.Order==1?TEXT("货单已登记"):TEXT("回执 B 已签收");
    if(Id==Fog::Receipt)return Ch.Order==1?TEXT("F    提交回执 B"):Ch.Order==0?TEXT("先在 A 站登记"):TEXT("联运已登记");
    if(Id==Fog::Echo)
    {
        if(R().EchoBy>=0)return Ch.bEcho?TEXT("已取得回声匣"):TEXT("回声匣已取走");
        if(R().Decoder<0)return TEXT("F    解码回声舱");
        return R().Decode<12?TEXT("解码中     留在 14 米内"):TEXT("F    取回回声匣");
    }
    if(Id>=Fog::West&&Id<=Fog::Air&&Ch.Exit<0&&GateReady(Id,Ch))
        return FString::Printf(TEXT("F  登乘返航   /   %s   ·   %d 秒"),*FogAmount::Name(PlaceName(Id),TEXT("撤离点")),FMath::CeilToInt(GateTime(Id)));
    const auto Detail=GateNote(Id,Ch,true);
    if(Detail.StartsWith(TEXT("F  ")))return Detail;
    return PlaceName(Id)+TEXT("   /   ")+Detail;
}
void AFogRun::Abort(FFogRunner& Who)
{
    if(auto* C=R().Cache(Who.ActivityNode);C&&C->ClaimedBy==Who.Id)C->ClaimedBy=-1;
    if(Who.Activity==EFogActivity::Toss)StopToss(Who);
    if(Who.Activity==EFogActivity::Mend)
    {
        if(Who.Body.IsValid())Who.Body->Pose.Aid.bActive=false;
        if(!Who.Id)
        {
            const FString Result=FString::Printf(TEXT("本人 · %s · %s    已中断 · 未消耗"),
                Who.Condition.Obscured()?TEXT("伤情待查"):FFogBodyState::Name(Who.DressingSite),*FogStore::Label(Who.DressingItem));
            Notify(0,Result);
            FieldFeed.Interrupted(R().Elapsed,Result);
        }
    }
    if(Who.Activity==EFogActivity::Transcribe)
    {
        if(Who.Body.IsValid()){Who.Body->Pose.DeskReach=0;Who.Body->Pose.bWatchReach=false;}
        if(Who.Id==0)CancelWatch();
    }
    if(Who.Activity==EFogActivity::PickShelf&&Who.Body.IsValid())
    {
        Who.Body->Pose.DeskReach=0;
        Who.Body->Pose.bShelfReach=false;
        Who.Body->SetPosture(ERidgeStance::Standing,false);
        Who.NextPlan=0;
    }
    if(Who.Activity==EFogActivity::SwitchPrimary&&Who.Body.IsValid())Who.Body->Pose.DrawPhase=-1.f;
    if(Who.Activity==EFogActivity::PackRounds||Who.Activity==EFogActivity::Charge)
    {
        const auto& Job=Who.Pressing;
        if(!Who.Id&&Who.Activity==EFogActivity::PackRounds&&Job.Done<Job.Goal)
            FieldFeed.PackingStopped(R().Elapsed,Job);
        if(!Who.Id&&Who.Activity==EFogActivity::Charge&&Who.ActivityLeft>0.f&&Who.IsActive())
            FieldFeed.Interrupted(R().Elapsed,Who.MagPass.bSeated?TEXT("换匣中断 · 已装入"):TEXT("换匣中断 · 已还原"));
        RestoreSwap(Who);
        if(auto* Ch=Who.Body.Get())
        {
            auto& P=Ch->Pose;
            P.BoltPhase=-1.f;
            P.PackStyle=INDEX_NONE;
            P.PressBeat=-1.f;
            P.InPalm=0;P.ReturnPocket=0.f;P.bSeatAfterPack=false;
            Ch->IncomingMagazine=Ch->WornMagazine;
            Ch->bReturningMagazine=P.ReloadPhase>=0.f&&P.ReloadPhase<1.f;
            if(Ch->bReturningMagazine)
            {
                if(Who.MagPass.bSeated)P.ReloadPhase=FMath::Max(.90f,P.ReloadPhase);
                else
                {
                    P.ReloadPhase=FMath::Min(P.ReloadPhase,.49f);
                    P.ExchangeNew=INDEX_NONE;
                    P.ExchangeOld=Ch->WornMagazine;
                }
            }
            else P.ReloadPhase=-1.f;
        }
    }
    Who.ClearAction();
}
bool AFogRun::EquipFound(int32 NodeId,uint8 Requested)
{
    if(!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty())return false;
    auto& Me=Player();
    auto* C=R().Cache(NodeId);
    if(!Me.IsActive()||!Me.Body.IsValid()||Me.Body->Transit.IsBusy()||Me.Activity!=EFogActivity::None||
        !C||!C->bSearched||C->ClaimedBy>=0||Near(Me)!=NodeId)return false;
    if(Requested==Fog::LinkUnit&&Me.bEquipped&&!Me.Worn.Rank[FogStore::OtherPrimary]&&C->Rank(FogStore::Primary))
        return ChangeWear(FogStore::Kind(FogStore::Primary,C->Rank(FogStore::Primary)),NodeId);
    const uint8 Grant=C->Equipment&Me.MissingGear()&Requested;
    if(!Grant)return false;
    const int Previous=Me.Worn.Appearance();
    const uint8 Before=C->Equipment;
    if(Grant&Fog::FieldPack)
    {
        Me.Worn.Rank[FogStore::Pack]=C->Rank(FogStore::Pack);
        Me.bHasPack=true;Me.Module=R().Outfit;
        UpdateCapacity(Me);ApplyCargo(Me);
        C->Equipment&=~Fog::FieldPack;
    }
    for(int I=2;I<FogStore::Slots;++I)
    {
        if(!(Grant&(1<<I)))continue;
        if(I==FogStore::Safe&&Me.Protected>=0)
        {
            Notify(0,TEXT("请先取消基地保险仓标记，再穿戴保险箱。"));continue;
        }
        Me.Worn.Rank[I]=C->Rank(I);C->Equipment&=~(1<<I);
        Me.Worn.Details[I]=C->Rating.Details[I];C->Rating.Details[I]={};
    }
    if(Grant&Fog::LinkUnit)
    {
        auto* Bag=Me.Body->Pack();
        Me.bEquipped=true;UpdateCapacity(Me);
        if(Bag->Change(ERidgeItem::Scanner,1))
        {
            Me.Worn.Rank[FogStore::Primary]=C->Rank(FogStore::Primary);
            Me.Worn.Details[FogStore::Primary]=C->Rating.Details[FogStore::Primary];
            C->Rating.Details[FogStore::Primary]={};C->Equipment&=~Fog::LinkUnit;
            Bag->bScanner=true;
            // The case contains real, finite magazines. Move only the ones we can carry.
            const bool Explicit=Me.AdoptWell(FogStore::Primary);
            if(!Explicit)LoadMag(Me);
            for(int I=0;C->FallenId<0&&I<C->Extras.Num();)
            {
                const int K=C->Extras[I];
                const auto State=C->PeekExtra(K);
                if(!FogStore::IsMag(K)||!Me.Worn.PutPocket(K,INDEX_NONE,State.Layers)){++I;continue;}
                C->RemoveExtra(K,&State);
                if(!Explicit&&!Me.bMagazine)LoadMag(Me);
            }
        }
        else
        {
            Me.bEquipped=false;UpdateCapacity(Me);
            Notify(0,TEXT("当前手持状态已变化，请重新选择。"));
        }
    }
    if(Before==C->Equipment)return false;
    if(Grant&Fog::FieldPack)
    {
        StockPack(Me);
        C=R().Cache(NodeId); // a spare plate may have produced a new ground cache
    }
    ApplyCargo(Me);
    if(auto* P=Node(NodeId);C&&P)P->ShowStock(*C,NodeId>=Fog::FirstDrop&&!C->bSupply);
    Me.Body->DressOutfit(Me.Worn,false,Me.OtherMagazine);
    Me.Body->RefreshFieldProp();Me.Body->GearCue(Previous);
    Notify(0,Me.bEquipped&&!Me.Charge?TEXT("步枪已装备，缺弹药。"):TEXT("装备已穿戴"));
    return true;
}
void AFogRun::GatherAtCase(FFogRunner& Who,int32 Index)
{
    auto* C=R().Cache(Index);
    auto* Ch=Who.Body.Get();
    if(Who.Id<=0||!Who.IsActive()||!Who.bHasPack||!Ch||Who.Activity!=EFogActivity::None||
        !C||!C->bSearched||C->ClaimedBy>=0||Near(Who)!=Index)return;
    if(MailAt(Index))TakeMail(Who,Index);
    // Evaluate a single physical pickup only at the open case. A
    // complete mag saves a repack, but a packet fits a short pocket.
    if(C->FallenId<0&&!Who.Visited.Contains(Index))
    {
        using namespace FogStore;
        const auto& Pockets=Who.Worn.Pouches;
        const auto TakeOne=[&](auto Wanted,bool AllowBag=false)
        {
            int K=INDEX_NONE;
            for(int Candidate:C->Extras)
            {
                if(!Wanted(Candidate)||!C->PeekExtra(Candidate).Plain())continue;
                if(!ReadyAmmo(Who,Candidate)&&!(AllowBag&&FitsExtra(Who,Candidate)&&Who.ChangeBagPiece(Candidate,1)))continue;
                K=Candidate;break;
            }
            if(K<0)return false;
            C->RemoveExtra(K);
            ApplyCargo(Who);
            if(auto* P=Node(Index))P->ShowStock(*C,Index>=Fog::FirstDrop&&!C->bSupply);
            Ch->ItemCue(K,true);
            return true;
        };
        // One field item per visit. A missing dressing takes priority here,
        // after the seal was opened and only if it fits a real container.
        const int Need=Who.NeededAid();
        const bool TookAid=Need>=0&&(TakeOne([Need](int K){return K==Need;},true)||
            (Need!=CareBrace&&TakeOne([](int K){return K==Patch;},true)));
        const bool Low=Who.bEquipped&&Who.Charge<=Who.ActiveCapacity/3&&!Who.Bullets();
        const bool Shell=(Who.bMagazine&&!Who.bLoanMagazine)||Pockets.ContainsByPredicate(IsMag);
        const bool Supplied=TookAid||(Low&&(TakeOne([](int K){return IsMag(K)&&Rounds(K);})||
            (Shell&&TakeOne(IsBox))));
        if(!Supplied&&!FitFind(Who,*C)&&!Pockets.ContainsByPredicate(IsCast))TakeOne(IsCast);
        // An exposed object can also be ordinary salvage. The same fit,
        // ownership and capacity checks still apply. TakeOne requires a plain item.
        if((C->RoomSlot>=0||C->bLabDisplay)&&!C->Extras.IsEmpty()&&TakeOne([](int K){return K>=Gear&&K<Owned;},true))
            ++Who.Collected;
    }
    if(C->Contents.Num()>0)FinishSearch(Who);
    else Who.Visited.Add(Index);
}

void AFogRun::Use(int32 Id,bool Inspect)
{
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& Who=R().Runners[Id];
    auto* Ch=Who.Body.Get();
    if(!Id&&!SharedRound&&Who.Exit>=0&&Who.IsActive())
    {
        Who.Exit=INDEX_NONE;Who.Waiting=0.f;
        BoardingStop=TEXT("已取消撤离");BoardingStopUntil=R().Elapsed+1.2f;
        return;
    }
    if(!Who.IsActive()||!Ch||Ch->Transit.IsBusy()||Ch->bHauling||
        (Id&&(Ch->HandlingKnife()||Ch->UsingSidearm())))return;
    if((Id==0&&Who.Activity==EFogActivity::Search)||Who.Activity==EFogActivity::PickShelf)return;
    if(Who.Activity!=EFogActivity::None)
    {
        const bool Receipt=Who.Activity==EFogActivity::Mend||Who.Activity==EFogActivity::PackRounds||
            (!Id&&Who.Activity==EFogActivity::Charge&&Who.ActivityLeft>0.f);
        Abort(Who);
        if(!Receipt)Notify(Id,TEXT("操作已取消。"));
        return;
    }
    const int32 Index=Near(Who,true,Inspect);
    auto& S=R();
    if(Id==0&&!Inspect&&!SharedRound)
    {
        // If a shelf was emptied since the last rendered prompt, never
        // reinterpret the same press as a nearby case, gate or terminal.
        if(PreviewSite>=0&&GFrameCounter-PreviewFrame<=2&&PreviewSite!=Index)
        {PreviewSite=INDEX_NONE;Notify(0,TEXT("目标已变化，请重新对准。"));return;}
        if(const auto* Bin=S.Cache(Index);Bin&&Bin->Exposed()&&!MailAt(Index))
        {Pickup(Index);return;}
    }
    if(Id==0&&Index<0&&!Inspect)
    {
        if(int Control=FacingGateControl();Control>=0){GateControlKey(Control);return;}
        if(FacingReceiver())
        {
            auto& Relay=S.Districts.FindChecked(Fog::Tiger);
            if(!Relay.bReceiverBroken)
            {
                Relay.bReceiverOn=!Relay.bReceiverOn;
                ReceiverDial->SetVisibility(Relay.bReceiverOn);
                Notify(0,Relay.bReceiverOn?FString(TEXT("南线列车 · "))+GateNote(Fog::Train,Who):FString(TEXT("电台已关闭")));
            }
            return;
        }
        if(const int Bay=FacingShopDoor();Bay>=0){TouchShopDoor(Bay);return;}
        const int Door=FacingFreightDoor();
        if(Door>=0)
        {
            auto& Wing=FreightDoors[Door];
            Wing.Fold=!Wing.Fold;
            Wing.Moving=true;
            return;
        }
    }
    if(Id==0&&Index<0&&Transcribe())return;
    if(Index<0){Notify(Id,TEXT("靠近物资箱或终端再按 F。"));return;}
    if(Id>0)
    {
        // A loose item has no lid timer. Leave it available to other runners
        // until the pickup hand actually reaches the shelf.
        if(const auto* Bin=S.Cache(Index);Bin&&(Bin->RoomSlot>=0||Bin->bLabDisplay))
        {
            auto* Driver=Who.Pilot.Get();
            if(!Driver||Who.Target!=Index||!Who.bHasPack||Who.Visited.Contains(Index)||
                !Ch->GetCharacterMovement()->IsMovingOnGround())return;
            Driver->StopRace();
            Driver->bHandsBusy=true;
            Who.Activity=EFogActivity::PickShelf;Who.ActivityNode=Index;
            Who.ActivityTime=Who.ActivityLeft=1.06f;
            return;
        }
    }
    // Calling the aircraft is separate from boarding it once it arrives.
    if(Id==0&&Index>=Fog::West&&Index<=Fog::Air&&!(Index==Fog::Air&&Who.bEcho&&S.AirAt<0))
    {
        if(!SharedRound&&Local&&Local->Page==EFogPage::Field&&Ch->GetCharacterMovement()->IsMovingOnGround()&&
            GateReady(Index,Who)&&OnBoardingPad(Index,Who))
        {
            Who.Exit=Index;Who.Waiting=0.f;BoardingStopUntil=-1.f;
        }
        return;
    }
    if(Index==Fog::Air&&(!Ch->GetCharacterMovement()->IsMovingOnGround()||!OnBoardingPad(Index,Who)))return;
    Ch->MulticastCollect();
    if(auto* C=S.Cache(Index))
    {
        if(Id>0&&C->Contents.IsEmpty()&&!MailAt(Index)&&!C->Equipment&&C->Extras.IsEmpty()){Notify(Id,TEXT("物资已被取走。"));Who.Visited.Add(Index);return;}
        if(C->ClaimedBy>=0&&C->ClaimedBy!=Id){Notify(Id,TEXT("已有行动员正在搜索。"));return;}
        if(!C->bSearched)
        {
            if(Id==0&&!Ch->GetCharacterMovement()->IsMovingOnGround()){Notify(0,TEXT("落地后可以搜索。"));return;}
            C->Opening=0;
            C->ClaimedBy=Id;
            Who.Activity=EFogActivity::Search;Who.ActivityNode=Index;
            Who.ActivityLeft=Who.ActivityTime=C->BeginSearch(MailAt(Index),Who.Module==Fog::Coupler);
            if(Who.ActivityTime==0.f)ProgressSearch(Who,0.f);
            Ch->Cue(TEXT("box"),.27f);
            if(Id>0)return; // ProgressSearch takes care of the completed stop.
        }
        if(Id==0)
        {
            if(C->bSearched)ReadAccess(Id,Index);
            if(C->FallenId>=0){Who.Visited.Add(Index);NextHint=0;}
            if(Local&&Local->Page==EFogPage::Field)Local->ViewPage(EFogPage::Transfer);
            return;
        }
        GatherAtCase(Who,Index);
        return;
    }
    RegisterLine(Who,Index);
    if(Index==Fog::Relay)
    {
        Who.bRelayRead=true;
        if(S.RelayBy<0){S.RelayBy=Id;S.News(S.NameOf(Id)+TEXT(" 接通北线中继"));Ch->Cue(TEXT("seal"),.4f);}
        Notify(Id,TEXT("北线应急口已启用。"));
    }
    else if(Index==Fog::Dispatch)
    {
        if(Who.Order>0)
        {
            Notify(Id,Who.Order==1?TEXT("货单已登记 · 去 B 站"):TEXT("回执 B 已签收"));
            return;
        }
        Who.Order=1;Notify(Id,TEXT("货单已收好，接下来前往 B 站登记。"));
        Ch->Cue(TEXT("paper"),.39f);
    }
    else if(Index==Fog::Receipt)
    {
        if(Who.Order==0){Notify(Id,TEXT("需要先在南线 A 站登记。"));return;}
        if(Who.Order==2){Notify(Id,GateNote(Fog::Train,Who));return;}
        Who.Order=2;
        if(S.TrainAt<0){S.TrainAt=S.Elapsed+24;S.News(TEXT("南线列车 24 秒后抵达。"));}
        Notify(Id,TEXT("回执已登记。成功撤离可得额外报酬。"));
    }
    else if(Index==Fog::Echo)
    {
        if(S.EchoBy>=0){if(!AtDesk(Who))Notify(Id,TEXT("回声匣已取出。"));return;}
        if(S.Decoder<0){S.Decoder=Id;S.News(TEXT("回声舱开始解码。"));Notify(Id,TEXT("解码需 12 秒，请留在 14 米内。"));}
        else if(S.Decode>=12)
        {
            if(!CanTake(Who,-1)){Notify(Id,TEXT("回声匣需要 1 格和 0.7 kg 空间。"));return;}
            Who.bEcho=true;S.EchoBy=Id;ApplyCargo(Who);
            S.News(S.NameOf(Id)+TEXT(" 取得回声匣"));Notify(Id,TEXT("可前往空运坪呼叫接驳，或从任意开放出口撤离。"));
        }
    }
    else if(Index==Fog::Air&&Who.bEcho&&S.AirAt<0)
    {
        S.AirAt=S.Elapsed+14;S.News(TEXT("空运已受理，14 秒后抵达。"));Notify(Id,TEXT("接驳停靠 38 秒 · 登机需 3 秒"));
    }
    else if(Id==0)Notify(0,Prompt());
    Who.Visited.Add(Index);NextHint=0;
}
void AFogRun::FinishSearch(FFogRunner& Who,int32 Single)
{
    const int32 Id=Near(Who);
    auto* C=R().Cache(Id);
    if(!C||C->Contents.IsEmpty()||(!C->bSearched&&(Single<0||!C->CanTakeKind(Who,Single))))return;
    if(!Who.bHasPack){Notify(Who.Id,TEXT("请先装备背包。"));return;}
    const int32 Initial=Who.Value();
    const int Needed=RestockKind(Who);
    // Inspect only this opened container, in reach. A requested part takes
    // precedence over general resale value. Leave the rest in the box.
    if(Single<0&&Needed>=0&&!Who.Count(Needed)&&C->Contents.Contains(Needed)&&CanTake(Who,Needed))Single=Needed;
    int Taken=0;
    bool Discovered=false;
    for(int I=0;I<C->Contents.Num();)
    {
        const int32 Item=C->Contents[I];
        if(Single>=0&&Item!=Single){++I;continue;}
        if(!CanTake(Who,Item))
        {
            if(Who.Id>0&&SwapItem(Who,*C,I))
            {
                ++Taken;
                if(!C->Returned.RemoveSingle(Item))Discovered=true;
                C->Returned.Add(C->Contents[I]);
            }
            ++I;continue;
        }
        Who.Cargo.Add(Item);
        if(!Who.Id)FieldFeed.Collect(R().Elapsed,Item,Fog::Goods(Item).Title,1,Fog::Goods(Item).Value);
        if(!C->Returned.RemoveSingle(Item))Discovered=true;
        C->Contents.RemoveAt(I);
        ApplyCargo(Who);++Taken;
        if(Single>=0)break;
    }
    Who.Visited.Add(Id);Who.Collected+=Taken;
    if(Taken&&Needed>=0&&Who.Count(Needed))
    {
        Who.NextPlan=0;
        UE_LOG(LogTemp,Display,TEXT("FOG_RESTOCK runner=%d wanted=%d source=%d remaining=%d t=%.2f"),Who.Id,Needed,Id,C->Contents.Num(),R().Elapsed);
    }
    if(!Taken){Notify(Who.Id,TEXT("背包装不下，请整理或减重后再取"));return;}
    if(auto* P=Node(Id))P->ShowStock(*C,Id>=Fog::FirstDrop&&!C->bSupply);
    if(Discovered)Stamp(Who,*C);
    Who.Body->Cue(TEXT("bag"),.36f);
    if(Who.Id==0)
    {
        auto& S=R();
        S.LastCache=Id;S.LastGain=Who.Value()-Initial;S.RecentLoot=S.Elapsed;
        if(S.MarkNode==Id&&C->Contents.IsEmpty())Track(S.Contract>=0?6:1);
        if(!S.bManualTrack&&!Who.bMail)
        {
            if(MailAt(Id))Track(7);
            else if(S.bIntroduction&&Id==0&&Who.CountAreas()==1&&S.Contract==0&&S.Chapter==0)
            {
                Track(1);S.bFork=true;
            }
            else if(S.Contract<0)Track(1);
            else Track(6);
        }
        NextHint=0;
    }
    else R().AILoot+=Taken;
}
void AFogRun::Remove(int32 Item,int32 BagTile)
{
    if(!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty()||Item<0||Item>=Fog::Slots)return;
    auto& Me=Player();
    if(!Me.IsActive()||Me.Activity!=EFogActivity::None)return;
    if(BagTile!=INDEX_NONE&&(!Me.Layout.IsValidIndex(BagTile)||Me.Layout[BagTile].Kind!=Item))return;
    if(!Me.Count(Item))return;
    if(Me.Count(Item)<=Me.ProtectedCount(Item)){Notify(0,TEXT("先取消保险仓保护。"));return;}
    if(!Me.Body.IsValid()||!Me.Body->GetCharacterMovement()->IsMovingOnGround()||Me.Body->Transit.IsBusy())
    {Notify(0,TEXT("请在落地后再放下物资。"));return;}
    auto& C=R().Caches.AddDefaulted_GetRef();
    C.Position=Me.Body->FootPoint()-FVector(0,0,2);
    C.Serial=R().NextSerial++;C.Contents.Add(Item);C.Returned.Add(Item);C.bSearched=true;C.Opening=1;
    if(!PlaceDrop(C))
    {
        R().Caches.Pop();--R().NextSerial;
        Notify(0,TEXT("物资仍在背包，请移到空地再放下"));return;
    }
    if(BagTile!=INDEX_NONE)Me.Layout.RemoveAt(BagTile);
    Me.Cargo.RemoveSingle(Item);ApplyCargo(Me);Me.Body->ItemCue(Item,true);
    if(!HasLoad(Me)&&R().Focus==1)Track(0);
    FieldFeed.Collect(R().Elapsed,Item,Fog::Goods(Item).Title,-1,-Fog::Goods(Item).Value,TEXT("件"),TEXT("放在脚边"));
}
void AFogRun::Drop(FFogRunner& Who)
{
    if(Who.bEcho)
    {
        R().EchoBy=-1;Who.bEcho=false;
        R().EchoReportAt=12.f*(1+FMath::FloorToInt(R().Elapsed/12.f));
    }
    auto& C=R().Caches.AddDefaulted_GetRef();
    C.FallenId=Who.Id;
    C.Position=Who.Body->GetCharacterMovement()->IsMovingOnGround()?Who.Body->FootPoint():Who.LastSafe;
    C.Serial=R().NextSerial++;
    if(Who.bMail)
    {
        Who.bMail=false;R().Line.CacheId=C.Serial;
        R().Line.bCheckIn=false;R().Line.Charge=0;
        // No out-of-band message. The next scheduled parcel broadcast
        // updates the public location even if a new carrier never arrives.
    }
    C.Contents=MoveTemp(Who.Cargo);
    C.Extras=MoveTemp(Who.Spares);
    if(auto* Carry=Who.Body->Pack())
    {
        for(int N=Carry->Pieces(ERidgeItem::Canteen);N>0;--N)C.Extras.Add(FogStore::Water);
        for(int N=Carry->Pieces(ERidgeItem::Patch);N>0;--N)C.Extras.Add(FogStore::Patch);
    }
    for(const auto& T:Who.Layout)if(!T.State.Plain())C.ExtraDetails.Emplace(T.Kind,INDEX_NONE,false,T.State);
    Who.Layout.Reset();
    if(Who.bMagazine&&!Who.bLoanMagazine)C.AddExtra(Who.MountedSupply(FogStore::Primary),FFogSpec::Magazine(Who.LoadedLayers));
    if(Who.Worn.Rank[FogStore::SideSlot]>0)
    {
        C.AddExtra(FogStore::Kind(FogStore::SideSlot,Who.Worn.Rank[FogStore::SideSlot]),Who.Worn.Details[FogStore::SideSlot]);
        Who.Worn.Rank[FogStore::SideSlot]=0;
        Who.Worn.Details[FogStore::SideSlot]={};
        if(Who.Body.IsValid())Who.Body->FitSidearm(0,false);
    }
    if(Who.Worn.Rank[FogStore::OtherPrimary]>0)
        C.AddExtra(FogStore::Kind(FogStore::Primary,Who.Worn.Rank[FogStore::OtherPrimary]),Who.Worn.Details[FogStore::OtherPrimary]);
    if(Who.OtherMagazine>=0&&!Who.bOtherLoan)C.AddExtra(Who.OtherMagazine,FFogSpec::Magazine(Who.OtherLayers));
    Who.OtherMagazine=INDEX_NONE;Who.LoadedLayers=Who.OtherLayers=0;Who.bOtherLoan=false;
    C.FallenRig=Who.Worn.Rank[FogStore::Rig];
    C.Rating.Pouches=MoveTemp(Who.Worn.Pouches);
    C.Rating.PocketCells=MoveTemp(Who.Worn.PocketCells);
    C.Rating.PocketLayers=MoveTemp(Who.Worn.PocketLayers);
    if(C.Rating.PocketCells.Num()!=C.Rating.Pouches.Num())
    {
        const auto Pockets=C.FallenCarrier().PocketGrid();
        C.Rating.PocketCells.Reset();
        for(const auto& T:Pockets.Tiles)C.Rating.PocketCells.Add(T.Cell);
    }
    for(int I=0;I<FogStore::Safe;++I)
    {
        if(Who.Worn.Rank[I]<=0)continue;
        C.Equipment|=1<<I;C.Rating.Rank[I]=Who.Worn.Rank[I];C.Rating.Details[I]=Who.Worn.Details[I];
    }
    Who.Worn=FFogEquipment{};Who.bMagazine=false;Who.Charge=0;
    if(auto* P=PlaceDrop(C))P->BeginFall(C,*Who.Body.Get(),Who.FallPush);
}
void AFogRun::Action(int32 Id,EFogActivity Kind,int32 ExactMag)
{
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& Who=R().Runners[Id];
    auto* Ch=Who.Body.Get();
    if(!Ch||!Who.IsActive()||Who.Activity!=EFogActivity::None||Ch->Transit.IsBusy())return;
    if(Kind==EFogActivity::Mend){BeginCare(Id);return;}
    if(Kind==EFogActivity::Charge)
    {
        if(!Who.Condition.Sim.S.Abilities().bReload){Notify(Id,TEXT("手臂受限，无法换匣。"));return;}
        if(!Who.bEquipped){Notify(Id,TEXT("请先在箱内装备步枪。"));return;}
        const bool Explicit=ExactMag!=INDEX_NONE;
        if(Explicit&&(!Who.Worn.Pouches.IsValidIndex(ExactMag)||!FogStore::FitsWell(Who.Worn.GunAt(FogStore::Primary),Who.Worn.Pouches[ExactMag])||Who.bLoanMagazine))
        {Notify(Id,TEXT("这个弹匣暂时不能换入。"));return;}
        if(!Explicit&&Who.NextSupply>=0&&!Who.Worn.Pouches.Contains(Who.NextSupply))
        {Who.NextSupply=INDEX_NONE;Notify(Id,TEXT("所选备用匣已移动，请重新选择。"));return;}
        const int M=Explicit?ExactMag:Who.ReadyMag();
        const int Spare=M<0?0:FogStore::Rounds(Who.Worn.Pouches[M]);
        if(!Explicit&&Who.NextSupply<0&&Spare<=Who.Charge)
        {Notify(Id,TEXT("没有可替换的弹匣。备有散装弹时按 R 压弹。"));return;}
        if(M<0||(!Explicit&&Who.NextSupply>=0&&(Who.bLoanMagazine||Who.Worn.Pouches[M]!=Who.NextSupply))||
           !StartMagazine(Who,M))Notify(Id,TEXT("快取区没有适配的已装弹弹匣。"));
    }
}
void AFogRun::Tool(int32 Id)
{
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& Who=R().Runners[Id];
    if(!Who.IsActive()||!Who.Body.IsValid())return;
    if(!Who.bEquipped){Notify(Id,TEXT("需先装备步枪。"));return;}
    if(Fog::Quiet(R())){Notify(Id,TEXT("浓雾静默中，暂时无法扫描。"));return;}
    if(Who.ToolReady>R().Elapsed){Notify(Id,TEXT("扫描器冷却中。"));return;}
    Who.ToolReady=R().Elapsed+(Who.Module==Fog::Scope?17.f:32.f)*(Id==0&&Voyage->Ledger.LineRuns>=2?.75f:1.f);
    Who.Body->Cue(TEXT("tick"),.46f,.86f);
    if(Id==0)
    {
        R().LastPing=R().Elapsed;
        if(Who.Body->ActionDistance>28.f)Who.Body->LastCast=Who.Body->Clock();
        Notify(0,Who.Module==Fog::Scope?TEXT("长波扫描    /    36 米内物资显示 14 秒"):TEXT("扫描    /    附近物资显示 8 秒"));
    }
    ++R().Actions;
}
