#include "FogRecord.h"
#include "FogFitNote.h"

bool FFogGunTarget::Preview(int32 Socket,const FFogTile* Incoming,FFogGunTarget& Result)const
{
    using namespace FogStore;
    if(Carrier())
    {
        Result=*this;
        auto& Armor=Result.Piece.State;
        if(Socket==Count&&!Incoming)Swap(Armor.Front,Armor.Back);
        else
        {
            if(Socket<0||Socket>1||(Incoming?(!Matches(Socket,Incoming->Kind)||!Incoming->State.Valid(Incoming->Kind)):Installed(Socket)<0))return false;
            auto& Insert=Socket?Armor.Back:Armor.Front;
            Insert={};
            if(Incoming){Insert.Rank=Incoming->Kind-Plates+1;Insert.Wear=Incoming->State.Wear;}
        }
        return Armor.Valid(Piece.Kind);
    }
    const bool Short=IsSidearm(Piece.Kind);
    if(Socket<0||Socket>=Count||(Short?Socket!=Well:!IsGear(Piece.Kind)||SlotOf(Piece.Kind)!=Primary)||
        (Incoming?(!Matches(Socket,Incoming->Kind)||!Incoming->State.Valid(Incoming->Kind)):Installed(Socket)<0))return false;
    Result=*this;
    auto& Detail=Result.Piece.State;
    if(Socket==Well)
    {
        Result.Shell=Detail.Seated=Incoming?Incoming->Kind:Short?FFogSpec::UnsetWell:INDEX_NONE;
        Result.Order=Detail.SeatedLayers=Incoming?Incoming->State.Layers:0;
    }
    else if(Socket==Glass)Detail.Sight=Incoming?Incoming->Kind-Lenses+1:0;
    else if(!Detail.SetPart(Socket,Incoming?1+(Incoming->Kind-Fittings)%2:0))return false;
    return Detail.Valid(Piece.Kind);
}

bool UFogVoyage::InspectRifle(int32 Row,int32 Mount,FFogGunTarget& Out)const
{
    using namespace FogStore;
    if(Suspended()||!CanEditWatch()||DeskPack.Goal)return false;
    FFogGunTarget Source;
    if(Mount==INDEX_NONE)
    {
        if(!Ledger.Shelves.IsValidIndex(Row))return false;
        const auto& Tile=Ledger.Shelves[Row];
        if((!IsSidearm(Tile.Kind)&&(!IsGear(Tile.Kind)||(SlotOf(Tile.Kind)!=Primary&&SlotOf(Tile.Kind)!=Vest)))||!LockerItems().Contains(Tile))return false;
        Source.Piece=Tile;
        Source.Shell=Tile.State.Seated;Source.Order=Tile.State.SeatedLayers;
    }
    else
    {
        if((Mount!=Primary&&Mount!=OtherPrimary&&Mount!=SideSlot)||Selected.Borrowed()||Selected.Rank[Mount]<=0)return false;
        Source.Piece=FFogTile(Kind(Mount,Selected.Rank[Mount]),Mount,false,Selected.Details[Mount]);
        if(Ledger.Returns)
        {
            if(!Ledger.Wearing.Gear.Contains(Source.Piece))return false;
        }
        else
        {
            // A first deployment is a reversible reservation, not another gun.
            const auto Match=[&](const FFogTile& T){return T.Kind==Source.Piece.Kind&&T.State==Source.Piece.State;};
            int Index=INDEX_NONE;
            for(int I=0;I<FitClaims.Num();++I)if(Match(FitClaims[I]))
            {
                Index=I;
                if(Mount==Primary)break;
            }
            if(Index<0||!Ledger.Shelves.Contains(FitClaims[Index]))return false;
            Source.Piece=FitClaims[Index];
        }
        Source.Mount=Mount;
        Source.Shell=Selected.Attached(Mount);Source.Order=Selected.AttachedOrder(Mount);
    }
    Source.Revision=Ledger.Revision;
    Out=Source;
    return true;
}

