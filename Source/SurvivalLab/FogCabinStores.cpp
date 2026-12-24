#include "FogCabinStores.h"
#include "FogFitNote.h"

namespace CabinStock
{
    static int32& Stack(FFogCabinSave& C,int Area,int K)
    {
        if(Area==RackA)return K==FogStore::Sidearms?C.ShortA:C.ShortA2;
        return K==FogStore::Sidearms?C.ShortB1:C.ShortB;
    }
    int ShortCount(const FFogCabinSave& C,int Area,int K)
    {
        if(!Rack(Area)||!FogStore::IsSidearm(K))return 0;
        if(Area==RackA)return K==FogStore::Sidearms?C.ShortA:C.ShortA2;
        return K==FogStore::Sidearms?C.ShortB1:C.ShortB;
    }
    TArray<FFogTile> Items(const FFogLedger& L,int Area)
    {
        const auto& Cabin=L.Cabin;
        if(Shared(Area))return L.Shelves;
        if(Area==Wardrobe)return Cabin.Wardrobe;
        if(Area==Case)return Cabin.Showcase;
        TArray<FFogTile> Out;
        if(Rack(Area))
        {
            const int Start=Area==RackA?0:5;
            for(auto T:Cabin.Racks)
                if(T.Cell>=Start&&T.Cell<Start+5)
                {
                    T.Cell-=Start;
                    Out.Add(T);
                }
            for(int I=0;I<2;++I)
                if(ShortCount(Cabin,Area,FogStore::Sidearms+I)>0)Out.Emplace(FogStore::Sidearms+I,5+I);
        }
        return Out;
    }

    int Find(const TArray<FFogTile>& List,int Area,int Cell)
    {
        if(Cell<0)return INDEX_NONE;
        const int Width=Cols(Area);
        return List.IndexOfByPredicate([&](const FFogTile& T)
        {
            if(IsShelf(Area))return Cell==T.Cell;
            const FIntPoint D=FogStore::Shape(T.Kind,T.bTurned);
            return Cell%Width>=T.Cell%Width&&Cell%Width<T.Cell%Width+D.X&&
                Cell/Width>=T.Cell/Width&&Cell/Width<T.Cell/Width+D.Y;
        });
    }

    bool Accepts(int Area,int K)
    {
        using namespace FogStore;
        if(K<0||K>=Owned)return false;
        if(Area==TravelBag)return K>=Gear;
        if(Area==Depot||Area==Locker||Area==Case)return true;
        if(Area==Wardrobe)return IsGear(K)&&SlotOf(K)!=Primary;
        if(Rack(Area))return (IsGear(K)&&SlotOf(K)==Primary)||IsSidearm(K);
        return false;
    }

    static bool Remove(FFogLedger& L,int Area,FFogTile T)
    {
        if(!Accepts(Area,T.Kind))return false;
        auto& C=L.Cabin;
        if(Area==Depot)
        {
            if(L.Count(T.Kind)<=L.Wearing.Count(T.Kind)||!L.Shelves.RemoveSingle(T))return false;
            --L.Units(T.Kind);
            return true;
        }
        if(Area==Wardrobe)return C.Wardrobe.RemoveSingle(T)==1;
        if(Area==Case)return C.Showcase.RemoveSingle(T)==1;
        if(T.Cell==5+T.Kind-FogStore::Sidearms&&FogStore::IsSidearm(T.Kind)&&T.State.Plain()&&!T.bTurned)
        {
            int32& Count=Stack(C,Area,T.Kind);
            if(Count<=0)return false;
            --Count;
            return true;
        }
        if(T.Cell<0||T.Cell>=5)return false;
        if(Area==RackB)T.Cell+=5;
        return C.Racks.RemoveSingle(T)==1;
    }

    static bool Insert(FFogLedger& L,int Area,FFogTile T)
    {
        if(!Accepts(Area,T.Kind)||T.Cell<INDEX_NONE||!T.State.Valid(T.Kind))return false;
        auto& C=L.Cabin;
        if(IsShelf(Area))
        {
            if(Rack(Area)&&FogStore::IsSidearm(T.Kind))
            {
                int32& Count=Stack(C,Area,T.Kind);
                if((T.Cell!=INDEX_NONE&&T.Cell!=5+T.Kind-FogStore::Sidearms)||!T.State.Plain()||Count==MAX_int32)return false;
                ++Count;
                return true;
            }
            auto& Target=Area==Case?C.Showcase:C.Racks;
            const int Start=Area==RackB?5:0;
            for(int I=0;I<(Area==Case?6:5);++I)
            {
                if(T.Cell>=0&&T.Cell!=I)continue;
                if(Target.ContainsByPredicate([&](const auto& Tile){return Tile.Cell==Start+I;}))continue;
                T.Cell=Start+I;
                T.bTurned=false;
                Target.Add(T);
                return true;
            }
            return false;
        }
        auto& Dest=Area==Depot?L.Shelves:C.Wardrobe;
        const int Width=Cols(Area);
        FFogGrid Grid(Width,Width*Rows(Area,L));
        if(!Grid.Restore(Dest))return false;
        if(T.Cell<0)
        {
            if(!Grid.Insert(T.Kind))return false;
            Grid.Tiles.Last().State=T.State;
        }
        else if(!Grid.Place(T))return false;
        if(Area==Depot)
        {
            if(L.Count(T.Kind)>=100000)return false;
            ++L.Units(T.Kind);
        }
        Dest=MoveTemp(Grid.Tiles);
        return true;
    }

