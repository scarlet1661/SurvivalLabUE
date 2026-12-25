#include "RidgeController.h"
#include "HAL/IConsoleManager.h"
#include "FogViewSurvey.h"
#include "FogCopyAudit.h"
#include "FogOrigin.h"
#include "FogShore.h"
#include "FogReach.h"
#include "FogVisit.h"
#include "FogParty.h"
#include "RidgeArticulation.h"
#include "ClinicControl.h"
#include "FogRecord.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/GameStateBase.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/HUD.h"

#if !UE_BUILD_SHIPPING
#if WITH_EDITOR
// One opt-in, headless movement pass supplies real skin matrices to the local
// wardrobe preview. Coordinates are mesh-space centimetres; never record input,
// world locations, player identities, save data or a network session.
static void RecordTrailFit(USkeletalMeshComponent* Body,int32 Stage,int32 Trial,float Time)
{
    static const bool Requested=FParse::Param(FCommandLine::Get(),TEXT("RidgeFit")) &&
        FParse::Param(FCommandLine::Get(),TEXT("RidgeCheck"));
    if(!Requested||!Body||Body->GetNetMode()!=NM_Standalone||Stage>19)return;
    const auto* Asset=Body->GetSkeletalMeshAsset();
    if(!Asset||(Asset->GetFName()!=TEXT("SK_Trail06")&&Asset->GetFName()!=TEXT("SK_PatrolBase")))return;
    const auto& Ref=Asset->GetRefSkeleton();
    static float Last=-1.f;
    static int32 Previous=INDEX_NONE;
    const bool First=Last<0||Time<Last;
    if(!First&&Previous==Stage&&Time-Last<.032f)return;
    TArray<FMatrix44f> Matrices;
    Body->GetCurrentRefToLocalMatrices(Matrices,0);
    if(Matrices.Num()!=Ref.GetNum())return;
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("RidgeTests");
    const FString File=Dir/TEXT("TrailFit.csv");
    FString Row;
    if(First)
    {
        IFileManager::Get().MakeDirectory(*Dir,true);
        Row=TEXT("stage,trial,time");
        for(int32 I=0;I<Matrices.Num();++I)
            Row+=TEXT(",")+Ref.GetBoneName(I).ToString();
        Row.AppendChar('\n');
    }
    Row+=FString::Printf(TEXT("%d,%d,%.4f"),Stage,Trial,Time);
    for(const auto& M:Matrices)
    {
        const FTransform3f D(M);
        const auto Q=D.GetRotation();
        const auto V=D.GetTranslation();
        Row+=FString::Printf(TEXT(",%.7f %.7f %.7f %.7f %.4f %.4f %.4f"),
            Q.X,Q.Y,Q.Z,Q.W,V.X,V.Y,V.Z);
    }
    Row.AppendChar('\n');
    if(!FFileHelper::SaveStringToFile(Row,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
        &IFileManager::Get(),First?0:FILEWRITE_Append))
        UE_LOG(LogTemp,Error,TEXT("Cannot export 06 fitting poses to %s"),*File);
    Last=Time;Previous=Stage;
}
#endif

