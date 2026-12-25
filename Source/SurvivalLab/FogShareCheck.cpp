#include "FogParty.h"
#include "FogRun.h"
#include "FogBuddy.h"
#include "RidgeSession.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
// Called only from the two isolated loopback seats in UFogParty::Test.
bool UFogParty::TradeTest(ARidgeController& PC)
{
    auto* M=UFogBuddy::Field(&PC);
    auto* Ch=PC.Runner();
    if(!M||!Ch||!PC.bTesting||!bLive)return false;
    const bool Host=Role==Owner;
    auto& Aid=*Ch->Buddy;
    auto& V=Aid.Cargo;
    auto& S=M->R();
    auto& Store=M->PartyStock;
    static int Phase=0,Old=0,Visit=0,Initial=0,Fresh=0,Expected=0,Tag=0,FrameAt=-1;
    static double Since=FPlatformTime::Seconds();
    const double Age=FPlatformTime::Seconds()-Since;
    constexpr int Site=0;
    const int Exit=Host?Fog::West:Fog::East;
    const auto Path=FPaths::ProjectSavedDir()/TEXT("RidgeTests")/(PC.Voyage()->SlotName(0).LeftChop(7)+
        TEXT("_Flats")+(bOpposed?TEXT("Duel"):TEXT("Team")));
    auto Signal=[&](const TCHAR* Key)
    {return FFileHelper::SaveStringToFile(TEXT("ok"),*(Path+Key+TEXT(".ready")));};
    auto Sent=[&](const TCHAR* Key){return FPaths::FileExists(Path+Key+TEXT(".ready"));};
    auto Trace=[&]()
    {
        UE_LOG(LogTemp,Display,TEXT("SHARE_STEP host=%d step=%d site=%d visit=%d available=%d shown=%d bag=%d sel=%d gate=%d hp=%d end=%d pos=%s"),
            Host,Phase,V.Site,V.Visit,V.Count,V.Shelf.Num(),V.Bag.Num(),Loot.Selected,Aid.Info.Gate,Aid.Info.HP,
            Aid.Mark.Outcome,*Ch->FootPoint().ToCompactString());
    };
    auto Next=[&](int N){Phase=N;Since=FPlatformTime::Seconds();Trace();};
    auto Check=[&](bool OK,const TCHAR* Name)
    {
        PC.Require(OK,Name);
        if(!OK){Trace();PC.EndBench();}
        return OK;
    };
    if(Age> (Phase==8?25.:8.))return Check(false,TEXT("shared loot step timeout"));
    auto K=[&](FKey Key){PC.Hotkey(Key);};
    auto Frame=[&](const TCHAR* Stem)
    {
        if(FrameAt==Phase||FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))return false;
        PC.TakeFrame(Stem);FrameAt=Phase;return true;
    };
    auto Place=[&](int Id,int Destination,double Offset)
    {
        auto* C=S.Runners[Id].Body.Get();
        const auto At=M->Spot(Destination)+FVector(Offset,0,C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+3.);
        const FRotator Angle(0,Offset>0?180:0,0);
        C->GetCharacterMovement()->StopMovementImmediately();
        C->SetActorLocationAndRotation(At,Angle,false,nullptr,ETeleportType::TeleportPhysics);
        auto* Ctrl=CastChecked<ARidgeController>(C->GetController());
        Ctrl->SetControlRotation(Angle);Ctrl->ClientSetLocation(At,Angle);
    };
    switch(Phase)
    {
    case 0:
        if(Host)
        {
            if(!Check(Store.Cases.Num()==Fog::Relay&&Store.Cases[Site].Stock.Num()>=2&&S.Caches.IsEmpty()&&Store.Trip.IsValid(),
                TEXT("single authority holds all distinct pieces at the map entrance")))return false;
            Place(0,Site,-123);Place(1,Site,123);
            if(!Check(Signal(TEXT("walked")),TEXT("present both seats at the same container")))return false;
        }
        else if(!Sent(TEXT("walked")))return false;
        Next(1);break;
    case 1:
        if(Age<.32||Ch->GetCharacterMovement()->IsFalling())return false;
        if(!Check(FFogStock::Nearby(*M,*Ch)==Site&&V.Site<0&&V.Shelf.IsEmpty()&&V.Bag.IsEmpty(),TEXT("start empty at a real reachable case")))return false;
        Aid.Trade(EFogTrade::Inspect,Fog::Relay+10,V.Visit);
        if(Host)
        {
            Aid.Trade(EFogTrade::Inspect,Fog::Relay-1,V.Visit);
            if(!Check(V.Site<0,TEXT("remote case is inaccessible")))return false;
        }
        K(EKeys::F);
        if(Host)
        {
            Aid.Trade(EFogTrade::Take,Store.Cases[Site].Stock.Last().Row.Tag,V.Visit);
            if(!Check(V.Site==Site&&V.Shelf.IsEmpty()&&V.Bag.IsEmpty(),TEXT("cannot take an unrevealed piece")))return false;
        }
        Next(2);break;
    case 2:
        if(!Loot.bBrowse||V.Site!=Site||V.Shelf.IsEmpty()||Loot.Selected<=0)return false;
        Old=V.Shelf[0].Tag;Visit=V.Visit;Initial=V.Count;
        if(!Check(Initial>=2&&Loot.Selected==Old&&Visit>0&&V.Progress<100&&V.Shelf.Num()<Initial,
            TEXT("both see an early find while some goods are still concealed")))return false;
        if(!Host&&!Check(Signal(TEXT("viewed")),TEXT("guest selected the same item")))return false;
        Next(3);break;
    case 3:
        if(Host)
        {
            if(!Sent(TEXT("viewed"))||V.Progress<100||Age<.3||Frame(TEXT("SharedCase")))return false;
            auto* Pack=Ch->Pack();
            const auto OriginalCapacity=Pack->Capacity;
            Pack->Capacity=0;
            K(EKeys::Enter);Pack->Capacity=OriginalCapacity;
            if(!Check(V.Bag.IsEmpty()&&V.Count==Initial,TEXT("full bag does not spend a shared find")))return false;
            const auto Kg=Pack->MaxKg;
            Pack->MaxKg=0.f;
            K(EKeys::Enter);Pack->MaxKg=Kg;
            if(!Check(V.Bag.IsEmpty()&&V.Count==Initial,TEXT("overweight leaves stock in place")))return false;
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))K(EKeys::Enter);
            else
            {
                auto* H=CastChecked<ARidgeHUD>(PC.GetHUD());
                auto Press=[&](FKey Key,int Selected)
                {
                    for(const auto& B:H->Buttons)if(B.Key==Key&&(Selected<0||B.Index==Selected))
                    {
                        PC.PointerDownAt=FVector2D(H->Left,H->Top)+(B.P+B.Size*.5)*H->Scale;
                        K(EKeys::LeftMouseButton);PC.PointerDownAt={-1,-1};
                        return true;
                    }
                    return false;
                };
                K(EKeys::Down);
                if(!Check(Loot.Selected!=Old&&Press(EKeys::Left,Old)&&Loot.Selected==Old&&Press(EKeys::Enter,-1),
                    TEXT("press exact item row and loot button from the rendered HUD")))return false;
            }
            Aid.Trade(EFogTrade::Take,Old,Visit);
            auto& Other=*S.Runners[1].Body->Buddy;
            // Same tick, same visible tag and no opportunity for the other UI to refresh.
            Other.Trade(EFogTrade::Take,Old,Other.Cargo.Visit);
            if(!Check(Other.Cargo.Bag.IsEmpty()&&V.Bag.Num()==1&&V.Bag[0].Tag==Old&&
                V.Count==Initial-1&&V.Shelf==Other.Cargo.Shelf&&Signal(TEXT("card2")),TEXT("same frame contest and replay give one owner")))return false;
        }
        else
        {
            if(!Sent(TEXT("card2"))||V.Count>=Initial||Loot.Selected!=-1)return false;
            Aid.Trade(EFogTrade::Take,Old,Visit);K(EKeys::Enter);
            for(TActorIterator<ARidgeCharacter> It(PC.GetWorld());It;++It)
                if(*It!=Ch&&It->Buddy->Mark.Id==0&&!Check(It->Buddy->Cargo.Bag.IsEmpty()&&It->Buddy->Cargo.Shelf.IsEmpty(),
                    TEXT("guest cannot read host bag or view")))return false;
            if(!Check(V.Bag.IsEmpty()&&V.Count==Initial-1,TEXT("stale selection cannot consume its successor")))return false;
        }
        Next(4);break;
    case 4:
        if(Host)
        {
            if(Age<.65)return false;
            K(EKeys::Tab);K(EKeys::Enter);
            if(!Check(V.Bag.IsEmpty()&&V.Count==Initial&&V.Shelf.Num()==Initial&&V.Shelf[0].Tag!=Old,
                TEXT("return assigns fresh tag")))return false;
            Fresh=V.Shelf[0].Tag;
            Aid.Trade(EFogTrade::Take,Old,Visit);Aid.Trade(EFogTrade::Take,Fresh,Visit-1);
            if(!Check(V.Bag.IsEmpty(),TEXT("old tag and previous visit ignored")))return false;
            K(EKeys::Tab);K(EKeys::Down);K(EKeys::Down);K(EKeys::Enter);
            if(!Check(V.Bag.Num()==1&&V.Bag[0].Tag!=Fresh,TEXT("host takes a different piece by explicit selection")))return false;
        }
        else
        {
            if(V.Shelf.IsEmpty()||V.Shelf[0].Tag==Old||V.Shelf[0].Tag<Initial+1||V.Count!=Initial-1)return false;
            Fresh=V.Shelf[0].Tag;
            Aid.Trade(EFogTrade::Take,Old,Visit);
            K(EKeys::Down);K(EKeys::Enter);
        }
        Next(5);break;
    case 5:
        if(V.Bag.IsEmpty()||V.Count!=Initial-2||Age<.25)return false;
        if(!Check(V.Bag.Num()==1&&(Host?V.Bag[0].Tag!=Fresh:V.Bag[0].Tag==Fresh),
            TEXT("one distinct piece per seat after the transfer")))return false;
        Tag=V.Bag[0].Tag;Expected=500+V.Bag[0].Price;
        K(EKeys::Escape);
        Aid.Trade(EFogTrade::Return,Tag,Visit);
        Next(6);break;
    case 6:
        if(V.Site>=0||Age<.19)return false;
        K(EKeys::Tab);
        if(!Check(Loot.bBag&&!Loot.bBrowse&&!PC.bLeaveCrew&&V.Bag.Num()==1&&V.Bag[0].Tag==Tag,TEXT("closed visit cannot return goods, Tab brings up pack")))return false;
        K(EKeys::Tab);
        if(!Host&&!Check(Signal(TEXT("observed")),TEXT("guest bag confirmed")))return false;
        Next(7);break;
    case 7:
        if(Host)
        {
            if(!Sent(TEXT("observed")))return false;
            const auto& Other=S.Runners[1].Body->Buddy->Cargo;
            if(!Check(Other.Bag.Num()==1&&Other.Bag[0].Tag==Fresh&&
                V.Bag[0].Tag!=Fresh&&Ch->Pack()->CargoCells>=FogStore::Area(V.Bag[0].Kind),
                TEXT("authoritative bags distinct and charged for their space")))return false;
            Place(0,Fog::West,113);Place(1,Fog::East,-113);
        }
        Next(10);break;
    case 10:
        if(FFogStock::Gate(*M,*Ch)!=Exit||Age<(Host?2.2:.46)||Ch->GetCharacterMovement()->IsFalling())return false;
        K(EKeys::F);K(EKeys::F);Next(8);break;
    case 8:
    {
        if(!Loot.bReceipt||!Aid.Mark.Outcome||Age<14.7)return false;
        if(M->Ride.Index==INDEX_NONE&&Age<17.)return false;
        if(M->Ride.Showing())
        {
            if(M->Ride.Age>M->Ride.PullTime+.8f)Frame(Host?TEXT("WestRide"):TEXT("EastRide"));
            return false;
        }
        if(!Check(M->Ride.Index==Exit-Fog::West&&M->Ride.Metres>9.f&&Aid.Info.Gate==Exit&&
            !UGameplayStatics::IsGamePaused(&PC),TEXT("each owner completed an independent ride in a live world")))return false;
        auto Bad=Loot.Last;
        ++Bad.Award;
        if(!Check(!Bad.Valid(),TEXT("reject inflated receipt even with a matching manifest")))return false;
        Bad=Loot.Last;
        if(Bad.Kept.Num()){const auto Dupe=Bad.Kept[0];Bad.Kept.Add(Dupe);Bad.Award+=Dupe.Price;}
        if(!Check(!Bad.Valid(),TEXT("reject duplicate tags even if the sum matches")))return false;
        if(!Check(Loot.bSaved&&Loot.Last.Valid()&&Loot.Last.Map==Field&&Loot.Last.Gate==Exit&&
            Loot.Last.Kept.Num()==1&&Loot.Last.Kept[0].Tag==Tag&&Loot.Last.Award==Expected&&
            Aid.Info.Bonus==Expected&&Aid.Mark.Outcome==uint8(EFogOutcome::Evacuated),
            TEXT("independent gate, bonus, receipt and exact kept piece")))return false;
        if(Host)
        {
            auto& A=S.Runners[0];
            M->LeaveCrew(A,EFogOutcome::Evacuated);
            int Count=0;
            for(const auto& Piece:Store.Cases[Site].Stock)Count+=Piece.bSettled;
            if(!Check(Store.Finish(*M,A,EFogOutcome::Evacuated)==0&&S.Escaped==2&&Store.Finished.Num()==2&&
                S.Runners[1].Outcome==EFogOutcome::Evacuated&&Store.Cases[Site].Stock.Num()==Initial&&
                Count==2&&A.Condition.Sim.S.Credit==Expected,TEXT("two distinct exits and no duplicate payment, loss or copy")))return false;
        }
        Next(9);break;
    }
    case 9:
        if(Age<.24||Frame(Host?TEXT("WestReceipt"):TEXT("EastReceipt"))||Age<.55)return false;
        K(EKeys::Escape);
        Loot.Settle(PC,Loot.Last);
        if(!Check(!Loot.bReceipt&&!PC.bLeaveCrew&&Loot.bSaved,TEXT("repeat confirmation cannot grant or reopen the receipt")))return false;
        K(EKeys::L);
        if(!Check(Loot.bReceipt,TEXT("player can review an already settled result")))return false;
        K(EKeys::Escape);
        UE_LOG(LogTemp,Display,TEXT("LAN_SHARE host=%d old=%d new=%d tag=%d value=%d single=1 saved=1"),Host,Old,Fresh,Tag,Expected);
        return true;
    }
    return false;
}
#endif
