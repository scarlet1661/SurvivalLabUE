#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogWorkshop.h"
#include "FogCareer.h"

void ARidgeController::CancelReview()
{
    WorkPending=WorkRevision=INDEX_NONE;
    bProcessMissing=false;
}
TArray<int32> ARidgeController::WorkOrders()const
{
    using namespace FogWorks;
    TArray<int32> List;
    if(WorkGroup==4)
    {
        for(int K=FogStore::FirstCare;K<FogStore::EndCare;++K)
            if(FogWatch::MedicalGoal(MedicalJob(K)))List.Add(MedicalJob(K));
    }
    else if(WorkGroup==3)
    {
        const auto& L=Voyage()->Ledger;
        for(int K=FogStore::Gear;K<FogStore::Mag;++K)
            if(L.Count(K)>0&&Recycle(K)>=0)List.Add(Recycle(K));
    }
    else if(WorkGroup>=0&&WorkGroup<3)
    {
        constexpr int Bounds[]={First,First+RawCount,First+RawCount+EquipCount,Last};
        for(int I=Bounds[WorkGroup];I<Bounds[WorkGroup+1];++I)List.Add(I);
    }
    return List;
}
void ARidgeController::OpenOrder(int32 Id)
{
    using namespace FogWorks;
    auto* V=Voyage();
    if(!V||V->Suspended())return;
    WorkMaterial=INDEX_NONE;WorkMore=0;WorkTrail.Reset();
    V->Report.Reset();
    if(FogWatch::IsRecipe(Id))
    {
        ViewPage(EFogPage::Bench);PickRow(FogStore::SlotOf(Id));UpgradeTo=FogStore::GradeOf(Id);
        return;
    }
    if(Id>=FogStore::Device&&Id<FogStore::Gear)
    {
        ViewPage(EFogPage::Workshop);PickRow(Id-FogStore::Device);return;
    }
    if(Page!=EFogPage::Fabricate)ViewPage(EFogPage::Fabricate);
    CancelReview();
    WorkGroup=IsMedical(Id)?4:Id>=Salvage?3:Id>=First+RawCount+EquipCount?2:Id>=First+RawCount?1:0;
    Choice=FMath::Max(0,WorkOrders().IndexOfByKey(Id));
}
void ARidgeController::FollowOrder(int32 Id)
{
    const bool BackFromBench=Id==INDEX_NONE&&Page==EFogPage::Bench;
    const bool Module=Page==EFogPage::Workshop;
    if((Page!=EFogPage::Fabricate&&!Module&&!BackFromBench)||WorkPending>=0||!Voyage()||Voyage()->Suspended())return;
    auto Trail=WorkTrail;
    const int Material=WorkMaterial;
    if(Id==INDEX_NONE)
    {
        if(Trail.IsEmpty())return;
        Id=Trail.Pop(EAllowShrinking::No);
    }
    else
    {
        int Current=INDEX_NONE;
        if(Module)
        {
            if(Choice<0||Choice>=Fog::Devices)return;
            Current=FogStore::Device+Choice;
        }
        else
        {
            const auto List=WorkOrders();
            if(!List.IsValidIndex(Choice))return;
            Current=List[Choice];
        }
        if(Id==Current)return;
        const int Seen=Trail.IndexOfByKey(Id);
        if(Seen!=INDEX_NONE)Trail.SetNum(Seen);
        else Trail.Add(Current);
    }
    const auto Destination=FogWorks::Plan(Voyage()->Ledger,Id);
    if(!Destination.Usable())return;
    OpenOrder(Id);
    if(Material>=0&&Destination.Inputs.ContainsByPredicate([Material](const auto& Input){return Input.Kind==Material;}))
        WorkMaterial=Material;
    if(Page==EFogPage::Fabricate||Page==EFogPage::Bench||Page==EFogPage::Workshop)WorkTrail=MoveTemp(Trail);
}