    // The cabin and the fitting desk share one staged loadout. A direct move
    // across their inventories must not write an intermediate deposit.
    static bool OutfitMove(UFogVoyage& V,const FMove& R)
    {
        using namespace FogStore;
        const FFogTile To(R.Item.Kind,R.Cell,R.Turn,R.Item.State);
        int Mount=INDEX_NONE;
        if(R.Wear)
        {
            if(!IsWearable(To.Kind)){V.Report=TEXT("该物品不能直接穿戴。");return false;}
            Mount=SlotOf(To.Kind);
            if(R.Mount!=INDEX_NONE)
            {
                if(R.Mount<0||R.Mount>=WearSlots||FamilySlot(R.Mount)!=Mount)
                {V.Report=TEXT("该位置无法穿戴");return false;}
                Mount=R.Mount;
            }
            else if(Mount==Primary)
            {
                const auto& Fit=V.Selected;
                Mount=Fit.PrimaryAt(Fit.Rank[Fit.PrimaryAt(0)]&&!Fit.Rank[Fit.PrimaryAt(1)]?1:0);
            }
        }
        if(R.From==Depot)
        {
            const int I=V.Ledger.Shelves.IndexOfByKey(R.Item);
            return I>=0&&(R.Wear?V.Choose(Mount,GradeOf(To.Kind),I):V.PackPiece(I,R.Cell,R.Turn));
        }
        auto Next=V.Ledger;
        auto Fit=V.Selected;
        int Preferred=INDEX_NONE;
        if(R.From==TravelBag)
        {
            const int I=Fit.Packed.IndexOfByKey(R.Item);
            if(I<0||Fit.Borrowed()){V.Report=TEXT("背包已变化，请重新选择");return false;}
            if(R.Wear)return V.WearPacked(I,Mount);
            if(R.To==TravelBag)return V.MovePacked(I,R.Cell,R.Turn);
            if(R.To==Depot&&R.Cell>=0)return V.StowQuick(I,To,true);
            Fit.Packed.RemoveAt(I);
            if(R.To==Depot)return V.SetFit(MoveTemp(Fit));
            if(!IsStore(R.To)||!Insert(Next,R.To,To))
            {V.Report=TEXT("位置已占用或空间不足");return false;}
            if(Next.Returns)
            {
                if(!Next.Dress(Fit)||!Next.Withdraw(To.Kind,To.State))
                {V.Report=TEXT("物资状态已变化，请重新选择");return false;}
            }
            else
            {
                const int Claim=FindPiece(V.FitClaims,To.Kind,To.State);
                if(Claim<0||!Remove(Next,Depot,V.FitClaims[Claim]))
                {V.Report=TEXT("物资状态已变化，请重新选择");return false;}
            }
        }
        else
        {
            if(!IsStore(R.From)||!Remove(Next,R.From,R.Item))
            {V.Report=TEXT("物品已移动");return false;}
            if(R.Wear)
            {
                if(Fit.Borrowed())Fit={};
                if(!Fit.WearTile(To,Mount,V.Report))return false;
                if(const FString Issue=FogFitNote::PackProblem(Fit,Next);!Issue.IsEmpty()){V.Report=Issue;return false;}
            }
            else if(!Fit.PackTile(Next,To,V.Report))return false;
            if(Next.Returns)
            {
                if(!Next.Deposit(To.Kind,To.State)||!Next.Dress(Fit))
                {V.Report=TEXT("配装已变化，请重新选择");return false;}
            }
            else
            {
                // Until first extraction each chosen object still has a
                // reversible physical home, even if the user closes the game.
                if(!Insert(Next,Depot,{To.Kind,INDEX_NONE,false,To.State}))
                {V.Report=TEXT("请先腾出储物柜空间。");return false;}
                Preferred=Next.Shelves.Num()-1;
            }
        }
        if(!Next.Returns)
        {
            auto Trial=Next;
            if(!Trial.Dress(Fit)){V.Report=TEXT("物资状态已变化，请重新选择");return false;}
        }
        Next.Arrange();
        if(Next.Waiting()>V.Ledger.Waiting())Next.Arrange(true);
        if(Next.Waiting()>V.Ledger.Waiting()){V.Report=TEXT("请先腾出储物柜空间。");return false;}
        if(!V.Commit(MoveTemp(Next)))return false;
        V.Selected=V.Ledger.Returns?V.Ledger.Outfit():MoveTemp(Fit);
        V.RefreshClaims(Preferred);
        V.Report.Reset();
        return true;
    }

