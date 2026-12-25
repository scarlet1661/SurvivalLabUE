#include "FogParty.h"
#include "FogBuddy.h"
#include "FogWatch.h"
#include "FogOrigin.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "EngineUtils.h"

#if !UE_BUILD_SHIPPING
// Entered only by the isolated two-player loopback case after normal ready checks.
bool UFogParty::BriefTest(ARidgeController& PC)
{
    auto* Match=UFogBuddy::Field(&PC);
    auto* Ch=PC.Runner();
    if(!Match||!Ch||!bLive||!PC.bTesting)return false;
    auto& Aid=*Ch->Buddy;
    auto& Cargo=Aid.Cargo;
    auto& S=Match->R();
    const bool Host=Role==Owner,Second=Field==1;
    const bool Works=!Host||Second;
    const bool Render=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const int Gate=Host?Fog::West:Fog::East;
    const int Start=Second&&!Host?2:0;
    const auto& Desk=FogWatch::Desk(Field);
    const auto Root=FPaths::ProjectSavedDir()/TEXT("RidgeTests")/(PC.Voyage()->SlotName(0).LeftChop(7)+
        TEXT("_Flats")+(Second?TEXT("Duel"):TEXT("Team")));
    auto Send=[&](const TCHAR* ID){return FFileHelper::SaveStringToFile(TEXT("ok"),*(Root+ID+TEXT(".ready")));};
    auto Sent=[&](const TCHAR* ID){return FPaths::FileExists(Root+ID+TEXT(".ready"));};
    static int Phase=0,Shot=-1;
    static bool Contact=false,SawPeer=false;
    static double Time=FPlatformTime::Seconds();
    const auto Age=FPlatformTime::Seconds()-Time;
    auto Trace=[&]()
    {
        UE_LOG(LogTemp,Display,TEXT("BRIEF_STATE host=%d phase=%d field=%d step=%d near=%d copy=%d desk=%d visit=%d gate=%d exited=%d slip=%d mark=%d pos=%s"),
            Host,Phase,Field,Brief.Log.Step,Match->NearWatch(*Ch),Cargo.Copy,Cargo.Site,Cargo.Visit,
            Aid.Info.Gate,Aid.Mark.Outcome,Loot.bReceipt,Loot.Last.Witness,*Ch->FootPoint().ToCompactString());
    };
    auto Next=[&](int N){Phase=N;Time=FPlatformTime::Seconds();Trace();};
    auto Verify=[&](bool OK,const TCHAR* Note)
    {
        PC.Require(OK,Note);
        if(!OK){Trace();PC.EndBench();}
        return OK;
    };
    if(Age>(Phase==8?24.:12.))return Verify(false,TEXT("private objectives step timeout"));
    auto Frame=[&](const TCHAR* Name)
    {
        if(!Render||Shot==Phase)return false;
        PC.TakeFrame(Name);Shot=Phase;return true;
    };
    auto Key=[&](FKey K){PC.Hotkey(K);};
    auto Click=[&](FKey K)
    {
        if(!Render){Key(K);return true;}
        auto* H=Cast<ARidgeHUD>(PC.GetHUD());
        if(!H)return false;
        for(const auto& B:H->Buttons)if(B.Key==K)
        {
            const auto Mid=B.P+.5*B.Size;
            PC.PointerDownAt=FVector2D(H->Left+H->Scale*Mid.X,H->Top+H->Scale*Mid.Y);
            PC.Hotkey(EKeys::LeftMouseButton);PC.PointerDownAt=FVector2D(-1,-1);return true;
        }
        return false;
    };
    auto Place=[&](int Index,FVector Feet,FRotator Aim)
    {
        auto* Pawn=S.Runners[Index].Body.Get();
        auto* Ctrl=CastChecked<ARidgeController>(Pawn->GetController());
        const auto At=Feet+FVector(0,0,Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+3.);
        Pawn->GetCharacterMovement()->StopMovementImmediately();
        Pawn->SetActorLocationAndRotation(At,FRotator(0,Aim.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        Ctrl->SetControlRotation(Aim);
        Ctrl->ClientSetLocation(At,Aim);
    };
    switch(Phase)
    {
    case 0:
    {
        if(!Verify(!bOpposed&&Brief.CanFile()&&Brief.Log.Step==Start&&
            (Brief.Log.Target()==Field)==Works&&Brief.Log.Path==(Host?FogOrigin::Leaver:FogOrigin::Office)&&
            Brief.Caller().IsEmpty()&&Brief.Message().IsEmpty(),TEXT("same map, distinct single-owner assignments")))return false;
        FFogSlip Other;Other.Gate=Gate;Other.Award=500;Other.Trip=FGuid::NewGuid();Other.Map=Brief.Log.Target();Other.Witness=1-Aid.Mark.Id;
        Brief.Collect(PC,Other);
        if(!Verify(Other.Valid()&&Brief.Log.Step==Start,TEXT("cannot take the other seat's evidence")))return false;
        Aid.Trade(EFogTrade::Copy,0,Cargo.Visit);
        if(!Host&&!Verify(Send(TEXT("viewed")),TEXT("guest tests out of reach")))return false;
        Next(1);break;
    }
    case 1:
        if(Host)
        {
            if(!Sent(TEXT("viewed"))||Age<.5)return false;
            if(!Verify(!Cargo.Copy&&!S.Runners[1].Body->Buddy->Cargo.Copy,TEXT("server refuses remote transcription on both seats")))return false;
            for(int Index=0;Index<2;++Index)
            {
                const FVector Feet=Desk.Approach()+FVector(Index?41:-41,0,0);
                const auto Look=(Desk.Dial()-Feet-FVector(0,0,148)).Rotation();
                Place(Index,Feet,Look);
            }
            if(!Verify(Send(TEXT("walked")),TEXT("both clients at one physical station")))return false;
        }
        else if(!Sent(TEXT("walked")))return false;
        Next(2);break;
    case 2:
        if(Age<.38||Ch->GetCharacterMovement()->IsFalling())return false;
        if(!Verify(Match->NearWatch(*Ch)&&!Cargo.Copy,TEXT("in reach from the front of the real device")))return false;
        Key(EKeys::U);Key(EKeys::Enter);
        if(!Verify(Brief.bOpen&&Brief.Log.Step==Start&&Brief.Message().IsEmpty(),TEXT("no advance from early submit")))return false;
        Next(3);break;
    case 3:
        if(Age<.26||Frame(Host?(Second?TEXT("LeaverEast"):TEXT("HelpNorth")):(Second?TEXT("OfficeEast"):TEXT("OfficeNorth"))))return false;
        Key(EKeys::U);
        if(Works)Key(EKeys::F);
        Next(Works?4:6);break;
    case 4:
        if(Cargo.Copy<10)return false;
        if(!Verify(Cargo.Copy<100&&Brief.Log.Step==Start,TEXT("a partial copy is not evidence")))return false;
        Key(EKeys::X);Next(5);break;
    case 5:
        if(Cargo.Copy!=0||Age<.2)return false;
        if(!Verify(Brief.Log.Step==Start&&!Brief.Retry.IsValid(),TEXT("cancel leaves no progress or secret")))return false;
        Key(EKeys::F);Next(6);break;
    case 6:
        if(Host&&!SawPeer)
        {
            const auto& Peer=*S.Runners[1].Body.Get();
            if(Peer.Buddy->Mark.bWorkingAtDesk&&Peer.Pose.bWatchReach&&Peer.Pose.DeskReach>.8f&&Peer.Pose.Sling>.9f)
            {
                SawPeer=true;Frame(Second?TEXT("PeerEast"):TEXT("PeerNorth"));
            }
        }
        if(Works&&Cargo.Copy!=100)
        {
            if(!Contact&&Cargo.Copy>=45&&Cargo.Copy<=72)
            {
                Key(EKeys::U);Key(EKeys::Tab);
                if(!Verify(!Brief.bOpen&&!Loot.bBag&&Ch->Pose.bWatchReach&&Ch->Pose.DeskReach>.8f&&Match->WatchDial,
                    TEXT("hand reaches, competing panels stay shut while copying")))return false;
                const auto Aim=Match->WatchDial->GetComponentTransform();
                const auto Controls=Match->WatchDial->CalcBounds(FTransform::Identity).GetBox();
                double Gap=1.e4;
                FVector Closest=FVector::ZeroVector;
                auto* Rig=Ch->GetMesh();
                for(const TCHAR* Bone:{TEXT("Middle_02_L"),TEXT("Middle_02_R"),TEXT("Index_03_L"),TEXT("Index_03_R"),
                    TEXT("Thumb_03_L"),TEXT("Thumb_03_R")})
                {
                    if(Rig->GetBoneIndex(Bone)==INDEX_NONE)continue;
                    const auto Finger=Aim.InverseTransformPosition(Rig->GetSocketLocation(Bone));
                    const double Outside=Second?0.:FMath::Max(0.,FMath::Sqrt(Finger.Y*Finger.Y+Finger.Z*Finger.Z)-4.94);
                    const auto Distance=FMath::Max(Outside,FVector::Dist(Finger,Controls.GetClosestPointTo(Finger)));
                    if(Distance<Gap){Gap=Distance;Closest=Finger;}
                }
                UE_LOG(LogTemp,Display,TEXT("BRIEF_HAND east=%d host=%d gap=%.2f sling=%.2f finger=%s"),
                    Second,Host,Gap,Ch->Pose.Sling,*Closest.ToCompactString());
                Contact=true;
                if(!Host)Frame(Second?TEXT("RubSlip"):TEXT("TuneRecorder"));
                if(!Verify(Gap<=3.5&&Ch->Pose.Sling>.9f,TEXT("fingers contact the shared station with weapon low")))return false;
            }
            return false;
        }
        if(Works&&!Verify(Contact,TEXT("observed real contact before collecting")))return false;
        if(!Host)
        {
            for(TActorIterator<ARidgeCharacter> It(PC.GetWorld());It;++It)
                if(*It!=Ch&&It->Buddy->Mark.Id==0&&!Verify(It->Buddy->Cargo.Copy==0&&It->Buddy->Cargo.Visit==0,
                    TEXT("no replication of another owner's records")))return false;
            if(!Verify(Send(TEXT("observed")),TEXT("guest ready to extract")))return false;
        }
        else
        {
            if(!Sent(TEXT("observed")))return false;
            if(!Verify(SawPeer,TEXT("server observer sees peer reach and sling, even when only assisting")))return false;
            if(!Verify(Cargo.Copy==(Second?100:0)&&S.Runners[1].Body->Buddy->Cargo.Copy==100,
               TEXT("records can be taken independently without consuming the shared desk")))return false;
            Place(0,Match->Spot(Fog::West)+FVector(113,0,0),FRotator(0,180,0));
            Place(1,Match->Spot(Fog::East)-FVector(113,0,0),FRotator::ZeroRotator);
        }
        if(!Verify(Brief.Log.Step==Start&&Brief.Caller().IsEmpty(),TEXT("no permanent note before extraction")))return false;
        Next(7);break;
    case 7:
        if(!Aid.Mark.bLeaving&&!Aid.Mark.Outcome)
        {
            if(FFogStock::Gate(*Match,*Ch)!=Gate||Age<.54||Ch->GetCharacterMovement()->IsFalling())return false;
            Key(EKeys::F);Next(8);
        }
        break;
    case 8:
        if(!Loot.bReceipt||!Aid.Mark.Outcome||Match->Ride.Index==INDEX_NONE||Match->Ride.Showing())return false;
        if(!Verify(Match->Ride.Index==Gate-Fog::West&&Aid.Info.Gate==Gate,TEXT("task receipt follows the correct departure")))return false;
        if(!Verify(Loot.bSaved&&Loot.Last.Gate==Gate&&Loot.Last.Witness==(Works?Aid.Mark.Id:-1)&&
            Brief.Log.Step==Start+int(Works)&&Brief.Log.Pending()==Works&&!Brief.bHearing&&
            Brief.Caller().IsEmpty(),TEXT("own exit only stages own evidence for explicit submission")))return false;
        Brief.Collect(PC,Loot.Last);
        if(!Verify(Brief.Log.Step==Start+int(Works),TEXT("duplicate settlement cannot auto-submit")))return false;
        Next(9);break;
    case 9:
        if(Age<.2)return false;
        if(!Verify(Click(EKeys::U)&&Brief.bOpen,TEXT("receipt opens private tasks")))return false;
        Next(10);break;
    case 10:
        if(Age<.25||Frame(Host?(Second?TEXT("WestProof"):TEXT("WestNoProof")):(Second?TEXT("EastProof"):TEXT("NorthProof"))))return false;
        if(Works){if(!Verify(Click(EKeys::Enter),TEXT("explicit evidence submission via current action")))return false;}
        else Key(EKeys::Enter);
        Brief.Collect(PC,Loot.Last);
        if(!Verify(Brief.Log.Step==Start+2*int(Works)&&!Brief.Log.Pending()&&!Brief.bHearing&&
            Brief.Message().IsEmpty()&&Brief.Caller().IsEmpty()==(Host||!Second),
            TEXT("one submission per receipt, only the eligible route has an unanswered call")))return false;
        Next(11);break;
    case 11:
        if(Age<.24)return false;
        if(!Host&&Second)
        {
            if(!Verify(Click(EKeys::Enter)&&Brief.bHearing&&Brief.Log.Step==5&&!Brief.Message().IsEmpty()&&
               Brief.Caller().Contains(TEXT("内线")),TEXT("office owner must choose to answer")))return false;
        }
        else if(!Verify(Brief.Caller().IsEmpty()&&Brief.Message().IsEmpty()&&!Brief.bHearing,TEXT("no premature or other player's dialogue")))return false;
        Next(12);break;
    case 12:
        if(Age<.3||Frame(Host?(Second?TEXT("HostNext"):TEXT("HostUnaffected")):(Second?TEXT("OwnCall"):TEXT("GuestNext"))))return false;
        if(Brief.bHearing)
        {
            Key(EKeys::Enter);Key(EKeys::Enter);
            if(!Verify(Brief.bHearing&&Brief.Log.Step==5,TEXT("replay is private, free and idempotent")))return false;
        }
        Key(EKeys::Escape);Key(EKeys::Escape);
        if(!Verify(!Brief.bOpen&&!Loot.bReceipt&&!PC.bLeaveCrew,TEXT("return to same seat after checking notes")))return false;
        if(!Host&&!Verify(Send(TEXT("card2")),TEXT("guest exits after private review")))return false;
        Next(13);break;
    case 13:
        if(Host&&(!Sent(TEXT("card2"))||Aid.Info.Present>1))return false;
        return true;
    }
    return false;
}
#endif