void ARidgeController::Require(bool OK,const FString& Label)
{
    ++Checks;if(!OK)++Fails;
    if(bFogCheck&&Voyage()){Voyage()->CheckTotal=Checks;Voyage()->Rejected=Fails;}
    UE_LOG(LogTemp,Display,TEXT("RIDGE_CHECK %s  %s"),OK?TEXT("PASS"):TEXT("FAIL"),*Label);
}
void ARidgeController::TakeFrame(const FString& Stem)
{
    FString Folder=FPaths::ProjectSavedDir()/TEXT("RidgeProof"),Group;
    if(FParse::Value(FCommandLine::Get(),TEXT("RidgeProofGroup="),Group))
    {
        for(TCHAR Letter:Group)if(!FChar::IsAlnum(Letter)&&Letter!='-'&&Letter!='_')return;
        Folder/=Group.Left(48);
        int32 Target=-1;
        if(FParse::Value(FCommandLine::Get(),TEXT("RidgeVisualTier="),Target))
        {
            bool bMatch=Target>=0&&Target<=3;
            FString Applied;
            for(const TCHAR* Option:{TEXT("sg.ViewDistanceQuality"),TEXT("sg.AntiAliasingQuality"),TEXT("sg.ShadowQuality"),
                TEXT("sg.GlobalIlluminationQuality"),TEXT("sg.ReflectionQuality"),TEXT("sg.PostProcessQuality"),
                TEXT("sg.TextureQuality"),TEXT("sg.EffectsQuality"),TEXT("sg.FoliageQuality"),TEXT("sg.ShadingQuality"),
                TEXT("r.ShadowQuality"),TEXT("r.AntiAliasingMethod"),TEXT("r.TemporalAA.Quality"),TEXT("r.FXAA.Quality"),TEXT("r.MaxAnisotropy"),
                TEXT("r.SSR.Quality"),TEXT("r.SSGI.Quality"),TEXT("r.Streaming.PoolSize"),TEXT("r.ContactShadows"),TEXT("r.AmbientOcclusionLevels")})
            {
                const IConsoleVariable* Entry=IConsoleManager::Get().FindConsoleVariable(Option);
                const int32 Value=Entry?Entry->GetInt():-1;
                if(Option[0]=='s'&&Value!=Target)bMatch=false;
                if(!FCString::Strcmp(Option,TEXT("r.AmbientOcclusionLevels"))&&(Target==0?Value!=0:Value==0))bMatch=false;
                if(!FCString::Strcmp(Option,TEXT("r.SSR.Quality"))&&(Target==0?Value!=0:Value<=0))bMatch=false;
                if(!FCString::Strcmp(Option,TEXT("r.ContactShadows"))&&Value!=int32(Target>=2))bMatch=false;
                Applied+=FString::Printf(TEXT(" %s:%d"),Option,Value);
            }
            Require(bMatch,FString::Printf(TEXT("ART_TIER %d %s%s"),Target,*Stem,*Applied));
        }
    }
#if WITH_EDITOR
    FogViewSurvey::Record(*this, Stem);
    FogCopy::Capture(Stem);
#endif
    const auto File=FPaths::ConvertRelativePathToFull(Folder/(Stem+TEXT(".png")));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
    FScreenshotRequest::RequestScreenshot(File,false,false);
    UE_LOG(LogTemp,Display,TEXT("RIDGE_FRAME %s"),*File);
}
void ARidgeController::Advance(int32 Next)
{
    Stage=Next<0?Stage+1:Next;Elapsed=0;bObserved=false;
}
void ARidgeController::EndBench()
{
    if(Stage==9999)return;
    UE_LOG(LogTemp,Display,TEXT("RIDGE_END checks=%d failed=%d time=%.3f"),Checks,Fails,Overall);
    Stage=9999;ResetHeld();FPlatformMisc::RequestExit(false);
}
void ARidgeController::Bench(float Dt)
{
    if(Stage==9999)return;
    Overall+=Dt;Elapsed+=Dt;
    // The full six-district walk covers about 1 km. Keep the third delivery at 282 s.
    const bool ObserveThree=bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeLineContest"));
    const bool SixRoads=bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeSixRoads"));
    if(Overall>(SixRoads?540.f:ObserveThree?300.f:bFogCheck?225.f:90.f)){Require(false,FString::Printf(TEXT("timeout stage %d"),Stage));EndBench();return;}
    auto* Ch=Runner();if(!Ch||!Ch->Record()||!Ch->Pack())return;
#if WITH_EDITOR
    RecordTrailFit(Ch->GetMesh(),Stage,Subtest,Overall);
#endif
    // InputKey dispatches on the controller input tick. Let each menu
    // transition settle before issuing a second key or checking the result.
    if(!BenchTaps.IsEmpty())
    {
        if(Elapsed>=.05f)
        {
            const FKey Next=BenchTaps[0];
            BenchTaps.RemoveAt(0,1,EAllowShrinking::No);
            Inject(Next,true);
            Inject(Next,false);
            Elapsed=0;
        }
        return;
    }
    if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeStreet"))){StreetTest();return;}
    if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeParty"))){UFogParty::Get(GetWorld())->Test(*this);return;}
    if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeVisit"))){UFogVisit::Get(GetWorld())->Test(*this);return;}
    if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeReach"))){FFogReach::Test(*this);return;}
    if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeShore"))){FFogShore::Test(*this);return;}
    if(bFogCheck&&(FParse::Param(FCommandLine::Get(),TEXT("RidgeMoveAir"))||
        FParse::Param(FCommandLine::Get(),TEXT("RidgeMoveSelf"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeMoveHome"))||
        FParse::Param(FCommandLine::Get(),TEXT("RidgeMoveAwait")))){FFogReach::TestTransfer(*this);return;}
    if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeCamp"))){FFogReach::TestCamp(*this);return;}
    if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeDuty"))){DutyTest();return;}
    if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeOrigin")))
    {
        if(NewsAt>=0){if(NewsAt>.45f){Inject(EKeys::Escape,true);Inject(EKeys::Escape,false);}}
        else if(PersonalStory)PersonalStory->Test(*this);
        else if(Elapsed>2){Require(false,TEXT("personal shift did not open"));EndBench();}
    }
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeBulletin")))NewsBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeClinicUI")))ClinicUIBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeClinic")))ClinicBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeTerrain")))ClimbBench();
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeWatch")))WatchBench();
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeStores")))StoresBench();
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeKit")))FieldKitBench();
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeDisplay")))DisplayBench();
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeBasin")))BasinBench();
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeCareer")))CareerBench();
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeLine")))LineBench();
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeLineWalk")))LineWalkBench();
    else if(bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeLineContest")))LineContestBench();
    else if(bFogCheck)FogBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeSteps")))StepBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeClimb")))ClimbBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeStride")))StrideBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeInput")))InputBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeAudio")))AudioBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeRival")))RivalBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeRoute")))RouteBench(false);
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeProfile")))RouteBench(true);
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeRescue")))RescueBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeNet")))NetworkBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgePortrait")))PortraitBench();
    else if(FParse::Param(FCommandLine::Get(),TEXT("RidgeReel")))ReelBench();
    else MovementBench();
}
void ARidgeController::MovementBench()
{
    auto* Ch=Runner();
    auto* M=Ch->GetCharacterMovement();
    const auto Pos=Ch->GetActorLocation();
    auto* R=Ch->Record();
    auto* B=Ch->Pack();
    auto* D=Ch->Partner();
    auto Near=[&](ERidgeStation Kind)
    {
        for(TActorIterator<ARidgeStation> It(GetWorld());It;++It)if(It->Kind==Kind)
        {
            const auto Point=It->GetActorLocation()-It->GetActorForwardVector()*112+FVector(0,0,93);
            M->StopMovementImmediately();Ch->SetActorLocation(Point,false,nullptr,ETeleportType::TeleportPhysics);
            Ch->ResetCamera();return;
        }
        Require(false,TEXT("missing station"));
    };
    switch(Stage)
    {
    case 0:
    {
        if(Elapsed<.8f)break;
        Require(GetWorld()->GetMapName().EndsWith(TEXT("Ridge06"))&&D&&D!=Ch&&D->Vitals!=Ch->Vitals,TEXT("map + independent dummy"));
        Require(D&&D->BodyAsset&&D->BodyAsset!=Ch->BodyAsset&&D->BodyAsset->GetSkeleton()==Ch->BodyAsset->GetSkeleton()&&D->LastDrillMask==3&&D->ArmIndicator&&D->LegIndicator,TEXT("independent skinned rescue dummy with two status rings"));
        auto* Trail=Ch->BodyAsset.Get();
        Require(Trail&&Trail->GetFName()==TEXT("SK_PatrolBase")&&Trail->GetRefSkeleton().GetNum()==67&&
                RidgeArticulation::HasPatrolJoints(Trail->GetRefSkeleton())&&
                !Ch->IsSilver()&&!Ch->IrisSurface&&Trail->FindMorphTarget(TEXT("Blink"))&&
                Trail->FindMorphTarget(TEXT("Grip_L"))&&Trail->FindMorphTarget(TEXT("Grip_R"))&&
                Ch->GetMesh()->GetMaterialIndex(TEXT("Shell"))!=INDEX_NONE&&
                Ch->GetMesh()->GetMaterialIndex(TEXT("Visor"))==INDEX_NONE,
                TEXT("training uses the expedition body with two hand grips and no permanently attached visor"));
        if(!Ch->SetSilverLook(true)){Require(false,TEXT("optional look loads"));EndBench();return;}
        Require(Ch->BodyAsset&&Ch->BodyAsset->GetSkeleton()&&Ch->BodyAsset->GetRefSkeleton().GetNum()==29&&Ch->BodyAsset->GetMorphTargets().Num()>=12&&Ch->BodyAsset->GetMaterials().Num()==6,TEXT("restored skeleton, morphs and material sections"));
        Require(Ch->BodyAsset&&Ch->BodyAsset->FindMorphTarget(TEXT("Blink"))&&Ch->BodyAsset->FindMorphTarget(TEXT("A"))&&
                Ch->GetMesh()->GetMaterialIndex(TEXT("Iris"))!=INDEX_NONE,TEXT("addressable expression and iris slots"));
        Require(Ch->IsSilver()&&Ch->IrisSurface&&D&&!D->SetSilverLook(true),TEXT("only the live player can switch"));
        Require(Ch->SetSilverLook(false)&&Ch->BodyAsset==Trail&&!Ch->IrisSurface&&
                Ch->GetMesh()->GetSkeletalMeshAsset()==Trail&&Ch->GetMesh()->GetMaterialIndex(TEXT("Iris"))==INDEX_NONE&&
                Ch->GetMesh()->GetNumOverrideMaterials()==0,TEXT("original body restored without leftover material overrides"));
        Require(Ch->GetMesh()->GetAnimInstance()&&Ch->GetMesh()->GetAnimInstance()->IsA<USilverMotion>()&&Ch->Sounds.Num()>=30,TEXT("animation and field audio loaded"));
        Require(M->IsMovingOnGround()&&FMath::Abs(Pos.Z-92)<2,TEXT("player start and floor"));
        Require(B->Occupied()==0&&!bCaptured,TEXT("empty pack; no mouse capture"));
        Forward=1;ProbeOrigin=Pos;Advance();break;
    }
    case 1:
        Forward=1;
        if(Elapsed>.72)
        {
            Require(Pos.X-ProbeOrigin.X>92&&Ch->GetVelocity().X>270,TEXT("accelerates on W"));
            Forward=0;Advance();
        }break;
    case 2:
        if(Elapsed>.5){Hotkey(EKeys::LeftShift);Advance();}break;
    case 3:
        if(Elapsed>.45)
        {
            Require(Ch->Stance==ERidgeStance::Low&&Ch->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()==55&&FMath::Abs(Pos.Z-57)<2,TEXT("crouch with stable base"));
            Key(EKeys::LeftAlt);Key(EKeys::D);ProbeOrigin=Pos;Advance();
        }break;
    case 4:
        if(Elapsed>.5){Hotkey(EKeys::RightShift);Advance();}break;
    case 5:
        if(Elapsed>.4)
        {
            Require(Ch->Stance==ERidgeStance::Standing&&Ch->Reach==1&&Ch->Pose.Reach>.9&&FVector::Dist2D(Pos,ProbeOrigin)<.5,TEXT("side step survives Shift"));
            KeyUp(EKeys::D);KeyUp(EKeys::LeftAlt);Advance();
        }break;
    case 6:
        if(Elapsed>.48)
        {
            ProbeOrigin=Pos;MaxZ=0;SamplePatches=0;
            const double PreviousJump=Ch->LastJump;
            Key(EKeys::SpaceBar);
            Require(Ch->bHoldingSpace&&Ch->bConsumedSpace&&Ch->LastJump>PreviousJump,
                TEXT("flat ground requests a jump on key down before any release"));
            Advance();
        }break;
    case 7:
        MaxZ=FMath::Max(MaxZ,float(Pos.Z-ProbeOrigin.Z));
        if(!bObserved&&Elapsed>=.09f)
        {
            Require(Ch->bHoldingSpace&&M->IsFalling()&&Ch->GetVelocity().Z>0&&MaxZ>5,
                TEXT("flat jump rises while the key is still down"));
            const double Original=Ch->LastJump;
            KeyUp(EKeys::SpaceBar);
            Require(!Ch->bHoldingSpace&&Ch->LastJump==Original,TEXT("release never adds an extra jump"));
            bObserved=true;
        }
        if(!SamplePatches&&bObserved&&Elapsed>.28f&&M->IsMovingOnGround())
        {
            ClockProbe=Ch->LastJump;
            Key(EKeys::SpaceBar);SamplePatches=1;
            Require(Ch->LastJump==ClockProbe,TEXT("landing recovery rejects a fresh press"));
        }
        if(Elapsed>1.16f)
        {
            Require(SamplePatches==1&&Ch->bHoldingSpace&&ClockProbe==Ch->LastJump,
                TEXT("holding through the recovery does not queue a jump"));
            KeyUp(EKeys::SpaceBar);
            Require(ClockProbe==Ch->LastJump,TEXT("releasing after a refused jump does not launch it late"));
            Require(MaxZ>56&&MaxZ<65&&M->IsMovingOnGround(),FString::Printf(TEXT("tap jump %.1f cm and land"),MaxZ));
            Hotkey(EKeys::Home);Advance();
        }break;
    case 8:
        if(Elapsed>.3){Hotkey(EKeys::CapsLock);Forward=1;Advance();}break;
    case 9:
        Forward=1;
        if(Elapsed>1.01)
        {
            Require(Ch->GetVelocity().Size2D()>490,TEXT("sprint"));Hotkey(EKeys::Z);ProbeOrigin=Pos;Advance();
        }break;
    case 10:
        Forward=1;
        if(Elapsed>.42)
        {
            Require(Ch->Stance==ERidgeStance::Prone&&Ch->Pose.Prone>.95f&&!Ch->bSprint&&Pos.X>ProbeOrigin.X,TEXT("quick drop to crawl"));
            Forward=0;Key(EKeys::Q);Advance();
        }break;
    case 11:
        if(Elapsed>.22){Hotkey(EKeys::SpaceBar);ProbeOrigin=Pos;Advance();}break;
    case 12:
        if(Elapsed>.65)
        {
            Require(Pos.Y<ProbeOrigin.Y-85&&Ch->Stance==ERidgeStance::Prone&&!Ch->Transit.IsBusy(),TEXT("prone dodge"));
            KeyUp(EKeys::Q);Hotkey(EKeys::Home);Advance();
        }break;
    case 13:
        if(Elapsed>.38){Hotkey(EKeys::CapsLock);Forward=1;Advance();}break;
    case 14:
        Forward=1;
        if(Elapsed>.94){Hotkey(EKeys::LeftShift);ProbeOrigin=Pos;Forward=0;Advance();}break;
    case 15:
        if(Ch->Transit.Kind==ERidgeAction::Slide)bObserved=true;
        if(Elapsed>1.f)
        {
            const float Travel=FVector::Dist2D(Pos,ProbeOrigin);
            Require(bObserved&&Travel>62&&Travel<124&&Ch->Stance==ERidgeStance::Low&&!Ch->Transit.IsBusy()&&M->IsMovingOnGround()&&Ch->GetVelocity().IsNearlyZero(),
                FString::Printf(TEXT("flat knee stop in crouch %.1f cm"),Travel));
            Subtest=0;Advance();
        }break;
    case 16:
        if(Elapsed>.27)
        {
            Ch->ServerResetLane(Subtest);Advance();
        }break;
    case 17:
        if(Elapsed>.35){Key(EKeys::SpaceBar);Forward=1;Advance();}break;
    case 18:
        Forward=1;
        if(Ch->Transit.IsClimb()||Elapsed>2.1)
        {
            Require(Ch->Transit.Lane==Subtest,FString::Printf(TEXT("lane %d W+hold Space detection x=%.1f y=%.1f"),Subtest,Pos.X,Pos.Y));
            KeyUp(EKeys::SpaceBar);Forward=0;Advance();
        }break;
    case 19:
        if(Elapsed>1.9)
        {
            const float H[]={0,95,145,115};
            Require(!Ch->Transit.IsBusy()&&M->IsMovingOnGround()&&(R->LaneBits&(1<<Subtest))&&FMath::Abs(Pos.Z-92-H[Subtest])<2,
                FString::Printf(TEXT("lane %d exit x=%.1f z=%.1f"),Subtest,Pos.X,Pos.Z));
            if(++Subtest<4){Advance(16);break;}
            Near(ERidgeStation::Supply);Advance();
        }break;
    case 20:
        if(Elapsed>.38)
        {
            Hotkey(EKeys::F);Require(B->Pieces(ERidgeItem::Scanner)==1&&B->Pieces(ERidgeItem::Wrap)==1&&B->Occupied()>0,TEXT("collect finite kit"));
            const int32 OldCells=B->Occupied();
            Hotkey(EKeys::F);Require(B->Occupied()==OldCells&&!B->Change(ERidgeItem::Weight,5)&&!B->Change(ERidgeItem::Relay,-2),TEXT("duplicate input, load and underflow"));
            Hotkey(EKeys::One);Hotkey(EKeys::H);Require(B->bScanner&&B->bLeftHand,TEXT("reader equip and swap"));
            Hotkey(EKeys::Tab);Require(bBag&&!bCaptured,TEXT("Tab opens without capture"));Hotkey(EKeys::Tab);
            Hotkey(EKeys::C);Require(Ch->View==ERidgeCamera::Eye,TEXT("first person"));Hotkey(EKeys::C);Require(Ch->View==ERidgeCamera::Front,TEXT("front camera"));Hotkey(EKeys::C);
            Hotkey(EKeys::M);Require(D&&D->Mirrored==Ch,TEXT("mirror linked"));Hotkey(EKeys::M);
            Near(ERidgeStation::Mannequin);Advance();
        }break;
    case 21:
        if(Elapsed>.39)
        {
            Hotkey(EKeys::F);Hotkey(EKeys::B);Selected=1;Hotkey(EKeys::Enter);
            Require(B->Pieces(ERidgeItem::Wrap)==1,TEXT("empty dummy medication selection never uses the course wrap"));
            Hotkey(EKeys::C);Hotkey(EKeys::Enter);Selected=2;Hotkey(EKeys::Enter);Hotkey(EKeys::Tab);
            Require(D&&!D->Mirrored&&D->Vitals->Status.bAssisted&&Ch->Vitals->Status.Zones[2]==100&&!B->Pieces(ERidgeItem::Wrap),TEXT("pack to dummy only"));
            Near(ERidgeStation::Recorder);Advance();
        }break;
    case 22:
        if(Elapsed>.39)
        {
            Require(D&&D->LastDrillMask==0,TEXT("both independent status bands switched after treatment"));
            Hotkey(EKeys::F);Require(B->Pieces(ERidgeItem::Relay)==1,TEXT("collect relay"));Near(ERidgeStation::Return);Advance();
        }break;
    case 23:
        if(Elapsed>.39)
        {
            Hotkey(EKeys::F);Require(R->Finishes==1&&R->BestSeconds>0&&B->Pieces(ERidgeItem::Relay)==0,TEXT("timed finish commits once"));Advance();
        }break;
    case 24:
        if(Elapsed>.39)
        {
            Hotkey(EKeys::F);Require(R->Finishes==1,TEXT("no repeat credit"));
            Hotkey(EKeys::Home);Advance();
        }break;
    case 25:
        if(Elapsed>.4)
        {
            // Test each actual collision face, including an oblique approach, without assuming a fixed world axis.
            int32 Faces=0,Clear=0,Behind=0;
            for(TActorIterator<ARidgeBarrier> It(GetWorld());It;++It)
            {
                if(It->Lane<0||It->Lane>=4)continue;
                for(int I=0;I<4;I++)
                {
                    const float A=I*90+It->GetActorRotation().Yaw;
                    const FRotator In(0,A,0);
                    FVector At=It->GetActorLocation()-In.Vector()*((I%2?It->HalfSize.Y:It->HalfSize.X)+64.f);At.Z=92;
                    Ch->SetActorLocationAndRotation(At,In,false,nullptr,ETeleportType::TeleportPhysics);
                    FRidgeTransit Plan;
                    if(Ch->CanTraverse(Plan)&&Plan.Lane==It->Lane)++Clear;
                    Ch->SetActorRotation(FRotator(0,A+180,0));
                    if(!Ch->CanTraverse(Plan)||Plan.Lane!=It->Lane)++Behind;
                    ++Faces;
                }
            }
            Require(Clear==16&&Faces==16&&Behind==16,FString::Printf(TEXT("four faces x four lanes %d clear, %d reversed"),Clear,Behind));
            Hotkey(EKeys::Home);Advance();
        }break;
    case 26:
        if(Elapsed>.4){Hotkey(EKeys::Escape);Require(bMenu&&!bCaptured,TEXT("escape releases"));Hotkey(EKeys::Escape);EndBench();}break;
    }
}
void ARidgeController::NetworkBench()
{
    const bool Leader=FParse::Param(FCommandLine::Get(),TEXT("RidgeLead"));
    // Both replicas have been checked locally by the final stage. Leave a grace
    // period for replication, but do not restart arrival tests on logout.
    // Stagger shutdown to exercise this case even on a fast loopback link.
    if(Stage==6)
    {
        if(Elapsed>(Leader?1.3f:1.85f))EndBench();
        return;
    }
    auto* Ch=Runner();const auto* GS=GetWorld()->GetGameState();
    if(!GS||GetNetMode()!=NM_Client||GS->PlayerArray.Num()!=2||!Ch->Partner())
    {
        if(Overall>32){Require(false,TEXT("two remote clients did not arrive"));EndBench();}return;
    }
    ARidgeCharacter* Peer=nullptr;
    for(TActorIterator<ARidgeCharacter> It(GetWorld());It;++It)
        if(*It!=Ch&&!It->bMannequin&&It->Record())Peer=*It;
    if(!Peer)return;
    if(Stage==0)
    {
        Require(Ch->GetLocalRole()==ROLE_AutonomousProxy&&Peer->GetLocalRole()==ROLE_SimulatedProxy,TEXT("local and remote roles"));
        Require(Ch->BodyAsset&&Ch->BodyAsset==Peer->BodyAsset&&Ch->BodyAsset->GetFName()==TEXT("SK_PatrolBase")&&
                !Ch->SetSilverLook(true),TEXT("network practice uses the shared 06 body"));
        if(Leader){Ch->ServerResetLane(1);Ch->ServerMirror();}
        else Ch->PressShift();
        Advance();
    }
    else if(Stage==1)
    {
        if(Leader&&Elapsed>.55&&!bObserved){Key(EKeys::SpaceBar);bObserved=true;}
        if(Leader&&bObserved&&!Ch->Transit.IsClimb()&&!Ch->Record()->Passed())Forward=1;else Forward=0;
        auto* Lead=Leader?Ch:Peer;auto* Other=Leader?Peer:Ch;
        if(Lead->Record()->Passed()||Elapsed>13)
        {
            KeyUp(EKeys::SpaceBar);Forward=0;
            Require(Other->Stance==ERidgeStance::Low&&Other->Record()->Passed()==0,TEXT("independent replicated stance and score"));
            Require(Lead->Record()->LaneBits==2&&Lead->GetActorLocation().Z>175,TEXT("server validated climb visible to both"));
            Require(Ch->Partner()->Mirrored==Lead,TEXT("replicated reference on mannequin"));
            Advance();
        }
    }
    else
    {
        using Op=EClinicAction;
        auto* Subject=Bay->Target(false);
        auto* Stock=Bay->Locker();
        if(!Subject||!Stock||!Subject->Exam.Ready()||!Peer->Clinical->Exam.Ready())return;
        const auto& Record=Subject->Exam;
        const auto& Pouch=Stock->Kit.Items;
        const auto& Remote=(Leader?Ch:Peer)->Clinical->Exam;
        if(Stage==2)
        {
            if(Elapsed<.4f)return;
            Require(Bay->Here()&&Subject->GetOwner()==Ch->Partner()&&Record.bDummy,TEXT("shared patient is the training actor"));
            if(Leader)
            {
                Bay->Send(Op::SelectPart,7);
                Bay->Send(Op::Wound);
                Bay->Send(Op::SimNear);
                Bay->Send(Op::Pickup,1);
            }
            Advance();
        }
        else if(Stage==3)
        {
            if(Elapsed<6.f&&(!Record.Bleeding()||!Remote.bUnknown||(Leader&&Pouch.IsEmpty())))return;
            Require(Record.Parts[7].Wounds.Num()==1&&Record.Bleeding(),TEXT("same patient and wounded leg on both clients"));
            Require(Remote.bUnknown&&Remote.HP<0.&&Remote.Parts[7].Wounds.IsEmpty()&&!Remote.Bleeding()&&
                !(Leader?Peer:Ch)->Clinical->Exam.bUnknown,TEXT("incoming conceals only the attacked player on both clients"));
            Require(Pouch.Num()==(Leader?1:0),TEXT("one authoritative dressing belongs to the leader only"));
            if(Leader&&Pouch.Num())
            {
                const int Serial=Pouch[0].Serial;
                Bay->Send(Op::Packed,Serial,7,Record.WoundId);
                Bay->Send(Op::Packed,Serial,7,Record.WoundId);
            }
            Advance();
        }
        else if(Stage==4)
        {
            if(Elapsed<5.f&&(!Record.Job.Active()||(Leader&&(Pouch.IsEmpty()||!Pouch[0].bReserved))))return;
            Require(Record.Job.Active()&&Record.Job.Item==1&&Record.Job.Region==7,TEXT("treatment and its target replicated to both clients"));
            if(Leader)Require(Pouch.Num()==1&&Pouch[0].bReserved&&Pouch[0].Count==1,TEXT("replayed use reserves once"));
            else
            {
                Require(Pouch.IsEmpty()&&Peer->Record()->Shelf->Kit.Items.IsEmpty(),TEXT("personal kit stays private"));
                Bay->Send(Op::Cancel);
            }
            Advance();
        }
        else if(Stage==5)
        {
            if(Elapsed<9.f&&(Record.Job.Active()||!Pouch.IsEmpty()||Record.Bleeding()))return;
            Require(!Record.Job.Active()&&!Record.Bleeding()&&Record.Parts[7].Wounds.Num()==1&&
                Pouch.IsEmpty()&&Record.Credit==5000,TEXT("remote cannot cancel, one item spent, two clients see the same result"));
            Advance();
        }
    }
}
void ARidgeController::PortraitBench()
{
    // Offline inspection only. The active game pawn, clothing, world lighting
    // and animation tick stay in the level. No possession or input mapping changes.
    auto* Ch=Runner();
    if(Stage==0)
    {
        if(Elapsed<.34f)return;
        if(!Ch->SetSilverLook(true)){Require(false,TEXT("load optional portrait"));EndBench();return;}
        Hotkey(EKeys::V);
        Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<.18f)return;
        Require(Ch->View==ERidgeCamera::Front&&Ch->bClose,TEXT("training V opens close view"));
        Require(Ch->IrisSurface&&Ch->BodyAsset&&Ch->BodyAsset->FindMorphTarget(TEXT("Blink"))&&
                Ch->BodyAsset->FindMorphTarget(TEXT("A")),TEXT("named eyelid, mouth and fitted iris"));
        if(Fails){EndBench();return;}
        ACameraActor* Camera=GetWorld()->SpawnActor<ACameraActor>();
        if(!Camera){Require(false,TEXT("review camera"));EndBench();return;}
        Camera->GetCameraComponent()->bConstrainAspectRatio=false;
        Camera->GetCameraComponent()->SetFieldOfView(30.f);
        if(auto* H=GetHUD())H->bShowHUD=false;
        SetViewTarget(Camera);
        Advance();return;
    }
    if(Stage==2)
    {
        auto* Camera=Cast<ACameraActor>(GetViewTarget());
        if(!Camera){Require(false,TEXT("lost review camera"));EndBench();return;}
        const float T=FMath::Max(0.f,Elapsed-.44f);
        const float Progress=FMath::Clamp(T/7.2f,0.f,1.f);
        const float Swing=FMath::Cos(Progress*PI);
        const FVector Focus=Ch->FootPoint()+FVector(0,0,155.5);
        const float Dist=84.f+14.f*FMath::Square(Swing);
        const FVector Offset=FRotator(3.8f+1.7f*Swing,61.f*Swing,0.f).Vector()*Dist;
        Camera->SetActorLocationAndRotation(Focus+Offset,(-Offset).Rotation());
        // Exercise the same free-look variables as a middle-button turn.
        Ch->bFreeLook=true;
        Ch->FreeYaw=17.f*FMath::Sin(Progress*2*PI);
        Ch->FreePitch=-6.f*FMath::Square(FMath::Sin(Progress*2*PI));
        if(Elapsed<.44f)return;
        const float Lid=Ch->GetMesh()->GetMorphTarget(TEXT("Blink"));
        if(Lid>.985f)bObserved=true;
        if(Progress<1)
        {
            TakeFrame(FString::Printf(TEXT("Portrait/H-%04d"),Subtest++));
            return;
        }
        Require(bObserved&&Lid<.01f,TEXT("full blink and reopen during turn"));
        Require(Subtest>=210,TEXT("continuous portrait coverage"));
        Ch->bFreeLook=false;
        SetViewTarget(Ch);
        Camera->Destroy();
        Advance();return;
    }
    if(Elapsed>.2f)EndBench();
}
void ARidgeController::ReelBench()
{
    auto* Ch=Runner();
    if(Elapsed<(Stage==0?2.2f:.85f))return;
    switch(Stage)
    {
    case 0:MessageEnd=0;TakeFrame(TEXT("01-entry"));break;
    case 1:Ch->View=ERidgeCamera::Front;break;
    case 2:TakeFrame(TEXT("02-front"));break;
    case 3:Ch->bClose=true;break;
    case 4:TakeFrame(TEXT("03-detail"));break;
    case 5:Ch->View=ERidgeCamera::Eye;Ch->bClose=false;SetControlRotation(FRotator(-68,0,0));break;
    case 6:TakeFrame(TEXT("04-eye"));break;
    case 7:SetControlRotation(FRotator(0,0,0));Ch->View=ERidgeCamera::Follow;Hotkey(EKeys::LeftShift);break;
    case 8:TakeFrame(TEXT("05-low"));break;
    case 9:Hotkey(EKeys::Z);break;
    case 10:if(Elapsed<1.3)return;TakeFrame(TEXT("06-prone"));break;
    case 11:Ch->ServerResetLane(2);break;
    case 12:Key(EKeys::SpaceBar);Forward=1;break;
    case 13:if(!Ch->Transit.IsClimb()&&Elapsed<3){Forward=1;return;}Forward=0;KeyUp(EKeys::SpaceBar);break;
    case 14:TakeFrame(TEXT("07-climb"));break;
    case 15:TakeFrame(TEXT("08-top"));break;
    case 16:Hotkey(EKeys::B);break;
    case 17:TakeFrame(TEXT("09-pack"));break;
    case 18:Hotkey(EKeys::Tab);Hotkey(EKeys::F1);break;
    case 19:TakeFrame(TEXT("10-help"));break;
    case 20:Hotkey(EKeys::F1);Ch->ServerResetLane(-1);break;
    case 21:if(Elapsed<3)return;TakeFrame(TEXT("11-base"));break;
    case 22:
        Ch->SetActorLocation(FVector(-575,414,93),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->GetCharacterMovement()->StopMovementImmediately();Ch->ResetCamera();
        SetControlRotation(FRotator(-4,-18,0));Ch->View=ERidgeCamera::Eye;break;
    case 23:TakeFrame(TEXT("12-rescue"));break;
    case 24:Ch->View=ERidgeCamera::Follow;Ch->ServerResetLane(-1);break;
    default:EndBench();return;
    }
    Advance();
}
#endif
