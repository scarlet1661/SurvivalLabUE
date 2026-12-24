#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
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
            const auto& Fit=V->Selected;
            if(!Check(Fit.Rank[FogStore::Primary]>0&&Fit.Rank[FogStore::Pack]>0&&
                Fit.MainShell==L.Wearing.Hand&&Fit.PocketGrid().Tiles==L.Wearing.Pockets&&
                L.Wearing.Num()>0&&V->FitReady(),TEXT("a real exit retains the worn rifle, shell, pack and pockets at the depot")))return;
            UE_LOG(LogTemp,Display,TEXT("FOG_CIRCUIT depot leg=%d bonus=%d patch=%d format=%d grid=%d credits=%d quantity=%d"),
                Leg,L.BonusSpace(),L.SparePatch(),L.SaveFormat(),L.Placed(),L.Credits,L.Quantity());
            if(Leg==3)
            {
                if(!Check(L.BonusSpace()==2&&L.SparePatch()==1&&L.SaveFormat()==14&&L.Placed()&&L.Credits>8000&&L.Quantity()>=4,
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
        UE_LOG(LogTemp,Display,TEXT("FOG_CIRCUIT %s leg=%d stage=%d t=%.2f xy=%d,%d aim=%d near=%d hint=%s life=%d rounds=%d spare=%d ready=%d hit=%.2f page=%d vest=%d front=%d rear=%d aid=%d rush=%d wait=%.2f activity=%d holder=%d order=%d check=%d gate=%d"),
            Name,Leg,Stage,S.Elapsed,int(Here.X),int(Here.Y),Aim,Run->Near(W),
            Run->Hint.IsEmpty()?TEXT("none"):*Run->Hint[0].ToCompactString(),int(W.Link),W.Charge,W.Bullets(),W.ReadyMag(),W.LastHit,int(Page),W.CarrierLeft(),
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
            W.Link==100&&Aim==(Leg==1?10:12)&&S.Paid==490&&S.Elapsed<1,
            TEXT("live basin route starts with the selected contract, fee and goal")))return;
        const auto& Fit=S.Fitted;
        if(!Check(!L.Wearing.Num()&&W.bEquipped&&W.bHasPack&&W.bStockIssued&&
            W.Worn.Rank[FogStore::Pack]==Fit.Rank[FogStore::Pack]&&W.Worn.Rank[FogStore::Primary]==Fit.Rank[FogStore::Primary]&&
            W.Worn.Details[FogStore::Primary]==Fit.Details[FogStore::Primary]&&
            W.MountedSupply(FogStore::Primary)==Fit.MainShell&&W.Worn.PocketGrid().Tiles==Fit.PocketGrid().Tiles,
            TEXT("next journey starts with the same equipment once, without selecting or searching again")))return;
        const auto& Before=Fit.Details[FogStore::Vest];
        const auto& After=W.Worn.Details[FogStore::Vest];
        if(!Check(W.Worn.Rank[FogStore::Vest]==1&&W.CarrierLeft()==25-Before.Wear&&
            (Leg==1?(!Fit.Rank[FogStore::Vest]&&After.Front.Left()==40&&!After.Back.Rank):
            (Fit.Rank[FogStore::Vest]==1&&Before.Front.Rank==1&&!Before.Back.Rank&&
                After.Front==Before.Front&&After.Back.Left()==40)),
            TEXT("490 CR issue fills the first empty plate slot and never repairs the existing carrier or front plate")))return;
        Shot(TEXT("start"));
        KitMin=W.Charge+W.Bullets();
        if(Leg==2&&W.ReadyMag()>=0&&FogStore::Rounds(W.Worn.Pouches[W.ReadyMag()])>W.Charge)
        {
            Tap(EKeys::R);Advance(101);return;
        }
        Advance();return;
    }
    if(Stage==101)
    {
        if(Elapsed<.35f||W.Activity!=EFogActivity::None)return;
        if(!Check(W.Charge>FogStore::Rounds(S.Fitted.MainShell)&&W.Worn.Pouches.Contains(S.Fitted.MainShell)&&
            W.Charge+W.Bullets()==KitMin,TEXT("an ordinary reload stows the original magazine and conserves the carried rounds")))return;
        Report(TEXT("prepared"));Advance(1);return;
    }
    // At the pump wall, use the decoding wait to replace a nearly
    // spent magazine. Do not stand in the lane with a loaded spare unused.
    const bool Decoding=Stage==6&&Leg==2&&V->Phase==3&&!M.bVerified&&S.Decode<12.f;
    if(Decoding)
    {
        const int Spare=W.ReadyMag();
        if(W.Activity==EFogActivity::None&&Spare>=0&&FogStore::Rounds(W.Worn.Pouches[Spare])>W.Charge)
        {
            if(Held.Contains(EKeys::K))Inject(EKeys::K,false);
            Report(TEXT("reserve"));Tap(EKeys::R);return;
        }
    }
    const bool Crossing=Stage==1&&Leg==1&&Aim==Fog::Receipt;
    // Replay a defended crossing through player inputs. Reuse the normal
    // perception cone and occlusion test, never assign hits or move a rival.
    const auto Eye=Ch->FieldEye();
    auto Facing=GetControlRotation();
    FVector Seen;
    double ContactRange=2250.;
    bool Contact=false;
    const bool Patrol=Stage==1||Stage==6||Stage==7||(Leg==2&&Stage==2&&Aim<Fog::Relay);
    const bool Guarding=(W.bMail||Leg==2)&&Patrol&&Page==EFogPage::Field&&W.Charge>0&&W.Activity==EFogActivity::None&&
        W.RushUntil<=S.Elapsed&&W.Condition.Sim.S.Dazzle<=.28;
    if(Guarding)
    {
        for(const auto& Opponent:S.Runners)
        {
            FVector Point;
            if(Opponent.Id&&Opponent.IsActive()&&Opponent.Body.IsValid()&&
                RidgeRace::Visible(*Ch,*Opponent.Body.Get(),Eye,Facing.Vector(),.78,ContactRange,Point))
            {
                Seen=Point;ContactRange=(Point-Eye).Size();Contact=true;
                if(Leg==2)
                {
                    // Prefer the head only if the visible opponent's eye is also in view.
                    const auto Head=Opponent.Body->FieldEye();
                    FHitResult Hit;
                    if((Head-Eye).GetSafeNormal().Dot(Facing.Vector())>.78&&
                        (!GetWorld()->LineTraceSingleByChannel(Hit,Eye,Head,ECC_Visibility,
                            FCollisionQueryParams(SCENE_QUERY_STAT(DeliverySight),false,Ch))||Hit.GetActor()==Opponent.Body.Get()))
                        Seen=Head;
                }
            }
        }
    }
    if(Contact)
    {
        if(bObserved){Inject(EKeys::W,false);bObserved=false;}
        if(bSprintLock)Tap(EKeys::CapsLock);
        if(!Held.Contains(EKeys::K)){Inject(EKeys::K,true);KitPeak=S.Elapsed;Report(TEXT("contact"));}
        const auto Turn=((Seen-Eye).Rotation()-Facing).GetNormalized();
        Facing.Yaw+=FMath::Clamp(Turn.Yaw,-3.,3.);
        Facing.Pitch+=FMath::Clamp(Turn.Pitch,-3.,3.);
        SetControlRotation(Facing);
        if(S.Elapsed-KitPeak>.22f&&W.NextSignal<=S.Elapsed&&
            FVector::DotProduct(Ch->WeaponHeading().Vector(),(Seen-Eye).GetSafeNormal())>.99991)
            Tap(EKeys::J);
        return;
    }
    if(Held.Contains(EKeys::K))Inject(EKeys::K,false);
    // The ordinary HUD flashes on damage without showing the shooter's
    // location. Look around, then re-acquire through the visible cone.
    if(Guarding&&S.Elapsed-W.LastHit<1.f&&W.LastHit>0.f)
    {
        if(bObserved){Inject(EKeys::W,false);bObserved=false;}
        Facing.Yaw-=5.8;Facing.Pitch=-4;SetControlRotation(Facing);return;
    }
    if(Guarding&&(Decoding||(Stage==2&&Elapsed<3.f)))
    {
        Facing.Yaw-=2.;Facing.Pitch=-4.;SetControlRotation(Facing);return;
    }
    if(Guarding&&Stage==6&&Leg==1&&!M.bVerified)
    {
        Facing.Yaw-=2.;Facing.Pitch=-4.;SetControlRotation(Facing);return;
    }
    if((Stage==1||Stage==6||Stage==7)&&W.bEquipped&&W.Activity==EFogActivity::None)
    {
        // Cross the exposed channel before starting a treatment. A second
        // hit interrupts the dressing and can leave the runner crawling.
        const bool OpenDeck=Crossing&&Here.X>-2560&&Here.X<-580;
        if(W.RushReady<=S.Elapsed&&Ch->Vitals->Status.Stamina>=FFogRunner::RushCost&&
            ((OpenDeck&&W.Charge<=0)||(W.Link<=60&&((S.Elapsed-W.LastHit<.9f&&Aim<Fog::West)||W.Exit>=0))))Tap(EKeys::X);
        else if(!(Stage==1&&Aim>=Fog::West&&Aim<=Fog::Air)&&!OpenDeck&&W.Link<=76&&S.Elapsed-W.LastHit>2.6f&&Ch->Pack()->Pieces(ERidgeItem::Patch))Tap(EKeys::Four);
    }
    if(Stage==1)
    {
        const auto Destination=Run->Spot(Aim);
        const bool Gate=Aim>=Fog::West&&Aim<=Fog::Air;
        const float Range=FVector::Dist2D(Here,Destination);
        if((Gate&&Run->Near(W)==Aim&&Run->GateReady(Aim,W)&&W.Activity==EFogActivity::None)||(!Gate&&Run->Near(W)==Aim&&Range<156))
        {
            Inject(EKeys::W,false);
            if(bSprintLock)Tap(EKeys::CapsLock);
            Report(TEXT("near"));
            if(Gate)Tap(EKeys::F);
            Advance(Gate?7:2);return;
        }
        FVector Step=Destination;
        if(Range>235)for(const auto& Point:Run->Hint)
        {
            if(FVector::Dist2D(Here,Point)<76)continue;
            Step=Point;break;
        }
        // Follow the outer rail behind case 24 instead of walking into the
        // open approach to the pump house. Return to the marker at the train.
        if(Crossing)
        {
            if(Here.Y<3510&&Here.X<-2990)Step=FVector(-3380,3650,0);
            else if(Here.X<-680)Step=FVector(-554,3650,0);
        }
        if(Aim==Fog::East&&Here.Y>2700&&Here.X>1200&&Here.X<2260)Step=FVector(2440,2950,0);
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
        Report(TEXT("searched"));
        const auto* Box=S.Cache(Aim);
        if(!Check(Box&&Box->bSearched&&Run->MailAt(Aim),TEXT("a normal search exposed the physical parcel")))return;
        // Take the last case's cargo as well as its dispatch. The test uses
        // actual selection and packing, leaving both mounted weapons alone.
        if(Leg==2)
        {
            if(!Check(PackCaseForBench()&&W.Cargo.Num()>0,TEXT("the final search also transfers its goods without replacing the fitted gear")))return;
        }
        else BenchTaps.Add(EKeys::G);
        Advance(103);return;
    }
    if(Stage==103)
    {
        if(!Check(Page==EFogPage::Field&&W.Worn.Rank[FogStore::Vest]==1&&W.bHasPack&&W.bEquipped&&S.Paid==490&&
            W.Worn.Details[FogStore::Primary]==S.Fitted.Details[FogStore::Primary]&&
            W.Worn.Rank[FogStore::Pack]==S.Fitted.Rank[FogStore::Pack]&&
            W.Charge+W.Bullets()+S.Sent==KitMin&&
            (W.Worn.Pouches.Contains(S.Fitted.MainShell)||
             W.MountedSupply(FogStore::Primary)==FogStore::Supply(FogStore::Family(S.Fitted.MainShell),
                FogStore::Rounds(S.Fitted.MainShell)-S.Sent,false,FogStore::ClipSize(S.Fitted.MainShell))),
            TEXT("searching the indicated case preserves issued kit and the fitted rifle and magazine")))return;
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
