#include "RidgeController.h"
#include "FogFitNote.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogService.h"
#include "FogCareer.h"
#include "Algo/Count.h"

// Selection is always a physical warehouse or bag tile. A sort, purchase or
// exchange invalidates the row, so bind again before accepting the next action.
void ARidgeController::SelectService(int32 Group,int32 Option,int32 Preferred)
{
    using namespace FogStore;
    auto* V=Voyage();
    auto* Run=Fog();
    if(!V||Page!=EFogPage::Service)return;
    ServicePage=FMath::Clamp(Group,0,3);
    if(ServicePage!=2)bSightPage=false;
    if(!bSightPage||Run)bTrySight=false;
    const auto& Equipment=Run?Run->Player().Worn:V->Selected;
    const auto& List=Run?Run->Player().Layout:V->Ledger.Shelves;
    if(Option<0)
    {
        const auto& Base=Equipment.Details[bOtherService?OtherPrimary:Primary];
        Option=Group==2?(bSightPage?Base.Sight:Base.Part(ServiceMount)):Group==3&&Run?Run->Player().LoadedType:0;
        if(Group<=1)
        {
            for(int C=2;C>=0;--C)
            {
                if(List.ContainsByPredicate([&](const auto& T){return FogService::Match(T.Kind,Group,C);})){Option=C;break;}
            }
        }
    }
    ServicePick=FMath::Clamp(Option,0,2);
    ServiceRevision=V->Ledger.Revision;
    ServiceTile=INDEX_NONE;ServiceCount=0;ServiceIndex=0;ServicePiece={};
    if(ServicePage==2&&ServicePick)
    {
        const auto K=bSightPage?LensKind(ServicePick):Fitting(ServiceMount,ServicePick);
        ServiceTile=List.IsValidIndex(Preferred)&&List[Preferred].Kind==K?Preferred:FindPiece(List,K,{});
    }
    if(ServicePage>1)
    {
        if(List.IsValidIndex(ServiceTile))ServicePiece=List[ServiceTile];
        return;
    }
    bool Exact=false;
    for(int J=0;J<List.Num();++J)
    {
        if(!FogService::Match(List[J].Kind,ServicePage,ServicePick))continue;
        if(J==Preferred||(!Exact&&(ServiceTile<0||List[J].State.Wear<List[ServiceTile].State.Wear)))
        {
            ServiceTile=J;ServiceIndex=ServiceCount;Exact=J==Preferred;
        }
        ++ServiceCount;
    }
    if(List.IsValidIndex(ServiceTile))ServicePiece=List[ServiceTile];
}
void ARidgeController::OpenService(int32 Item,int32 Target)
{
    using namespace FogStore;
    auto* V=Voyage();
    auto* Run=Fog();
    if(!V||Page==EFogPage::Service)return;
    if(!Run&&(V->Suspended()||!V->CanEditWatch()))
    {V->Report=TEXT("请先结束当前行动。");return;}
    if(Run&&(!Run->bReady||Run->R().bEnded||Run->R().Runners.IsEmpty()))return;
    const int Fit=Run&&WearPick==OtherPrimary&&IsGear(Item)&&SlotOf(Item)==Primary?OtherPrimary:
        IsGear(Item)?SlotOf(Item):Page==EFogPage::Loadout?Choice:WearPick;
    bTrySight=false;
    bSightPage=IsLens(Item);
    ServiceMount=IsFitting(Item)?(Item-Fittings)/2:FrontEnd;
    bOtherService=Fit==OtherPrimary||(Fit==Primary&&Page==EFogPage::Loadout&&bEditOther);
    const int Group=IsPlate(Item)?0:bSightPage||IsFitting(Item)?2:IsMag(Item)||IsBox(Item)?3:Fit==Helmet?1:FamilySlot(Fit)==Primary?2:0;
    const int Option=IsFitting(Item)?1+(Item-Fittings)%2:bSightPage?Item-Lenses+1:Group==3?Family(Item):Group==1&&IsGear(Item)?GradeOf(Item)-1:IsPlate(Item)?Item-Plates:INDEX_NONE;
    ServiceReturn=Page;ServiceTier=UpgradeTo;
    ServiceSearch=Page==EFogPage::Transfer?SearchId:INDEX_NONE;
    // A vacant second mount is still an explicit selection. Do not turn
    // it into the active weapon when the swivel view closes.
    ServiceRow=Page==EFogPage::Loadout&&Choice==Primary&&bEditOther?OtherPrimary:Choice;
    if(Run&&(Page==EFogPage::Inventory||Page==EFogPage::Transfer))ServiceRow=WearPick;
    const auto& Coat=(Run?Run->Player().Worn:V->Selected).Details[Vest];
    bRearPlate=Coat.Front.Rank&&!Coat.Back.Rank;
    const auto Carried=(Run?Run->Player().Worn:V->Selected).GunAt(bOtherService?OtherPrimary:Primary);
    ServiceCalibre=Calibre(Group==3?Item:Carried)==ECalibre::Heavy?ECalibre::Heavy:ECalibre::Light;
    ViewPage(EFogPage::Service);
    SelectService(Group,Option,Target);
    ServiceNote.Reset();
}
bool ARidgeController::ServiceKey(FKey Op)
{
    using namespace FogStore;
    using FogService::ETask;
    auto* V=Voyage();
    auto* Run=Fog();
    if(!V)return false;
    if(Page!=EFogPage::Service)
    {
        const bool FieldKit=Run&&(Page==EFogPage::Inventory||Page==EFogPage::Loadout||Page==EFogPage::Health);
        const bool OnShip=!Run&&(Page==EFogPage::Depot||Page==EFogPage::Loadout||Page==EFogPage::Market||
            Page==EFogPage::Bench||Page==EFogPage::Warehouse||Page==EFogPage::Workshop);
        if(!FieldKit&&!OnShip)return false;
        if(Run&&(!Run->bReady||Run->R().bEnded||Run->R().Runners.IsEmpty()))return true;
        const bool PlateSelected=Page==EFogPage::Inventory&&IsInsert(Choice)&&Run->Player().Layout.IsValidIndex(BagPick);
        const bool DepotPlate=Page==EFogPage::Warehouse&&V->Ledger.Shelves.IsValidIndex(Choice)&&IsInsert(V->Ledger.Shelves[Choice].Kind);
        if(Op!=EKeys::L&&!(Op==EKeys::Enter&&PlateSelected)&&!(Op==EKeys::F&&DepotPlate))return false;
        int Item=INDEX_NONE,Tile=INDEX_NONE;
        if(Page==EFogPage::Inventory){Item=Choice;Tile=BagPick;}
        if(Page==EFogPage::Health&&Run)
        {
            const int Section=CareSite==FFogBodyState::Head?Helmet:Vest;
            Item=Kind(Section,FMath::Max(1,int(Run->Player().Worn.Rank[Section])));
        }
        if(Page==EFogPage::Warehouse&&V->Ledger.Shelves.IsValidIndex(Choice))
        {Item=V->Ledger.Shelves[Choice].Kind;Tile=Choice;}
        if(Page==EFogPage::Market||Page==EFogPage::Bench)
            Item=Choice<Slots?Kind(Choice,1):RifleFull;
        if(Op==EKeys::L&&Tile>=0&&(Page==EFogPage::Inventory||Page==EFogPage::Warehouse)&&
            IsGear(Item)&&(SlotOf(Item)==Primary||SlotOf(Item)==Vest))
        {
            const auto& Items=Run?Run->Player().Layout:V->Ledger.Shelves;
            if(Items.IsValidIndex(Tile)&&Items[Tile].Kind==Item&&OpenRifle(Tile))return true;
            if(Run)Notice(TEXT("装备已移位，请重新选择"));
            else V->Report=TEXT("请重新选择可用装备");
            return true;
        }
        OpenService(Item,Tile);return true;
    }
    if(GunOpen())return GunInput(Op);
    if(Op==EKeys::L||Op==EKeys::Escape||Op==EKeys::Tab||Op==EKeys::RightMouseButton)
    {
        auto Return=Op==EKeys::Tab?(Run?EFogPage::Inventory:EFogPage::Warehouse):ServiceReturn;
        if(Run&&Return==EFogPage::Transfer)
        {
            auto* Bin=Run->R().Cache(ServiceSearch);
            if(!Bin||Run->R().Runners.IsEmpty()||!Bin->Readable(Run->Player())||Run->Near(Run->Player())!=ServiceSearch)
                Return=EFogPage::Inventory;
        }
        const float Yaw=FitYaw;
        const int PreviousSite=CareSite;
        ViewPage(Return);FitYaw=Yaw;
        if(Return==EFogPage::Health)MarkCare(PreviousSite);
        if(Run&&(Return==EFogPage::Inventory||Return==EFogPage::Transfer)&&
            (ServiceReturn==EFogPage::Inventory||ServiceReturn==EFogPage::Transfer))
        {
            if(FMath::IsWithin(ServiceRow,0,WearSlots)&&Run->bReady&&!Run->R().Runners.IsEmpty())
            {
                const int Rank=Run->Player().Worn.Rank[ServiceRow];
                if(Rank>0){PickRow(Kind(ServiceRow,Rank));WearPick=ServiceRow;}
            }
        }
        else if(Return==ServiceReturn&&Return!=EFogPage::Inventory&&Return!=EFogPage::Health)
        {
            bEditOther=Return==EFogPage::Loadout&&ServiceRow==OtherPrimary;
            Choice=bEditOther?Primary:ServiceRow;UpgradeTo=ServiceTier;
            if(Return==EFogPage::Warehouse)Choice=FMath::Clamp(Choice,0,FMath::Max(0,V->Ledger.Shelves.Num()-1));
        }
        V->Report.Reset();return true;
    }
    if(Run&&(!Run->bReady||Run->R().bEnded||Run->R().Runners.IsEmpty()))return true;
    const int G=ServicePage,C=ServicePick;
    const int RoundKey=C+(ServiceCalibre==ECalibre::Heavy?Families:0);
    if(G==3&&(Op==EKeys::Five||Op==EKeys::Six))
    {
        ServiceCalibre=Op==EKeys::Five?ECalibre::Light:ECalibre::Heavy;
        ServiceNote.Reset();SelectService(3,C);return true;
    }
    if(Op==EKeys::M&&Run&&Runner())
    {
        const int Location=FogService::Lead(Run->R(),Run->Player(),Runner()->FootPoint(),G,G==3?RoundKey:C,bSightPage,ServiceMount);
        if(Location<0){ServiceNote=TEXT("未找到可标记的常备货箱。");return true;}
        Run->Track(0,Location,true);
        if(Run->Objective()==Location)ViewPage(EFogPage::District);
        else ServiceNote=TEXT("目前无法标记这一站。");
        return true;
    }
    const auto& List=Run?Run->Player().Layout:V->Ledger.Shelves;
    auto Switch=[&](int Group,int NewPick,int Row=INDEX_NONE)
    {
        ServiceNote.Reset();SelectService(Group,NewPick,Row);
    };
    if(G==2&&(Op==EKeys::Five||Op==EKeys::Six||Op==EKeys::Seven||Op==EKeys::Eight))
    {
        ServiceMount=Op==EKeys::Five?Tail:Op==EKeys::Six?Palm:Op==EKeys::Seven?Fore:FrontEnd;
        bSightPage=false;Switch(G,INDEX_NONE);return true;
    }
    if(G==2&&Op==EKeys::Y)
    {
        bOtherService=!bOtherService;bTrySight=false;Switch(G,INDEX_NONE);return true;
    }
    if(!Run&&G==2&&bSightPage&&Op==EKeys::SpaceBar){bTrySight=!bTrySight;return true;}
    if(Op==EKeys::D&&G==2){bSightPage=!bSightPage;Switch(2,-1);return true;}
    if(Op==EKeys::One||Op==EKeys::Two||Op==EKeys::Three||Op==EKeys::Four)
    {Switch(Op==EKeys::One?0:Op==EKeys::Two?1:Op==EKeys::Three?2:3,-1);return true;}
    if(Op==EKeys::Left||Op==EKeys::Right){Switch((G+(Op==EKeys::Left?3:1))%4,-1);return true;}
    const bool Prev=Op==EKeys::Up||Op==EKeys::MouseScrollUp;
    if(Prev||Op==EKeys::Down||Op==EKeys::MouseScrollDown){Switch(G,(C+(Prev?2:1))%3);return true;}
    if((Op==EKeys::F||Op==EKeys::G)&&G==0){bRearPlate=Op==EKeys::G;ServiceNote.Reset();return true;}
    if(Op==EKeys::Q&&ServiceCount>1)
    {
        for(int D=1;D<=List.Num();++D)
        {
            const int Id=(ServiceTile+D)%List.Num();
            if(FogService::Match(List[Id].Kind,G,C)){Switch(G,C,Id);break;}
        }
        return true;
    }
    if(!Run&&ServiceRevision!=V->Ledger.Revision)
    {
        Switch(G,C);ServiceNote=TEXT("库存已更新，请核对本次选择。");return true;
    }
    const int Slot=G==2&&bOtherService?OtherPrimary:FogService::ItemForPage(G);
    const int Fitted=bSightPage?LensKind(C):Fitting(ServiceMount,C);
    const int Piece=G==0?PlateKind(C+1):G==1?Kind(Helmet,C+1):G==2?(C?Fitted:Kind(Primary,1)):
        StandardMag(ServiceCalibre,C,ServiceCalibre==ECalibre::Heavy?HeavySize:RifleSize);
    const bool Apply=Op==EKeys::Enter,Remove=Op==EKeys::X;
    bool Changed=false;
    ServiceNote.Reset();V->Report.Reset();
    if(Run)
    {
        auto& RunnerState=Run->Player();
        if(G==0&&Op==EKeys::Y)
        {
            Changed=FogService::ReversePlates(*Run,ServiceNote);
            if(Changed)
            {
                const auto& Coat=RunnerState.Worn.Details[Vest];
                bRearPlate=Coat.Back.Rank&&(!Coat.Front.Rank||!bRearPlate);
            }
        }
        else if((G==0||G==2)&&(Apply||Remove))
        {
            const bool Stow=Remove||(G==2&&C==0);
            const int Socket=G==0?int(bRearPlate):bSightPage?FFogGunTarget::Glass:ServiceMount;
            if(!Stow&&ServiceTile<0)ServiceNote=FogFitNote::Reject(FogFitNote::Target(Slot,Socket,RunnerState.Worn),TEXT("背包缺")+Label(Piece));
            else if(!Stow&&(!List.IsValidIndex(ServiceTile)||List[ServiceTile]!=ServicePiece||ServicePiece.Kind!=Piece))
            {
                SelectService(G,C);
                ServiceNote=TEXT("物品位置已变，请重新确认。");
            }
            else Changed=FogService::Refit(*Run,Slot,Socket,Stow?nullptr:&ServicePiece,ServiceNote);
        }
        else if(G==1&&Apply)
        {
            if(ServiceTile<0)ServiceNote=FogFitNote::Reject(TEXT("头盔"),TEXT("背包缺")+Label(Piece));
            else
            {
                Message.Reset();
                Changed=Run->ChangeWear(Piece,INDEX_NONE,false,ServiceTile);
                ServiceNote=Changed?TEXT("已更换头盔"):Message.IsEmpty()?TEXT("头盔位置已变，配装未变"):Message;
            }
        }
        else if(G==3&&Apply)Changed=FogService::PickSupply(*Run,RoundKey,ServiceNote);
        else if(G==3&&Remove){RunnerState.NextSupply=INDEX_NONE;ServiceNote=TEXT("已取消备用匣选择。");}
        else if(G==3&&Op==EKeys::I)
        {
            Changed=Run->FillMag(RunnerState,INDEX_NONE,INDEX_NONE,RoundKey);
            ServiceNote=Changed?TEXT("正在逐发压弹。按 F 停止。"):TEXT("需要散装弹与未满弹匣。");
        }
        else if(Apply||Op==EKeys::B||Op==EKeys::C||Op==EKeys::R||Op==EKeys::Y)
            ServiceNote=TEXT("回到泊灯号后可采购、制造和维护。");
    }
    else
    {
        if(!V->CanEditWatch()||V->Suspended()){ServiceNote=TEXT("暂时无法更改储物柜");return true;}
        auto Submit=[&](ETask Job,int Row=INDEX_NONE)
        {
            return FogService::Submit(*V,Job,Slot,C,Row,ServiceRevision);
        };
        if(G==0&&(Op==EKeys::Five||Op==EKeys::Six))Changed=V->Buy(Kind(Vest,Op==EKeys::Five?2:3));
        else if(bSightPage&&C&&Op==EKeys::B)Changed=V->Buy(Piece);
        else if(bSightPage&&C&&Op==EKeys::C)Changed=Submit(ETask::MakeLens);
        else if(bSightPage&&Apply)Changed=Submit(ETask::SetSight,C?ServiceTile:INDEX_NONE);
        else if(G==2&&Op==EKeys::T)Changed=V->Buy(Kind(Primary,1));
        else if(G==2&&!bSightPage&&Op==EKeys::B&&C)Changed=V->Buy(Piece);
        else if(G==2&&!bSightPage&&Apply)
        {
            if(C>0&&ServiceTile==INDEX_NONE&&ServiceMount==FrontEnd)
                Changed=Submit(ETask::Finish);
            else Changed=Submit(FogService::FitTask(ServiceMount),C?ServiceTile:INDEX_NONE);
        }
        else if(G==3&&C>0&&Op==EKeys::C)Changed=V->MakePacket(RoundKey,ServiceRevision);
        else if(G==3&&C>0&&(Op==EKeys::B||Op==EKeys::T))ServiceNote=TEXT("可用同口径标准弹委托制弹");
        else if(G!=2&&Op==EKeys::B&&ShopCost(Piece)>0)Changed=V->Buy(Piece);
        else if(Op==EKeys::V&&(G==0||G==2)&&V->Selected.Rank[Slot]<=0)
        {
            const int Rank=V->BestRank(FamilySlot(Slot));
            if(Rank>0)Changed=V->Choose(Slot,Rank);
            else ServiceNote=TEXT("请先将装备放入储物柜");
        }
        else if(Op==EKeys::T&&G==0&&V->Selected.Rank[Vest]<=0)Changed=V->Buy(Kind(Vest,1));
        else if(Op==EKeys::C&&G==0)Changed=Submit(ETask::Make);
        else if(Op==EKeys::R&&G<2)Changed=Submit(ETask::FixShell);
        else if(Op==EKeys::Y&&G==0)Changed=Submit(bRearPlate?ETask::FixBack:ETask::FixFront);
        else if(G==0&&(Apply||Remove))
        {
            if(Apply&&ServiceTile<0)ServiceNote=FogFitNote::Reject(bRearPlate?TEXT("后背插板"):TEXT("前胸插板"),TEXT("储物柜缺")+Label(Piece));
            else Changed=Submit(bRearPlate?ETask::SetBack:ETask::SetFront,Remove?INDEX_NONE:ServiceTile);
        }
        else if(G==1&&Apply)
        {
            if(ServiceTile<0)ServiceNote=FogFitNote::Reject(TEXT("头盔"),TEXT("储物柜缺")+Label(Piece));
            else Changed=V->Choose(Helmet,C+1,ServiceTile);
        }
        else if(G==1&&Remove)Changed=V->Choose(Helmet,0);
        else if(G==3)
        {
            if(Op==EKeys::I)Changed=V->Refill(RoundKey);
            if(Op==EKeys::T)Changed=V->Buy(KeyPacket(RoundKey,12));
            if(Op==EKeys::O)Changed=V->Buy(StandardMag(ServiceCalibre,0,0));
            if(Apply||Op==EKeys::G)
            {
                const bool Loose=Op==EKeys::G;
                const auto Stock=V->LockerItems();
            const FFogTile* Chosen=nullptr;
            for(const auto& Parcel:Stock)
            {
                const int K=Parcel.Kind;
                if(!(Loose?IsBox(K):IsMag(K))||!Rounds(K)||AmmoKey(K)!=RoundKey)continue;
                if(!Chosen||Rounds(K)>Rounds(Chosen->Kind))Chosen=&Parcel;
            }
            if(Chosen)Changed=V->AddSupply(Chosen->Kind,V->Ledger.Shelves.IndexOfByKey(*Chosen));
            if(!Changed&&V->Report.IsEmpty())ServiceNote=TEXT("没有可分配的同类库存。");
            }
            auto Fit=V->Selected;auto& Rack=Fit.Pouches;
            if(Remove||Op==EKeys::Y)
            {
                int Index=INDEX_NONE;
                for(int J=0;J<Rack.Num();++J)
                {
                    if(!Rounds(Rack[J])||AmmoKey(Rack[J])!=RoundKey)continue;
                    if(Remove||(IsMag(Rack[J])&&(Index<0||Rounds(Rack[J])>Rounds(Rack[Index]))))Index=J;
                }
                if(Index<0)ServiceNote=TEXT("快取区没有匹配的物品。");
                else
                {
                    if(Remove)Fit.RemovePocket(Index);
                    else
                    {
                        auto& Anchors=Fit.PocketCells;
                        if(Anchors.Num()!=Rack.Num())
                        {
                            Anchors.Reset();
                            for(auto& It:Fit.PocketGrid().Tiles)Anchors.Add(It.Cell);
                        }
                        if(Anchors.Num()!=Rack.Num()){ServiceNote=TEXT("快取格位异常，已取消。");return true;}
                        const int64 RoundOrder=Fit.LayersAt(0);
                    Fit.SetLayers(0,Fit.LayersAt(Index));Fit.SetLayers(Index,RoundOrder);
                    Rack.Swap(0,Index);Anchors.Swap(0,Index);
                    }
                    Changed=V->SetFit(Fit);
                    if(Changed)ServiceNote=Remove?TEXT("已卸回储物柜。"):TEXT("已将所选弹匣移到快取首位。");
                }
            }
        }
        if(ServiceNote.IsEmpty())ServiceNote=V->Report;
        if(Changed)
        {
            SyncFitting();
            if(auto* Ch=Runner())Ch->ItemCue(Piece,true);
        }
    }
    if(Changed)SelectService(G,C);
    return true;
}
