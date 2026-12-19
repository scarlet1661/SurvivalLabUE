#include "FogCabinStores.h"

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
        if(Area==Depot)return L.Shelves;
        if(Area==Locker)return Cabin.Locker;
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
        if(Area==Locker)return C.Locker.RemoveSingle(T)==1;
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
        if(!Accepts(Area,T.Kind)||T.Cell<INDEX_NONE)return false;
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
        auto& Dest=Area==Depot?L.Shelves:Area==Locker?C.Locker:C.Wardrobe;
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

    bool Transfer(UFogVoyage& V,const FMove& Request)
    {
        const auto& R=Request;
        if(V.Suspended()||V.bWriteBlocked||R.Revision!=V.Ledger.Revision)
        {V.Report=TEXT("物资状态已变化，请重新选择");return false;}
        if(R.From==R.To&&R.Item.Cell==R.Cell&&R.Item.bTurned==R.Turn)return false;
        if(R.From==Depot&&!V.LockerItems().Contains(R.Item))
        {V.Report=TEXT("物资状态已变化，请重新选择");return false;}
        if(!Accepts(R.To,R.Item.Kind))
        {
            V.Report=R.To==Wardrobe?TEXT("装备柜仅收穿戴件"):TEXT("此处仅放武器");
            return false;
        }
        // All checks run against a copy. From either direction a bad drop
        // must leave the exact variant, its original cell and the save intact.
        auto Next=V.Ledger;
        if(!Remove(Next,R.From,R.Item)){V.Report=TEXT("物品已移动");return false;}
        const FFogTile To(R.Item.Kind,R.Cell,R.Turn,R.Item.State);
        if(!Insert(Next,R.To,To)){V.Report=TEXT("位置已占用或空间不足");return false;}
        if(!V.Ledger.Returns&&!V.Selected.Borrowed()&&!V.Selected.Empty())
        {
            auto Fit=Next;
            if(!Fit.Dress(V.Selected)){V.Report=TEXT("已选作出发装备，请先卸下");return false;}
        }
        if(!V.Commit(MoveTemp(Next)))return false;
        V.Report.Reset();
        return true;
    }

    int Contraband(const FFogCabinSave& Cabin)
    {
        int N=0;
        for(const auto& T:Cabin.Locker)
        {
            if(FogStore::IsBox(T.Kind)||FogStore::IsMag(T.Kind))N+=FogStore::Rounds(T.Kind);
            N+=FogStore::Rounds(T.State.Seated);
        }
        return N;
    }
    int Fine(int Rounds){return Rounds>0?FMath::Min(360,12+Rounds*2):0;}

    bool Inspect(FFogLedger& Next,int PreviousTrips,int Roll)
    {
        // One decision inside the deployment transaction, never on a menu
        // visit or a resumed raid. Cash cannot go negative.
        if(PreviousTrips<0||Next.Expeditions!=PreviousTrips+1||
            Next.Cabin.LastInspection>=Next.Expeditions||Roll<0||Roll>3)return false;
        const int Charge=Fine(Contraband(Next.Cabin));
        Next.Cabin.LastInspection=Next.Expeditions;
        Next.Cabin.LastFine=Charge&&Roll==0?FMath::Min(Charge,Next.Credits):0;
        Next.Credits-=Next.Cabin.LastFine;
        return true;
    }
}
