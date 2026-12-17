#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
// Continue LineWalk through the remaining trips. No repositioning, direct
// inventory changes or competitor suppression. Follow only visible objectives.
void ARidgeController::LineCircuitBench()
{
    auto* V=Voyage();auto* Ch=Runner();
    if(!V||!bTesting||bChangingWorld||Stage==9999||!Ch)return;
    const auto& L=V->Ledger;
    const int Leg=V->SampleCount;
    auto Check=[&](bool Pass,const TCHAR* Why)
    {
        Require(Pass,Why);
        if(!Pass)EndBench();
        return Pass;
    };
    auto Tap=[&](FKey K){Inject(K,true);Inject(K,false);};
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    auto Shot=[&](const TCHAR* What)
    {
        if(Render)TakeFrame(FString::Printf(TEXT("circuit-%d-%s"),Leg+1,What));
    };
    if(!InFog())
    {
        if(Elapsed<.4f)return;
        if(Stage==0)
        {
            if(!Check(Page==EFogPage::Depot&&L.LineRuns==Leg&&L.Expeditions==Leg&&L.Returns==Leg&&
                L.Revision==Leg*2&&!V->Suspended()&&V->SlotName(0).StartsWith(TEXT("Test_Fog_LineWalk_")),
                TEXT("a paid return with no missing or repeated trips at the real depot")))return;
            if(Leg==3)
            {
                if(!Check(L.BonusSpace()==2&&L.SparePatch()==1&&L.SaveFormat()==10&&L.Placed()&&L.Credits>8000&&L.Quantity()>=4,
                    TEXT("a full playable circuit retains loot and unlocks all three bonuses")))return;
                EndBench();return;
            }
            if(!Check(FogStyle::Credit(-490)==TEXT("-490 CR")&&FogStyle::Credit(-1020)==TEXT("-1,020 CR")&&
                FogStyle::Credit(10090)==TEXT("10,090 CR")&&FogStyle::Format(0)==TEXT("0")&&
                FogStyle::Format(MIN_int32)==TEXT("-2,147,483,648"),TEXT("signed costs preserve the sign and thousands groups")))return;
            if(V->Kit==0)BenchTaps.Add(EKeys::Up);
            BenchTaps.Add(EKeys::M);Advance();return;
        }
        if(Stage==1)
        {
            if(!Check(Page==EFogPage::LinePlan&&V->Kit==2,TEXT("player picks the defensive loadout and opens the route board")))return;
            BenchTaps.Add(EKeys::Enter);Advance();return;
        }
        if(Stage==2)
        {
            if(!Check(Page==EFogPage::Depot&&V->bTrackLine&&V->MapId==1,TEXT("second and third dispatch can both start at the basin")))return;
            BenchTaps.Add(EKeys::Enter);Advance();return;
        }
        return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady)return;
    const auto& S=Run->R();const auto& W=Run->Player();const auto& M=S.Line;
    const auto Here=Ch->FootPoint();
    const int Aim=Run->Objective();
    auto Report=[&](const TCHAR* Name)
    {
        UE_LOG(LogTemp,Display,TEXT("FOG_CIRCUIT %s leg=%d stage=%d t=%.2f xy=%d,%d aim=%d near=%d hint=%s life=%d vest=%d front=%d rear=%d aid=%d status=%d wait=%.2f kit=%d holder=%d order=%d check=%d gate=%d"),
            Name,Leg,Stage,S.Elapsed,int(Here.X),int(Here.Y),Aim,Run->Near(W),
            Run->Hint.IsEmpty()?TEXT("none"):*Run->Hint[0].ToCompactString(),int(W.Link),W.CarrierLeft(),
            W.Worn.Details[FogStore::Vest].Front.Left(),W.Worn.Details[FogStore::Vest].Back.Left(),
            Ch->Pack()->Pieces(ERidgeItem::Patch),int(W.RushUntil>S.Elapsed),W.Waiting,int(W.Activity),
            S.MailCarrier(),W.Order,M.bVerified,W.Exit);
    };
    if(Stage==8)
    {
        if(Elapsed<.61f)return;
        ++V->SampleCount;Tap(EKeys::Enter);Advance();return;
    }
    if(S.bEnded)
    {
        Report(TEXT("end"));
        Shot(TEXT("report"));
        const int Price=Leg==1?1580:2070;
        if(!Check(W.Outcome==EFogOutcome::Evacuated&&S.bSaved&&W.bMail&&M.bVerified&&M.bDelivered&&M.Credit==Price&&
            L.LineRuns==Leg+1&&S.Trip>45&&S.ExitUsed>=40&&(Leg!=1||W.Order==2),
            TEXT("normal traversal, live competitors, all stamps and the real extraction receipt")))return;
        Advance(8);return;
    }
    if(Elapsed>41||S.Elapsed>158||M.bGone||S.MailCarrier()>0)
    {
        Report(TEXT("blocked"));Shot(TEXT("blocked"));
        Check(false,TEXT("the indicated route is reachable by foot before the courier escapes"));return;
    }
    if(Stage==0&&Elapsed>.48f)
    {
        Report(TEXT("spawn"));
        if(!Check(S.MapId==1&&S.Line.Leg==Leg&&S.Line.bScheduled&&S.Active()==5&&S.Focus==7&&S.Kit==2&&
            W.CarrierLeft()==0&&!W.bEquipped&&!W.bHasPack&&W.Link==100&&Aim==(Leg==1?10:12)&&S.Paid==490&&S.Elapsed<1,
            TEXT("live basin route starts empty with the selected contract, fee and goal")))return;
        Shot(TEXT("start"));Advance();return;
    }
    if((Stage==1||Stage==6||Stage==7)&&W.bEquipped&&W.Link<=76&&W.Activity==EFogActivity::None)
    {
        if(W.RushReady<=S.Elapsed&&Ch->Vitals->Status.Stamina>=FFogRunner::RushCost&&W.Link<=60&&
            ((S.Elapsed-W.LastHit<.9f&&Aim<Fog::West)||W.Exit>=0))Tap(EKeys::X);
        else if(S.Elapsed-W.LastHit>1.5f&&Ch->Pack()->Pieces(ERidgeItem::Patch))Tap(EKeys::Four);
    }
    if(Stage==1)
    {
        const auto Destination=Run->Spot(Aim);
        const bool Gate=Aim>=Fog::West&&Aim<=Fog::Air;
        const float Range=FVector::Dist2D(Here,Destination);
        if((Gate&&W.Exit==Aim)||(!Gate&&Run->Near(W)==Aim&&Range<156))
        {
            Inject(EKeys::W,false);
            if(bSprintLock)Tap(EKeys::CapsLock);
            Report(TEXT("near"));
            Advance(Gate?7:2);return;
        }
        FVector Step=Destination;
        if(Range>235)for(const auto& Point:Run->Hint)
        {
            if(FVector::Dist2D(Here,Point)<76)continue;
            Step=Point;break;
        }
        auto View=GetControlRotation();
        const double Delta=FMath::FindDeltaAngleDegrees(View.Yaw,(Step-Here).Rotation().Yaw);
        View.Yaw+=FMath::Clamp(Delta,-5.8,5.8);View.Pitch=-6;
        SetControlRotation(View);
        const bool Move=FMath::Abs(Delta)<32.;
        if(bObserved!=Move){Inject(EKeys::W,Move);bObserved=Move;}
        const bool RunFast=Range>410;
        if(bSprintLock!=RunFast)Tap(EKeys::CapsLock);
        if(int(Elapsed*60)%240==2)Report(TEXT("travel"));
        return;
    }
    if(Elapsed<.33f)return;
    if(Stage==2)
    {
        if(!Check(Run->Near(W)==Aim,TEXT("ordinary stop remains inside reach")))return;
        if(W.Activity==EFogActivity::Mend&&Elapsed<2.f)return;
        Tap(EKeys::F);Advance(Aim<Fog::Relay?3:5);return;
    }
    if(Stage==3&&Elapsed>1&&W.Activity!=EFogActivity::Search)
    {
        const auto* Box=S.Cache(Aim);
        if(!Check(Box&&Box->bSearched&&Run->MailAt(Aim),TEXT("a normal search exposed the physical parcel")))return;
        BenchTaps.Add(EKeys::One);BenchTaps.Add(EKeys::Two);BenchTaps.Add(EKeys::G);
        Advance(103);return;
    }
    if(Stage==103)
    {
        if(!Check(Page==EFogPage::Field&&W.Worn.Rank[FogStore::Vest]==1&&W.Worn.Details[FogStore::Vest].Front.Left()==40&&W.CarrierLeft()==25&&W.bHasPack&&W.bEquipped&&S.Paid==490,
            TEXT("live route fits the paid pack at the indicated crate")))return;
        Tap(EKeys::Eight);Advance(4);return;
    }
    if(Stage==4)
    {
        if(!Check(W.bMail&&S.MailCarrier()==0&&Aim==(Leg==1?Fog::Dispatch:Fog::Echo),TEXT("courier navigation begins after claim")))return;
        Shot(TEXT("parcel"));Advance(1);return;
    }
    if(Stage==5)
    {
        if(Leg==1&&V->Phase==0)
        {
            if(!Check(W.Order==1&&Aim==Fog::Receipt,TEXT("A directs the courier to B")))return;
            V->Phase=1;Advance(1);return;
        }
        if(!Check(M.bCheckIn&&Run->AtDesk(W),TEXT("the courier is at the requested desk")))return;
        Shot(TEXT("desk"));V->Phase=0;Advance(6);return;
    }
    // Follow the west walkway around the pump wall while the archive
    // decodes, then return to the reader. This uses only movement input.
    if(Stage==6&&Leg==2&&!M.bVerified&&V->Phase<7)
    {
        const FVector Path[]={FVector(-790,-650,0),FVector(-1115,-650,0),FVector(-1115,-990,0),
            FVector::ZeroVector,FVector(-1115,-650,0),FVector(-798,-650,0),FVector(-191,-1120,0)};
        if(V->Phase==3)
        {
            if(S.Decode<12.f)return;
            if(!Check(M.bCheckIn&&!Run->AtDesk(W)&&!M.bVerified&&M.Charge==0,
                TEXT("player moved freely while decoding, must return to verify")))return;
            ++V->Phase;
        }
        const auto Waypoint=Path[V->Phase];
        const bool Reached=FVector::Dist2D(Here,Waypoint)<67;
        const auto Delta=FMath::FindDeltaAngleDegrees(GetControlRotation().Yaw,(Waypoint-Here).Rotation().Yaw);
        auto View=GetControlRotation();View.Yaw+=FMath::Clamp(Delta,-6.,6.);
        SetControlRotation(View);
        const bool Move=!Reached&&FMath::Abs(Delta)<17.;
        if(bSprintLock!=(Move&&FVector::Dist2D(Here,Waypoint)>145))Tap(EKeys::CapsLock);
        if(bObserved!=Move){Inject(EKeys::W,Move);bObserved=Move;}
        if(Reached)
        {
            Report(TEXT("relay"));++V->Phase;bObserved=false;
            if(V->Phase==7)Tap(EKeys::Z);
        }
        if(int(Elapsed*60)%300==3)Report(TEXT("decode"));
        return;
    }
    if(Stage==6&&M.bVerified)
    {
        if(Ch->Stance==ERidgeStance::Prone)Tap(EKeys::Z);
        if(bSprintLock)Tap(EKeys::CapsLock);
        Report(TEXT("verified"));
        if(!Check(Aim>=Fog::West&&Aim<=Fog::Air&&Run->Open(Aim,W),TEXT("verification directs the player to a usable gate")))return;
        Advance(1);return;
    }
    if(Stage==7&&Elapsed>.86f&&!bObserved){Shot(TEXT("gate"));bObserved=true;}

}
#endif
