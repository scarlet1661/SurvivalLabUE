#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

#if !UE_BUILD_SHIPPING
void FogRollCheck(ARidgeController& PC)
{
    auto* V=PC.Voyage();
    auto* Run=PC.Fog();
    auto* Ch=PC.Runner();
    auto& S=V->Round;
    const int Phase=PC.Stage;
    const auto Wait=PC.Elapsed;
    auto Advance=[&](){PC.Advance();};
    auto Tap=[&](){PC.Inject(EKeys::F,true);PC.Inject(EKeys::F,false);};
    auto Guard=[&](bool Ok,const FString& Msg)
    {
        PC.Require(Ok,Msg);
        if(!Ok)PC.EndBench();
        return Ok;
    };
    auto Shot=[&](const TCHAR* Stem)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))PC.TakeFrame(Stem);
    };
    const bool Lab=FParse::Param(FCommandLine::Get(),TEXT("RollAccess"));
    if(!PC.InFog())
    {
        if(PC.bStartDepot||Wait<.72f||Phase)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank116"))&&PC.Page==EFogPage::Depot&&V->Slot<0&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
            TEXT("isolated shutter check")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Lab?Fog::Lab:0;
        Advance();PC.Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    const auto O=Lab?S.StreetBase(Fog::Lab):Run->SouthCurtain.Origin;
    auto Aim=[&](FVector Local){PC.SetControlRotation((O+Local-Ch->FieldEye()).Rotation());};
    auto Place=[&](FVector Feet,FVector Point)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(O+Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        Aim(Point);
    };
    auto Through=[&](double Half)
    {
        const auto Shape=FCollisionShape::MakeCapsule(Ch->GetCapsuleComponent()->GetScaledCapsuleRadius(),Half);
        auto P=[&](double D){return O+(Lab?FVector(320+D,0,Half+2):FVector(0,D,Half+2));};
        return !PC.GetWorld()->SweepTestByChannel(P(-87),P(87),FQuat::Identity,ECC_Pawn,Shape,
            FCollisionQueryParams(SCENE_QUERY_STAT(GateProof),false,Ch));
    };
    if(!Phase)
    {
        if(Wait<.65f)return;
        if(!Guard(S.bPractice&&!S.bEnded&&PC.Page==EFogPage::Field,TEXT("isolated deployment")))return;
        for(auto& Peer:S.Runners)if(Peer.Id&&Peer.Pilot.IsValid())
        {
            Peer.Pilot->StopRace();Peer.Pilot->SetActorTickEnabled(false);Peer.NextPlan=1.e5f;
        }
        if(Lab)Place({165,0,0},{320,34,144});
        else
        {
            if(!Guard(Run->SouthCurtain.Curtain.IsValid()&&O.Equals(FVector(9665,1496.2,0),.02)&&
                Run->SouthCurtain.Slats.Num()==20,TEXT("shop mounted on original shed")))return;
            Place({0,-316,0},{0,0,133});
        }
        Advance();return;
    }
    if(Lab)
    {
        const FVector Desk=Run->Spot(Fog::AccessDesk)-O;
        if(Phase==1)
        {
            if(Wait<.4f)return;
            if(!Guard(!S.bLabAdmit&&Run->FacingGateControl()==1&&Run->Prompt().Contains(TEXT("标记门禁台"))&&
                !Through(90)&&!Through(55),TEXT("real locked 06 explains missing verification and blocks both stances")))return;
            Shot(TEXT("01-lock"));Tap();Advance();return;
        }
        if(Phase==2)
        {
            if(Wait<.34f)return;
            if(!Guard(S.MarkNode==Fog::AccessDesk&&S.bManualTrack&&!S.bRouteMuted&&!S.bLabAdmit&&S.LabTravel==0,
                TEXT("F marks the desk without granting access")))return;
            Place(Desk+FVector(0,-110,-Desk.Z),Desk+FVector(0,0,48));Advance();return;
        }
        if(Phase==3)
        {
            if(Wait<.4f)return;
            if(!Guard(Run->Near(Run->Player())==Fog::AccessDesk,TEXT("real desk in reach")))return;
            Shot(TEXT("02-desk"));Tap();Advance();return;
        }
        if(Phase==4)
        {
            if(!S.bLabAdmit&&Wait<18.f)return;
            if(!Guard(S.bLabAdmit&&S.Cache(Fog::AccessDesk)->bSearched&&S.LabTravel<.22f&&
                !Through(55)&&!Through(90),TEXT("early opening cannot be bypassed")))return;
            PC.Inject(EKeys::G,true);PC.Inject(EKeys::G,false);
            Place({109,0,0},{320,0,135});Advance();return;
        }
        if(Phase==5)
        {
            if(S.LabTravel<.55f&&Wait<2.)return;
            if(!Guard(S.LabTravel<.78f&&Through(90)&&Through(55),TEXT("both stances pass once both panels clear")))return;
            Shot(TEXT("03-moving"));Advance();return;
        }
        if(Phase==6)
        {
            if(Wait<1.1f)return;
            Run->ReadAccess(0,Fog::AccessDesk);
            if(!Guard(S.LabTravel==1.f&&S.bLabAdmit&&Through(90)&&!Run->Open(Fog::East,Run->Player())&&
                PC.Page==EFogPage::Field,TEXT("idempotent unlock does not grant freight exit")))return;
            Shot(TEXT("04-open"));Advance();return;
        }
        if(Wait>.25f)PC.EndBench();
        return;
    }
    const auto& G=Run->SouthCurtain;
    auto Shape=[&]()
    {
        return FMath::IsNearlyEqual(G.Gap,S.Districts.FindChecked(0).ParcelShutter,.02)&&
            FMath::IsNearlyEqual(G.Curtain->Bounds.Origin.Z-G.Curtain->Bounds.BoxExtent.Z,G.Gap,.02)&&
            FMath::IsNearlyEqual(G.Edge->GetComponentLocation().Z,G.Gap,.02);
    };
    if(Phase==1)
    {
        if(Wait<.48f)return;
        if(!Guard(G.Gap==235.&&Shape()&&Through(90)&&Through(55),TEXT("clear from street to counter")))return;
        Shot(TEXT("01-shed"));Advance();return;
    }
    if(Phase==2)
    {
        if(Wait<.28f)return;
        Place({84,-142,0},{118,-19,124});Advance();return;
    }
    if(Phase==3)
    {
        if(Wait<.35f)return;
        if(!Guard(Run->FacingGateControl()==0&&Run->Prompt().Contains(TEXT("降闸")),TEXT("street control")))return;
        Shot(TEXT("02-button"));Tap();Advance();return;
    }
    if(Phase==4)
    {
        if(G.Gap>146.&&Wait<2.5f)return;
        if(!Guard(G.Moving&&!G.Rising&&Shape(),TEXT("curtain moves vertically with collision")))return;
        Tap();Advance();return;
    }
    if(Phase==5)
    {
        if(Wait<.24f)return;
        if(!Guard(G.Gap<160.&&G.Gap>119.&&!G.Moving&&Shape()&&Through(55)&&!Through(90),
            FString::Printf(TEXT("part way up only low runner fits %.2f"),G.Gap)))return;
        Place({0,-196,0},{0,0,122});Advance();return;
    }
    if(Phase==6)
    {
        if(Wait<.38f)return;
        Shot(TEXT("03-low"));Advance();return;
    }
    if(Phase==7)
    {
        if(Wait<.26f)return;
        Place({74,131,0},{118,19,125});Advance();return;
    }
    if(Phase==8)
    {
        if(Wait<.42f)return;
        if(!Guard(Run->FacingGateControl()==0&&Run->Prompt().Contains(TEXT("继续降闸")),TEXT("indoor control resumes")))return;
        Tap();Advance();return;
    }
    if(Phase==9)
    {
        if(Wait<1.82f)return;
        if(!Guard(G.Gap==0.&&Shape()&&!Through(90)&&!Through(55)&&!Through(35),TEXT("sealed to floor with no sliding bypass")))return;
        Place({0,-151,0},{0,0,138});Advance();return;
    }
    if(Phase==10)
    {
        if(Wait<.45f)return;
        if(!Guard(Run->Prompt().Contains(TEXT("升闸")),TEXT("shut slats can be raised directly")))return;
        Shot(TEXT("04-sealed"));Tap();Advance();return;
    }
    if(Phase==11)
    {
        if(Wait<2.6f)return;
        if(!Guard(Through(90)&&G.Gap==235.&&Shape(),TEXT("full reopening")))return;
        Place({61,-115,0},{118,-18,125});Advance();return;
    }
    if(Phase==12)
    {
        if(Wait<.4f)return;
        if(!Guard(Run->FacingGateControl()==0,TEXT("start descending before entering doorway")))return;
        Tap();Advance();return;
    }
    if(Phase==13)
    {
        if(Wait<.13f)return;
        if(!Guard(G.Moving&&!G.Rising&&G.Gap<235.&&G.Gap>182.,TEXT("obstruction test started closing")))return;
        Place({0,0,0},{92,-43,112});
        Advance();return;
    }
    if(Phase==14)
    {
        if(!G.Rising&&Wait<.62f)return;
        if(!Guard(G.Rising&&G.Moving&&G.Gap>=182.&&FVector::Dist2D(O,Ch->FootPoint())<.5&&Ch->GetVelocity().Size()<1.,
            TEXT("standing player trips safety edge before contact")))return;
        Advance();return;
    }
    if(Wait<1.f)return;
    if(Guard(!G.Moving&&Shape()&&G.Gap==235.&&Through(90),TEXT("returned fully open without a second command")))PC.EndBench();
}
#endif
