#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogOrigin.h"
#include "FogRun.h"
#include "FogCabin.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::DutyTest()
{
    using namespace FogDuty;
    auto* V=Voyage();
    if(bChangingWorld||bStartDepot||Elapsed<.23f)return;
    if(!bTesting||!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))||!PersonalStory)
    {Require(false,TEXT("duty checks require isolated cabin and identity"));EndBench();return;}
    const auto& L=V->Ledger;
    const auto& D=L.Duty;
    auto& Phase=V->Phase;
    auto& P=DutyPage;
    const bool Hide=FParse::Param(FCommandLine::Get(),TEXT("RidgeHide"));
    const bool Poor=FParse::Param(FCommandLine::Get(),TEXT("RidgePoor"));
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    auto Proof=[&](bool OK,const TCHAR* Text)
    {
        Require(OK,Text);
        if(!OK)
        {
            UE_LOG(LogTemp,Display,TEXT("DUTY_ERROR stage=%d phase=%d page=%d returns=%d revision=%d reason=%s"),
                Stage,Phase,int(Page),L.Returns,L.Revision,*V->Report);
            EndBench();
        }
        return OK;
    };
    auto Frame=[&](const TCHAR* KeyName)
    {
        if(!Render||bObserved)return false;
        TakeFrame(KeyName);bObserved=true;return true;
    };
    auto Find=[&]()
    {
        const auto Slip=D.Original();
        for(int I=0;I<3;++I)
        {
            const auto Copy=D.Copy(I);
            if(Copy.Post==Slip.Post&&Copy.Minute==Slip.Minute&&Copy.Number==Slip.Number)return I;
        }
        return -1;
    };
    auto Select=[&](int Index){Hotkey(Index==0?EKeys::One:Index==1?EKeys::Two:EKeys::Three);};
    auto File=[&](){Select(Find());Hotkey(EKeys::Enter);};
    auto Go=[&]()
    {
        auto Setup=L;Setup.Cabin.Issued=Setup.Expeditions;
        if(!Proof(V->Commit(Setup),TEXT("valid departure allowance on isolated ledger")))return;
        V->Kit=0;V->Contract=-1;V->Module=-1;V->Level=0;
        V->MapId=Phase==0?0:1;
        Hotkey(EKeys::Escape);Hotkey(EKeys::Escape);
        if(!Proof(Page==EFogPage::Depot&&!P.Screen,TEXT("return from duty contact to ordinary departure")))return;
        ++Phase;
        Deploy();
        Proof(bChangingWorld,TEXT("regular launch accepted"));
    };
    if(Read)
    {
        if(Elapsed<1)return;
        if(!Proof(PersonalStory->Signed()&&D.Arrival==PersonalStory->Path&&D.Member==PersonalStory->Identity&&
            L.Placed()&&L.SaveFormat()==15,TEXT("cold load bound to signed owner")))return;
        for(int I=0;I<2;++I)
        {
            auto* Entry=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(I),0));
            if(!Proof(Entry&&Entry->Format==15&&Entry->Stamp==Entry->Ledger.Key()&&Entry->Ledger.Placed(),TEXT("both save slots cover duty changes")))return;
        }
        if(!Proof(D.Way==(Hide?Buried:Declared)&&D.Cleared()&&D.CanShip()==!Hide&&!D.bWarrant&&
            !D.CanCheck(L.Returns)&&!D.CanChoose(),TEXT("no duplicate authority or claim after restart")))return;
        EndBench();return;
    }
    if(InFog())
    {
        auto* Run=Fog();
        if(!Run||!Run->bReady||Run->R().Runners.IsEmpty())return;
        auto& S=V->Round;
        auto& W=Run->Player();
        if(!Proof(S.bStarted&&!S.bPractice&&W.bStockIssued&&D.Checked==(Phase+1)/2,
            TEXT("duty and personal inventory survive actual level change")))return;
        const int Want=1+int(Phase==3);
        if(!Proof(W.BagPieces(FogStore::Patch)==Want,Phase==3?TEXT("trusted runner receives second physical first aid kit"):
            TEXT("baseline runner receives normal first aid kit")))return;
        Run->StockPack(W);
        if(!Proof(W.BagPieces(FogStore::Patch)==Want,TEXT("rearming cannot repeat support")))return;
        if(!Proof(S.bMessMeal==(Phase==1)&&L.Cabin.Fed==0,TEXT("lunch redeemed on first outing only")))return;
        Run->EndRound(EFogOutcome::Evacuated);
        if(!Proof(S.bSaved&&L.Returns==(Phase+1)/2&&D.CanCheck(L.Returns),TEXT("successful settlement earns next dated slip")))return;
        ++Phase;Run->SendHome(false);return;
    }
    if(!Quarters||!Quarters->Inside())return;
    switch(Stage)
    {
    case 0:
    {
        if(!Phase)
        {
            if(!Proof(V->Slot<0&&L.SaveFormat()==14&&!D.Met()&&!PersonalStory->Signed(),TEXT("unopened game remains format fourteen")))return;
            if(!Proof(!V->VisitLeader(PersonalStory,L.Revision,Meet),TEXT("anonymous player cannot claim trust")))return;
            PersonalStory->Identity=FGuid::NewGuid();PersonalStory->Alias=TEXT("WATCH7");
            if(!Proof(PersonalStory->Store(*this,true),TEXT("test identity registered through normal save")))return;
            PersonalStory->Path=Poor?FogOrigin::Technician:Hide?FogOrigin::Office:FogOrigin::Leaver;
            if(Poor)PersonalStory->Port=1;
            if(!Proof(PersonalStory->Store(*this,false),TEXT("independent personal route saved")))return;
            if(!Proof(FString(Greeting(2)).Contains(TEXT("孩子"))&&!FString(Greeting(1)).Contains(TEXT("孩子"))&&
                !FString(Greeting(3)).Contains(TEXT("孩子")),TEXT("only former employee gets the family greeting")))return;
            auto Seed=Poor?FFogLedger{}:L;
            if(Poor)Seed.Credits=0;
            if(!Proof(V->Commit(Seed)&&L.SaveFormat()==14,TEXT("unchanged pre-duty storage version written")))return;
            if(!Poor&&!Proof(V->Choose(FogStore::Pack,1),TEXT("bring ordinary bag for aid count")))return;
        }
        ViewPage(EFogPage::Depot);Hotkey(EKeys::J);
        if(!Proof(Page==EFogPage::Watch,TEXT("night watch opens through normal J")))return;
        Hotkey(EKeys::G);
        if(!Proof(P.Screen==Duty&&L.Placed(),TEXT("contact via G")))return;
        Advance(Phase==0?1:Phase==2?6:Phase==4?8:12);return;
    }
    case 1:
    {
        if(Frame(TEXT("meet")))return;
        const int Prev=L.Revision;
        const auto Items=L.Contents();
        const auto Worn=L.Wearing.Digest();
        const int Money=L.Credits;
        Hotkey(EKeys::Enter);
        if(!Proof(D.Met()&&D.Trust()==0&&L.SaveFormat()==15&&L.Credits==Money&&Worn==L.Wearing.Digest()&&Items==L.Contents()&&
            L.Revision==Prev+1,TEXT("first duty entry upgrades old record keeping inventory intact")))return;
        if(!Proof(!V->VisitLeader(PersonalStory,L.Revision,Meet)&&!V->VisitLeader(PersonalStory,Prev,Compare,Find())&&
            !V->VisitLeader(PersonalStory,L.Revision,FogDuty::Choose,Declared),TEXT("duplicate introduction stale record and missing warrant blocked")))return;
        Hotkey(EKeys::B);
        if(!Proof(V->Selected.Borrowed()==Poor&&L.Credits==Money&&L.Contents()==Items,TEXT("old loan conditions and no free player inventory")))return;
        if(Poor){EndBench();return;}
        Hotkey(EKeys::Enter);
        Advance();return;
    }
    case 2:
    {
        if(Frame(TEXT("compare")))return;
        if(!Proof(P.Screen==Match&&Find()>=0&&D.Checked==0,TEXT("pairing requires one specific slip")))return;
        Select((Find()+1)%3);Hotkey(EKeys::Enter);
        if(!Proof(!D.Checked&&!L.Cabin.Fed&&P.Screen==Match&&!V->Report.IsEmpty(),TEXT("wrong ticket remains retryable without trust or meal")))return;
        Advance();return;
    }
    case 3:
        if(Frame(TEXT("wrong")))return;
        File();
        if(!Proof(P.Screen==Duty&&D.Checked==1&&L.Cabin.Fed&&D.Trust()==1&&!D.ExtraKit(),
            TEXT("first shared job feeds the runner without changing a kit")))return;
        Hotkey(EKeys::Enter);
        if(!Proof(P.Screen==Duty&&D.Checked==1&&!V->VisitLeader(PersonalStory,L.Revision,Compare,Find()),
            TEXT("cannot farm the same receipt")))return;
        Hotkey(EKeys::T);Advance();return;
    case 4:
        if(Frame(TEXT("terms")))return;
        Hotkey(EKeys::Two);Hotkey(EKeys::Enter);
        if(!Proof(P.Screen==Plans&&!D.Way&&!D.CanShip(),TEXT("preview alone cannot determine departure")))return;
        Hotkey(EKeys::Escape);Go();return;
    case 6:
    {
        if(!Proof(D.Checked==1&&D.CanCheck(L.Returns),TEXT("night log preserved and new return available")))return;
        Hotkey(EKeys::Enter);File();
        if(!Proof(D.Trust()==2&&D.Cleared()&&D.ExtraKit()&&!L.Cabin.Fed,TEXT("second dated job opens inquiries and additional aid")))return;
        auto Invalid=L;
        Invalid.Duty.Checked=0;
        if(!Proof(!Invalid.Valid()&&Invalid.Key()!=L.Key(),TEXT("receipt bounds and duty key checked")))return;
        auto* Wrong=DuplicateObject<UFogOrigin>(PersonalStory.Get(),GetTransientPackage());
        Wrong->Identity=FGuid::NewGuid();
        if(!Proof(!V->VisitLeader(Wrong,L.Revision,Meet),TEXT("different operator cannot take over a log")))return;
        Advance();return;
    }
    case 7:
        if(Frame(TEXT("support")))return;
        Go();return;
    case 8:
    {
        if(!Proof(D.Trust()==2&&L.Returns==2&&!D.CanChoose(),TEXT("no synthetic campaign credit in the base game")))return;
        // Only this isolated fixture supplies the later laboratory receipt.
        auto Next=L;Next.Duty.bWarrant=true;
        if(!Proof(V->Commit(Next),TEXT("test-only lab receipt supplied separately")))return;
        Hotkey(EKeys::T);
        if(!Proof(P.Screen==Duty&&P.Revision==L.Revision,TEXT("stale screen cancels selection")))return;
        Hotkey(EKeys::T);
        Select(Hide?0:1);Hotkey(EKeys::Escape);
        if(!Proof(P.Screen==Plans&&D.CanChoose()&&!D.Way,TEXT("review either outcome without commitment")))return;
        Select(Hide?1:0);Advance();return;
    }
    case 9:
    {
        if(Frame(TEXT("decision")))return;
        const auto Items=L.Contents();const auto Gear=L.Wearing.Digest();
        const int Cash=L.Credits;
        Hotkey(EKeys::Enter);
        if(!Proof(P.Screen==Duty&&D.Way==(Hide?Buried:Declared)&&D.CanShip()==!Hide&&D.ExtraKit()==!Hide&&
            D.Trust()==(Hide?0:2)&&!D.CanChoose()&&!V->VisitLeader(PersonalStory,L.Revision,FogDuty::Choose,Hide?Declared:Buried),
            TEXT("explicit choice sets contact and shipping only once")))return;
        if(!Proof(Items==L.Contents()&&L.Wearing.Digest()==Gear&&L.Credits==Cash&&PersonalStory->Path==D.Arrival,
            TEXT("no transfer of equipment credits or origin in relationship decision")))return;
        Hotkey(EKeys::Enter);File();
        if(!Proof(D.Checked==3&&D.Trust()==(Hide?1:3)&&D.Cleared()==!Hide,TEXT("external help still accessible after expulsion")))return;
        Advance();return;
    }
    case 10:
        if(Frame(TEXT("settled")))return;
        if(Hide){Go();return;}
        Advance(12);return;
    case 12:
    {
        if(Hide)
        {
            if(!Proof(L.Returns==3&&D.Trust()==1&&D.CanCheck(L.Returns)&&!D.ExtraKit(),
                TEXT("actual third trip opens second aftercare slip without private perks")))return;
            Hotkey(EKeys::Enter);File();
            if(!Proof(D.Cleared()&&!D.CanShip()&&!D.ExtraKit()&&D.Way==Buried&&D.Trust()==2,
                TEXT("second job restores access but not membership transport or extra supplies")))return;
        }
        auto Trial=D;
        for(uint8 Arrival=1;Arrival<=3;++Arrival)for(uint8 Way=Declared;Way<=Buried;++Way)
        {
            Trial.Arrival=Arrival;Trial.Way=Way;Trial.LostAt=Way==Buried?Trial.Checked:-1;
            if(!Proof(Trial.Valid(L.Returns)&&Trial.AvailableEndings(false)==0&&Trial.AvailableEndings(true)==4,
                TEXT("each origin and departure retains all four outcomes after evidence regardless of trust")))return;
        }
        Hotkey(EKeys::T);Advance(11);return;
    }
    case 11:
        if(Frame(TEXT("depart")))return;
        if(!Proof(P.Screen==Plans&&L.Placed()&&D.Cleared()&&D.CanShip()==!Hide&&!D.CanCheck(L.Returns),
            TEXT("active ledger and future relocation capability consistent")))return;
        EndBench();return;
    }
}
#endif