    bool Transfer(UFogVoyage& V,const FMove& Request)
    {
        // The cabin and the fitting desk expose the same physical shelves.
        auto R=Request;
        if(R.From==Locker)R.From=Depot;
        if(R.To==Locker)R.To=Depot;
        if(V.Suspended()){V.Report=TEXT("行动暂存中，先继续行动再转移");return false;}
        if(V.bWriteBlocked){V.Report=TEXT("存档只读，未转移，请重开游戏");return false;}
        if(V.DeskPack.Goal){V.Report=TEXT("正在装卸弹药，完成后再转移");return false;}
        if(R.Revision!=V.Ledger.Revision||R.Cell<INDEX_NONE)
        {V.Report=TEXT("库存已变，未转移，请重新选择");return false;}
        if(!R.Wear&&R.Mount!=INDEX_NONE)return false;
        if(!R.Wear&&R.From==R.To&&R.Item.Cell==R.Cell&&R.Item.bTurned==R.Turn)return false;
        if(R.From==Depot&&!V.LockerItems().Contains(R.Item))
        {V.Report=TEXT("物品已变，未转移，请重新选择");return false;}
        if(!R.Wear&&!Accepts(R.To,R.Item.Kind))
        {
            V.Report=R.To==TravelBag?TEXT("原料与预设组件留在舰上，请选随身物品。"):
                R.To==Wardrobe?TEXT("装备柜仅收穿戴件"):TEXT("此处仅放武器");
            return false;
        }
        if(!R.Wear&&Rack(R.To)&&FogStore::IsSidearm(R.Item.Kind)&&!R.Item.State.Plain())
        {V.Report=TEXT("请先卸下手枪弹匣");return false;}
        if(R.Wear||R.From==TravelBag||R.To==TravelBag)return OutfitMove(V,R);
        if(R.From==Depot&&R.To==Depot)
        {
            if(R.Cell<0)return false;
            if(V.ShiftStock(R.Item,{R.Item.Kind,R.Cell,R.Turn,R.Item.State}))return true;
            V.Report=TEXT("此处放不下，请换柜内空格");return false;
        }
        // All checks run against a copy. From either direction a bad drop
        // must leave the exact variant, its original cell and the save intact.
        auto Next=V.Ledger;
        if(!Remove(Next,R.From,R.Item)){V.Report=TEXT("物品已移动，请重新选择");return false;}
        const FFogTile To(R.Item.Kind,R.Cell,R.Turn,R.Item.State);
        if(!Insert(Next,R.To,To)){V.Report=TEXT("格位不足或被占用，请换位置。物品未动");return false;}
        if(!V.Ledger.Returns&&!V.Selected.Borrowed()&&!V.Selected.Empty())
        {
            auto Fit=Next;
            if(!Fit.Dress(V.Selected)){V.Report=TEXT("已选作出发装备，请先卸下");return false;}
        }
        if(!V.Commit(MoveTemp(Next)))return false;
        V.Report.Reset();
        return true;
    }

    int AtRisk(const FFogLedger& L,const FFogTile& Item)
    {
        // The whole item must fit in the ready rows, including a magazine
        // inside a weapon. Rotation changes the last occupied row.
        const int N=FogStore::Rounds(Item.Kind)+FogStore::Rounds(Item.State.Seated);
        if(!N||Item.Cell<0)return 0;
        const int End=Item.Cell/FogStore::DepotWidth+FogStore::Shape(Item.Kind,Item.bTurned).Y;
        return End>L.ReadyRows()?N:0;
    }

    int Contraband(const FFogLedger& L,const TArray<FFogTile>& Items)
    {
        int N=0;
        for(const auto& T:Items)N+=AtRisk(L,T);
        return N;
    }

    int Fine(int Rounds,int Credits)
    {
        return Rounds>0?FMath::Clamp(Credits,0,FMath::Min(360,12+Rounds*2)):0;
    }

    FString RiskText(int Rounds,int Credits)
    {
        return Rounds>0?FString::Printf(TEXT("超线 %d 发   /   最高罚 %d CR"),Rounds,Fine(Rounds,Credits)):
            FString(TEXT("无超线存弹"));
    }

    bool Inspect(FFogLedger& Next,int PreviousTrips,int Roll)
    {
        // One decision inside the deployment transaction, never on a menu
        // visit or a resumed raid. Cash cannot go negative.
        if(PreviousTrips<0||Next.Expeditions!=PreviousTrips+1||
            Next.Cabin.LastInspection>=Next.Expeditions||Roll<0||Roll>3)return false;
        Next.Cabin.LastInspection=Next.Expeditions;
        Next.Cabin.LastFine=Roll==0?Fine(Contraband(Next,Next.Shelves),Next.Credits):0;
        Next.Credits-=Next.Cabin.LastFine;
        return true;
    }
}
