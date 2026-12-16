#include "FogRun.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "GameFramework/CharacterMovementComponent.h"

// Exchange a single physical piece. Preflight on a copy so neither a failed
// downsizing nor a rejected quick-slot change can alter the original load.
bool AFogRun::ChangeWear(int32 K,int32 Container,bool Stow)
{
    using namespace FogStore;
    if(!HasAuthority()||!bReady||R().bEnded||R().bAway||R().Runners.IsEmpty()||!IsGear(K))return false;
    auto& W=Player();
    auto* Ch=W.Body.Get();
    auto Fail=[&](const TCHAR* Why){Notify(0,Why);return false;};
    if(!Ch||!Ch->Pack()||!W.IsActive())return false;
    if(Ch->Transit.IsBusy()||W.Activity!=EFogActivity::None||!Ch->GetCharacterMovement()->IsMovingOnGround())
        return Fail(TEXT("请在站稳并结束当前动作后换装。"));
    auto* Bag=Ch->Pack();
    const int I=SlotOf(K),Old=W.Worn.Rank[I],Tier=Stow?0:GradeOf(K);
    auto* Cache=Container>=0?R().Cache(Container):nullptr;
    if(Container>=0&&(!Cache||!Cache->bSearched||Cache->ClaimedBy>=0||Near(W)!=Container||Stow))return false;
    if(Stow)
    {
        if(Old!=GradeOf(K))return false;
        if(I==Pack)return Fail(TEXT("背包不能收进自身。选另一只背包直接更换。"));
    }
    else if(Cache?Cache->StockCount(K)<1:!W.Spares.Contains(K))return Fail(TEXT("物品已不在原位。"));
    if(I==Safe&&(Old||W.Protected>=0))
        return Fail(Old?TEXT("保险箱出发后锁定，请在基地更换。"):TEXT("先取消基地保险仓标记。"));
    if(Tier==Old)return Fail(TEXT("已穿戴同款，可将备用件装进背包。"));
    if(I==Rig&&W.Worn.Used()>RigCells(Tier))return Fail(TEXT("新快取区装不下，先把备用物品转至背包。"));

    const bool Mounted=Cache&&Cache->Rank(I)==Tier;
    if(!Old&&Mounted)return EquipFound(Container,1<<I);
    FFogRunner Next=W;
    Next.Worn.Rank[I]=Tier;
    if(!Cache)
    {
        if(!Stow)Next.Spares.RemoveSingle(K);
        if(Old>0)Next.Spares.Add(Kind(I,Old));
    }
    if(I==Vest)Next.Shield=FMath::Max(0.f,W.Shield-W.VestLeft(Old))+Next.VestLeft(Tier);
    if(I==Pack)
    {
        Next.bHasPack=true;
        Next.Module=R().Outfit;
    }
    if(I==Primary)
    {
        Next.bEquipped=Tier!=0;
        if(Stow||Next.bLoanMagazine)
        {
            if(Next.bMagazine&&!Next.bLoanMagazine&&!ReadyAmmo(Next,Mag+Next.Charge))
                Next.Spares.Add(Mag+Next.Charge);
            Next.bMagazine=false;
            Next.bLoanMagazine=false;
            Next.Charge=0;
        }
        if(!Stow&&!Next.bMagazine)LoadMag(Next);
    }

    int32 Space=0;
    float Kg=0;
    CarryLimit(Next,Space,Kg);
    const int BeltDelta=int(Next.bEquipped)-Bag->Pieces(ERidgeItem::Scanner);
    const float Predicted=Bag->Kg()-Bag->CargoKg+Next.KgTenths()*.1f+BeltDelta*Mass(Belt);
    FFogGrid Packed(BagWidth,Space);
    if(Predicted>Kg+.0001f)return Fail(TEXT("更换后超重，原配装已保留。"));
    if(!FitBag(Next,Packed)&&!FitBag(Next,Packed,true))
        return Fail(TEXT("背包内没有足够的连续空格，保留原配装。"));
    Next.Layout=MoveTemp(Packed.Tiles);

    // No player or cache mutation above this line.
    if(Cache)
    {
        if(Mounted)Cache->Equipment&=~(1<<I);
        else Cache->Extras.RemoveSingle(K);
        if(Old>0)
        {
            if(Cache->Rank(I))Cache->Extras.Add(Kind(I,Old));
            else {Cache->Equipment|=1<<I;Cache->Rating.Rank[I]=Old;}
        }
    }
    const int Previous=W.Worn.Appearance();
    W=MoveTemp(Next);
    UpdateCapacity(W);
    if(BeltDelta)
    {
        Bag->Items[int32(ERidgeItem::Scanner)]=W.bEquipped?1:0;
        Bag->bScanner=W.bEquipped;
        Bag->GetOwner()->ForceNetUpdate();
    }
    if(I==Pack&&!Old)StockPack(W);
    ApplyCargo(W);
    Ch->Dress(W.Worn.Appearance());
    Ch->RefreshFieldProp();
    Ch->GearCue(Previous);
    if(Cache)
        if(auto* Pt=Node(Container))Pt->ShowStock(*Cache,Container>=Fog::FirstDrop&&!Cache->bSupply);
    Notify(0,(Stow?TEXT("已收进背包    "):TEXT("已穿戴    "))+Label(K)+
        (Stow||!Old?TEXT(""):Old<0?TEXT("    旧借用装备已归还"):Cache?TEXT("    原件留在箱中"):TEXT("    原件放回背包")));
    return true;
}
