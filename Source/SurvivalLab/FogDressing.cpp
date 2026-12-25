#include "FogRoom.h"
#include "FogLabStock.h"
#include "FogFitNote.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"

// Exchange a single physical piece. Preflight on a copy so neither a failed
// downsizing nor a rejected quick-slot change can alter the original load.
bool AFogRun::ChangeWear(int32 K,int32 Container,bool Stow,int32 BagTile,const FFogTile* Target,bool Ground,const FFogTile* Selected,int32 Mount)
{
    using namespace FogStore;
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty()||!IsWearable(K))return false;
    auto& W=Player();
    auto* Ch=W.Body.Get();
    auto Fail=[&](const FString& Why)
    {
        Notify(0,FogFitNote::Reject(FogStore::Name(Mount==INDEX_NONE?SlotOf(K):Mount),Why));
        return false;
    };
    if(!Ch||!Ch->Pack()||!W.IsActive())return false;
    const bool Finding=Container>=0&&!Stow&&Selected&&W.Activity==EFogActivity::Search;
    if(Ch->Transit.IsBusy()||(!Finding&&W.Activity!=EFogActivity::None)||!Ch->GetCharacterMovement()->IsMovingOnGround())
        return Fail(TEXT("请站稳，结束当前动作"));
    auto* Bag=Ch->Pack();
    const int Category=SlotOf(K);
    if(Mount!=INDEX_NONE&&(!FMath::IsWithin(Mount,0,WearSlots)||FamilySlot(Mount)!=Category))return Fail(TEXT("装备不匹配"));
    // An unspecified pickup fills the empty card. A drop on a specific card
    // always addresses that physical slot, even when both items are identical.
    if(Mount==INDEX_NONE)Mount=Category==Primary&&!Stow&&W.bEquipped&&!W.Worn.Rank[OtherPrimary]?OtherPrimary:Category;
    const bool FirstOnSecond=Mount==OtherPrimary&&!W.bEquipped&&!Stow;
    const int I=FirstOnSecond?Primary:Mount;
    const int Old=W.Worn.Rank[I],Tier=Stow?0:GradeOf(K);
    auto* Cache=Container>=0?R().Cache(Container):nullptr;
    if(Container>=0&&(!Cache||!Cache->Readable(W)||Near(W)!=Container))return false;
    if(Finding&&!Cache->SearchList(Cache->SeenShelf(MailAt(Container))).Contains(*Selected))return false;
    const bool ToContainer=Cache&&Stow;
    const bool Leaving=Ground||ToContainer;
    if((Ground&&(!Stow||Cache||Target))||(Target&&!Stow)|| (Selected&&(!Cache||Stow||Selected->Kind!=K)))return false;
    if(BagTile!=INDEX_NONE&&(Stow||Cache||!W.Layout.IsValidIndex(BagTile)||W.Layout[BagTile].Kind!=K))return false;
    if(Stow)
    {
        if(Old!=GradeOf(K))return false;
        if(I==Pack)
        {
            if(!Leaving)return Fail(TEXT("不能收进自身，请直接换包"));
            if(W.bMail||W.bEcho||W.SafeCount())return Fail(TEXT("先交付任务物品、取出保险物资"));
        }
    }
    else if(Cache?Cache->StockCount(K)<1:!W.Spares.Contains(K))return Fail(TEXT("物品已移动"));
    if(I==Safe&&(Old||W.Protected>=0))
        return Fail(Old?TEXT("已锁定，请回基地更换"):TEXT("先取消基地保险仓标记"));
    if(!Cache&&!Stow&&BagTile==INDEX_NONE)
        BagTile=W.Layout.IndexOfByPredicate([K](const auto& T){return T.Kind==K;});
    const bool Mounted=Category<Slots&&Cache&&!Stow&&(!Selected||Cache->FallenId<0||Selected->Cell==INDEX_NONE)&&
        Cache->Rank(Category)==Tier&&(!Selected||Selected->State==Cache->Rating.Details[Category]);
    if(Selected&&!Mounted&&!Cache->HasExtra(K,Selected->State))return Fail(TEXT("物品已移动"));
    const auto Prior=W.Worn.Details[I];
    if(Cache&&Cache->RoomSlot>=0&&!Stow&&Old&&!FogRoom::Fit(Cache->RoomSlot,Kind(I,Old),Prior))
        return Fail(TEXT("容器空间不足"));
    const auto Incoming=Stow?FFogSpec{}:Selected?Selected->State:Mounted?Cache->Rating.Details[Category]:Cache?Cache->PeekExtra(K):
        W.Layout.IsValidIndex(BagTile)?W.Layout[BagTile].State:FFogSpec{};
    if(Tier==Old&&Incoming==Prior)return Fail(TEXT("已穿戴同款"));
    if(I==Rig&&!W.Worn.CanWearRig(Tier))return Fail(TEXT("快取区已满，先移物品到背包"));

    if(!Old&&Mounted&&I!=OtherPrimary)
    {
        if(!EquipFound(Container,1<<Category))return false;
        if(FirstOnSecond)W.Worn.bSecondActive=true;
        return true;
    }
    FFogCache Placed;
    if(Leaving)
    {
        Placed.Position=Ch->FootPoint();Placed.bSearched=true;Placed.Opening=1;
        if(I==SideSlot){if(Ground)Placed.AddExtra(K,Prior);}
        else {Placed.Equipment=1<<Category;Placed.Rating.Rank[Category]=Old;Placed.Rating.Details[Category]=Prior;}
    }
    FFogRunner Next=W;
    FFogTile LooseShell;
    if(BagTile!=INDEX_NONE)Next.Layout.RemoveAt(BagTile);
    if(I==Rig&&Old!=Tier)Next.Worn.PocketCells.Reset();
    Next.Worn.Rank[I]=Tier;Next.Worn.Details[I]=Incoming;
    if(FirstOnSecond)Next.Worn.bSecondActive=true;
    if(!Cache)
    {
        if(!Stow)Next.Spares.RemoveSingle(K);
        if(Old>0&&!Ground)Next.Spares.Add(Kind(I,Old));
    }
    FFogTile ExactTarget;
    if(Target){ExactTarget=*Target;ExactTarget.State=Prior;Target=&ExactTarget;}
    if(!Cache&&!Ground&&Old>0&&!Target&&!Prior.Plain())
        Next.Layout.Emplace(Kind(I,Old),INDEX_NONE,false,Prior);
    if(I==Pack)
    {
        Next.bHasPack=!Leaving;
        Next.Module=Leaving?-1:R().Outfit;
        if(Leaving)
        {
            Placed.Contents=MoveTemp(Next.Cargo);
            Placed.Returned=Placed.Contents;
            Placed.Extras=MoveTemp(Next.Spares);
            for(const auto& T:Next.Layout)if(!T.State.Plain())Placed.ExtraDetails.Emplace(T.Kind,INDEX_NONE,false,T.State);
            for(int J=0;J<Bag->Pieces(ERidgeItem::Canteen);++J)Placed.Extras.Add(FogStore::Water);
            for(int J=0;J<Bag->Pieces(ERidgeItem::Patch);++J)Placed.Extras.Add(Patch);
            Next.Layout.Reset();
        }
    }
    if(I==Primary)
    {
        Next.bEquipped=Tier!=0;
        Next.bSemi=false;
        if(Stow||Next.bLoanMagazine||Incoming.Seated!=FFogSpec::UnsetWell||
            (Next.bMagazine&&!FitsWell(K,W.MountedSupply(Primary))))
        {
            if(Next.bMagazine&&!Next.bLoanMagazine)
            {
                const int Remaining=W.MountedSupply(Primary);
                const auto Load=FFogSpec::Magazine(Next.LoadedLayers);
                if(Leaving)Placed.AddExtra(Remaining,Load);
                else if(!Next.Worn.PutPocket(Remaining,INDEX_NONE,Load.Layers))
                {
                    Next.Spares.Add(Remaining);
                    if(Load.Layers)LooseShell=FFogTile(Remaining,INDEX_NONE,false,Load);
                }
            }
            Next.bMagazine=false;
            Next.bLoanMagazine=false;
            Next.Charge=0;Next.LoadedType=0;Next.LoadedLayers=0;Next.ActiveCapacity=12;
        }
        if(Stow&&Next.Worn.Rank[OtherPrimary])Next.SwapPrimaries();
        else if(Stow)Next.Worn.bSecondActive=false;
        else if(!Next.AdoptWell(Primary)&&!Next.bMagazine)LoadMag(Next);
    }
    else if(I==OtherPrimary)
    {
        Next.bOtherSemi=false;
        if(Stow||Next.bOtherLoan||Incoming.Seated!=FFogSpec::UnsetWell||
            (Next.OtherMagazine>=0&&!FitsWell(K,Next.OtherMagazine)))
        {
            if(Next.OtherMagazine>=0&&!Next.bOtherLoan)
            {
                const auto Load=FFogSpec::Magazine(Next.OtherLayers);
                if(Leaving)Placed.AddExtra(Next.OtherMagazine,Load);
                else if(!Next.Worn.PutPocket(Next.OtherMagazine,INDEX_NONE,Load.Layers))
                {
                    Next.Spares.Add(Next.OtherMagazine);
                    if(Load.Layers)LooseShell=FFogTile(Next.OtherMagazine,INDEX_NONE,false,Load);
                }
            }
            Next.OtherMagazine=INDEX_NONE;Next.OtherLayers=0;Next.bOtherLoan=false;
        }
        if(!Stow&&!Next.AdoptWell(OtherPrimary))Next.LoadOther();
    }

    int32 Space=0;
    float Kg=0;
    CarryLimit(Next,Space,Kg);
    if(Target&&!ToContainer)
    {
        if(!Next.bHasPack||K!=Target->Kind)return Fail(TEXT("需要可用背包"));
        FFogGrid Exact(BagWidth,Space);
        if(!Exact.Restore(Next.Layout))return Fail(TEXT("背包格位已变"));
        if(!Exact.Place(*Target))return Fail(TEXT("背包")+FogFitNote::Space(Exact,*Target));
        Next.Layout=MoveTemp(Exact.Tiles);
    }
    if(LooseShell.State.Layers)Next.Layout.Add(LooseShell);
    const float Predicted=Leaving&&I==Pack?0.f:Bag->Kg()-Bag->CargoKg+Next.KgTenths()*.1f;
    FFogGrid Packed(BagWidth,Space);
    if(Predicted>Kg+.0001f)return Fail(TEXT("背包")+FogFitNote::Weight(Predicted-Kg));
    if(!FitBag(Next,Packed)&&(Target||!FitBag(Next,Packed,true)))
        return Fail(FogFitNote::FieldSpace(Next,Space));
    if(Target&&!ToContainer&&!Packed.Tiles.Contains(*Target))return Fail(TEXT("背包格位已变"));
    Next.Layout=MoveTemp(Packed.Tiles);

    // No player or cache mutation above this line. Publish a ground container
    // only after a complete trial, including its supplies and the chosen tile.
    if(Ground)
    {
        Placed.Serial=R().NextSerial;
        auto& Drop=R().Caches.Add_GetRef(MoveTemp(Placed));
        if(!PlaceDrop(Drop)){R().Caches.Pop();return Fail(TEXT("地面无法放置"));}
        ++R().NextSerial;
    }
    if(ToContainer)
    {
        // Stage the whole bundle, including the contents of a discarded bag.
        // Never partially empty a player into a crowded storage grid.
        FFogGrid Room(1,0);
        if(!Target||Target->Kind!=K||Target->State!=Prior||Target->Cell<0||
            !Cache->CanReceive(*Target,MailAt(Container),Room))return Fail(TEXT("容器空间不足"));
        Placed.Equipment=0; // The selected piece already occupies Target.
        const auto Bundle=Placed.Shelf(false);
        if(Cache->RoomSlot>=0&&!Bundle.Tiles.IsEmpty())return Fail(TEXT("容器空间不足"));
        if(Cache->bLabDisplay&&Room.Tiles.Num()+Bundle.Tiles.Num()>LabStock::MaxItems)return Fail(TEXT("容器空间不足"));
        for(const auto& T:Bundle.Tiles)
        {
            if(!Room.Insert(T.Kind))return Fail(TEXT("容器空间不足"));
            Room.Tiles.Last().State=T.State;
        }
        Cache->Placement=MoveTemp(Room.Tiles);
        if(I==SideSlot||Cache->Rank(Category)||Cache->FallenId>=0)Cache->AddExtra(K,Prior);
        else
        {
            Cache->Equipment|=1<<Category;
            Cache->Rating.Rank[Category]=Old;Cache->Rating.Details[Category]=Prior;
        }
        Cache->Contents.Append(Placed.Contents);
        Cache->Returned.Append(Placed.Returned);
        Cache->Extras.Append(Placed.Extras);
        Cache->ExtraDetails.Append(Placed.ExtraDetails);
    }
    else if(Cache)
    {
        if(Mounted){Cache->Equipment&=~(1<<Category);Cache->Rating.Details[Category]={};}
        else Cache->RemoveExtra(K,&Incoming);
        if(Old>0)
        {
            if(I==SideSlot||Cache->Rank(Category)||(!Mounted&&Cache->FallenId>=0))Cache->AddExtra(Kind(I,Old),Prior);
            else {Cache->Equipment|=1<<Category;Cache->Rating.Rank[Category]=Old;Cache->Rating.Details[Category]=Prior;}
        }
    }
    if(Leaving&&I==Pack)
    {
        Bag->Items[int32(ERidgeItem::Canteen)]=Bag->Items[int32(ERidgeItem::Patch)]=0;
        Bag->GetOwner()->ForceNetUpdate();
    }
    const int Previous=W.Worn.Appearance();
    W=MoveTemp(Next);
    UpdateCapacity(W);
    if(Bag->Pieces(ERidgeItem::Scanner)!=int(W.bEquipped))
    {
        Bag->Items[int32(ERidgeItem::Scanner)]=W.bEquipped?1:0;
        Bag->bScanner=W.bEquipped;
        Bag->GetOwner()->ForceNetUpdate();
    }
    if(I==Pack&&!Old)
    {
        StockPack(W);
        if(Container>=0)Cache=R().Cache(Container);
    }
    if(I==Primary)W.NextSupply=INDEX_NONE;
    ApplyCargo(W);
    Ch->DressOutfit(W.Worn,false,W.OtherMagazine);
    Ch->RefreshFieldProp();
    Ch->GearCue(Previous);
    if(Cache)
        if(auto* Pt=Node(Container))Pt->ShowStock(*Cache,Container>=Fog::FirstDrop&&!Cache->bSupply);
    if(Leaving)
    {
        if(!HasLoad(W)&&R().Focus==1)Track(0);
        Notify(0,(ToContainer?TEXT("已放入容器    "):TEXT("已放在脚边    "))+Label(K));return true;
    }
    Notify(0,(Stow?TEXT("已收进背包    "):TEXT("已穿戴    "))+Label(K)+
        (Stow||!Old?TEXT(""):Old<0?TEXT("    旧借用装备已归还"):Cache?TEXT("    原件留在箱中"):TEXT("    原件放回背包")));
    return true;
}
