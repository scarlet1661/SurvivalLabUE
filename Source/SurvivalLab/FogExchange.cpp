#include "FogRun.h"
#include "FogCareer.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"

int32 AFogRun::Near(const FFogRunner& Who,bool bIncludeExits)const
{
    if(!Who.Body.IsValid())return -1;
    const FVector Feet=Who.Body->FootPoint();
    int32 Result=-1;double Best=DBL_MAX;
    const int Pinned=Who.Id==0&&Local&&Local->Page==EFogPage::Transfer?Local->SearchId:INDEX_NONE;
    for(const auto& Pair:Points)
    {
        const int32 I=Pair.Key;
        if(Pinned>=0&&I!=Pinned)continue;
        const bool Exit=I>=Fog::West&&I<=Fog::Air;
        if(I==Fog::Shuttle||(Exit&&!bIncludeExits))continue;
        if(I>=Fog::FirstDrop&&I!=Pinned)
        {
            const auto* Bin=R().Cache(I);
            if(!Bin||(Bin->Contents.IsEmpty()&&!Bin->Equipment&&Bin->Extras.IsEmpty()&&!MailAt(I)))continue;
        }
        FVector At=Pair.Value->GetActorLocation();
        const double Range=FVector::Dist2D(Feet,At);
        if(Range>(Exit?168.:181.)||FMath::Abs(At.Z-Feet.Z)>84||Range>=Best)continue;
        if(!Exit)
        {
            // Stop a prompt from reaching through a solid partition.
            FHitResult Occlusion;
            if(GetWorld()->LineTraceSingleByChannel(Occlusion,Feet+FVector(0,0,90),At+FVector(0,0,94),
                ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(FogReach),false,Who.Body.Get()))&&
                FVector::Dist2D(Occlusion.ImpactPoint,At)>82)continue;
        }
        Best=Range;Result=I;
    }
    return Result;
}
int32 AFogRun::NearestGate(const FFogRunner& Who)const
{
    int32 Best=Fog::West;float Score=FLT_MAX;
    for(int32 I=Fog::West;I<=Fog::Air;++I)
    {
        if(!Open(I,Who))continue;
        const float Cost=FVector::Dist2D(Who.Body->GetActorLocation(),Spot(I))/370.f+GateTime(I);
        if(I==Fog::Train&&R().Elapsed+Cost>=R().TrainAt+60.f)continue;
        if(I==Fog::Air&&R().Elapsed+Cost>=R().AirAt+38.f)continue;
        if(Cost<Score){Score=Cost;Best=I;}
    }
    return Best;
}
float AFogRun::GateTime(int32 Gate)const
{
    return Gate==Fog::Air?3.f:Gate==Fog::North||Gate==Fog::Train?4.f:7.f;
}
bool AFogRun::Open(int32 Gate,const FFogRunner& Who)const
{
    const auto& S=R();
    switch(Gate)
    {
        case Fog::West:return CanLeaveHome(Who);
        case Fog::East:return true;
        case Fog::North:return S.RelayBy>=0;
        case Fog::Train:return Who.Order==2&&S.TrainAt>=0&&S.Elapsed>=S.TrainAt&&S.Elapsed<S.TrainAt+60;
        case Fog::Air:return Who.bEcho&&S.AirAt>=0&&S.Elapsed>=S.AirAt&&S.Elapsed<S.AirAt+38;
    }
    return false;
}
FString AFogRun::GateNote(int32 Gate,const FFogRunner& Who)const
{
    const auto& S=R();
    if(Open(Gate,Who))
    {
        if(Gate==Fog::Train)return TEXT("停靠中  ")+Fog::Time(S.TrainAt+60-S.Elapsed);
        if(Gate==Fog::Air)return TEXT("停留中  ")+Fog::Time(S.AirAt+38-S.Elapsed);
        if(Gate==Fog::West&&!S.bIntroduction)return TimeLeft()<=90.f?TEXT("应急放行"):TEXT("已满足条件");
        return Gate==Fog::North?TEXT("中继已连接"):TEXT("常开");
    }
    if(Gate==Fog::North)return TEXT("需开启中继台");
    if(Gate==Fog::West)
        return S.Freight==0?TEXT("需在两区取货"):S.Freight==1?TEXT("需南线回执 B"):TEXT("北线登记且货物 ≤ 8 kg");
    if(Gate==Fog::Train)
    {
        if(Who.Order<2)return Who.Order==0?TEXT("先登记南线货单 A"):TEXT("需登记回执 B");
        if(S.TrainAt>S.Elapsed)return TEXT("到站  ")+Fog::Time(S.TrainAt-S.Elapsed);
        return TEXT("列车已离站");
    }
    if(Gate==Fog::Air)
    {
        if(!Who.bEcho)return TEXT("需携带回声匣");
        if(S.AirAt<0)return TEXT("F  呼叫空运");
        return S.AirAt>S.Elapsed?TEXT("抵达  ")+Fog::Time(S.AirAt-S.Elapsed):TEXT("空运已离场");
    }
    return TEXT("未开放");
}
int32 AFogRun::Objective()const
{
    auto& S=R();
    const auto& Me=Player();
    if(S.MarkNode>=0)return S.MarkNode;
    switch(S.Focus)
    {
        case 1:return NearestGate(Me);
        case 7:return LineTarget(Me);
        case 2:return Me.bRelayRead?Fog::North:Fog::Relay;
        case 3:if(Me.Order==2&&S.TrainAt>=0&&S.Elapsed>S.TrainAt+56)return NearestGate(Me);
            return Me.Order==0?Fog::Dispatch:Me.Order==1?Fog::Receipt:Fog::Train;
        case 4:if((Me.bEcho&&S.AirAt>=0&&S.Elapsed>S.AirAt+35)||(!Me.bEcho&&S.EchoBy>=0))return HasLoad(Me)?NearestGate(Me):Assignment();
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
        if(C.ClaimedBy>0||(C.Contents.IsEmpty()&&!(C.Equipment&Me.MissingGear())))continue;
        if(!Me.bHasPack&&!(C.Equipment&Fog::FieldPack))continue;
        const double Dist=FVector::DistSquared2D(Me.Body->GetActorLocation(),C.Position);
        if(Dist<D){D=Dist;Best=C.Serial;}
    }
    return Best>=0?Best:NearestGate(Me);
}
FString AFogRun::Prompt()const
{
    const auto& Ch=Player();
    if(Ch.Activity==EFogActivity::Transcribe)return R().MapId?TEXT("拓印回执     F  取消"):TEXT("抄录频段     F  取消");
    if(Ch.Activity==EFogActivity::Search)return TEXT("搜索中     F  取消");
    if(Ch.Activity==EFogActivity::Mend)return TEXT("正在急救");
    if(Ch.Activity==EFogActivity::SwitchPrimary)return TEXT("切换主武器");
    if(Ch.Activity==EFogActivity::Charge)return TEXT("更换弹匣");
    const int32 Id=Near(Ch);
    if(Id<0)return WatchPrompt();
    if(auto* Case=R().Cache(Id))
    {
        if(Case->bSearched&&Case->ClaimedBy<0&&(Case->Equipment&Ch.MissingGear()))
        {
            const int Found=Case->Equipment&Ch.MissingGear();
            const auto* What=Found==Fog::FieldSet?TEXT("枪和背包"):Found==Fog::FieldPack?TEXT("背包"):Found==Fog::LinkUnit?TEXT("步枪"):TEXT("可用装备");
            return FString::Printf(TEXT("F    装备%s%s    /    G 挑选"),What,Case->Contents.Num()&&(Ch.bHasPack||(Found&Fog::FieldPack))?TEXT("并收取"):TEXT(""));
        }
        if(MailAt(Id))
        {
            if(Case->ClaimedBy>0)return TEXT("有人正在搜索中转箱");
            if(!Case->bSearched)return TEXT("F    搜索    /    橙色中转箱");
            if(Case->Contents.IsEmpty())return {};
            return TEXT("F  收取普通物资     /     G  挑选");
        }
        if(Case->Contents.IsEmpty()&&Case->bSearched)return Case->Equipment||Case->Extras.Num()?TEXT("G    挑选剩余装备"):TEXT("已取空");
        if(Case->bSearched&&!Ch.bHasPack)return TEXT("未找到背包    /    M 追踪附近物资");
        if(Case->ClaimedBy>0)return TEXT("其他行动员正在搜索");
        if(!Case->bSearched)return TEXT("F    搜索  /  ")+Fog::Site(Id);
        return FString::Printf(TEXT("F    收取 %d 件   ·   %d CR     /     G  挑选"),Case->Contents.Num(),Case->Worth());
    }
    if(Ch.bMail&&!R().Line.bVerified&&Id==Fog::NextDesk(R(),Ch))
    {
        if(R().Line.bCheckIn)return {};
        return Id==Fog::Dispatch?TEXT("F    南线 A 登记     /    前往 B 站"):Id==Fog::Receipt?
            TEXT("F    提交回执并核验"):Id==Fog::Echo?TEXT("F    同步回声记录"):TEXT("F    给中继台接电");
    }
    if(Id==Fog::Relay)return R().RelayBy<0?TEXT("F    开启中继台"):!Ch.bRelayRead?TEXT("F    确认北线中继"):TEXT("北线已登记");
    if(Id==Fog::Dispatch)return Ch.Order==0?TEXT("F    登记南线货单 A"):TEXT("货单已登记");
    if(Id==Fog::Receipt)return Ch.Order==1?TEXT("F    提交回执 B"):Ch.Order==0?TEXT("先在 A 站登记"):TEXT("联运已登记");
    if(Id==Fog::Echo)
    {
        if(R().EchoBy>=0)return Ch.bEcho?TEXT("已取得回声匣"):TEXT("回声匣已取走");
        if(R().Decoder<0)return TEXT("F    解码回声舱");
        return R().Decode<12?TEXT("解码中     留在 14 m 内"):TEXT("F    取回回声匣");
    }
    if(Open(Id,Ch)&&!HasLoad(Ch))return TEXT("先取一件物资或完成委托");
    return Fog::Site(Id)+TEXT("   /   ")+GateNote(Id,Ch);
}
void AFogRun::Abort(FFogRunner& Who)
{
    if(auto* C=R().Cache(Who.ActivityNode);C&&C->ClaimedBy==Who.Id)C->ClaimedBy=-1;
    if(Who.Activity==EFogActivity::Transcribe&&Who.Body.IsValid())Who.Body->Pose.DeskReach=0;
    if(Who.Activity==EFogActivity::SwitchPrimary&&Who.Body.IsValid())Who.Body->Pose.DrawPhase=-1.f;
    if(Who.Activity==EFogActivity::Charge&&Who.Body.IsValid())
    {
        // A cancelled exchange never commits. Return the hand along its current path.
        auto* Ch=Who.Body.Get();
        Ch->IncomingMagazine=Ch->WornMagazine;
        Ch->bReturningMagazine=Ch->Pose.ReloadPhase>=0.f;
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
        const bool Room=!Me.bHasPack||FitsExtra(Me,FogStore::Belt);
        Me.bEquipped=true;UpdateCapacity(Me);
        if(Room&&Bag->Change(ERidgeItem::Scanner,1))
        {
            Me.Worn.Rank[FogStore::Primary]=C->Rank(FogStore::Primary);
            Me.Worn.Details[FogStore::Primary]=C->Rating.Details[FogStore::Primary];
            C->Rating.Details[FogStore::Primary]={};C->Equipment&=~Fog::LinkUnit;
            Bag->bScanner=true;
            // The case contains real, finite magazines. Move only the ones we can carry.
            LoadMag(Me);
            for(int I=0;I<C->Extras.Num();)
            {
                const int K=C->Extras[I];
                if(!FogStore::IsMag(K)||!ReadyAmmo(Me,K)){++I;continue;}
                C->Extras.RemoveAt(I);
                if(!Me.bMagazine)LoadMag(Me);
            }
        }
        else
        {
            Me.bEquipped=false;UpdateCapacity(Me);
            Notify(0,TEXT("步枪的随身弹袋需要连续 2 格。"));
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
void AFogRun::Use(int32 Id)
{
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& Who=R().Runners[Id];
    auto* Ch=Who.Body.Get();
    if(!Who.IsActive()||!Ch||Ch->Transit.IsBusy())return;
    if(Who.Activity!=EFogActivity::None){Abort(Who);Notify(Id,TEXT("操作已取消。"));return;}
    const int32 Index=Near(Who);
    auto& S=R();
    if(Id==0&&Index<0&&Transcribe())return;
    if(Index<0){Notify(Id,TEXT("靠近物资箱或终端再按 F。"));return;}
    Ch->MulticastCollect();
    if(auto* C=S.Cache(Index))
    {
        if(Id==0&&C->bSearched&&C->ClaimedBy<0)NoteSearch();
        if(C->Contents.IsEmpty()&&!MailAt(Index)&&!C->Equipment&&C->Extras.IsEmpty()){Notify(Id,TEXT("物资已被取走。"));Who.Visited.Add(Index);return;}
        if(C->ClaimedBy>=0&&C->ClaimedBy!=Id){Notify(Id,TEXT("已有行动员正在搜索。"));return;}
        if(!C->bSearched)
        {
            C->ClaimedBy=Id;
            Who.Activity=EFogActivity::Search;Who.ActivityNode=Index;
            Who.ActivityLeft=Who.ActivityTime=Who.Module==Fog::Coupler?.442f:.68f;
            Ch->Cue(TEXT("box"),.27f);
        }
        else
        {
            const bool Equipped=Id==0&&EquipFound(Index,Fog::AllGear);
            if(Id==0&&!Equipped&&C->Contents.IsEmpty()&&!MailAt(Index)&&(C->Equipment||C->Extras.Num()))
            {Notify(0,TEXT("按 G 挑选装备和弹药。"));return;}
            if(!Who.bHasPack)
            {
                if(!Equipped)Notify(Id,TEXT("需要背包，可在地图追踪附近物资。"));
                return;
            }
            if(MailAt(Index)&&(Id>0||(!Equipped&&C->Contents.IsEmpty())))TakeMail(Who,Index);
            if(C->Contents.Num()>0)FinishSearch(Who);
        }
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
        Who.Order=FMath::Max(Who.Order,1);Notify(Id,TEXT("货单已收好，接下来前往 B 站登记。"));
        Ch->Cue(TEXT("paper"),.39f);
    }
    else if(Index==Fog::Receipt)
    {
        if(Who.Order==0){Notify(Id,TEXT("需要先在南线 A 站登记。"));return;}
        Who.Order=2;
        if(S.TrainAt<0){S.TrainAt=S.Elapsed+24;S.News(TEXT("南线列车 24 秒后抵达。"));}
        Notify(Id,TEXT("回执已登记。成功撤离可得额外报酬。"));
    }
    else if(Index==Fog::Echo)
    {
        if(S.EchoBy>=0){if(!AtDesk(Who))Notify(Id,TEXT("回声匣已取出。"));return;}
        if(S.Decoder<0){S.Decoder=Id;S.News(TEXT("回声舱开始解码。"));Notify(Id,TEXT("解码需 12 秒，请留在 14 m 内。"));}
        else if(S.Decode>=12)
        {
            if(!CanTake(Who,-1)){Notify(Id,TEXT("回声匣需要 1 格和 0.7 kg 空间。"));return;}
            Who.bEcho=true;S.EchoBy=Id;ApplyCargo(Who);
            S.News(S.NameOf(Id)+TEXT(" 取得回声匣"));Notify(Id,TEXT("可前往空运坪呼叫接驳，或从任意开放出口撤离。"));
        }
    }
    else if(Index==Fog::Air&&Who.bEcho&&S.AirAt<0)
    {
        S.AirAt=S.Elapsed+14;S.News(TEXT("空运已受理，14 秒后抵达。"));Notify(Id,TEXT("接驳机停留 38 秒，请留在圈内。"));
    }
    else if(Id==0)Notify(0,Prompt());
    Who.Visited.Add(Index);NextHint=0;
}
void AFogRun::FinishSearch(FFogRunner& Who,int32 Single)
{
    const int32 Id=Near(Who);
    auto* C=R().Cache(Id);
    if(!C||!C->bSearched||C->Contents.IsEmpty())return;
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
    if(!Taken){Notify(Who.Id,TEXT("背包空间不足，按 Tab 整理。"));return;}
    if(auto* P=Node(Id))P->ShowStock(*C,Id>=Fog::FirstDrop&&!C->bSupply);
    if(Discovered)Stamp(Who,*C);
    Who.Body->Cue(TEXT("bag"),.36f);
    if(Who.Id==0)
    {
        Notify(0,FString::Printf(TEXT("已装入 %d 件    /    估值 %d CR，撤离后入库"),Taken,Who.Value()-Initial));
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
        Notify(0,TEXT("无法放下物资，物品仍在背包。"));return;
    }
    if(BagTile!=INDEX_NONE)Me.Layout.RemoveAt(BagTile);
    Me.Cargo.RemoveSingle(Item);ApplyCargo(Me);Me.Body->ItemCue(Item,true);
    if(!HasLoad(Me)&&R().Focus==1)Track(0);
    Notify(0,TEXT("物资放回脚边，可按 F 取回。"));
}
void AFogRun::Drop(FFogRunner& Who)
{
    if(Who.bEcho){R().EchoBy=-1;Who.bEcho=false;}
    if(Who.Cargo.IsEmpty()&&!Who.bMail&&Who.Worn.Empty()&&Who.Spares.IsEmpty()&&!Who.bMagazine)return;
    auto& C=R().Caches.AddDefaulted_GetRef();
    C.Position=Who.Body->GetCharacterMovement()->IsMovingOnGround()?Who.Body->FootPoint():Who.LastSafe;
    C.Serial=R().NextSerial++;
    if(Who.bMail)
    {
        Who.bMail=false;R().Line.CacheId=C.Serial;
        R().Line.bCheckIn=false;R().Line.Charge=0;
        R().News(TEXT("中转箱落地，可重新接力"));
        Notify(0,TEXT("橙箱已落地    /    8  追踪"));
        NextHint=0;
    }
    C.Contents=MoveTemp(Who.Cargo);
    C.Extras=MoveTemp(Who.Spares);
    for(const auto& T:Who.Layout)if(!T.State.Plain())C.ExtraDetails.Emplace(T.Kind,INDEX_NONE,false,T.State);
    Who.Layout.Reset();
    if(Who.bMagazine&&!Who.bLoanMagazine)C.Extras.Add(FogStore::Supply(Who.LoadedType,Who.Charge));
    if(Who.Worn.Rank[FogStore::OtherPrimary]>0)
        C.AddExtra(FogStore::Kind(FogStore::Primary,Who.Worn.Rank[FogStore::OtherPrimary]),Who.Worn.Details[FogStore::OtherPrimary]);
    if(Who.OtherMagazine>=0&&!Who.bOtherLoan)C.Extras.Add(Who.OtherMagazine);
    Who.OtherMagazine=INDEX_NONE;Who.bOtherLoan=false;
    C.Extras.Append(Who.Worn.Pouches);
    for(int I=0;I<FogStore::Safe;++I)
    {
        if(Who.Worn.Rank[I]<=0)continue;
        C.Equipment|=1<<I;C.Rating.Rank[I]=Who.Worn.Rank[I];C.Rating.Details[I]=Who.Worn.Details[I];
    }
    Who.Worn=FFogEquipment{};Who.bMagazine=false;Who.Charge=0;
    C.bSearched=true;C.Opening=1;
    PlaceDrop(C);
}
void AFogRun::Action(int32 Id,EFogActivity Kind)
{
    if(!bReady||R().bEnded||!R().Runners.IsValidIndex(Id))return;
    auto& Who=R().Runners[Id];
    auto* Ch=Who.Body.Get();
    if(!Ch||!Who.IsActive()||Who.Activity!=EFogActivity::None||Ch->Transit.IsBusy())return;
    if(Kind==EFogActivity::Mend)
    {
        if(Who.Link>99){Notify(Id,TEXT("生命值已满。"));return;}
        if(!Ch->Pack()->Pieces(ERidgeItem::Patch)){Notify(Id,TEXT("急救包已用完。"));return;}
        Who.ActivityLeft=Who.ActivityTime=1.5f;Ch->Cue(TEXT("unzip"),.23f);
    }
    else if(Kind==EFogActivity::Charge)
    {
        if(!Who.bEquipped){Notify(Id,TEXT("请先在箱内装备步枪。"));return;}
        if(Who.NextSupply>=0&&!Who.Worn.Pouches.Contains(Who.NextSupply))
        {Who.NextSupply=INDEX_NONE;Notify(Id,TEXT("所选备用匣已移动，请重新选择。"));return;}
        if(Who.Charge>=12&&Who.NextSupply<0)return;
        const int M=Who.ReadyMag();
        const int Spare=M<0?0:FogStore::Rounds(Who.Worn.Pouches[M]);
        const bool Loose=Who.Worn.Pouches.ContainsByPredicate([&](int K)
        {return FogStore::IsBox(K)&&(!Who.Charge||FogStore::Family(K)==Who.LoadedType);});
        if(Who.NextSupply<0&&Spare<=Who.Charge&&!(Loose&&((Who.bMagazine&&!Who.bLoanMagazine)||M>=0)))
        {Notify(Id,TEXT("快取区没有可用弹药。按 G 搜取补给。"));return;}
        // Resolve the appearance on a value copy using the real inventory rules.
        // Only the completion event is allowed to consume the selected item.
        auto Preview=Who;
        if(!LoadMag(Preview)){Notify(Id,TEXT("快取区没有可用弹药。按 G 搜取补给。"));return;}
        Ch->WornMagazine=Who.bMagazine?Who.LoadedType:INDEX_NONE;
        Ch->IncomingMagazine=Preview.LoadedType;
        Ch->bReturningMagazine=false;
        Ch->Pose.ReloadPhase=0.f;
        if(Id==0&&Local)Local->MessageEnd=0;
        Who.ActivityLeft=Who.ActivityTime=Who.Module==Fog::Coupler?.8f:1.23f;Ch->Cue(TEXT("links"),.32f);
    }
    else return;
    Who.Activity=Kind;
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
        Notify(0,Who.Module==Fog::Scope?TEXT("长波扫描    /    36 m 内物资显示 14 秒"):TEXT("扫描    /    附近物资显示 8 秒"));
    }
    ++R().Actions;
}
