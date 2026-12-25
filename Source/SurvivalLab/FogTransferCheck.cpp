#include "FogReach.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "FogOrigin.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
namespace
{
    bool SameFreight(const TArray<FFogTile>& A,const TArray<FFogTile>& B)
    {
        if(A.Num()!=B.Num())return false;
        for(int I=0;I<A.Num();++I)
            if(A[I].Kind!=B[I].Kind||A[I].Cell!=B[I].Cell||A[I].bTurned!=B[I].bTurned||!(A[I].State==B[I].State))return false;
        return true;
    }
}
void FFogReach::TestTransfer(ARidgeController& PC)
{
    using namespace FogReach;
    using namespace FogCamp;
    if(PC.bChangingWorld||PC.bStartDepot||PC.Elapsed<.22f)return;
    auto* V=PC.Voyage();
    auto* Cabin=PC.Quarters.Get();
    auto* S=PC.PersonalStory.Get();
    if(!PC.bTesting||!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))||!S||!S->Signed()||!S->Identity.IsValid())
    {PC.Require(false,TEXT("relocation needs the signed lab slot"));PC.EndBench();return;}
    if(!Cabin||!Cabin->Inside())return;
    const bool Own=FParse::Param(FCommandLine::Get(),TEXT("RidgeMoveSelf"));
    const bool Await=FParse::Param(FCommandLine::Get(),TEXT("RidgeMoveAwait"));
    const bool Final=FParse::Param(FCommandLine::Get(),TEXT("RidgeMoveHome"));
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const auto& L=V->Ledger;
    auto& Field=Cabin->Reach;
    auto& Pass=L.Transfer;
    const auto& D=L.Duty;
    const int Plot=Own||D.Way==FogDuty::Buried?13:4;
    const auto Me=Member(PC);
    const auto Piece=FogStore::Supply(2,5,false,30);
    const auto Mixed=FFogSpec::Magazine(37);
    const auto Body=L.Wearing.Digest();
    auto Check=[&](bool OK,const TCHAR* Label)
    {
        PC.Require(OK,Label);
        if(!OK)
        {
            UE_LOG(LogTemp,Display,TEXT("MOVE_ERROR stage=%d page=%d near=%d screen=%d trust=%d rev=%d funds=%d transit=%d save=%s hint=%s"),
                PC.Stage,Field.Page,Field.Nearby(*Cabin),int(PC.DutyPage.Screen),D.Checked,L.Revision,Pass.Fund,
                Pass.Freight.Num(),*V->Report,*Cabin->Hint);
            PC.EndBench();
        }
        return OK;
    };
    auto K=[&](FKey Key){PC.Hotkey(Key);};
    auto Shot=[&](const TCHAR* Name)
    {
        if(!Render||PC.bObserved)return false;
        PC.TakeFrame(Name);PC.bObserved=true;return true;
    };
    auto Log=[&](const TCHAR* Stage)
    {
        UE_LOG(LogTemp,Display,TEXT("MOVE_OK %s format=%d rev=%d lot=%d credit=%d loose=%d box=%d transit=%d delivered=%d"),
            Stage,L.SaveFormat(),L.Revision,L.Camp.Lot,L.Credits,L.Shelves.Num(),L.Camp.Cargo.Num(),Pass.Freight.Num(),Pass.Delivered);
        PC.EndBench();
    };
    auto FinishMove=[&]()
    {
        if(!Check(L.Placed()&&L.SaveFormat()==18&&Pass.Member==Me&&L.Camp.Home(Me,Plot)&&Pass.Delivered>0&&
            !Pass.Flying()&&!Pass.Fund&&D.CanShip()==(Plot==4),TEXT("permanent independent route and receipt")))return;
        if(!Check(Plot==4?(FogStore::FindPiece(L.Camp.Cargo,Piece,Mixed)>=0&&!L.Count(Piece)):
            (L.Camp.Cargo.IsEmpty()&&L.Count(Piece)==1&&FogStore::FindPiece(L.Shelves,Piece,Mixed)>=0),
            TEXT("same mixed magazine in only one store on the correct route")))return;
        if(!Check(!L.Wearing.Gear.IsEmpty(),TEXT("equipped articles from the lab were never shipped")))return;
        Log(Final?TEXT("cold-home"):Plot==4?TEXT("signed"):TEXT("self-built"));
    };
    auto Land=[&]()
    {
        PC.ViewPage(EFogPage::Field);Cabin->Show(ECabinPage::Passage);
        K(EKeys::One);K(EKeys::Four);K(EKeys::Five);
        if(!Check(Field.Active()&&Field.bValid&&Field.Here(*Cabin)==Plot,TEXT("arrive on registered destination")))return;
        PC.Advance(Await?5:4);
    };
    switch(PC.Stage)
    {
    case 0:
    {
        if(Final){FinishMove();return;}
        if(Await)
        {
            if(!Check(L.SaveFormat()==18&&Pass.Flying()&&Pass.Delivered==0&&L.Camp.Cargo.IsEmpty()&&
                !L.Count(Piece)&&FogStore::FindPiece(Pass.Freight,Piece,Mixed)>=0,TEXT("restart while manifest sealed preserves sole ownership")))return;
            Land();return;
        }
        if(!Check(D.Member==Me&&D.Checked==1&&D.bWarrant&&D.CanChoose()&&L.Returns==1&&!D.Way&&
            !Pass.Issued()&&!L.Camp.Pitched(),TEXT("real laboratory clearance in this member's slot")))return;
        FBook BookCopy;
        if(!Check(BookCopy.Reserve(Area(*V),Plot,Me),TEXT("choose own destination before leaving ship")))return;
        auto Prep=L;
        Prep.Stock[0]+=1;
        if(!Check(Prep.Deposit(Piece,Mixed),TEXT("test piece added to isolated shelf")))return;
        Prep.Arrange();
        const int Index=FogStore::FindPiece(Prep.Shelves,Piece,Mixed);
        if(!Check(Index>=0,TEXT("test piece is on actual shelf")))return;
        Prep.Shelves.Swap(0,Index);
        if(!Check(V->Commit(Prep),TEXT("commit unlisted cargo for A5 or B5")))return;
        PC.ViewPage(EFogPage::Depot);K(EKeys::J);K(EKeys::G);K(EKeys::Enter);
        for(int I=0;I<3;++I)
            if(D.Copy(I).Matches(D.Original()))K(I==0?EKeys::One:I==1?EKeys::Two:EKeys::Three);
        K(EKeys::Enter);K(EKeys::T);K(Own?EKeys::Two:EKeys::One);K(EKeys::Enter);K(EKeys::T);
        if(!Check(PC.DutyPage.Screen==FogDuty::Plans&&D.Way==(Own?FogDuty::Buried:FogDuty::Declared)&&
            D.CanShip()==!Own&&!Pass.Issued(),TEXT("personal choice enables only this route")))return;
        PC.Advance();return;
    }
    case 1:
    {
        if(Shot(TEXT("RelocationTerms")))return;
        const int Money=L.Credits;
        const int Revision=L.Revision;
        const auto Units=L.Contents();
        if(Own)
        {
            auto Poor=L;Poor.Credits=199;FString Message;
            if(!Check(!FFogTransfer::Issue(Poor,Message)&&Message.Contains(TEXT("还差 1 CR"))&&
                Poor.Credits==199&&!Poor.Transfer.Issued(),TEXT("one credit short cannot reserve or deduct")))return;
        }
        K(EKeys::Enter);
        if(!Check(Pass.Issued()&&Pass.Fund==(Own?200:0)&&L.Credits==Money-Pass.Fund&&L.SaveFormat()==18&&
            !V->VisitLeader(S,Revision,FogDuty::IssuePass)&&!V->VisitLeader(S,L.Revision,FogDuty::IssuePass)&&
            L.Revision==Revision+1&&Body==L.Wearing.Digest()&&Units==L.Contents(),TEXT("issued once, fund held only for expelled member")))return;
        K(EKeys::T);
        PC.Advance();return;
    }
    case 2:
        if(Shot(TEXT("RelocationPass")))return;
        Land();return;
    case 4:
    {
        K(EKeys::F);
        if(!Check(Field.Page==Clearing,TEXT("price review before accepting")))return;
        PC.Advance(40);return;
    }
    case 40:
    {
        if(Shot(TEXT("RelocationPitch")))return;
        const int RevBefore=L.Revision,Money=L.Credits;
        K(EKeys::Escape);K(EKeys::G);
        if(!Check(!Field.Active()&&!L.Camp.Pitched()&&L.Revision==RevBefore&&Money==L.Credits&&
            Pass.Fund==(Own?200:0),TEXT("leaving before pitching preserves cash, escrow and property")))return;
        Cabin->Show(ECabinPage::Passage);K(EKeys::One);K(EKeys::Four);K(EKeys::Five);
        if(!Check(Field.Active()&&Field.Here(*Cabin)==Plot,TEXT("return to the same lot")))return;
        PC.Advance(41);return;
    }
    case 41:
    {
        const int Start=L.Credits;
        const int Spools=L.Count(0);
        K(EKeys::F);K(EKeys::Enter);
        if(!Check(L.Camp.Home(Me,Plot)&&L.Credits==Start-(Own?0:200)&&L.Count(0)==Spools-1&&Pass.Fund==0&&
            Pass.Delivered==(Own?1:0),TEXT("use either reserved or current money once")))return;
        PC.Advance(5);return;
    }
    case 5:
    {
        const auto Diff=Center(Plot)+FVector(12,-11,0)-Field.Local(*Cabin);
        if(PC.Elapsed>10){Check(false,TEXT("could not walk to lock"));return;}
        PC.SetControlRotation(FRotator(-10,Diff.Rotation().Yaw,0));
        if(Diff.Size2D()>35){PC.Forward=1;return;}
        PC.Forward=0;PC.Runner()->GetCharacterMovement()->StopMovementImmediately();
        K(EKeys::F);K(EKeys::P);
        if(!Check(Field.Page==Transit,TEXT("enter waybill from in-world lock")))return;
        PC.Advance();return;
    }
    case 6:
    {
        if(Shot(Own?TEXT("RelocationBuried"):Await?TEXT("RelocationArrival"):TEXT("RelocationPreview")))return;
        const int Prev=L.Revision;
        if(Own)
        {
            K(EKeys::Enter);
            auto Copy=L;FString Problem;
            if(!Check(!Prepare(Copy,Me,Plot,Order::Fly,0,1000,Problem)&&L.Revision==Prev&&
                FFogTransfer::Manifest(L).IsEmpty(),TEXT("self settlement can never call aircraft or recover a second fund")))return;
            FinishMove();return;
        }
        if(Await)
        {
            if(Pass.Due>FDateTime::UtcNow().ToUnixTimestamp())
            {
                if(PC.Elapsed>13)Check(false,TEXT("arrival did not occur"));
                return;
            }
            const auto Items=Pass.Freight;
            K(EKeys::Enter);
            if(!Check(!Pass.Flying()&&Field.Page==Chest&&Pass.Delivered==Items.Num()&&
                SameFreight(Items,L.Camp.Cargo)&&Body==L.Wearing.Digest(),TEXT("sign all reserved positions without duplicating any state")))return;
            auto Clone=L;FString Why;
            if(!Check(!Prepare(Clone,Me,Plot,Order::Sign,0,1900000000,Why)&&
                !Prepare(Clone,Me,Plot,Order::Recall,0,1900000000,Why)&&L.Revision==Prev+1,
                TEXT("duplicate confirmation and recall rejected")))return;
            FinishMove();return;
        }
        const auto Before=L.Contents();
        const auto First=L.Shelves[Field.Manifest[0]];
        if(!Check(!Field.Manifest.IsEmpty()&&!Pass.Flying()&&L.Camp.Cargo.IsEmpty(),TEXT("non-destructive preview")))return;
        K(EKeys::Enter);
        if(!Check(Pass.Flying()&&L.Revision==Prev+1&&!L.Count(Piece)&&
            FogStore::FindPiece(Pass.Freight,Piece,Mixed)>=0&&L.Camp.Cargo.IsEmpty()&&Body==L.Wearing.Digest(),
            TEXT("exact mixed magazine sealed once outside both inventories")))return;
        auto Tamper=L;
        Tamper.Transfer.Freight[0].Cell=3000;
        if(!Check(!Tamper.Placed()&&Tamper.Key()!=L.Key(),TEXT("bad reserved cell fails validation and digest")))return;
        auto Draft=L;
        FString Problem;
        if(!Check(!Prepare(Draft,FGuid::NewGuid(),Plot,Order::Sign,0,Pass.Due,Problem)&&
            !Prepare(Draft,Me,Plot+1,Order::Sign,0,Pass.Due,Problem)&&
            !Prepare(Draft,Me,Plot,Order::Sign,0,Pass.Due-1,Problem)&&
            !Prepare(Draft,Me,Plot,Order::Fly,0,Pass.Due,Problem)&&
            !Prepare(Draft,Me,Plot,Order::Store,0,Pass.Due,Problem)&&Draft.Key()==L.Key(),
            TEXT("foreign, early or duplicate deliveries and competing fills blocked")))return;
        const auto Batch=Pass.Freight;
        auto Incoming=L;
        ++Incoming.Units(0);
        Incoming.Shelves.Emplace(0,First.Cell);
        if(!Check(Incoming.Placed()&&Prepare(Incoming,Me,Plot,Order::Recall,0,Pass.Due,Problem),
            TEXT("new ship loot occupying original cell does not block recall")))return;
        Incoming.Arrange();
        if(!Check(Incoming.Placed()&&Incoming.Count(0)==Before[0]+1+Incoming.Wearing.Count(0)&&
            FogStore::FindPiece(Incoming.Shelves,Piece,Mixed)>=0&&Incoming.Count(Piece)==1,
            TEXT("return preserves new loot in place and exact recovered item")))return;
        auto Limit=L;
        Limit.Units(Piece)=100000;
        const auto Key=Limit.Key();
        if(!Check(!Prepare(Limit,Me,Plot,Order::Recall,0,Pass.Due,Problem)&&Key==Limit.Key()&&
            Limit.Transfer.Flying(),TEXT("a saturated ship retains its complete shipment")))return;
        Draft.Duty.Checked=1;
        if(!Check(!Prepare(Draft,Me,Plot,Order::Sign,0,Pass.Due,Problem)&&
            Prepare(Draft,Me,Plot,Order::Recall,0,Pass.Due,Problem)&&Draft.Contents()==Before,
            TEXT("even revoked air clearance allows lost freight to be restored")))return;
        K(EKeys::R);
        if(!Check(!Pass.Flying()&&Field.Page==Chest&&Before==L.Contents()&&
            L.Shelves[0]==First&&FogStore::FindPiece(L.Shelves,Piece,Mixed)>=0&&L.Revision==Prev+2&&Body==L.Wearing.Digest(),
            TEXT("recall returns complete contents and mixed state")))return;
        K(EKeys::P);K(EKeys::Enter);
        if(!Check(Pass.Flying()&&!L.Count(Piece)&&L.Placed()&&SameFreight(Batch,Pass.Freight)&&Pass.Delivered==0,TEXT("resend moves the original only")))return;
        PC.Advance();return;
    }
    case 7:
        if(Shot(TEXT("RelocationSealed")))return;
        K(EKeys::Escape);K(EKeys::G);
        if(!Check(Pass.Flying()&&!Field.Active()&&L.Camp.Cargo.IsEmpty(),TEXT("leaving the lot does not sign for delivery")))return;
        Log(TEXT("interrupt"));return;
    }
}
#endif