bool UFogVoyage::RefitRifle(FFogGunTarget& Target,int32 Socket,const FFogTile* Incoming,EFogMagOrigin Origin,FString* PreviewIssue)
{
    using namespace FogStore;
    FString& Feedback=PreviewIssue?*PreviewIssue:Report;
    auto Reject=[&](const TCHAR* Why){Feedback=Why;return false;};
    FFogGunTarget Current,After;
    if(Target.bInPack||Target.Revision!=Ledger.Revision||
        !InspectRifle(Ledger.Shelves.IndexOfByKey(Target.Piece),Target.Mount,Current)||!(Target==Current))
        return Reject(TEXT("装备已移动，请重新打开。"));
    const bool Staged=Origin!=EFogMagOrigin::Shelf;
    const bool Pocket=Origin==EFogMagOrigin::Pocket;
    if(Suspended()||DeskPack.Goal)return Reject(TEXT("请先结束当前动作。"));
    int Row=Incoming?Ledger.Shelves.IndexOfByKey(*Incoming):INDEX_NONE;
    int At=INDEX_NONE;
    if(Staged)
    {
        if(!Incoming||Socket!=FFogGunTarget::Well||Target.Mount<0)return Reject(TEXT("请拖到已装备的武器。"));
        const auto Ready=Selected.PocketGrid();
        const auto& Items=Pocket?Ready.Tiles:Selected.Packed;
        At=Items.IndexOfByKey(*Incoming);
        if(At<0)return Reject(TEXT("弹匣已移动，请重新选择。"));
        if(!Ledger.Returns)
        {
            // Before the first return, every carried tile is a reservation.
            // Use its position in RefreshClaims, including identical twins.
            int Claim=At+(Pocket?0:Ready.Tiles.Num());
            for(int Rank:Selected.Rank)Claim+=int(Rank>0);
            if(!FitClaims.IsValidIndex(Claim)||FitClaims[Claim].Kind!=Incoming->Kind||
                FitClaims[Claim].State!=Incoming->State)return Reject(TEXT("预留弹匣已变化。"));
            Row=Ledger.Shelves.IndexOfByKey(FitClaims[Claim]);
            if(Row<0)return Reject(TEXT("预留弹匣已移动。"));
        }
    }
    else if(Incoming&&(Row<0||!LockerItems().Contains(*Incoming)))return Reject(TEXT("物品已移动，请重新选择。"));
    if(Socket==FFogGunTarget::Well&&Incoming)
        if(const TCHAR* Why=WellIssue(Current.Piece.Kind,Incoming->Kind))return Reject(Why);
    if(!Current.Preview(Socket,Incoming,After))return Reject(TEXT("无法装入此栏。"));
    const int Old=Current.Installed(Socket);
    const bool Reverse=Current.Carrier()&&Socket==FFogGunTarget::Count;
    const auto Returned=Current.Removed(Socket);
    const int64 Order=Returned.Layers;
    if(Current.Carrier()?After.Piece==Current.Piece:Incoming&&Incoming->Kind==Old&&Incoming->State.Layers==Order)
        return Reject(TEXT("已经装有相同物品。"));

    auto Next=Ledger;
    const bool Carried=Target.Mount!=INDEX_NONE;
    const bool Worn=Carried&&Ledger.Returns>0;
    const int Shelf=Ledger.Shelves.IndexOfByKey(Current.Piece);
    auto* Gun=Worn?Next.Wearing.At(Target.Mount):Next.Shelves.IsValidIndex(Shelf)?&Next.Shelves[Shelf]:nullptr;
    if(!Gun||*Gun!=Current.Piece)return Reject(TEXT("装备已移位。"));
    Gun->State=After.Piece.State;
    // Returned weapons may still own the separate v9+ hand/back magazine.
    // Move it out exactly once when changing to a self-contained weapon.
    if(Carried&&Target.Mount!=SideSlot&&Socket==FFogGunTarget::Well)
    {
        const bool Main=Target.Mount==Primary;
        const int Before=Main?Selected.MainShell:Selected.ReserveShell;
        if(Before>=0)
        {
            if(!Worn||Before!=Old||Next.Count(Before)<=0)return Reject(TEXT("弹匣已移动。"));
            --Next.Units(Before);
        }
        if(Worn)
        {
            (Main?Next.Wearing.Hand:Next.Wearing.Back)=FFogEquipment::AutoLoad;
            (Main?Next.Wearing.HandLayers:Next.Wearing.BackLayers)=0;
        }
    }
    auto Fit=Selected;
    if(Staged)
    {
        if(Pocket)
        {
            if(Old<0)Fit.RemovePocket(At);
            else {Fit.Pouches[At]=Old;Fit.SetLayers(At,Order);}
        }
        else
        {
            if(Old<0)Fit.Packed.RemoveAt(At);
            else {Fit.Packed[At].Kind=Old;Fit.Packed[At].State=Returned;}
            if(const FString Issue=FogFitNote::PackProblem(Fit,Next);!Issue.IsEmpty()){Feedback=Issue;return false;}
        }
    }
    if(Incoming)
    {
        if(Next.Count(Incoming->Kind)<=0)return Reject(TEXT("库存数量已变化。"));
        --Next.Units(Incoming->Kind);
        if(Staged&&Worn)
        {
            auto& Items=Pocket?Next.Wearing.Pockets:Next.Wearing.Packed;
            if(!Items.IsValidIndex(At)||Items[At]!=*Incoming)return Reject(TEXT("随身物品已变化。"));
            if(Old>=0){Items[At].Kind=Old;Items[At].State=Returned;++Next.Units(Old);}
            else Items.RemoveAt(At);
        }
        else if(Old>=0)
        {
            // All magazines occupy the same 1x2 footprint, even when turned.
            auto& Cell=Next.Shelves[Row];
            Cell.Kind=Old;Cell.State=Returned;
            ++Next.Units(Old);
        }
        else Next.Shelves.RemoveAt(Row);
    }
    else if(!Reverse&&(Old<0||!Next.Deposit(Old,Returned)))return Reject(TEXT("储物柜放不下卸下的物品"));
    Next.Arrange();
    if(Next.Waiting()>Ledger.Waiting()||!Next.Placed())return Reject(TEXT("储物柜空间不足，已保留原装配"));
    if(!Worn&&!Next.Shelves.Contains(After.Piece))return Reject(TEXT("原格位被占用，已保留原装配。"));
    if(PreviewIssue)
    {
        if(bWriteBlocked)return Reject(TEXT("库存暂不可改动"));
        PreviewIssue->Reset();
        return true;
    }
    if(!Commit(Next))return false;
    if(Carried)
    {
        if(Worn)Selected=Ledger.Outfit();
        else
        {
            Selected=MoveTemp(Fit);
            Selected.Details[Target.Mount]=After.Piece.State;
            if(Target.Mount!=SideSlot&&Socket==FFogGunTarget::Well)
            {
                (Target.Mount==Primary?Selected.MainShell:Selected.ReserveShell)=FFogEquipment::AutoLoad;
                (Target.Mount==Primary?Selected.MainLayers:Selected.ReserveLayers)=0;
            }
            RefreshClaims(Ledger.Shelves.IndexOfByKey(After.Piece));
        }
    }
    After.Revision=Ledger.Revision;
    Target=After;
    Report=Reverse?TEXT("前后插板已对调"):Incoming?(Old>=0?Staged?TEXT("原匣已放回原位。"):TEXT("原件已放回储物柜"):TEXT("已装入。")):TEXT("已卸回储物柜。");
    return true;
}
