#include "FogReach.h"
#include "FogCabin.h"
#include "FogCamp.h"
#include "FogRecord.h"
#include "FogOrigin.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
void FFogReach::TestCamp(ARidgeController& PC)
{
    using namespace FogReach;
    using namespace FogCamp;
    if(PC.bChangingWorld||PC.bStartDepot||PC.Elapsed<.24f)return;
    auto* V=PC.Voyage();
    auto* Cabin=PC.Quarters.Get();
    auto* S=PC.PersonalStory.Get();
    if(!PC.bTesting||!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))||!S)
    {PC.Require(false,TEXT("camp test requires isolated ledger"));PC.EndBench();return;}
    if(!Cabin||!Cabin->Inside())return;
    auto& Field=Cabin->Reach;
    const auto& L=V->Ledger;
    const auto& C=L.Camp;
    auto* Body=PC.Runner();
    const auto Me=Member(PC);
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    constexpr int Plot=4;
    const FVector LocalPos=Field.Local(*Cabin)-Center(Plot);
    const int Rifle=FogStore::Kind(FogStore::Primary,2);
    const int Starter=FogStore::Kind(FogStore::Primary,1);
    const int Mag=FogStore::Supply(2,6,false,30);
    FFogSpec Mix=FFogSpec::Magazine(7);
    FFogSpec Gun;Gun.Sight=2;Gun.Grip=1;Gun.Seated=Mag;Gun.SeatedLayers=5;
    auto Check=[&](bool OK,const TCHAR* TestName)
    {
        PC.Require(OK,TestName);
        if(!OK)
        {
            UE_LOG(LogTemp,Display,TEXT("CAMP_ERROR stage=%d pos=%s page=%d near=%d rows=%d rev=%d hint=%s save=%s"),
                PC.Stage,*LocalPos.ToString(),Field.Page,Field.Nearby(*Cabin),C.Cargo.Num(),L.Revision,*Cabin->Hint,*V->Report);
            PC.EndBench();
        }
        return OK;
    };
    auto Frame=[&](const TCHAR* Name)
    {
        if(!Render||PC.bObserved)return false;
        PC.TakeFrame(Name);PC.bObserved=true;return true;
    };
    auto Press=[&](FKey K){PC.Hotkey(K);};
    auto Arrive=[&](){Cabin->Show(ECabinPage::Passage);Press(EKeys::One);Press(EKeys::Four);Press(EKeys::Five);};
    auto Hit=[&](FVector A,FVector B)
    {
        FHitResult R;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CampTest),false,Body);
        const auto Base=Field.CenterWorld(*Cabin,Plot);
        return PC.GetWorld()->LineTraceSingleByChannel(R,A+Base,B+Base,ECC_Visibility,Query);
    };
    auto Walk=[&](FVector To)
    {
        if(PC.Elapsed>9){Check(false,TEXT("camp access blocked"));return;}
        auto Diff=To-LocalPos;
        PC.SetControlRotation(FRotator(-6,Diff.Rotation().Yaw,0));
        if(Diff.Size2D()>35){PC.Forward=1;return;}
        PC.Forward=0;Body->GetCharacterMovement()->StopMovementImmediately();
        if(!Check(Body->GetCharacterMovement()->IsMovingOnGround(),TEXT("walking on accessible path")))return;
        PC.Advance();
    };
    auto Transfer=[&](bool Take,int K,const FFogSpec& Props)
    {
        const auto& Source=Take?C.Cargo:L.Shelves;
        int I=FogStore::FindPiece(Source,K,Props);
        if(!Check(I>=0,TEXT("chosen individual piece is present")))return false;
        Press(Take?EKeys::Right:EKeys::Left);
        for(int N=0;N<I;++N)Press(EKeys::Down);
        const int Before=L.Revision;
        Press(EKeys::Enter);
        return Check(Before+1==L.Revision&&FogStore::FindPiece(Take?L.Shelves:C.Cargo,K,Props)>=0&&
            L.Placed()&&C.Valid(),TEXT("single exact transfer and ledger readback"));
    };
    switch(PC.Stage)
    {
    case 0:
    {
        if(!Read)
        {
            if(!Check(V->Slot<0&&!S->Signed()&&L.Count(Starter)==1&&!L.Count(Rifle)&&!L.Count(Mag),
                TEXT("new slot has one original rifle and neither test item")))return;
            S->Identity=FGuid::NewGuid();S->Alias=TEXT("PORT7");
            if(!Check(S->Store(PC,true),TEXT("issued named badge")))return;
            S->Path=FogOrigin::Leaver;
            FBook Claim;
            if(!Check(S->Store(PC,false)&&Claim.Reserve(Area(*V),Plot,S->Identity),TEXT("registered A5 on dry land")))return;
        }
        else if(!Check(S->Signed()&&C.Home(Me,Plot)&&C.Built==15&&C.Valid()&&L.SaveFormat()==17,
            TEXT("cold start restores owner, lot and every module")))return;
        Arrive();
        if(!Check(Field.Active()&&Field.bValid&&Field.Here(*Cabin)==Plot&&Field.Site.Active()==Read,
            TEXT("landed on registered lot with matching scene")))return;
        PC.Advance();return;
    }
    case 1:
    {
        if(Read){PC.Advance(2);return;}
        if(!PC.bObserved){Press(EKeys::F);Press(EKeys::Enter);}
        if(!Check(Field.Page==Clearing&&!C.Pitched()&&V->Slot<0,TEXT("no free tent before first extraction")))return;
        if(Frame(TEXT("CampCost")))return;
        auto Seed=L;Seed.Expeditions=Seed.Returns=1;Seed.Credits=5000;
        FString Why;
        if(!Check(!Prepare(Seed,Me,Plot,Order::Pitch,0,10000,Why)&&!Seed.Camp.Pitched()&&
            Why.Contains(TEXT("纤维线轴"))&&Seed.Credits==5000,TEXT("spool required")))return;
        if(!Check(V->Commit(Seed),TEXT("record first return without a spool")))return;
        Press(EKeys::Escape);Press(EKeys::F);Press(EKeys::Enter);
        if(!Check(Field.Page==Clearing&&Cabin->Hint.Contains(TEXT("纤维线轴"))&&L.Credits==5000&&
            !C.Pitched(),TEXT("no spool, no debit, still on lot")))return;
        PC.Advance(101);return;
    }
    case 101:
    {
        if(Frame(TEXT("CampMissing")))return;
        auto Seed=L;Seed.Stock[0]=2;Seed.Stock[2]=1;
        if(!Check(Seed.Deposit(Mag,Mix)&&Seed.Deposit(Rifle,Gun)&&V->Commit(Seed),TEXT("seed equipment after first return")))return;
        Press(EKeys::Enter);
        if(!Check(Field.Page<0&&!C.Pitched()&&L.Count(0)==2&&L.Credits==5000,TEXT("stale menu has no effect")))return;
        Press(EKeys::F);Press(EKeys::Enter);
        if(!Check(C.Home(Me,Plot)&&!C.Built&&Field.Page<0&&C.Cargo.IsEmpty()&&C.Capacity()==15&&
            L.Credits==4800&&L.Count(0)==1&&Field.Site.Lids.Num()==1,TEXT("one locked chest at startup")))return;
        PC.Advance(2);return;
    }
    case 2:
        if(PC.Elapsed<.75f||Frame(TEXT("CampEntry")))return;
        if(!Check(!Hit({-400,0,164},{40,0,164})&&Hit({0,0,130},{0,280,130})&&
            Hit({0,0,140},{0,-280,140})&&Hit({0,0,142},{250,0,142})&&Hit({0,0,100},{0,0,420})&&
            Hit({0,-58,37},{169,-58,37}),TEXT("open entrance, solid case, canvas, back and roof")))return;
        PC.Advance();return;
    case 3:Walk({18,-18,0});return;
    case 4:
        PC.SetControlRotation(FRotator(-32,-19,0));
        if(PC.Elapsed<.56f||Frame(TEXT("CampInside")))return;
        Press(EKeys::F);
        if(!Check(Field.Page==Chest,TEXT("walk through entrance to shell lock")))return;
        PC.Advance();return;
    case 5:
    {
        if(PC.Elapsed<.66f||Frame(TEXT("CampChest")))return;
        if(!Check(Field.Site.Open==1&&Field.Site.Lids[0].IsValid()&&FMath::Abs(Field.Site.Lids[0]->GetRelativeRotation().Pitch)>70,
            TEXT("animated lid linked to lock menu")))return;
        if(Read){PC.Advance(24);return;}
        if(!Transfer(false,Mag,Mix)||!Transfer(true,Mag,Mix)||!Transfer(false,Mag,Mix)||
            !Transfer(false,0,{})||!Transfer(false,2,{}))return;
        if(!Check(L.Count(Mag)==0&&L.Count(0)==0&&L.Count(2)==0&&C.Cargo.Num()==3,TEXT("no mirrored stock")))return;
        Press(EKeys::U);Press(EKeys::Enter);
        const int After=L.Revision;
        Press(EKeys::Enter);
        if(!Check(C.Has(Lookout)&&C.Buffer()==6&&After==L.Revision&&L.Credits==4440,TEXT("duplicate tower is free of side effects")))return;
        Press(EKeys::Down);Press(EKeys::Enter);
        if(!Check(C.Capacity()==30&&Field.Site.Lids.Num()==2&&C.Cargo.Num()==3,TEXT("expansion keeps all original items")))return;
        Press(EKeys::Down);Press(EKeys::Enter);Press(EKeys::Down);Press(EKeys::Enter);
        if(!Check(C.Built==15&&L.Credits==2660&&C.Power==8&&C.Pending==0,TEXT("all four modules charged once")))return;
        PC.Advance();return;
    }
    case 6:
    {
        if(Frame(TEXT("CampUpgrades")))return;
        Press(EKeys::Escape);
        if(!Transfer(false,Rifle,Gun)||!Transfer(true,Rifle,Gun)||!Transfer(false,Rifle,Gun))return;
        if(!Check(Field.SelectCampRow(*Cabin,804,337)&&Field.Column==1&&Field.Row==2&&
            !Field.SelectCampRow(*Cabin,804,542),TEXT("valid pointer targets only visible items")))return;
        auto CheckDraft=L;
        auto& B=CheckDraft.Camp;
        FString Problem;
        if(!Check(!Prepare(CheckDraft,FGuid::NewGuid(),Plot,Order::Take,0,B.LastRelay,Problem)&&
            !Prepare(CheckDraft,Me,Plot+1,Order::Take,0,B.LastRelay,Problem),TEXT("wrong person or wrong plot denied")))return;
        B.Built=0;B.Cargo.Reset();B.Power=0;B.LastRelay=0;
        for(int N=0;N<15;++N)if(!Check(B.Stow(FogStore::CareGauze,{}),TEXT("fill all fifteen original cells")))return;
        if(!Check(B.Valid()&&!B.Stow(FogStore::CareGauze,{}),TEXT("original size blocks sixteenth item")))return;
        B.Built=Rack;
        for(int N=0;N<15;++N)if(!Check(B.Stow(FogStore::CareGauze,{}),TEXT("fill exactly fifteen additional cells")))return;
        if(!Check(B.Valid()&&!B.Stow(FogStore::CareGauze,{}),TEXT("no overflow after expanding")))return;
        B.Cargo[2].Cell=B.Cargo[1].Cell;
        if(!Check(!CheckDraft.Valid(),TEXT("overlapping storage is rejected")))return;
        auto Test=C;
        Test.Built=Mast;
        const auto T=Test.LastRelay;
        Test.Receive(T-1);Test.Receive(T+899);
        if(!Check(Test.Power==8&&!Test.Pending,TEXT("no early passive income")))return;
        Test.Receive(T+9000);
        if(!Check(Test.Power==5&&Test.Pending==3&&Test.LastRelay==T+9000,TEXT("unprotected relay holds three and drops missed traffic")))return;
        Test.Built|=Lookout;
        Test.Receive(T+9001);
        if(!Check(Test.Power==5&&Test.Pending==3,TEXT("protection cannot reclaim past traffic")))return;
        Test.Receive(T+20000);Test.Receive(T+25000);
        if(!Check(Test.Power==2&&Test.Pending==6,TEXT("guard protects exactly six messages")))return;
        Press(EKeys::Escape);PC.Advance();return;
    }
    case 7:
        if(PC.Elapsed<.67f||Frame(TEXT("CampClosed")))return;
        if(!Check(Field.Site.Open==0&&Field.Site.Lids[1].IsValid()&&Field.Site.Lids[1]->GetRelativeRotation().IsNearlyZero(),
            TEXT("second case resets at hinge")))return;
        PC.Advance();return;
    case 8:Walk({-362,0,0});return;
    case 9:Walk({-365,380,0});return;
    case 10:Walk({12,366,0});return;
    case 11:
        PC.SetControlRotation(FRotator(-22,-91,0));
        if(PC.Elapsed<.53f||Frame(TEXT("CampTools")))return;
        Press(EKeys::F);
        if(!Check(Field.Page==Bench,TEXT("bench is reachable outside the right canvas")))return;
        PC.Advance();return;
    case 12:
    {
        if(Frame(TEXT("CampWork")))return;
        Press(EKeys::Enter);
        const int After=L.Revision;
        Press(EKeys::Enter);
        if(!Check(After==L.Revision&&C.Cargo.FilterByPredicate([](const FFogTile& T){return T.Kind==FogStore::CareGauze;}).Num()==3&&
            L.Credits==2630,TEXT("one input yields three gauze, missing input preserves balance")))return;
        Press(EKeys::Down);Press(EKeys::Enter);
        if(!Check(L.Credits==2535&&FogStore::FindPiece(C.Cargo,FogStore::Supply(0,30,true),{})>=0,
            TEXT("second recipe stays in main box")))return;
        Press(EKeys::Escape);
        PC.Advance();return;
    }
    case 13:Walk({-410,365,0});return;
    case 14:Walk({-407,-372,0});return;
    case 15:Walk({-13,-367,0});return;
    case 16:
    {
        PC.SetControlRotation(FRotator(-23,87,0));
        if(PC.Elapsed<.59f||Frame(TEXT("CampRelay")))return;
        Press(EKeys::F);
        const int Before=L.Revision;
        Press(EKeys::Enter);Press(EKeys::Down);Press(EKeys::Enter);
        if(!Check(Field.Page==Beacon&&Before==L.Revision,TEXT("relay requires elapsed time, no premature servicing")))return;
        Press(EKeys::Escape);
        auto Temp=L;Temp.Camp.LastRelay-=9050;
        if(!Check(V->Commit(Temp),TEXT("isolated clock fixture, full guard buffer")))return;
        Press(EKeys::F);
        PC.Advance();return;
    }
    case 17:
    {
        if(Frame(TEXT("CampPay")))return;
        Press(EKeys::Enter);Press(EKeys::Enter);
        if(!Check(C.Power==2&&C.Pending==0&&L.Credits==2745,TEXT("exactly six messages paid once")))return;
        Press(EKeys::Escape);
        auto Temp=L;Temp.Camp.LastRelay-=1900;
        if(!Check(V->Commit(Temp),TEXT("isolated clock fixture, exhausted transmitter")))return;
        PC.Advance();return;
    }
    case 18:
        if(!Check(!Field.Site.bLit,TEXT("equipment off on last use")))return;
        Press(EKeys::F);Press(EKeys::Enter);
        if(!Check(!C.Power&&L.Credits==2815,TEXT("two final payments, no more than eight")))return;
        Press(EKeys::Down);Press(EKeys::Enter);Press(EKeys::Enter);
        if(!Check(C.Power==8&&L.Credits==2735&&C.Pending==0,TEXT("single repair restores service")))return;
        Press(EKeys::Escape);PC.Advance();return;
    case 19:
        if(!Check(Field.Site.bLit,TEXT("indicator back on after service")))return;
        Press(EKeys::G);
        if(!Check(!Field.Active()&&!Field.Site.Active()&&C.Home(Me,Plot),TEXT("return to ship unloads camp scene only")))return;
        Arrive();
        PC.Advance(24);return;
    case 24:
    {
        if(!Check(C.Home(Me,Plot)&&C.Built==15&&C.Cargo.Num()==6&&L.Credits==2735&&C.Power==8&&
            FogStore::FindPiece(C.Cargo,Mag,Mix)>=0&&FogStore::FindPiece(C.Cargo,Rifle,Gun)>=0&&
            L.Count(Mag)==0&&L.Count(Rifle)==0&&L.Count(Starter)==1&&FogStore::FindPiece(L.Shelves,Starter,{})>=0&&
            Field.Site.Lids.Num()==2&&Field.Site.Active()&&L.Placed()&&L.Valid(),
            TEXT("return restores two cases, exact contents, fitted weapon, rates and balance")))return;
        if(Read&&(!Transfer(true,Rifle,Gun)||!Transfer(false,Rifle,Gun)))return;
        UE_LOG(LogTemp,Display,TEXT("CAMP_OK rev=%d read=%d lot=%d cargo=%d built=%d power=%d credits=%d"),
            L.Revision,int(Read),C.Lot,C.Cargo.Num(),int(C.Built),C.Power,L.Credits);
        Press(EKeys::G);PC.EndBench();return;
    }
    }
}
#endif