bool ARidgeController::WorkKey(FKey K)
{
    using namespace FogWorks;
    auto* V=Voyage();
    if(!V)return false;
    const auto& L=V->Ledger;
    if(Page==EFogPage::Watch)return NightKey(K);
    auto Pin=[&](int Id)
    {
        if(Id>=0&&V->PinRecipe(L.Recipe==Id?INDEX_NONE:Id))Runner()->Cue(TEXT("paper"),.23f);
        return true;
    };
    if(Page!=EFogPage::Fabricate)
    {
        if(V->Suspended())return false;
        const bool Home=Page==EFogPage::Depot,Shop=Page==EFogPage::Market,Store=Page==EFogPage::Warehouse;
        const bool Device=Page==EFogPage::Workshop,Upgrade=Page==EFogPage::Bench;
        if(!Home&&!Shop&&!Store&&!Device&&!Upgrade)return false;
        if((Device||Upgrade)&&!WorkTrail.IsEmpty()&&(K==EKeys::Escape||K==EKeys::BackSpace||K==EKeys::N))
        {
            FollowOrder(INDEX_NONE);return true;
        }
        if(K==EKeys::J&&Home)
        {
            V->Report.Reset();ViewPage(EFogPage::Watch);Runner()->Cue(TEXT("paper"),.17f);return true;
        }
        if(K==EKeys::Z&&Device)return Pin(FogStore::Device+Choice);
        if(K==EKeys::Z&&Upgrade)return Pin(FogStore::Kind(Choice,UpgradeTo));
        if(K!=EKeys::N)return false;
        const int Chosen=Store?(L.Shelves.IsValidIndex(Choice)?L.Shelves[Choice].Kind:L.OverflowKind()):INDEX_NONE;
        int Id=L.Recipe>=First?L.Recipe:First;
        if(FogStore::IsPart(Chosen))Id=ComponentJob(Chosen);
        else if(Recycle(Chosen)>=0)Id=Recycle(Chosen);
        else if(Store&&Chosen>=0&&Chosen<FogStore::Device)
            for(int J=0;J<RawCount;++J)
            {
                const FJob Target=Plan(L,First+J);
                if(Target.Inputs.ContainsByPredicate([Chosen](const FInput& I){return I.Kind==Chosen;}))
                {Id=First+J;break;}
            }
        OpenOrder(Id);return true;
    }
    if((K==EKeys::BackSpace||K==EKeys::Escape)&&WorkPending>=0){CancelReview();V->Report.Reset();return true;}
    if(K==EKeys::BackSpace||(K==EKeys::Escape&&!WorkTrail.IsEmpty())){FollowOrder(INDEX_NONE);return true;}
    if(K==EKeys::Escape||K==EKeys::N){ViewPage(EFogPage::Depot);V->Report.Reset();return true;}
    if(K==EKeys::Tab||K==EKeys::K||K==EKeys::R||K==EKeys::J)
    {
        ViewPage(EFogPage::Depot);V->Report.Reset();Hotkey(K);return true;
    }
    if(K==EKeys::V&&L.Recipe>=0){OpenOrder(L.Recipe);return true;}
    if(K==EKeys::One||K==EKeys::Two||K==EKeys::Three||K==EKeys::Four||K==EKeys::Five||K==EKeys::Left||K==EKeys::Right)
    {
        WorkGroup=K==EKeys::One?0:K==EKeys::Two?1:K==EKeys::Three?2:K==EKeys::Four?3:K==EKeys::Five?4:
            (WorkGroup+(K==EKeys::Left?4:1))%5;
        WorkMaterial=INDEX_NONE;WorkMore=0;WorkTrail.Reset();
        Choice=0;CancelReview();V->Report.Reset();return true;
    }
    const auto Orders=WorkOrders();
    if(Orders.IsEmpty())return true;
    const bool Up=K==EKeys::Up||K==EKeys::MouseScrollUp;
    if(Up||K==EKeys::Down||K==EKeys::MouseScrollDown)
    {
        PickRow((Choice+Orders.Num()+(Up?-1:1))%Orders.Num());return true;
    }
    if(!Orders.IsValidIndex(Choice))return true;
    const auto Basic=Plan(L,Orders[Choice]);
    if(K==EKeys::C)
    {
        const bool Expand=!bProcessMissing&&Combine(L,Basic).Usable();
        CancelReview();bProcessMissing=Expand;V->Report.Reset();return true;
    }
    const auto Job=bProcessMissing?Combine(L,Basic):Basic;
    if(!Job.Usable())return true;
    if(K==EKeys::Z&&!Job.IsSalvage())
    {
        const bool Expanded=bProcessMissing;
        CancelReview();bProcessMissing=Expanded;return Pin(Job.Id);
    }
    const int Index=K==EKeys::F?0:K==EKeys::G?1:K==EKeys::H?2:-1;
    if(!bProcessMissing&&Job.Inputs.IsValidIndex(Index)&&FogStore::IsPart(Job.Inputs[Index].Kind))
    {FollowOrder(ComponentJob(Job.Inputs[Index].Kind));return true;}
    if(K==EKeys::X)
    {
        const bool Expanded=bProcessMissing;
        CancelReview();bProcessMissing=Expanded;
        FFogLedger WouldBe;
        V->Report.Reset();
        if(Preview(*V,Job,WouldBe,V->Report))
        {
            WorkPending=Job.Id;WorkRevision=L.Revision;
            Runner()->Cue(TEXT("paper"),.18f);
        }
        return true;
    }
    if(K==EKeys::Enter&&WorkPending>=0)
    {
        const int Reviewed=WorkPending,Revision=WorkRevision;
        const bool Expanded=bProcessMissing;
        CancelReview();
        if(Reviewed!=Job.Id){V->Report=TEXT("已取消，请核对新的工单。");return true;}
        if(V->Fabricate(Reviewed,Revision,Expanded))
        {
            if(Job.Improvement)Runner()->Cue(TEXT("seal"),.27f);
            else Runner()->ItemCue(Job.Output,true);
            Choice=FMath::Clamp(Choice,0,FMath::Max(0,WorkOrders().Num()-1));
        }
    }
    return true;
}
