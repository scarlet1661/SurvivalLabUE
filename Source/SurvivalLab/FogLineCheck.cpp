#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogCareer.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
// Isolated depot, real controls and settlement. Only this fixture places the
// player at sites. The separate LineWalk route must use normal locomotion.
void ARidgeController::LineBench()
{
    auto* V=Voyage();auto* Ch=Runner();
    if(!bTesting||!V||!Ch||bChangingWorld||Stage==9999)return;
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeLineRead"));
    auto Tap=[&](FKey K){BenchTaps.Add(K);};
    auto Shot=[&](const FString& Title)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(Title);
    };
    auto Check=[&](bool OK,const TCHAR* Why)
    {
        Require(OK,Why);if(!OK)EndBench();return OK;
    };
    const auto& L=V->Ledger;
    auto& S=V->Round;auto& M=S.Line;
    if(Elapsed<.28f)return;
    if(!InFog())
    {
        if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_Line_"))&&!V->bWriteBlocked&&!bCaptured,
            TEXT("relay check restricted to a separate depot")))return;
        if(Read)
        {
            if(V->Phase==0)
            {
                if(!Check(L.Revision==6&&L.Returns==3&&L.Expeditions==3&&L.LineRuns==3&&L.Credits==10270&&
                    L.SaveFormat()==14&&L.Placed()&&L.BonusSpace()==2&&L.SparePatch()==1&&L.Quantity()==0,
                    TEXT("second process loads all three legs, unlocks and 10270 CR")))return;
                for(int I=0;I<2;++I)
                {
                    auto* Save=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(I),0));
                    if(!Check(Save&&Save->Format==14&&Save->Ledger.Placed()&&Save->Ledger.Key()==Save->Stamp&&
                        Save->Ledger.Revision>=5&&Save->Ledger.Revision<=6,TEXT("both version 4 slots readable and authenticated")))return;
                }
                V->Phase=1;Tap(EKeys::G);Tap(EKeys::Enter);Advance();return;
            }
            if(!Check(L.Revision==6&&L.Credits==10270&&L.LineRuns==3&&L.Expeditions==3,
                TEXT("a practice delivery cannot advance or charge the account")))return;
            EndBench();return;
        }
        if(V->Phase==7)
        {
            if(Stage==0)
            {
                if(!Check(V->Suspended()&&Page==EFogPage::Field&&S.Elapsed==V->CheckClock&&M.Deadline==V->Sample.X&&
                    !Ch->Pack()->CargoCells&&S.MailCarrier()==0,TEXT("F6 freezes the parcel, account and delivery deadline")))return;
                Tap(EKeys::F6);Advance();return;
            }
            if(!Check(V->Suspended()&&Page==EFogPage::Depot,TEXT("a relay can resume from training")))return;
            V->Phase=8;Tap(EKeys::Enter);Advance();return;
        }
        if(Stage==0)
        {
            if(!Check(V->Phase==L.LineRuns&&L.Revision==2*L.LineRuns&&Page==EFogPage::Depot&&!V->Suspended(),
                TEXT("one stop in depot per completed delivery")))return;
            if(V->Phase==3){Shot(TEXT("line-09-completed"));Advance(9);return;}
            Tap(EKeys::M);Advance();return;
        }
        if(Stage==9){EndBench();return;}
        if(Stage==1)
        {
            if(!Check(Page==EFogPage::LinePlan,TEXT("the depot route board opens with M")))return;
            if(V->Phase==0)Shot(TEXT("line-00-board"));
            Tap(EKeys::Enter);Advance();return;
        }
        if(!Check(Page==EFogPage::Depot&&V->MapId==(V->Phase>0?1:0),
            TEXT("recommendation picks the right field without deploying automatically")))return;
        Tap(EKeys::Enter);Advance();return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady)return;
    auto& W=Run->Player();
    auto Place=[&](int Id,double Offset=-119.)
    {
        auto* Move=Ch->GetCharacterMovement();Move->StopMovementImmediately();
        Ch->SetActorLocation(Run->Spot(Id)+FVector(Offset,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Walking);SetControlRotation(FRotator(-9,0,0));
    };
    const int Leg=M.Leg;
    const int Site=Leg==0?1:Leg==1?10:12;
    const int Desk=Leg==0?35:Leg==1?37:38;
    const int Gate=Leg==0?42:41;
    if(Stage==0)
    {
        if(!Check(Run->FieldSounds.Num()==44&&Run->FieldSounds.Contains(TEXT("guard"))&&
            Run->FieldSounds.Contains(TEXT("casedrop5"))&&Run->FieldSounds.Contains(TEXT("rackhome1"))&&
            Run->FieldSounds.Contains(TEXT("reporta1"))&&Run->FieldSounds.Contains(TEXT("reportc3"))&&
            Run->FieldSounds.Contains(TEXT("haulclip"))&&Run->FieldSounds.Contains(TEXT("canopy"))&&
            Run->FieldSounds.Contains(TEXT("impact"))&&Run->FieldSounds.Contains(TEXT("door"))&&Run->Waybill&&Run->Waybill->IsVisible()&&Run->Fans.Num()==4&&Run->Sling&&Run->Lift,
            TEXT("field art, marker, carrier and sound bank mounted")))return;
        if(Read)
        {
            if(!GetBenchKit())return;
            if(!Check(S.bPractice&&Leg==0&&Ch->Pack()->Capacity==22&&Ch->Pack()->Pieces(ERidgeItem::Patch)==2,
                TEXT("new cycle starts with all unlocks, no stacking")))return;
            Tap(EKeys::Y);Advance(23);return;
        }
        if(V->Phase==8)
        {
            if(!Check(W.bMail&&M.Deadline==V->Sample.X&&S.MailCarrier()==0&&M.CacheId==-1&&Ch->Pack()->CargoCells==2&&
                L.Revision==1&&S.Elapsed-V->CheckClock<1.5f,TEXT("resume holds exactly one parcel without extending express time")))return;
            V->Phase=0;Tap(EKeys::Tab);Advance(5);return;
        }
        if(!Check(S.Focus==7&&Run->Objective()==Site&&!V->bTrackLine,TEXT("chosen route leads directly to this leg on deployment")))return;
        if(!Check(!S.bPractice&&Leg==V->Phase&&M.bScheduled&&M.CacheId==Site&&S.MailCarrier()<0&&
            L.Revision==2*Leg+1&&L.LineRuns==Leg&&W.bEquipped==(Leg>0)&&W.bHasPack==(Leg>0)&&
            Ch->Pack()->Capacity==(Leg?22:0)&&(!Leg||(S.Fitted.Rank[FogStore::Primary]&&S.Fitted.Rank[FogStore::Pack])),
            TEXT("fresh contract, one unpaid parcel and one deployment")))return;
        // Stand on the open aisle used by the walking test; the west wall
        // streams in after spawn and blocks interaction from the old fixture.
        if(!Leg)
        {
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(Run->Spot(Site)+FVector(27,111,92),false,nullptr,ETeleportType::TeleportPhysics);
            Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            SetControlRotation(FRotator(-19,-104,0));
        }
        else Place(Site);
        Tap(EKeys::Eight);Advance();return;
    }
    if(Stage==23)
    {
        if(!Check(W.ToolReady-S.Elapsed>23.f&&W.ToolReady-S.Elapsed<24.01f,TEXT("earned scanner has a 24s cooldown")))return;
        const float Link=W.Link,Shell=W.CarrierLeft();
        const int Charge=W.Charge,Sends=S.Sent;
        const float Stamina=Ch->Vitals->Status.Stamina;
        const auto Speed=Ch->GetCharacterMovement()->GetMaxSpeed();
        Ch->Vitals->Status.Stamina=17;
        Hotkey(EKeys::X);
        if(!Check(W.RushUntil<=S.Elapsed&&W.RushReady<=S.Elapsed&&Ch->Vitals->Status.Stamina==17&&W.Charge==Charge,
            TEXT("no emergency pace below threshold, no debt or cooldown")))return;
        Ch->Vitals->Status.Stamina=Stamina;
        Hotkey(EKeys::X);
        if(!Check(W.Charge==Charge&&W.RushUntil>S.Elapsed+2.39f&&W.RushReady>S.Elapsed+17.99f&&
            Ch->Vitals->Status.Stamina==Stamina-18&&Ch->GetCharacterMovement()->GetMaxSpeed()>Speed*1.15f,
            TEXT("emergency pace pays stamina once and only increases speed")))return;
        Hotkey(EKeys::X);Hotkey(EKeys::J);Run->Tag(0,1);
        if(!Check(W.Charge==Charge&&S.Sent==Sends&&Ch->Vitals->Status.Stamina==Stamina-18&&
            W.LastHit==S.Elapsed&&W.Link==Link-24&&W.LastDamage==24&&W.CarrierLeft()==Shell,
            TEXT("no repeat or primary action during the burst, incoming event still reaches the body")))return;
        Advance(25);return;
    }
    if(Stage==25&&Elapsed>2.5f)
    {
        const float Before=W.Link,Shell=W.CarrierLeft(),End=W.RushUntil;
        const float Stamina=Ch->Vitals->Status.Stamina;
        const int Charge=W.Charge;
        Hotkey(EKeys::X);Run->Tag(0,1);
        if(!Check(W.Charge==Charge&&W.RushUntil==End&&S.Elapsed>End&&Ch->RushRemaining==0&&W.Link==Before-24&&
            W.CarrierLeft()==Shell&&Ch->Vitals->Status.Stamina==Stamina,
            TEXT("cooldown never charges twice and the same event has the same cost outside the burst")))return;
        // Exercise the identical reward function independently of player saves.
        for(int I=0;I<6;++I)
        {
            FFogRound F;FFogRunner Me;Me.bMail=true;Me.Outcome=I==4?EFogOutcome::Lost:EFogOutcome::Evacuated;
            F.Elapsed=20;F.Line.Deadline=I==3?19:20;F.Line.bVerified=I!=0;F.Line.bScheduled=I!=1;
            F.bPractice=I==2;F.Line.bGone=I==5;
            Fog::PayLine(F,Me);Fog::PayLine(F,Me);
            const int Expected[]={280,1540,0,1060,0,0};
            if(!Check(F.Bonus==Expected[I]&&F.Pending.LineRuns==(I==3?1:0),
                TEXT("early, local, practice, late, lost and removed parcels settle at most once")))return;
        }
        Tap(EKeys::P);Tap(EKeys::Home);Tap(EKeys::Enter);Advance(24);return;
    }
    if(Stage==24){V->Phase=2;Tap(EKeys::Enter);Advance();return;}
    if(Stage==1)
    {
        UE_LOG(LogTemp,Display,TEXT("RELAY_APPROACH case=%d focus=%d cache=%d carried=%d player=%s box=%s"),Site,Run->Near(W),M.CacheId,
            int(W.bMail),*Ch->FootPoint().ToString(),*Run->Spot(Site).ToString());
        if(!Check(!W.bMail&&M.CacheId==Site&&Run->Near(W)==Site,TEXT("8 cannot bypass an unopened case")))return;
        Tap(EKeys::F);Advance();return;
    }
    if(Stage==2)
    {
        if(Elapsed<.94f||W.Activity==EFogActivity::Search)return;
        if(!Check(S.Cache(Site)&&S.Cache(Site)->bSearched,TEXT("normal search exposes the relay parcel")))return;
        if(!Leg)
        {
            if(!Check(!W.bHasPack&&!W.bEquipped&&!Run->TakeMail(W,Site)&&!W.bMail,TEXT("a found parcel requires a real pack")))return;
            Shot(TEXT("line-01-found"));
            Tap(EKeys::Two);Tap(EKeys::One);
        }
        else if(!Check(W.bEquipped&&W.bHasPack&&!W.bMail&&S.Cache(Site)->Rank(FogStore::Pack)>0,
            TEXT("returning courier keeps the previous loadout without taking another pack")))return;
        Advance(102);return;
    }
    if(Stage==102)
    {
        if(!Check(Page==EFogPage::Transfer&&W.bHasPack&&W.bEquipped&&Ch->Pack()->Capacity==(Leg?22:20)&&
            W.Cargo.Num()==0&&L.Revision==2*Leg+1,TEXT("the correct pack bonus is applied once before the courier claim")))return;
        if(Leg)Tap(EKeys::G);
        Tap(EKeys::Eight);Advance(3);return;
    }
    if(Stage==3)
    {
        if(!Check(W.bMail&&M.CacheId<0&&S.MailCarrier()==0&&Ch->Pack()->CargoCells==2&&W.KgTenths()==14&&
            !Run->TakeMail(W,Site)&&M.Deadline>S.Elapsed+65,TEXT("single parcel occupies two slots and 1.4 kg and starts its own clock")))return;
        if(!Leg){Tap(EKeys::Escape);Advance();return;}
        Advance(8);return;
    }
    if(Stage==4)
    {
        if(!Check(Page==EFogPage::Field,TEXT("transfer closes to the same field")))return;
        V->Phase=7;V->CheckClock=S.Elapsed;V->Sample.X=M.Deadline;
        Hotkey(EKeys::F6);return;
    }
    if(Stage==5)
    {
        if(!Check(Page==EFogPage::Inventory&&W.bMail,TEXT("manifest shown in the pack")))return;
        Shot(TEXT("line-02-inventory"));Tap(EKeys::Eight);Tap(EKeys::Tab);
        // The original container is still straight ahead. Look at our feet
        // to select the dropped parcel using the same focus rule as a player.
        SetControlRotation(FRotator(-72,0,0));Advance();return;
    }
    if(Stage==6)
    {
        if(!Check(!W.bMail&&M.CacheId>=Fog::FirstDrop&&Run->Near(W)==M.CacheId&&Run->MailAt(M.CacheId)&&!Ch->Pack()->CargoCells,
            TEXT("voluntary drop forms one recoverable loose parcel at the feet")))return;
        Tap(EKeys::Eight);Advance();return;
    }
    if(Stage==7)
    {
        if(!Check(W.bMail&&M.CacheId<0&&M.Deadline==V->Sample.X,TEXT("reclaim cannot refresh express time")))return;
        Advance();return;
    }
    if(Stage==8)
    {
        // Isolate station rules from rival contact. The walk and contest
        // scenarios use the full population and real locomotion.
        for(auto& Rival:S.Runners)if(Rival.Id>0&&Rival.IsActive())
        {
            if(Rival.Pilot.IsValid())Rival.Pilot->StopRace();
            Rival.Outcome=EFogOutcome::Lost;
            if(auto* Body=Rival.Body.Get()){Body->SetActorEnableCollision(false);Body->SetActorHiddenInGame(true);}
        }
        if(!Check(Run->Objective()==(Leg==1?36:Desk),TEXT("pickup changes navigation to the required terminal")))return;
        Place(Desk);Tap(EKeys::F);Advance();return;
    }
    if(Stage==9)
    {
        if(Leg==1)
        {
            if(!Check(!M.bCheckIn&&!W.Order&&Run->Objective()==36,TEXT("B rejects a parcel missing A's receipt")))return;
            Place(36);Tap(EKeys::F);Advance(12);return;
        }
        if(Leg==2)
        {
            if(!Check(M.bCheckIn&&S.Decoder==0&&S.Decode>0&&M.Charge==0,
                TEXT("archive waits for decoding before verification")))return;
            Shot(TEXT("line-06-archive"));Place(Desk,-620);Advance(26);return;
        }
        if(!Check(M.bCheckIn&&M.Charge>0&&M.Charge<1,TEXT("verification advances only at the terminal")))return;
        Place(Desk,-670);Advance();return;
    }
    if(Stage==10)
    {
        if(!Check(!M.bVerified&&!M.bCheckIn&&M.Charge==0,TEXT("leaving resets incomplete verification")))return;
        Place(Desk);Tap(EKeys::F);Advance(13);return;
    }
    if(Stage==12)
    {
        if(!Check(!M.bCheckIn&&W.Order==1&&Run->Objective()==37,TEXT("signed at A, now directed to B")))return;
        Place(Desk);Tap(EKeys::F);Advance();return;
    }
    if(Stage==13)
    {
        if(Elapsed<1.2f)return;
        if(!Check(M.bCheckIn&&M.Charge>1&&M.Charge<3&&(!Leg||W.Order==2),TEXT("uninterrupted four-second verification underway")))return;
        Shot(Leg?TEXT("line-05-receipt"):TEXT("line-03-check"));Advance();return;
    }
    if(Stage==26)
    {
        if(Elapsed<.65f)return;
        if(!Check(M.bCheckIn&&!Run->AtDesk(W)&&S.Decode>0.7f&&!M.bVerified&&M.Charge==0,
            TEXT("moving beyond four metres still decodes in the larger archive area")))return;
        Advance(27);return;
    }
    if(Stage==27)
    {
        if(S.Decode<12&&Elapsed<13.f)return;
        if(!Check(S.Decode==12&&M.bCheckIn&&!M.bVerified&&M.Charge==0,
            TEXT("archive completion outside four metres cannot verify the delivery")))return;
        Place(Desk);Advance(14);return;
    }
    if(Stage==14)
    {
        if(!M.bVerified&&Elapsed<18)return;
        if(!Check(W.bMail&&M.bVerified&&!M.bCheckIn&&M.Charge==4&&(!Leg||Leg==1||S.Decode>=12)&&
            Run->Open(Gate,W)&&L.LineRuns==Leg&&!M.bDelivered,TEXT("verified, still must extract to collect credit")))return;
        Place(Gate,20);Tap(EKeys::F);Advance();return;
    }
    if(Stage==15)
    {
        if(!S.bEnded&&Elapsed<10.f)return;
        const int Credit[]={1060,1580,2070},Express[]={480,660,880},Balance[]={3520,7140,10270};
        UE_LOG(LogTemp,Display,TEXT("FOG_LINE_PAID leg=%d ordinary=%d dispatch=%d express=%d balance=%d"),Leg,
            S.Bonus-M.Credit-M.SpeedPay,M.Credit,M.SpeedPay,L.Credits);
        if(!Check(S.bEnded&&S.bSaved&&W.Outcome==EFogOutcome::Evacuated&&S.ExitUsed==Gate&&
            M.bDelivered&&M.Credit==Credit[Leg]&&M.SpeedPay==Express[Leg]&&L.LineRuns==Leg+1&&
            L.Returns==Leg+1&&L.Credits==Balance[Leg]&&L.Quantity()==0,TEXT("account credited once with verified parcel, exit and speed payment")))return;
        Run->EndRound(EFogOutcome::Evacuated);
        if(!Check(Run->Settle()&&L.Revision==2*Leg+2&&L.Credits==Balance[Leg],
            TEXT("settlement retries cannot duplicate rewards")))return;
        Shot(FString::Printf(TEXT("line-0%d-award"),4+Leg*2));Advance();return;
    }
    if(Stage==16&&!Run->Ride.Showing()){V->Phase=Leg+1;Tap(EKeys::Enter);Advance();return;}
}
#endif
