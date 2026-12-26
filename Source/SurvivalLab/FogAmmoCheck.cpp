#include "RidgeController.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogPointerCheck.h"
#include "Camera/PlayerCameraManager.h"
#include "RidgeRival.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

#if !UE_BUILD_SHIPPING
#if WITH_EDITOR
#include "Engine/SkeletalMesh.h"
#include "RidgeArticulation.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"

// Independent of the wrist targets. Sample only the glove vertices carried
// by the working thumb. In the model the broad part of every round shares
// the same taper, irrespective of the narrower tip (Tools/hand_props.py).
static double ThumbSurface(USkeletalMeshComponent* Body,UStaticMeshComponent* Unit,bool Left)
{
    const int Tip=Body->GetBoneIndex(Left?TEXT("Thumb_03_L"):TEXT("Thumb_03_R"));
    const auto* Render=Body->GetSkeletalMeshAsset()->GetResourceForRendering();
    const auto* Weights=Body->GetSkinWeightBuffer(0);
    if(Tip<0||!Render||!Render->LODRenderData.Num()||!Weights||!Weights->GetNeedsCPUAccess())return 100.;
    const auto& Data=Render->LODRenderData[0];
    TArray<FVector3f> Skin;
    if(!RidgeArticulation::ReadSurface(Body,Skin))return 100.;
    const auto Local=Body->GetComponentTransform().GetRelativeTransform(Unit->GetComponentTransform());
    double Best=100.;
    for(const auto& Section:Data.RenderSections)
    {
        const int Slot=Section.BoneMap.IndexOfByKey(Tip);
        if(Slot<0)continue;
        for(uint32 N=0;N<Section.NumVertices;++N)
        {
            const uint32 J=Section.BaseVertexIndex+N;
            if(!Skin.IsValidIndex(J))return 100.;
            const FVector K=Local.TransformPosition(FVector(Skin[J]));
            if(K.X< -2.48||K.X>1.19||FMath::Abs(K.Y)>4.||FMath::Abs(K.Z)>4.)continue;
            for(uint32 I=0;I<Weights->GetMaxBoneInfluences();++I)
            {
                if(int(Weights->GetBoneIndex(J,I))!=Slot||!Weights->GetBoneWeight(J,I))continue;
                const double Wall=FMath::Lerp(.635,.593,FMath::Clamp((K.X+2.16)/3.01,0.,1.));
                Best=FMath::Min(Best,FMath::Sqrt(K.Y*K.Y+K.Z*K.Z)-Wall);
                break;
            }
        }
    }
    return Best;
}
#endif
void ARidgeController::AmmoBench()
{
    using namespace FogStore;
    auto* Ch=Runner();
    auto* Run=Fog();
    if(!Ch||!Run||!Run->bReady)return;
    if(Stage>=660&&Stage<=679){BladeBench();return;}
    if(Stage>=680&&Stage<=699){ShotBench();return;}
    if(!Ch->LinkProp)return;
    const bool Reel=FParse::Param(FCommandLine::Get(),TEXT("RidgeMotionClip"));
    if(Reel&&(Stage==101||Stage==1))
        TakeFrame(FString::Printf(TEXT("hand-film-%04d"),SamplePatches++));
    auto& W=Run->Player();
    const bool Clip=FParse::Param(FCommandLine::Get(),TEXT("RidgeActionClip"));
    if(Clip)
    {
        // Two uninterrupted views. Skip the long packing wait between the two scenarios.
        const bool Empty=(Stage==1&&W.ActivityLeft<=2.22f)||Stage==2;
        const bool Mixed=(Stage>=246&&Stage<=250)||(Stage==251&&Elapsed<=.13f);
        if(Empty||Mixed)TakeFrame(FString::Printf(TEXT("%s-%04d"),Empty?TEXT("auto"):TEXT("mixed"),SamplePatches++));
    }
    auto Photo=[&](const TCHAR* Key){if(!Reel&&!Clip)TakeFrame(Key);};
    const auto& P=Ch->Pose;
    const auto& Job=W.Pressing;
    auto& Webbing=W.Worn;
    auto Tap=[&](FKey K){Hotkey(K);};
    auto Check=[&](bool Ok,const FString& Name)
    {
        Require(Ok,Name);
        if(!Ok)
        {
            UE_LOG(LogTemp,Error,TEXT("AMMO_FAIL stage=%d page=%d action=%d done=%d remaining=%d chamber=%d elapsed=%.3f"),
                Stage,int(Page),int(W.Activity),Job.Done,W.Bullets(),W.Charge,Elapsed);
            EndBench();
        }
        return Ok;
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeCycleLowLight")))
    {
        // Same dimmed field as the optic test, confined to this practice run.
        if(!Run->Sun.IsValid()||!Run->Fill.IsValid()||!Run->Horizon.IsValid()||!Run->Valley.IsValid())
        {Check(false,TEXT("dim cycle has all field lights"));return;}
        Run->Sun->SetIntensity(.055f);Run->Fill->SetIntensity(.012f);Run->Horizon->SetIntensity(.021f);
        Run->Valley->SetFogInscatteringColor(FLinearColor(.008f,.014f,.026f));
        Run->Valley->SetDirectionalInscatteringColor(FLinearColor(.002f,.004f,.008f));
    }
    auto Seed=[&](TArray<int32> Items,TArray<int32> Cells)
    {
        W.Charge=0;W.bMagazine=true;W.bLoanMagazine=false;W.ActiveCapacity=12;
        W.LoadedType=0;W.LoadedLayers=0;Webbing.PocketLayers.Reset();W.NextSupply=INDEX_NONE;W.CountView={};
        W.Spares.Reset();Webbing.Pouches=MoveTemp(Items);Webbing.PocketCells=MoveTemp(Cells);
        Run->ApplyCargo(W);
        KitPeak=0;KitMin=999;
        KitOrigin.X=W.WornMass();KitOrigin.Y=0;KitOrigin.Z=ProbeOrigin.Z=0;
    };
    // The off hand places the rendered magazine. Independently measure
    // the working thumb on the other solved wrist, including bind rotation.
    // Read the same animation sample that produced the sockets. The round
    // clock advances in PostPhysics, after this skeleton was displayed.
    const auto* Motion=Cast<USilverMotion>(Ch->GetMesh()->GetAnimInstance());
    if(!Motion){Check(false,TEXT("the player's field animation is live"));return;}
    const auto& Drawn=Motion->EvaluatedPose();
    auto MeasurePress=[&]()
    {
        if(Drawn.PressHand<=.99f||Drawn.PressHold<=.99f||Drawn.PressBeat<0.f||Drawn.ReturnPocket>=.01f)return;
        const FName Working=Drawn.HandSide>0?TEXT("Hand_R"):TEXT("Hand_L");
        const auto* Mesh=Ch->GetMesh();
        const auto& Ref=Mesh->GetSkinnedAsset()->GetRefSkeleton();
        const int Wrist=Ref.FindBoneIndex(Working);
        if(Wrist<0||!Ch->HandMagazine||!Ch->HandMagazine->IsVisible()){KitOrigin.Z=999.;return;}
        FQuat Bind=FQuat::Identity;
        for(int I=Wrist;I>=0;I=Ref.GetParentIndex(I))Bind=Ref.GetRefBonePose()[I].GetRotation()*Bind;
        auto Glove=Mesh->GetSocketTransform(Working);
        Glove.SetRotation(Glove.GetRotation()*Bind.Inverse());
        const double Slip=FVector::Dist(Glove.TransformPosition(Drawn.ThumbPad()),
            Ch->HandMagazine->GetComponentTransform().TransformPosition(Drawn.FeedPoint()));
        KitOrigin.Z=FMath::Max(KitOrigin.Z,Slip);
        ++ProbeOrigin.Z;
    };
    auto CheckWrist=[&]()
    {
        // Compare the live local joint with its reference pose. This catches
        // a folded cuff even when the hand and handle positions still agree.
        const auto* Mesh=Ch->GetMesh();
        const FName Hand=Drawn.HandSide>0.f?TEXT("Hand_L"):TEXT("Hand_R");
        const auto& Ref=Mesh->GetSkinnedAsset()->GetRefSkeleton();
        const int Id=Ref.FindBoneIndex(Hand);
        if(Id<0||Ref.GetParentIndex(Id)<0)return Check(false,TEXT("support wrist joint exists"));
        const FName Parent=Ref.GetBoneName(Ref.GetParentIndex(Id));
        const FQuat Local=Mesh->GetSocketQuaternion(Parent).Inverse()*Mesh->GetSocketQuaternion(Hand);
        const double Angle=FMath::RadiansToDegrees(Local.AngularDistance(Ref.GetRefBonePose()[Id].GetRotation()));
        return Check(Angle<95.,FString::Printf(TEXT("rack wrist %s %.1f degrees from bind"),*Hand.ToString(),Angle));
    };
    const bool Packing=W.Activity==EFogActivity::PackRounds;
    if(Stage>=620&&Stage<=625)
    {
        const auto* Readout=Cast<ARidgeHUD>(GetHUD());
        // Inspect the first shots from the default right shoulder before H,
        // using the normal trigger and the actual first-person projection.
        if(Stage==620||Stage==622)
        {
            const bool Sight=Stage==622;
            const int First=Sight?16:1;
            if(Elapsed>5.f){Check(false,TEXT("held trigger completed its burst"));return;}
            if(Ch->Ejections!=uint32(RifleSize-W.Charge)||P.HandSide<0)
            {Check(false,TEXT("right shoulder emits one spent shell per shot"));return;}
            if(Ch->Ejections>=uint32(First)&&Ch->SpentCases.IsValidIndex(Ch->LastEjected))
            {
                auto* Part=Ch->SpentCases[Ch->LastEjected].Get();
                const FVector At=Part->GetComponentLocation();
                const int Age=int(GFrameCounter-Ch->FlameFrame);
                FVector2D Pixel(-1,-1);
                int X=0,Y=0;
                GetViewportSize(X,Y);
                const bool Seen=Part->IsVisible()&&ProjectWorldLocationToScreen(At,Pixel)&&
                    Pixel.X>0&&Pixel.Y>0&&Pixel.X<X&&Pixel.Y<Y;
                if(Seen)++SamplePatches;
                if(Ch->Ejections==uint32(First)&&Age>=0&&Age<9&&X&&Y)
                {
                    const auto Key=FString::Printf(TEXT("right-%s-%02d"),Sight?TEXT("aim"):TEXT("hip"),Age);
                    UE_LOG(LogTemp,Display,TEXT("CASE_VIEW %s visible=%d in_frame=%d xy=%.3f,%.3f slide=%.2f"),
                        *Key,Part->IsVisible(),Seen,Pixel.X/X,Pixel.Y/Y,Ch->SlideProp->GetRelativeLocation().X);
                    Photo(*Key);
                }
            }
            if(W.Charge>(Sight?0:15))return;
            Inject(EKeys::LeftMouseButton,false);
            if(!Check(SamplePatches>=15,FString::Printf(TEXT("projected shell during %s for %d frames"),
                Sight?TEXT("ADS"):TEXT("hip fire"),SamplePatches)))return;
            if(Sight)Inject(EKeys::RightMouseButton,false);
            else Inject(EKeys::RightMouseButton,true);
            Advance();return;
        }
        if(Stage==621)
        {
            if(Elapsed<.85f)return;
            if(!Check(P.Focus>.96f&&W.Charge==15,TEXT("ADS ready after right-hand burst")))return;
            if(!Check(Readout&&Readout->OnscreenCount==-2&&!Readout->OnscreenTicks,
                TEXT("long burst hides the precise count and the individual ticks")))return;
            Photo(TEXT("right-uncertain"));
            SamplePatches=0;
            Inject(EKeys::LeftMouseButton,true);
            Advance();return;
        }
        if(Stage==623)
        {
            if(Elapsed<.8f)return;
            if(!Check(!W.Charge&&W.bMagazine&&Ch->Ejections==30,TEXT("thirty shots stop at empty")))return;
            if(!Check(Readout&&Readout->OnscreenCount==0&&Readout->OnscreenTicks==30&&Readout->OnscreenFeed==TEXT("空膛"),
                TEXT("empty magazine clears uncertainty and cannot advertise the previous cartridge")))return;
            Photo(TEXT("right-empty"));
            Tap(EKeys::R);
            if(!Check(W.Activity==EFogActivity::Charge&&W.MagPass.bFromEmpty,TEXT("begin right-hand reload from empty")))return;
            SamplePatches=-1;
            Advance();return;
        }
        if(Stage==624)
        {
            if(W.Activity==EFogActivity::Charge&&Elapsed<4.f)
            {
                if(P.BoltPhase>=0.f&&P.BoltPhase<=1.f)
                {
                    int32 Width=0,Height=0;
                    GetViewportSize(Width,Height);
                    if(Width<=0||Height<=0||!Ch->SlideProp){Check(false,TEXT("rack camera and handle are ready"));return;}
                    FVector2D Knob(-1,-1);
                    const auto At=Ch->SlideProp->GetComponentTransform().TransformPosition(FVector(.51,-4.74,.02));
                    const bool OnScreen=ProjectWorldLocationToScreen(At,Knob);
                    UE_LOG(LogTemp,Display,TEXT("RACK_VIEW phase=%.3f handle=%.3f,%.3f pull=%.2f"),
                        P.BoltPhase,Knob.X/Width,Knob.Y/Height,P.BoltTravel());
                    if(P.BoltClasp()>.8f&&(!OnScreen||Knob.X<0||Knob.X>=Width||Knob.Y<0||Knob.Y>=Height))
                    {Check(false,TEXT("grasped lever is on screen"));return;}
                    if(P.BoltPhase>.2f&&P.BoltPhase<.33f&&!Subtest){Photo(TEXT("right-handle"));Subtest=1;}
                    if(P.BoltPhase>.78f&&Subtest==1){Photo(TEXT("right-return"));Subtest=2;}
                }
                if(SamplePatches<0&&P.ReloadPhase>.62f&&P.ReloadPhase<.75f)
                {
                    if(!Check(!W.bMagazine&&Readout&&Readout->OnscreenFeed==TEXT("未装匣")&&!Readout->OnscreenTicks,
                        TEXT("stowed magazine leaves an empty well with no capacity ticks")))return;
                    Photo(TEXT("right-no-mag"));
                    ++SamplePatches;
                }
                if(P.BoltPhase>=.56f&&P.BoltPhase<.7f&&SamplePatches==0)
                {
                    if(!Check(P.BoltTravel()>.83f&&Ch->SlideProp->IsVisible()&&W.Charge==0&&W.Chambering()&&
                        Readout&&Readout->OnscreenCount==INDEX_NONE&&!Readout->OnscreenTicks&&Readout->OnscreenFeed==TEXT("上膛中"),
                        TEXT("right hand empty reload physically cycles before activation")))return;
                    if(!CheckWrist())return;
                    const auto* Fill=Ch->ActionFill.Get();
                    if(!Check(Fill&&Fill->IsVisible()&&!Fill->LightingChannels.bChannel0&&!Fill->LightingChannels.bChannel1&&
                        Fill->LightingChannels.bChannel2&&Fill->VolumetricScatteringIntensity==0.f&&
                        Ch->SlideProp->LightingChannels.bChannel2&&Ch->GetMesh()->LightingChannels.bChannel2&&
                        Ch->SpentCases.IsValidIndex(Ch->LastEjected)&&Ch->SpentCases[Ch->LastEjected]->LightingChannels.bChannel2,
                        TEXT("action highlights isolated from level, inventory and fog")))return;
                    const auto* Mesh=Ch->GetMesh();
                    const FVector Mid=(Mesh->GetSocketLocation(TEXT("Forearm_L"))+Mesh->GetSocketLocation(TEXT("Hand_L")))*.5;
                    FVector2D Pixel=FVector2D::ZeroVector;
                    int32 Width=0,Height=0;
                    GetViewportSize(Width,Height);
                    const bool Projected=ProjectWorldLocationToScreen(Mid,Pixel);
                    if(!Check(Width>0&&Height>0&&Projected&&Pixel.Y>Height*.75,
                        FString::Printf(TEXT("reload sleeve stays below center line y=%.1f/%d"),Pixel.Y,Height)))return;
                    Photo(TEXT("right-rack"));
                    ++SamplePatches;
                }
                return;
            }
            if(!Check(W.Activity==EFogActivity::None&&SamplePatches==1&&W.Charge==30&&
                Webbing.Pouches.Contains(RifleMag)&&P.BoltPhase<0,TEXT("empty shell in rig and fresh thirty loaded")))return;
            Advance();return;
        }
        if(Elapsed<.46f)return;
        if(!Check(CycleAudio(false),TEXT("complete game-only burst and rack recording without clipping")))return;
        if(!Check(Subtest==2&&Ch->ActionFill&&!Ch->ActionFill->IsVisible(),TEXT("hand grasp and return captured, action highlight has faded")))return;
        if(!Check(Readout&&Readout->OnscreenCount==30&&Readout->OnscreenTicks==30&&Readout->OnscreenFeed==TEXT("标准弹"),
            TEXT("closed action restores capacity and the loaded family")))return;
        Photo(TEXT("right-ready"));
        if(!Check(Ch->CaseContacts>=30&&Ch->CaseContacts<=90,FString::Printf(
            TEXT("thirty ejections, %u close hard-surface contacts"),Ch->CaseContacts)))return;
        if(!Check(Ch->Ejections==30&&W.Charge==30&&Ch->SpentCases.Num()<=20,
            TEXT("default shoulder cycle verified")))return;
        EndBench();return;
    }
    // Run the dynamic lens sequence by default. A fixed lens also repeats
    // both interruption paths for each shoulder and stance, in isolation.
    int FixedLens=0;
    if(Stage>=601&&Stage<=607)FParse::Value(FCommandLine::Get(),TEXT("RidgePackingFov="),FixedLens);
    if(Stage>=601&&Stage<=603)
    {
        // Drive the actual first-person camera and project the live magazine,
        // not an idealised transform. Each pose sees both limits and level.
        const bool LeftHand=(Subtest%2)!=0;
        const int StanceId=Subtest/2;
        const auto Wanted=StanceId==2?ERidgeStance::Prone:StanceId==1?ERidgeStance::Low:ERidgeStance::Standing;
        const TCHAR* Title=StanceId==2?TEXT("prone"):StanceId==1?TEXT("low"):TEXT("stand");
        const TCHAR* GripName=LeftHand?TEXT("L"):TEXT("R");
        constexpr int Angles[]={-72,-39,0,39,72,0};
        if(Stage==601)
        {
            if(!Check(Ch->Stance==Wanted||Ch->SetPosture(Wanted,false),TEXT("change posture for packing camera")))return;
            if((P.HandSide<0)!=LeftHand)Tap(EKeys::H);
            ViewDegrees=FixedLens?FixedLens:(LeftHand?70:80);
            SetControlRotation(FRotator(Angles[0],0,0));
            Advance();return;
        }
        if(Stage==602)
        {
            if(Elapsed<1.15f)return;
            if(!Check(Ch->Stance==Wanted&&(P.HandSide<0)==LeftHand&&P.SwitchHands<.01f,TEXT("stance and grip settled")))return;
            Seed({Mag,Supply(0,6,true)},{0,3});SamplePatches=0;ThumbSamples=0;
            Tap(EKeys::R);
            if(!Check(Job.bAuto&&Job.Goal==6,TEXT("start packing at full downward angle")))return;
            Advance();return;
        }
        if(Packing&&Elapsed<10.f)
        {
            MeasurePress();
            if(Job.Done<0||Job.Done>=6)return;
            const int Index=Job.Done;
            const int Tilt=Angles[Index];
            ViewDegrees=FixedLens?FixedLens:(Index==5?110:LeftHand?70:80);
            SetControlRotation(FRotator(Tilt,0,0));
#if WITH_EDITOR
            if(Drawn.PressHand>.995f&&Drawn.PressHold>.995f&&Drawn.ReturnPocket<.01f&&
                Drawn.PressBeat>=.445f&&Drawn.PressBeat<.95f)
            {
                const int Touch=Index+(Drawn.PressBeat>=.73f?6:0);
                if((ThumbSamples&(1<<Touch))==0)
                {
                    if(!Check(Ch->LooseUnit&&Ch->LooseUnit->IsVisible(),TEXT("the pressed round is visible")))return;
                    const float At=Drawn.PressBeat;
                    const double Contact=ThumbSurface(Ch->GetMesh(),Ch->LooseUnit,LeftHand);
                    if(!Check(At==Drawn.PressBeat&&Contact>=-.22&&Contact<=.10,
                        FString::Printf(TEXT("press surface pose=%d tilt=%d phase=%d beat=%.3f contact=%.3f"),
                            Subtest,Tilt,Touch,At,Contact)))return;
                    ThumbSamples|=1<<Touch;
                }
            }
#endif
            if((SamplePatches&(1<<Index))||Drawn.PressHand<.995f||Drawn.PressHold<.995f||
                Drawn.PressBeat<.32f||Drawn.PressBeat>.70f||Drawn.ReturnPocket>.01f||
                FMath::Abs(float(Ch->AimHeading().Pitch)-Tilt)>1.f)return;
            if(!Check(Ch->HandMagazine&&Ch->HandMagazine->IsVisible()&&Ch->LooseUnit&&Ch->LooseUnit->IsVisible(),
                TEXT("physical magazine and round visible during thumb press")))return;
            const auto Mat=Ch->HandMagazine->GetComponentTransform();
            const FVector Lip=Mat.TransformPosition(Drawn.FeedPoint());
            const FVector Base=Mat.GetLocation();
            const FVector RoundAt=Ch->LooseUnit->GetComponentLocation();
            FVector2D LipAt(-1,-1),BaseAt(-1,-1),RoundPos(-1,-1);
            int X=0,Y=0;GetViewportSize(X,Y);
            const bool Front=X&&Y&&ProjectWorldLocationToScreen(Lip,LipAt)&&
                ProjectWorldLocationToScreen(Base,BaseAt)&&ProjectWorldLocationToScreen(RoundAt,RoundPos);
            if(Front)
            {
                LipAt/=FVector2D(X,Y);BaseAt/=FVector2D(X,Y);RoundPos/=FVector2D(X,Y);
            }
            const auto Key=FString::Printf(TEXT("press-%s-%s-%d"),Title,GripName,Index);
            const auto Detail=FString::Printf(TEXT("%s pitch %d fov %d lip %.3f %.3f body %.3f %.3f unit %.3f %.3f above %.2f"),
                *Key,Tilt,ViewDegrees,LipAt.X,LipAt.Y,BaseAt.X,BaseAt.Y,RoundPos.X,RoundPos.Y,Base.Z-Ch->FootPoint().Z);
            if(FixedLens&&(!PlayerCameraManager||FMath::Abs(PlayerCameraManager->GetFOVAngle()-FixedLens)>.1f||
                Ch->Stance!=Wanted||(Drawn.HandSide<0)!=LeftHand))
            {
                Check(false,FString::Printf(TEXT("actual camera %.2f did not match %s"),
                    PlayerCameraManager?PlayerCameraManager->GetFOVAngle():-1.f,*Detail));
                return;
            }
            if(Index%2==0)Photo(*Key);
            Require(Front&&LipAt.X>.22&&LipAt.X<.78&&LipAt.Y>.53&&LipAt.Y<.90&&
                RoundPos.X>.18&&RoundPos.X<.82&&RoundPos.Y>.49&&RoundPos.Y<.92&&
                BaseAt.X>.2&&BaseAt.X<.8&&BaseAt.Y<1.09&&Base.Z-Ch->FootPoint().Z>4.,Detail);
            SamplePatches|=1<<Index;
            return;
        }
#if WITH_EDITOR
        if(!Check(ThumbSamples==0xfff,TEXT("glove sampled on approach and seating of all six rounds")))return;
#endif
        if(!Check(SamplePatches==63&&W.Charge==6&&W.Activity==EFogActivity::None&&ProbeOrigin.Z>12,
            FString::Printf(TEXT("all packing angles %s %s photographed mask=%d charge=%d"),Title,GripName,SamplePatches,W.Charge)))return;
        Require(KitOrigin.Z<=1.,FString::Printf(TEXT("%s %s packing worst thumb error %.3f cm"),Title,GripName,KitOrigin.Z));
        if(!FixedLens&&++Subtest<6)Advance(601);else Advance(604);
        return;
    }
    if(Stage==604)
    {
        if(Elapsed<.34f)return;
        // No spare. Interrupt at the steepest angle with just one round
        // seated, and keep looking around as the shell goes back in.
        ViewDegrees=FixedLens?FixedLens:80;
        SetControlRotation(FRotator(-72,0,0));
        Seed({Supply(0,4,true)},{3});
        Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::PackRounds&&Job.bMounted&&Job.Goal==4,TEXT("begin partial pack without spare at maximum downward angle")))return;
        Advance();return;
    }
    if(Stage==605)
    {
        MeasurePress();
        if(Packing&&Job.Done<1&&Elapsed<4.f)return;
        if(!Check(Packing&&Job.Done==1&&KitOrigin.Z<=1.&&ProbeOrigin.Z>=3,
            TEXT("one completed stroke before interruption at maximum downward angle")))return;
        Tap(EKeys::F);
        SetControlRotation(FRotator(72,0,0));
        if(!Check(Job.Goal==1&&W.Charge==0&&W.Bullets()==3,TEXT("stop debits only the first completed stroke")))return;
        Advance();return;
    }
    if(Stage==606)
    {
        if((Packing||P.PressHold>0||P.PressHand>0)&&Elapsed<3.f)return;
        if(!Check(W.Activity==EFogActivity::None&&W.bMagazine&&W.Charge==1&&W.Bullets()==3&&
            P.PressHold==0&&P.PressHand==0&&P.BoltPhase<0&&!Ch->LooseUnit->IsVisible()&&!Ch->HandMagazine->IsVisible(),
            TEXT("looking up during stop returns the loaded shell and clears both hands")))return;
        Seed({Mag,Supply(0,1,true)},{0,3});
        Tap(EKeys::R);
        if(!Check(Job.bAuto&&!Job.bMounted&&Job.Goal==1,TEXT("single round with a spare at full upward pitch")))return;
        Advance();return;
    }
    if(Stage==607)
    {
        MeasurePress();
        if(Packing&&Elapsed<7.f)return;
        if(!Check(W.Activity==EFogActivity::None&&W.Charge==1&&W.bMagazine&&W.Bullets()==0&&
            KitOrigin.Z<=1.&&ProbeOrigin.Z>=3&&P.BoltPhase<0&&!Ch->LooseUnit->IsVisible()&&!Ch->HandMagazine->IsVisible(),
            TEXT("full pitch single round and interrupt verified")))return;
        if(FixedLens)
        {
            const auto Position=Subtest/2==2?ERidgeStance::Prone:Subtest/2==1?ERidgeStance::Low:ERidgeStance::Standing;
            if(!Check(Ch->Stance==Position&&((P.HandSide<0)==bool(Subtest%2))&&PlayerCameraManager&&
                FMath::Abs(PlayerCameraManager->GetFOVAngle()-FixedLens)<.1f&&
                FMath::Abs(float(Ch->AimHeading().Pitch)-72.f)<1.f&&Ch->PalmUnits.Num()==2&&
                !Ch->PalmUnits[0]->IsVisible()&&!Ch->PalmUnits[1]->IsVisible()&&!Ch->HandMagazine->IsVisible(),
                FString::Printf(TEXT("fixed packing lens %d verified stop and resume for pose %d"),FixedLens,Subtest)))return;
            if(++Subtest<6){Advance(601);return;}
        }
        EndBench();
        return;
    }
    if(Stage==0)
    {
        if(Elapsed<.76f)return;
        if(!Check(Run->R().bPractice&&Page==EFogPage::Field&&W.bEquipped&&W.Charge==30&&W.ActiveCapacity==30&&
            Webbing.Rank[Rig]==2,TEXT("isolated practice loadout with 8-cell chest rig")))return;
        // Keep this close-up stationary. A controlled, real hit is applied
        // below after the uninterrupted clip, including the in-hand case.
        for(auto& Rival:Run->R().Runners)if(Rival.Id)
        {
            if(auto* AI=Rival.Pilot.Get()){AI->StopRace();AI->SetActorTickEnabled(false);}
            Rival.NextPlan=1.e5f;
        }
        SetControlRotation(FRotator(0,0,0));MessageEnd=0;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeImpactView")))
        {
            ViewDegrees=80;
            bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.7;
            SetControlRotation(FRotator(-19,0,0));Advance(680);return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeBladeView")))
        {
            ViewDegrees=80;
            bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.7;
            Inject(EKeys::Zero,true);Inject(EKeys::Zero,false);
            Advance(660);return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgePackingView")))
        {Subtest=0;Advance(601);return;}
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeCycleView")))
        {
            Webbing.Pouches={RifleFull};Webbing.PocketCells={0};Webbing.PocketLayers.Reset();
            Run->ApplyCargo(W);SamplePatches=0;ViewDegrees=80;Subtest=0;
            if(!Check(CycleAudio(true),TEXT("start isolated right shoulder mixer")))return;
            bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds()-.7;
            Inject(EKeys::LeftMouseButton,true);Advance(620);return;
        }
        FFogPacking MixedHand;
        MixedHand.Goal=3;MixedHand.Mag=FFogTile(Mag,0);
        MixedHand.Packets={FFogTile(Supply(2,1,true),3),FFogTile(Supply(1,1,true),4),FFogTile(Supply(0,2,true),5)};
        FRidgePose Grip;
        MixedHand.HandPose(Grip,MixedHand.BeginBeat(0)+.1f,2,true);
        if(!Check(Grip.InPalm==3&&Grip.PalmFamily[0]==2&&Grip.PalmFamily[1]==1&&Grip.PalmFamily[2]==0,
            TEXT("mixed scoop assigns one distinct model to every visible round")))return;
        MixedHand.Done=1;MixedHand.Packets.RemoveAt(0);
        MixedHand.HandPose(Grip,MixedHand.BeginBeat(1)+.1f,2,true);
        if(!Check(Grip.InPalm==2&&Grip.PalmFamily[0]==1&&Grip.PalmFamily[1]==0,
            TEXT("last round of one packet gives way to first round of next")))return;
        // Last stroke in a full handful. The support hand should keep
        // its seat as the other hand opens and travels back to the grip.
        FFogPacking LastScoop;
        LastScoop.Goal=3;LastScoop.Done=2;LastScoop.Mag=FFogTile(Supply(0,11),0);
        LastScoop.Packets={FFogTile(Supply(0,1,true),3)};
        const float Finish=LastScoop.Duration()-LastScoop.End;
        FRidgePose BeforeLast,AtLast,Released;
        LastScoop.HandPose(BeforeLast,Finish-.0001f,2,true);
        LastScoop.Done=3;LastScoop.Mag.Kind=Full;LastScoop.Packets.Reset();
        LastScoop.HandPose(AtLast,Finish+.0001f,2,true);
        LastScoop.HandPose(Released,Finish+.18f,2,true);
        const float SeatGap=FMath::RadiansToDegrees(BeforeLast.PackingFacing().AngularDistance(AtLast.PackingFacing()));
        if(!Check(SeatGap<.1f&&BeforeLast.InPalm==1&&!AtLast.InPalm&&Released.ThumbDrive()<.35f&&
            Released.FeedPoint().Y-AtLast.FeedPoint().Y>1.5,
            FString::Printf(TEXT("end scoop retains support angle, unclamps thumb and clears well gap=%.3f thumb=%.3f travel=%.3f"),
                SeatGap,Released.ThumbDrive(),Released.FeedPoint().Y-AtLast.FeedPoint().Y)))return;
        Seed({Supply(0,10,true),Mag,Mag,Box},{3,0,1,4});
        auto& Hurt=W.Condition.Sim.S.Parts[Clinic::LeftArm];
        const auto BaseFracture=Hurt.Fracture;
        Hurt.Fracture=2;
        Run->Reload(W);
        if(!Check(!Run->FillMag(W,1,INDEX_NONE)&&W.Activity==EFogActivity::None&&
            W.Bullets()==22&&!W.Charge&&W.bMagazine&&Webbing.Pouches.Num()==4&&
            Webbing.Pouches[1]==Mag,TEXT("broken supporting arm blocks both quick and manual packing before a shell is touched")))return;
        Hurt.Fracture=BaseFracture;
        MessageEnd=0;
        Run->Pulse(0);
        if(!Check(W.Activity==EFogActivity::None&&!W.Charge,TEXT("an empty trigger cannot start a packing job")))return;
        Inject(EKeys::R,true);Inject(EKeys::R,false);Advance(101);return;
    }
    if(Stage==101)
    {
        if(Elapsed<.075f)return;
        Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::PackRounds&&Job.Goal==12&&Job.Done==0&&Job.Mag.Cell==0&&
            W.Bullets()==22&&!W.Charge,TEXT("R reserves only one real empty shell and no rounds up front")))return;
        Subtest=0;Advance(1);return;
    }
    if(Stage==1||Stage==3)
    {
        const int Expected=Stage==1?12:10;
        if(Packing)
        {
            MeasurePress();
            const int Count=Rounds(Job.Mag.Kind);
            const auto& Pass=W.MagPass;
            const int Hand=Pass.bDrawn&&!Pass.bSeated?Count:0;
            if(W.Bullets()+W.Charge+Hand!=(Stage==1?22:10)||(!Pass.bSeated&&W.Charge)||Count!=Job.Done||FMath::Abs(KitOrigin.X-W.WornMass())>.001||
                Job.Done<KitPeak||Job.Done>KitPeak+1||Elapsed>11.45f)
            {Check(false,TEXT("every single step conserves stock and increments just one physical shell"));return;}
            KitPeak=Job.Done;
            if(Pass.bDrawn&&!Pass.bSeated&&P.ReloadPhase>=.627f&&P.ReloadPhase<.752f)
            {
                const FName Wrist=P.HandSide>0?TEXT("Hand_L"):TEXT("Hand_R");
                const auto Off=Ch->GetMesh()->GetSocketLocation(Wrist);
                const auto* HeldItem=Ch->HandMagazine.Get();
                const double Gap=HeldItem?FVector::Dist(Off,HeldItem->GetComponentTransform().TransformPosition(P.SupportOffset())):999.;
                KitOrigin.Y=FMath::Max(KitOrigin.Y,Gap);
                if(!HeldItem||!HeldItem->IsVisible()||Gap>1.0)
                {
                    Check(false,FString::Printf(TEXT("support hand lost the shell in flight phase=%.3f hold=%.3f gap=%.3f"),P.ReloadPhase,P.PressHold,Gap));
                    return;
                }
            }
            if(Stage==1&&Subtest==0&&P.ReloadPhase>=.36f)
            {
                if(!Check(W.bMagazine&&!Pass.bStored&&P.Sling==0.f&&Ch->MagazineProp->IsVisible()&&
                    FVector::Dist(Ch->MagazineProp->GetComponentLocation(),Ch->LinkProp->GetComponentTransform().TransformPosition(P.MagazineHome()))>10.,
                    TEXT("old shell leaves the prop while it is still held in the main hand")))return;
                Photo(TEXT("ammo-00-remove"));Subtest=1;
            }
            if(Stage==1&&Subtest==1&&P.ReloadPhase>=.519f)
            {
                if(!Check(Pass.bInPouch&&!Pass.bDrawn&&P.Sling<.1f&&Webbing.PocketCells.Last()==2&&
                    !W.bMagazine&&Webbing.Pouches.Last()==Mag&&P.FreeFingers()>.9f,
                    TEXT("actual old empty is stowed in spare pocket before drawing a different empty")))return;
                Photo(TEXT("ammo-00-stow"));Subtest=2;
            }
            if(Stage==1&&Subtest==2&&P.Sling>.92f)
            {
                if(!Check(!Pass.bDrawn&&!W.bMagazine&&Webbing.PocketCells.Last()==2&&Job.Done==0&&W.Bullets()==22,
                    TEXT("sling only after returning the old shell and before the first round")))return;
                Photo(TEXT("ammo-00-sling"));Subtest=3;
            }
            if(Stage==1&&Subtest==3&&W.MagPass.bDrawn)
            {
                if(!Check(P.Sling>.99f&&Job.Done==0&&Webbing.PocketCells[1]==2,TEXT("reserve is not lifted until after the sling is secure")))return;
                Subtest=4;
            }
            if(Stage==1&&P.PressHold>.99f&&Job.Done<=1&&P.PressBeat>.43f&&Subtest==4+Job.Done)
            {
                const bool First=Job.Done==0;
                if(!Check(P.InPalm==3-Job.Done&&Ch->PalmUnits.Num()==2&&Ch->PalmUnits[0]->IsVisible()&&
                    Ch->LooseUnit&&GetNameSafe(Ch->LooseUnit->GetStaticMesh())==TEXT("SM_HandSupply")&&
                Ch->PalmUnits[0]->GetStaticMesh()==Ch->LooseUnit->GetStaticMesh()&&
                Ch->PalmUnits[1]->IsVisible()==First,TEXT("visible reserve leaves the palm exactly once per deposit")))return;
                Photo(First?TEXT("ammo-01-palm"):TEXT("ammo-01-feed"));++Subtest;
            }
            if(Stage==1&&!bObserved&&Job.Done==2&&P.PressBeat>.40f&&P.PressBeat<.65f)
            {
                const auto Start=W.ActivityLeft;
                Tap(EKeys::R);Run->Pulse(0);
                if(!Check(Start==W.ActivityLeft&&P.Sling>.99f&&P.PressHold>.99f&&Ch->HandMagazine&&
                    Ch->HandMagazine->IsVisible()&&Ch->LooseUnit&&Ch->LooseUnit->IsVisible()&&
                    Ch->LinkProp->IsVisible()&&!Ch->MagazineProp->IsVisible()&&Subtest==6&&
                    Ch->GetMesh()->GetMorphTarget(TEXT("Gather_R"))>.56f&&
                    Ch->GetMesh()->GetMorphTarget(TEXT("Cradle_L"))>.99f&&Ch->GetMesh()->GetMorphTarget(TEXT("Grip_R"))<.01f,
                    TEXT("R repeat and fire do not interrupt the sling, carried shell or visible single round")))return;
                if(!Check(Ch->GetMesh()->GetMorphTarget(TEXT("Wield_R"))<.01f&&
                    Ch->GetMesh()->GetMorphTarget(TEXT("IndexOut_R"))<.01f&&Ch->GetMesh()->GetMorphTarget(TEXT("Clasp_R"))<.01f,
                    TEXT("the ammunition hand has no leftover rifle or blade corrections")))return;
                if(!Check(FVector::Distance(Ch->LinkProp->GetComponentLocation(),Ch->HandMagazine->GetComponentLocation())>32&&
                    Ch->HandMagazine->GetComponentTransform().TransformPosition(P.SupportOffset()).Equals(
                    Ch->GetMesh()->GetSocketLocation(TEXT("Hand_L")),1.f),TEXT("receiver remains with the supporting glove away from the slung item")))return;
                Photo(TEXT("ammo-01-take"));bObserved=true;
            }
            if(Stage==1&&Job.Done==3&&P.ReturnPocket>.92f&&Subtest==6){Photo(TEXT("ammo-01-return"));Subtest=7;}
            if(Stage==1&&Job.Done==4&&P.PressBeat>.8f&&KitMin>50.f)
            {Photo(TEXT("ammo-02-press"));KitMin=1;}
            if(Stage==3&&Job.Done==3&&P.PressBeat>.55f&&!bObserved)
            {Photo(TEXT("ammo-03-left"));bObserved=true;}
            const bool Pull=P.BoltPhase>.57f&&P.BoltPhase<.71f;
            if(Pull&&Subtest!=810+Stage)
            {
                if(!CheckWrist())return;
                const int Before=Run->R().Sent;
                Run->Pulse(0);
                const auto Wrist=Ch->GetMesh()->GetSocketLocation(P.HandSide>0.f?TEXT("Hand_L"):TEXT("Hand_R"));
                const auto Local=Ch->LinkProp->GetComponentTransform().InverseTransformPosition(Wrist);
                const auto Gap=FVector::Dist(Local,P.BoltPalm());
                const double At=Ch->SlideProp?Ch->SlideProp->GetRelativeLocation().X:999.;
                if(!Check(Run->R().Sent==Before&&Job.Done==Expected&&P.PressHold<.01f&&
                    Ch->SlideProp&&Ch->SlideProp->IsVisible()&&At<1.69&&Gap<2.3,
                    FString::Printf(TEXT("side %.0f support glove follows slide, trigger blocked at %.2f gap %.3f X %.2f local %s"),
                    P.HandSide,P.BoltPhase,Gap,At,*Local.ToCompactString())))return;
                Photo(Stage==1?TEXT("bolt-right"):TEXT("bolt-left"));Subtest=810+Stage;
            }
            return;
        }
        if(!Check(Subtest==810+Stage&&P.BoltPhase<0.f,TEXT("empty auto-pack ends after a manual cycle")))return;
        if(!Check(bObserved&&KitPeak==Expected&&W.Charge==Expected&&W.Bullets()==(Stage==1?10:0)&&
            W.Activity==EFogActivity::None&&Webbing.PocketCells[0]==(Stage==1?2:0)&&Webbing.PocketCells[1]==1&&
            Webbing.Pouches[0]==Mag&&Webbing.Pouches[1]==Mag&&Webbing.Pouches.Num()==(Stage==1?3:2)&&
            (Stage==3||Webbing.PocketCells.Last()==4),TEXT("exact new shell seated, old shell goes into its cell and packets vanish only when empty")))return;
        if(!Check(KitOrigin.Y<1.,FString::Printf(TEXT("no gap on pickup, travel or return, worst wrist error %.3f cm"),KitOrigin.Y)))return;
        Require(KitOrigin.Z<=1.&&ProbeOrigin.Z>12,FString::Printf(TEXT("standing hand %d worst thumb distance %.3f cm over %.0f samples"),
            int(P.HandSide),KitOrigin.Z,ProbeOrigin.Z));
        if(Stage==1){Tap(EKeys::H);Advance();return;}
        Advance(4);return;
    }
    if(Stage==2)
    {
        if(Elapsed<.48f)return;
        if(Ch->Ejections==1&&GFrameCounter-Ch->FlameFrame<=5)
        {
            static const TCHAR* First[]={TEXT("case-ready"),TEXT("case-end"),TEXT("case-free"),
                TEXT("case-turn"),TEXT("case-flight"),TEXT("case-out")};
            const int Age=int(GFrameCounter-Ch->FlameFrame);
            Photo(First[Age]);
            const auto PortAt=Ch->LinkProp->GetComponentTransform().TransformPosition(FRidgePose::CasePort());
            const auto HullAt=Ch->SpentCases[Ch->LastEjected]->GetComponentLocation();
            UE_LOG(LogTemp,Display,TEXT("RIDGE_FLIGHT %d slide=%.2f age=%.3f port=%s hull=%s"),Age,
                Ch->SlideProp->GetRelativeLocation().X,Ch->Flights[Ch->LastEjected].Age,
                *Ch->LastHeading.UnrotateVector(PortAt-Ch->LastCam).ToCompactString(),
                *Ch->LastHeading.UnrotateVector(HullAt-Ch->LastCam).ToCompactString());
        }
        if(Ch->Ejections==1&&Ch->Flights[Ch->LastEjected].Age>.04f)
        {
            const auto* Shell=Ch->SpentCases[Ch->LastEjected].Get();
            if(!Check(Shell->IsVisible()&&Ch->LinkProp->GetComponentTransform().InverseTransformPosition(
                Shell->GetComponentLocation()).Y>FRidgePose::CasePort().Y,TEXT("case clears the open window toward the right of the prop")))return;
        }
        if(W.Charge)
        {
            const int Before=W.Charge;
            const uint32 Count=Ch->Ejections;
            Run->Pulse(0);
            if(W.Charge<Before)
            {
                const int I=Ch->LastEjected;
                if(!Check(Count+1==Ch->Ejections&&Ch->SpentCases.IsValidIndex(I)&&
                    !Ch->SpentCases[I]->IsVisible()&&Ch->SpentCases[I]->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&
                    Ch->SpentCases[I]->GetComponentLocation().Equals(
                        Ch->LinkProp->GetComponentTransform().TransformPosition(FRidgePose::CasePort()),.01),
                    TEXT("one case starts at the window for each live round, including the last")))return;
            }
            return;
        }
        const uint32 Count=Ch->Ejections;Run->Pulse(0);
        if(!Check(Count==12&&Count==Ch->Ejections,TEXT("empty trigger cannot create another case")))return;
        if(!Check(P.HandSide<0&&Run->R().Sent==12&&W.Bullets()==10,TEXT("actual use of all twelve leaves ten loose rounds")))return;
        KitPeak=0;KitOrigin.Z=ProbeOrigin.Z=0;KitOrigin.X=W.WornMass();Tap(EKeys::R);
        if(!Check(Job.Goal==10,TEXT("next R uses only remaining ten rounds")))return;
        Advance();return;
    }
    if(Stage==4)
    {
        if(Elapsed<.38f)return;
        Seed({WideMag,Supply(2,6,true),Supply(1,9,true)},{1,4,3});
        Tap(EKeys::R);Advance();return;
    }
    if(Stage==5)
    {
        if(Packing&&Job.Done<3&&Elapsed<4.8f)return;
        if(!Check(Packing&&Job.Goal==15&&Job.Done==3&&Job.Mag.Kind==Supply(2,3,false,WideSize)&&!W.bMagazine&&
            !Job.Mag.State.Layers&&Job.Packets.Num()==2&&Job.Packets[0].Kind==Supply(2,3,true)&&Job.Packets[1].Kind==Supply(1,9,true),
            TEXT("legacy shell can accept both families in order without spending the second packet early")))return;
        Tap(EKeys::F);
        if(!Check(Message.Contains(TEXT("3 / 20 发"))&&Message.Contains(TEXT("已压入 3 发")),
            TEXT("stop notice reports the actual shell instead of a forecast")))return;
        if(!Check(W.Activity==EFogActivity::None&&Webbing.Pouches[0]==Supply(2,3,false,WideSize)&&Webbing.Pouches[1]==Supply(2,3,true)&&W.Bullets()==15,
            TEXT("interruption retains three loaded and three loose, without repeating the last step")))return;
        Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::Charge&&W.Charge==0&&!Run->FieldFeed.Stopped(Run->R().Elapsed),TEXT("partially loaded spare takes priority on R and clears the previous stop")))return;
        Advance();return;
    }
    if(Stage==6)
    {
        if(!bObserved&&P.ReloadPhase>.54f)
        {
            if(!Check(!W.bMagazine&&Webbing.Pouches.Last()==Mag&&Webbing.PocketCells.Last()==0&&
                Ch->HandMagazine&&Ch->HandMagazine->IsVisible()&&Ch->MagazineProp->IsVisible()&&
                Ch->HandMagazine->GetStaticMesh()!=Ch->MagazineProp->GetStaticMesh()&&
                FVector::Dist(Ch->HandMagazine->GetComponentLocation(),Ch->MagazineProp->GetComponentLocation())>5.,
                TEXT("empty hand travels between two distinct simultaneous shell models")))return;
            bObserved=true;
        }
        if(W.Activity==EFogActivity::Charge&&Elapsed<2.25f)
        {
            if(P.BoltPhase>.37f&&P.BoltPhase<.52f&&Subtest!=844)
            {
                if(!Check(W.MagPass.bFromEmpty&&P.BoltReach()>.98f&&W.Charge==0,TEXT("empty spare inserted before manual pull")))return;
                Subtest=844;Photo(TEXT("bolt-spare"));
            }
            return;
        }
        if(!Check(Subtest==844&&W.Activity==EFogActivity::None,TEXT("normal empty exchange completes with a pull")))return;
        if(!Check(W.Charge==3&&W.LoadedType==2&&W.ActiveCapacity==WideSize&&Webbing.Pouches[0]==Mag&&W.Bullets()==12,
            TEXT("ordinary exchange retained shell size, type and count")))return;
        Seed({Supply(1,2,true)},{3});
        W.bMagazine=false;Run->ApplyCargo(W);Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::None&&W.Bullets()==2,TEXT("loose rounds cannot create a missing magazine")))return;
        W.bMagazine=true;W.bLoanMagazine=true;Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::None&&W.Bullets()==2,TEXT("loan shell cannot swallow player property")))return;
        W.bLoanMagazine=false;W.Spares.Add(Box);Run->ApplyCargo(W);Tap(EKeys::R);
        if(!Check(Job.bMounted&&Job.Goal==2&&FMath::IsNearlyEqual(W.ActivityTime,Job.Duration()+.54f),TEXT("reuse an owned empty mounted shell with no spares")))return;
        Advance();return;
    }
    if(Stage==7)
    {
        if(Subtest!=76&&Packing&&P.PressBeat>.40f&&P.PressBeat<.68f&&Job.Done==0&&P.PressHold>.94f)
        {
            if(!Check(Ch->LooseUnit&&Ch->LooseUnit->IsVisible()&&Ch->PalmUnits[0]->IsVisible()&&
                GetNameSafe(Ch->LooseUnit->GetStaticMesh())==TEXT("SM_RoundFrost")&&
                Ch->LooseUnit->GetStaticMesh()==Ch->PalmUnits[0]->GetStaticMesh(),
                TEXT("first-person frost model on thumb and spare in palm")))return;
            Subtest=76;Photo(TEXT("ammo-hand-frost"));
        }
        if(Packing&&Elapsed<Job.Duration()+.54f+.09f)return;
        if(!Check(Subtest==76&&W.Activity==EFogActivity::None&&W.Charge==2&&W.LoadedType==1&&W.Bullets()==0&&
            W.Spares==TArray<int32>{Box}&&Ch->MagazineProp->IsVisible()&&!Ch->HandMagazine->IsVisible(),
            TEXT("R leaves backpack packet untouched and returns the magazine to its original mount")))return;
        W.Charge=0;Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::None&&W.Spares==TArray<int32>{Box},TEXT("backpack is not a quick supply source")))return;
        Seed({Supply(0,4,true)},{3});
        Tap(EKeys::R);Advance(710);return;
    }
    if(Stage==710)
    {
        if(Packing&&Job.Done<1&&Elapsed<3.f)return;
        if(!Check(Packing&&Job.bMounted&&Job.Done==1&&Job.Goal==4,TEXT("one round in the sole owned shell")))return;
        Tap(EKeys::F);Tap(EKeys::F);Run->Pulse(0);
        if(!Check(W.Activity==EFogActivity::PackRounds&&W.Charge==0&&W.Bullets()==3&&Job.Goal==1,
            TEXT("stop immediately ends pressing; a second stop cannot skip the return")))return;
        Advance();return;
    }
    if(Stage==711)
    {
        if(Packing&&Elapsed<2.17f)return;
        if(!Check(W.Activity==EFogActivity::None&&W.Charge==1&&W.Bullets()==3&&
            W.bMagazine&&P.BoltPhase<0.f,TEXT("completed partial return has exactly one usable round")))return;
        Seed({Mag,Mag,Supply(2,4,true)},{0,1,3});
        W.Spares={Supply(1,3,true),Supply(1,3,true),Box,WideMag};
        W.Layout.Reset();
        Run->ApplyCargo(W);
        Tap(EKeys::Tab);Advance(8);return;
    }
    if(Elapsed<.17f)return;
    if(Stage==12)
    {
        if(!Check(Page==EFogPage::Field&&W.Activity==EFogActivity::None&&Webbing.Pouches[2]==Supply(2,2,true)&&
            W.Spares.Contains(Supply(2,2,false,WideSize))&&P.PressHold==0.f&&P.PressHand==0.f,TEXT("close keeps partial counts and releases the hands")))return;
        Seed({Supply(1,2,true),Mag,Mag,Mag,Supply(1,3,true)},{3,1,0,2,4});
        Tap(EKeys::R);Advance();return;
    }
    if(Stage==13)
    {
        if(Packing&&Job.Done<2&&Elapsed<5.f)return;
        if(!Check(Packing&&Job.Done==2&&W.MagPass.SpareCell<0&&W.Bullets()==3&&W.MagPass.bDrawn&&
            FMath::Abs(W.WornMass()-KitOrigin.X)<.002,TEXT("full rig displaced no other item when the first packet ran out")))return;
        const float Before=W.Link;
        Run->Tag(0,1,EFogZone::Limb);
        if(!Check(W.Activity==EFogActivity::None&&W.Link<Before&&Webbing.Pouches.Num()==4&&W.bMagazine&&W.Charge==0&&
            Webbing.Pouches[0]==Supply(1,2)&&Webbing.PocketCells[0]==1&&W.Bullets()==5&&
            FMath::Abs(W.WornMass()-KitOrigin.X)<.002,TEXT("a real hit returns the held partial to the exact cell even after a packet disappeared")))return;
        // Movement was held above just for the player's close-up. Keep the
        // real field pilot update running and give the rival a physical rig.
        if(!Check(Run->R().Runners.IsValidIndex(1),TEXT("one opposing runner available")))return;
        auto& Rival=Run->R().Runners[1];
        if(!Check(Rival.IsActive()&&Rival.Pilot.IsValid()&&Rival.Body.IsValid()&&
            Rival.bEquipped&&Rival.Activity==EFogActivity::None,TEXT("rival on foot with a rifle")))return;
        Rival.Target=INDEX_NONE;
        Rival.NextPlan=1.e5f;Rival.LastHit=-10;Rival.NextSupply=INDEX_NONE;
        Rival.bMagazine=true;Rival.bLoanMagazine=false;Rival.Charge=0;Rival.LoadedType=0;
        Rival.ActiveCapacity=12;Rival.Worn.Rank[Rig]=2;
        Rival.Worn.Pouches={Mag,Supply(0,5,true)};Rival.Worn.PocketCells={0,3};
        Run->ApplyCargo(Rival);KitOrigin.X=Rival.WornMass();
        Advance(14);return;
    }
    if(Stage>=14&&Stage<=20)
    {
        auto& Rival=Run->R().Runners[1];
        if(Stage==14)
        {
            if(Rival.Activity!=EFogActivity::PackRounds&&Elapsed<1.f)return;
            if(!Check(Rival.Activity==EFogActivity::PackRounds&&Rival.Pressing.bAuto&&Rival.Pressing.Goal==5&&
                !Rival.Pressing.bMounted&&Rival.Charge==0&&Rival.Bullets()==5,
                FString::Printf(TEXT("pilot starts the same per-round reload from a spare and five loose action=%d charge=%d reserve=%d"),
                int(Rival.Activity),Rival.Charge,Rival.Bullets())))return;
            Advance();return;
        }
        if(Stage==15)
        {
            if(Rival.Activity==EFogActivity::PackRounds&&Elapsed<10.f)return;
            if(!Check(Rival.bMagazine&&Rival.Charge==5&&Rival.Bullets()==0&&Rival.Worn.Pouches==TArray<int32>{Mag}&&
                FMath::Abs(Rival.WornMass()-KitOrigin.X)<.002,TEXT("opponent seats five rounds and retains only one empty spare")))return;
            Rival.Charge=1;Rival.Pilot->SkillRank=2;
            Rival.Worn.Pouches={Mag,Supply(0,3,true)};Rival.Worn.PocketCells={0,3};
            Run->ApplyCargo(Rival);
            Rival.NextPlan=0;Subtest=Rival.Decision;
            Advance();return;
        }
        if(Stage==16)
        {
            if(Rival.Decision<=Subtest&&Elapsed<1.5f)return;
            if(!Check(Rival.Decision>Subtest&&Rival.Charge==1&&Rival.Bullets()==3&&Rival.Activity==EFogActivity::None,
                TEXT("loose-only reserve does not stall next route with a live round chambered")))return;
            Rival.Pilot->StopRace();Rival.NextPlan=1.e5f;Rival.Target=INDEX_NONE;
            Rival.Charge=0;Rival.Worn.Pouches={Mag,Supply(1,4),Supply(0,3,true)};Rival.Worn.PocketCells={0,1,3};
            Run->ApplyCargo(Rival);
            Advance();return;
        }
        if(Stage==17)
        {
            if((Rival.Activity!=EFogActivity::None||Rival.Charge!=4)&&Elapsed<4.f)return;
            if(!Check(Rival.Charge==4&&Rival.LoadedType==1&&Rival.Bullets()==3&&Rival.Activity==EFogActivity::None&&
                Rival.Worn.Pouches.Contains(Supply(0,3,true)),TEXT("opponent prefers a ready partial to loose rounds")))return;
            auto* Peer=Rival.Body.Get();
            auto* Pilot=Rival.Pilot.Get();
            ProbeOrigin=Peer->FootPoint();
            Rival.NextSignal=1.e5f;
            Pilot->SetRoute({ProbeOrigin+Peer->GetActorForwardVector()*950.},false,35071);
            Pilot->SetActorTickEnabled(true);
            Rival.bMagazine=false;Rival.Charge=0;
            Rival.Worn.Pouches={Supply(0,3,true)};Rival.Worn.PocketCells={3};
            Run->ApplyCargo(Rival);
            Advance();return;
        }
        if(Stage==18)
        {
            const float Speed=Rival.Body->GetVelocity().Size2D();
            if(Speed<315.f&&Elapsed<2.6f)return;
            if(!Check(Speed>280.f&&Rival.Activity==EFogActivity::None&&!Rival.bMagazine&&Rival.Bullets()==3,
                FString::Printf(TEXT("moving opponent with no shell neither stops nor invents one at %.0f"),Speed)))return;
            Rival.Worn.Pouches.Add(Mag);Rival.Worn.PocketCells.Add(0);
            Run->ApplyCargo(Rival);KitMin=Speed;
            Advance();return;
        }
        if(Stage==19)
        {
            if(Rival.Activity!=EFogActivity::PackRounds&&Elapsed<2.5f)return;
            const float Speed=Rival.Body->GetVelocity().Size2D();
            if(!Check(Rival.Activity==EFogActivity::PackRounds&&Rival.Pressing.Done==0&&Rival.Pressing.Goal==3&&
                Speed<=280.f&&KitMin>Speed&&Rival.Pilot->IsRacing(),
                FString::Printf(TEXT("pilot brakes %.0f to %.0f before handling the packet without losing its route"),KitMin,Speed)))return;
            Advance();return;
        }
        if(Rival.Activity==EFogActivity::PackRounds&&Elapsed<9.f)return;
        if(!Check(Rival.Charge==3&&Rival.bMagazine&&Rival.Bullets()==0&&Rival.Worn.Pouches.IsEmpty()&&Rival.Pilot->IsRacing(),
            TEXT("all three seated through shared pacing, route still available")))return;
        // Follow the normal interaction stop into a real map cache. This
        // location has both a flash and a single packet of alternate rounds.
        auto* Case=Run->R().Cache(4);
        if(!Check(Case&&!Case->bSearched&&Case->StockCount(Supply(2,12,true))==1&&
            Case->StockCount(Whitecap)==1,TEXT("field case holds one sealed packet and a flash")))return;
        Rival.Pilot->StopRace();Rival.Target=4;Rival.Visited.Remove(4);
        auto* Peer=Rival.Body.Get();
        // The west face can be flush against a wall. Use the same walkable
        // approach as the pilot's planner, keeping the actual interaction stop.
        const auto Access=Run->Path.To(Ch->FootPoint(),Run->Spot(4),true,false);
        if(!Check(!Access.IsEmpty()&&FVector::Dist2D(Access.Last(),Run->Spot(4))<=145.,
                  TEXT("pilot can reach the current packet fixture")))return;
        const auto Stop=Access.Last();
        auto* Move=Peer->GetCharacterMovement();
        Move->StopMovementImmediately();
        Peer->SetActorLocationAndRotation(Stop+FVector(0,0,95),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        Rival.Pilot->SetControlRotation(FRotator::ZeroRotator);
        Move->SetMovementMode(MOVE_Walking);Move->bForceNextFloorCheck=true;
        Rival.Pilot->SetRoute({Stop},false,35073);
        Rival.Pilot->SetInteractionStops({0});
        KitOrigin.X=Rival.WornMass();
        Advance();return;
    }
    if(Stage>=21&&Stage<=24)
    {
        auto& Rival=Run->R().Runners[1];
        const auto* Bin=Run->R().Cache(4);
        const int Packet=Supply(2,12,true);
        if(Stage==21)
        {
            if(Rival.Activity!=EFogActivity::Search&&Elapsed<3.f)return;
            if(!Check(Rival.Activity==EFogActivity::Search&&Run->Near(Rival)==4&&Bin->ClaimedBy==1&&
                !Bin->bSearched&&Bin->StockCount(Packet)==1&&Rival.Worn.Pouches.IsEmpty(),
                FString::Printf(TEXT("opponent waits through a real interaction stop before seeing the ammunition, near=%d target=%d at=%s feet=%s activity=%d searched=%d owner=%d"),
                    Run->Near(Rival),Rival.Target,*Run->Spot(4).ToCompactString(),*Rival.Body->FootPoint().ToCompactString(),int(Rival.Activity),Bin->bSearched,Bin->ClaimedBy)))return;
            Advance();return;
        }
        if(Stage==22)
        {
            if((!Bin->bSearched||!Rival.Visited.Contains(4))&&Elapsed<8.f)return;
            if(!Check(Bin->bSearched&&Bin->ClaimedBy<0&&Rival.Visited.Contains(4)&&Bin->StockCount(Packet)==0&&
                Bin->StockCount(Whitecap)==1&&Rival.Worn.Pouches==TArray<int32>{Packet}&&
                Rival.Bullets()==12&&Rival.Charge==3&&!Rival.BagPieces(Packet)&&Rival.Worn.PocketCells==TArray<int32>{3}&&
                FMath::Abs(Rival.WornMass()-KitOrigin.X-Mass(Packet))<.002,
                FString::Printf(TEXT("low reserve takes the real loose packet once before utility searched=%d remaining=%d reserve=%d target=%d near=%d visited=%d pack=%d charged=%d qty=%d"),
                    Bin->bSearched,Bin->StockCount(Packet),Rival.Bullets(),Rival.Target,Run->Near(Rival),Rival.Visited.Contains(4),
                    Rival.bHasPack,Rival.Charge,Bin->Contents.Num())))return;
            Rival.Pilot->StopRace();Rival.NextSignal=0;
            Run->Use(1);
            if(!Check(Bin->StockCount(Whitecap)==1&&Rival.Worn.Pouches==TArray<int32>{Packet},
                TEXT("same visit cannot collect an extra throw on a second interaction")))return;
            Advance();return;
        }
        if(Stage==23)
        {
            if(Rival.Charge&&Elapsed<4.f){Run->Pulse(1);return;}
            if(!Check(!Rival.Charge&&Rival.Bullets()==12&&Rival.bMagazine,
                TEXT("after firing the last three only the searched rounds remain")))return;
            KitOrigin.X=Rival.WornMass();
            Advance();return;
        }
        if(Rival.Activity==EFogActivity::PackRounds&&Elapsed<12.f)return;
        if(!Check(Rival.Activity==EFogActivity::None&&Rival.Charge==12&&Rival.LoadedType==2&&Rival.bMagazine&&
            Rival.Worn.Pouches.IsEmpty()&&!Rival.Bullets()&&Bin->StockCount(Packet)==0&&
            FMath::Abs(Rival.WornMass()-KitOrigin.X)<.002,
            TEXT("searched packet fills the same empty magazine with its own family and conserved weight")))return;
        // The second public case has full mags, but two isolated 1x1
        // pouches must not be combined into one 1x2 magazine slot.
        const auto* Rack=Run->R().Cache(3);
        if(!Check(Rack&&!Rack->bSearched&&Rack->StockCount(RifleFull)==2,
            TEXT("separate store still has its two real magazines")))return;
        Rival.Charge=0;Rival.LoadedType=0;
        Rival.Worn.Pouches={Mag,Mag,Mag};Rival.Worn.PocketCells={0,1,2};
        Rival.Target=3;Rival.Visited.Remove(3);Rival.NextPlan=1.e5f;Rival.NextSignal=1.e5f;
        Rival.Pilot->StopRace();Rival.Pilot->SetActorTickEnabled(false);
        auto* Peer=Rival.Body.Get();
        Peer->GetCharacterMovement()->StopMovementImmediately();
        Peer->SetActorLocationAndRotation(Run->Spot(3)+FVector(-128,0,95),FRotator::ZeroRotator,
            false,nullptr,ETeleportType::TeleportPhysics);
        Peer->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Peer->GetCharacterMovement()->bForceNextFloorCheck=true;
        Run->ApplyCargo(Rival);
        Advance();return;
    }
    if(Stage>=25&&Stage<=27)
    {
        auto& Rival=Run->R().Runners[1];
        auto* Rack=Run->R().Cache(3);
        if(Stage==25)
        {
            if(Elapsed<.5f)return;
            if(!Check(Run->Near(Rival)==3&&Rival.Worn.Used()==6&&Rival.bHasPack,
                TEXT("rival reaches the magazine case with only short pockets left")))return;
            Run->Use(1);Advance();return;
        }
        if(Stage==26)
        {
            if(!Rack->bSearched&&Elapsed<8.f)return;
            if(!Check(Rack->bSearched&&Rival.Visited.Contains(3)&&Rack->StockCount(RifleFull)==2&&
                Rival.Worn.Pouches==TArray<int32>{Mag,Mag,Mag}&&Rival.Bullets()==0,
                TEXT("a failed fit takes nothing from the opened store")))return;
            // Revisit with one long pocket free. Neither a foreign claim
            // nor a first failed placement may delete a magazine.
            Rival.Visited.Remove(3);Rival.Worn.RemovePocket(1);Run->ApplyCargo(Rival);
            Rack->ClaimedBy=0;Run->Use(1);
            if(!Check(Rack->StockCount(RifleFull)==2&&!Rival.Bullets(),
                TEXT("rival cannot take a magazine through a different search claim")))return;
            Rack->ClaimedBy=-1;
            KitOrigin.X=Rival.WornMass();Run->Use(1);
            if(!Check(Rack->StockCount(RifleFull)==1&&Rival.Bullets()==30&&Rival.Worn.Pouches.Last()==RifleFull&&
                Rival.Worn.PocketCells.Last()==1&&FMath::Abs(Rival.WornMass()-KitOrigin.X-Mass(RifleFull))<.002,
                TEXT("the one long space holds one physical mag and the other stays in the case")))return;
            Advance();return;
        }
        if((Rival.Activity!=EFogActivity::None||!Rival.Charge)&&Elapsed<5.f)return;
        if(!Check(Rival.Activity==EFogActivity::None&&Rival.Charge==30&&Rival.ActiveCapacity==30&&Rival.Bullets()==0&&
            Rack->StockCount(RifleFull)==1&&Rival.Worn.Pouches==TArray<int32>{Mag,Mag,Mag}&&
            FMath::Abs(Rival.WornMass()-KitOrigin.X-Mass(RifleFull))<.002,
            TEXT("ready mag taken from the public store seats and returns an empty to that long space")))return;
        Subtest=0;Advance();return;
    }
    if(Stage>=28&&Stage<=31)
    {
        const bool Prone=Subtest>=2;
        const int TestSide=Subtest%2?1:-1;
        const auto Stance=Prone?ERidgeStance::Prone:ERidgeStance::Low;
        const float Pitch=Prone?0.f:25.f;
        const auto Key=FString::Printf(TEXT("ammo-%s-%s"),Prone?TEXT("prone"):TEXT("low"),TestSide<0?TEXT("L"):TEXT("R"));
        if(Stage==28)
        {
            if(!Check(Ch->SetPosture(Stance,false),TEXT("change actual posture before checking reach")))return;
            if(TestSide*P.HandSide<0)Tap(EKeys::H);
            SetControlRotation(FRotator(Pitch,0,0));
            Advance();return;
        }
        if(Stage==29)
        {
            if(Elapsed<1.1f)return;
            if(!Check(Ch->Stance==Stance&&TestSide*P.HandSide>0&&P.SwitchHands<.01f&&FMath::Abs(P.WorkPitch-Pitch)<1.,
                FString::Printf(TEXT("%s settled before repack, pitch %.1f"),*Key,P.WorkPitch)))return;
            Seed({Mag,Supply(0,6,true)},{0,3});
            Tap(EKeys::R);
            if(!Check(Job.bAuto&&Job.Goal==6,TEXT("same R input starts six rounds in this stance")))return;
            bObserved=false;Advance();return;
        }
        if(Stage==30)
        {
            if(Packing&&Elapsed<11.f)
            {
                MeasurePress();
                if(!bObserved&&Job.Done==3&&P.PressBeat>=.82f&&P.PressHand>.99f)
                {Photo(*(Key+TEXT("-press")));bObserved=true;}
                return;
            }
            if(!Check(bObserved&&ProbeOrigin.Z>=12&&W.Charge==6&&W.Activity==EFogActivity::None,
                TEXT("captured fourth press and sampled settled working hand")))return;
            Require(KitOrigin.Z<=1.,FString::Printf(TEXT("%s worst thumb distance %.3f cm over %.0f samples"),
                *Key,KitOrigin.Z,ProbeOrigin.Z));
            Seed({Full},{0});W.Charge=6;
            Tap(EKeys::R);
            if(!Check(W.Activity==EFogActivity::Charge&&!W.MagPass.bFromEmpty&&W.MagPass.RackTime()==0.f,
                TEXT("directly change a partial for a full spare without racking")))return;
            Advance();return;
        }
        if(W.Activity==EFogActivity::Charge&&Elapsed<4.f)
        {
            if(W.Chambering()||P.BoltPhase>=0.f||P.BoltTravel()>0.f)
            {Check(false,TEXT("no extra charging stroke during tactical exchange"));return;}
            if(Drawn.ReloadPhase>=.245f&&Drawn.ReloadPhase<.30f)
            {
                if(!KitPeak)Photo(*(Key+TEXT("-pull")));
                KitPeak=1;
                const auto HandlingWrist=Ch->GetMesh()->GetSocketLocation(TestSide>0?TEXT("Hand_L"):TEXT("Hand_R"));
                const auto Target=Ch->LinkProp->GetComponentTransform().TransformPosition(
                    Drawn.MagazineMotion().TransformPosition(Drawn.MagazinePalm()));
                KitOrigin.Z=FMath::Max(KitOrigin.Z,FVector::Dist(HandlingWrist,Target));
                ++ProbeOrigin.Z;
            }
            if(P.ReloadPhase>=.835f&&KitPeak==1)
            {Photo(*(Key+TEXT("-seat")));KitPeak=2;}
            return;
        }
        if(!Check(KitPeak==2&&ProbeOrigin.Z>0&&W.Activity==EFogActivity::None&&W.Charge==12&&W.Bullets()==6,
            TEXT("both endpoints visible and the old six return to the rig")))return;
        Require(KitOrigin.Z<=1.,FString::Printf(TEXT("%s wrist distance on removal %.3f cm over %.0f samples"),
            *Key,KitOrigin.Z,ProbeOrigin.Z));
        if(++Subtest<4)Advance(28);else Advance(201);
        return;
    }
    using namespace FogProbe;
    auto* H=Cast<ARidgeHUD>(GetHUD());
    auto DragItem=[&](FVector2D From,FVector2D To)
    {
        const FVector2D A=FVector2D(H->Left,H->Top)+From*H->Scale;
        const FVector2D B=FVector2D(H->Left,H->Top)+To*H->Scale;
        return ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A)&&
            ProbePointer(GetWorld(),B,EProbe::Up,A);
    };
    if((Stage>=201&&Stage<=254)||(Stage>=260&&Stage<=267)||Stage==2460)
    {
        using Action=EFogItemOp;
        const int Twin=Supply(1,6),Partial=Supply(1,58,true),Other=Supply(2,3,true);
        const int Long=Supply(2,18,false,WideSize);
        if(Stage==201)
        {
            Seed({Supply(1,59,true),Other},{3,4});
            W.Layout.Reset();
            W.Spares={Supply(1,2,true)};Run->ApplyCargo(W);
            SetControlRotation(FRotator(0,0,0));
            Tap(EKeys::Tab);Advance(260);return;
        }
        if(Stage==227)
        {
            if(W.Activity==EFogActivity::Charge&&Elapsed<3.f)return;
            if(!Check(Page==EFogPage::Field&&W.Activity==EFogActivity::None&&W.Charge==6&&W.LoadedType==1&&
                Webbing.Pouches.Num()==2&&Webbing.Pouches[0]==Twin&&Webbing.PocketCells[0]==0&&
                Webbing.Pouches[1]==Mag,TEXT("second rig magazine completes real swap and the first twin stays at cell zero")))return;
            Webbing.Pouches={Wake,Wake};Webbing.PocketCells={3,4};Run->ApplyCargo(W);
            Tap(EKeys::Tab);Advance();return;
        }
        if(Stage==230)
        {
            if(!Check(Page==EFogPage::Field&&W.Activity==EFogActivity::Toss&&W.Toss.Slot==1&&
                !W.Toss.bStarted&&!W.Toss.bReleased&&Webbing.Pouches.Num()==2,
                TEXT("menu click readies the second grenade without pulling its pin or releasing it")))return;
            Tap(EKeys::F);
            if(!Check(W.Activity==EFogActivity::None&&Webbing.Pouches==TArray<int32>{Wake,Wake},
                TEXT("cancel ready keeps both grenades")))return;
            W.Condition.Sim.S.Water=33.;Ch->Vitals->Status.Hydration=33.f;
            Tap(EKeys::Tab);Advance();return;
        }
        if(Stage==233)
        {
            if(!Check(Page==EFogPage::Field&&W.Activity==EFogActivity::Mend&&W.DressingItem==Water&&
                !W.bFromPocket&&W.DressingCell==int(KitOrigin.X),TEXT("drink starts on the exact bottle without instant consumption")))return;
            Advance();return;
        }
        if(Stage==234)
        {
            if(W.Activity==EFogActivity::Mend&&Elapsed<7.f)return;
            if(!Check(W.Activity==EFogActivity::None&&W.Condition.Sim.S.Water>50.&&
                !W.BagPieces(Water)&&W.Charge==6,TEXT("drink actually resolves through field care, no extra shot or consumption")))return;
            Seed({Supply(0,2),Supply(1,2),Supply(2,4,true),Supply(0,1,true)},{0,1,3,4});
            W.Layout.Reset();Run->ApplyCargo(W);
            bObserved=false;Tap(EKeys::Tab);Advance();return;
        }
        const int Mixed=Supply(2,4);
        if(Stage==244)
        {
            if(Elapsed<.22)return;
            const int Id=Run->R().Caches.Last().Serial;
            const auto* Bin=Run->R().Cache(Id);
            if(!Check(Bin&&Bin->PeekExtra(Mixed).Layers==6&&Run->Near(W)==Id&&
                Run->CollectExtra(Id,Mixed,true)&&Webbing.Pouches.Last()==Mixed&&
                Webbing.LayersAt(Webbing.Pouches.Num()-1)==6&&Webbing.LayersAt(0)==3,
                TEXT("recover this exact mixed magazine from the ground into the rig, twin unchanged")))return;
            SetControlRotation(FRotator::ZeroRotator);Ch->ResetCamera();
            Tap(EKeys::Tab);
            Run->Action(0,EFogActivity::Charge,Webbing.Pouches.Num()-1);
            Advance();return;
        }
        if(Stage==245)
        {
            if(W.Activity==EFogActivity::Charge&&!W.MagPass.bDrawn&&Elapsed<4.)return;
            if(!Check(W.Activity==EFogActivity::Charge&&W.MagPass.bDrawn&&!W.MagPass.bSeated&&
                W.MagPass.NewLayers==6,TEXT("interrupt between drawing and seating the selected mixed magazine")))return;
            Run->Abort(W);
            const int J=Webbing.Pouches.Num()-1;
            if(!Check(W.bMagazine&&!W.Charge&&!W.LoadedLayers&&Webbing.Pouches[J]==Mixed&&
                Webbing.LayersAt(J)==6&&Webbing.LayersAt(0)==3,TEXT("cancel restores original mixed order and cell")))return;
            Run->Action(0,EFogActivity::Charge,J);
            Advance(2460);return;
        }
        if(Stage==2460)
        {
            if(W.Activity==EFogActivity::Charge&&P.BoltPhase<.41f&&Elapsed<2.65f)return;
            const auto Before=Ch->Ejections;
            if(!Check(W.Activity==EFogActivity::Charge&&W.MagPass.bFromEmpty&&W.MagPass.bDrawn&&
                !W.MagPass.bSeated&&W.Charge==0&&P.BoltTravel()>0.f,TEXT("interrupt a loaded spare during the manual stroke")))return;
            Tap(EKeys::F);
            Run->Pulse(0);
            const int J=Webbing.Pouches.Num()-1;
            if(!Check(W.Activity==EFogActivity::None&&W.bMagazine&&W.Charge==0&&Webbing.Pouches[J]==Mixed&&
                Webbing.LayersAt(J)==6&&Webbing.LayersAt(0)==3&&Before==Ch->Ejections,
                TEXT("stopping before chambering restores both original magazines without firing")))return;
            Run->Action(0,EFogActivity::Charge,J);
            Advance(246);return;
        }
        if(Stage==246)
        {
            if(W.Activity==EFogActivity::Charge&&Elapsed<4.)return;
            if(!Check(W.Activity==EFogActivity::None&&W.Charge==4&&W.LoadedType==2&&W.LoadedLayers==6&&
                Webbing.LayersAt(0)==3,TEXT("reload seats the selected twin with the original sequence")))return;
            Advance();return;
        }
        if(Stage>=247&&Stage<=250)
        {
            if(Elapsed<.45f)return;
            const int ShotNumber=Stage-247;
            const int Expected[4]={2,2,1,1};
            auto& S=Run->R();
            const int Before=S.Sent;
            Run->Pulse(0);
            if(!Check(Ch->SpentCases.IsValidIndex(Ch->LastEjected)&&Ch->SpentModels.IsValidIndex(Expected[ShotNumber])&&
                Ch->SpentCases[Ch->LastEjected]->GetStaticMesh()==Ch->SpentModels[Expected[ShotNumber]],
                TEXT("the spent shell matches the consumed layer, not the one below it")))return;
            if(!Check(S.Sent==Before+1&&!S.Pulses.IsEmpty()&&S.Pulses.Last().Family==Expected[ShotNumber]&&
                W.Charge==3-ShotNumber&&Webbing.LayersAt(0)==3&&
                (ShotNumber<3?W.LoadedType==Expected[ShotNumber+1]:!W.LoadedLayers),
                FString::Printf(TEXT("shot %d uses the next physical round and updates the chamber"),ShotNumber+1)))return;
            if(ShotNumber==3)
            {
                if(!Check(Run->UnloadMag(W,0,INDEX_NONE),TEXT("start stripping the other mixed twin")))return;
            }
            Advance();return;
        }
        if(Stage==251)
        {
            if(Packing&&Elapsed<5.)return;
            int Total[Families]={};
            for(int K:Webbing.Pouches)if(IsBox(K))Total[Family(K)]+=Rounds(K);
            for(int K:W.Spares)if(IsBox(K))Total[Family(K)]+=Rounds(K);
            if(!Check(!Packing&&Webbing.Pouches[0]==Mag&&!Webbing.LayersAt(0)&&
                Total[0]==3&&Total[1]==0&&Total[2]==2,TEXT("mixed twin returns separated rounds with no loss or conversion")))return;
            int Shell=RifleMag;
            int64 Order=0;
            for(int I=0;I<30;++I)
            {
                int Packet=Supply(I<2?I:I<10?2:I<20?0:1,1,true);
                if(!Check(Feed(Shell,Order,Packet)==1&&Packet==INDEX_NONE,TEXT("single loose round enters rifle magazine")))return;
            }
            if(!Check(Shell==Rifle(1)&&Order>MAX_int32,TEXT("full magazine with a deep mixed stack")))return;
            Seed({Shell,RifleMag},{0,1});
            Webbing.SetLayers(0,Order);
            W.Layout.Reset();Run->ApplyCargo(W);
            Tap(EKeys::Tab);Advance();return;
        }
        if(!H||H->Board.Tiles!=W.Layout||Page!=EFogPage::Inventory)
        {if(Elapsed>4.f)Check(false,TEXT("menu uses the live field board"));return;}
        const auto& Menu=H->ItemMenu;
        auto Press=[&](FVector2D Where,FKey Key=EKeys::LeftMouseButton)
        {
            const auto A=FVector2D(H->Left,H->Top)+Where*H->Scale;
            return ProbePointer(GetWorld(),A,EProbe::Down,A,Key)&&ProbePointer(GetWorld(),A,EProbe::Up,A,Key);
        };
        auto Open=[&](int Cell,bool Lower=false)
        {
            if(H->Board.At(Cell)<0)return false;
            return Press(H->BoardAt+FVector2D(Cell%BagWidth+.5,Cell/BagWidth+(Lower?1.5:.5))*H->CellSide,EKeys::RightMouseButton);
        };
        auto Find=[&](Action Op)
        {return Menu.Lines.IndexOfByPredicate([&](const auto& L){return L.Op==Op;});};
        auto Choose=[&](Action Op)
        {
            const int I=Find(Op);
            return Menu.Open()&&I>=0&&Press(Menu.At+FVector2D(Menu.Width*.5,Menu.Top()+(I+.5)*Menu.Step));
        };
        auto Fits=[&](){return Menu.Open()&&Menu.At.X>0&&Menu.At.Y>0&&Menu.At.X+Menu.Width<H->Width&&Menu.At.Y+Menu.Height()<H->Height;};
        auto Slot=[&](FKey Key,int Index)
        {
            for(const auto& B:H->Buttons)if(B.Key==Key&&B.Index==Index)return Press(B.P+B.Size*.55,EKeys::RightMouseButton);
            return false;
        };
        auto Has=[&](int Cell,int K){return W.Layout.Contains(FFogTile(K,Cell));};
        auto Count=[&](int FamilyId)
        {
            int Total=0;
            auto ReadyTiles=Webbing.PocketGrid().Tiles;
            for(const auto* Tiles:{&W.Layout,&ReadyTiles})
                for(const auto& T:*Tiles)
                    Total+=IsMag(T.Kind)?CountOf(T.Kind,T.State.Layers,FamilyId):
                        IsBox(T.Kind)&&Family(T.Kind)==FamilyId?Rounds(T.Kind):0;
            return Total;
        };
        const int A=int(KitOrigin.X),B=int(KitOrigin.Y);
        if(Stage>=260&&Stage<=267)
        {
            using Place=EFogItemPlace;
            auto SpotFor=[&](int Cell){return H->BoardAt+FVector2D(Cell%BagWidth+.5,Cell/BagWidth+.5)*H->CellSide;};
            const auto* Piece=W.Layout.FindByPredicate([](const FFogTile& T){return IsBox(T.Kind);});
            if(!Check(Piece&&Count(1)==61&&Count(2)==3&&H->PocketSites.IsValidIndex(4),
                TEXT("loose packet moves conserve both families and use the actual grid")))return;
            const auto From=SpotFor(Piece->Cell);
            const auto Pouch=H->PocketSites[3]+FVector2D(.5,.5)*H->QuickSide;
            if(Stage==260)
            {
                if(!Check(Rounds(Piece->Kind)==2&&DragItem(From,Pouch),TEXT("drag two rounds onto 59 in the rig")))return;
            }
            else if(Stage==261)
            {
                if(!Check(Rounds(Piece->Kind)==1&&W.Spares.Contains(Supply(1,1,true))&&Webbing.Pouches[0]==Supply(1,60,true)&&
                    !Run->StackPacket(-1,Place::Pack,*Piece,Place::Pocket,Webbing.PocketGrid().Tiles[0])&&
                    !Run->StackPacket(-1,Place::Pack,*Piece,Place::Pocket,Webbing.PocketGrid().Tiles[1])&&
                    Slot(EKeys::F7,0),TEXT("overflow stays at source and full and different-family stacks reject writes")))return;
            }
            else if(Stage==262)
            {
                if(!Check(Menu.Tile.Kind==Supply(1,60,true)&&Choose(Action::Split),TEXT("split the selected full packet via the pouch menu")))return;
            }
            else if(Stage==263)
            {
                if(!Check(Webbing.Pouches==TArray<int32>{Supply(1,30,true),Other,Supply(1,30,true)}&&
                    DragItem(H->PocketSites[Webbing.PocketCells[2]]+FVector2D(.5,.5)*H->QuickSide,Pouch),
                    TEXT("both halves have their own physical rig cells and recombine via drag")))return;
            }
            else if(Stage==264)
            {
                if(!Check(Webbing.Pouches==TArray<int32>{Supply(1,60,true),Other}&&Press(Pouch),
                    TEXT("one 60 round packet remains selected after recombining")))return;
            }
            else if(Stage==265)
            {
                if(!Check(!Menu.Open()&&H->RoundSize.X>100&&H->RoundKind==1&&!H->Dragging(),
                    TEXT("one rotatable model in the selected packet inspector")))return;
                Photo(TEXT("ammo-stack-sixty"));
                KitMin=FitYaw;
                const FVector2D Here=H->RoundAt+H->RoundSize*.5;
                if(!Check(DragItem(Here,Here+FVector2D(38,-5)),TEXT("drag the single round without moving the operator")))return;
            }
            else if(Stage==266)
            {
                if(!Check(!H->bRoundGrab&&FMath::Abs(H->RoundAngle.X-25.)>25.&&FMath::IsNearlyEqual(KitMin,FitYaw)&&
                    !H->Dragging()&&Webbing.Pouches[0]==Supply(1,60,true),TEXT("drag changes only the round inspection angle")))return;
                Photo(TEXT("ammo-stack-rotated"));
                if(!Check(Press(H->RoundAt+H->RoundSize*.5,EKeys::RightMouseButton),TEXT("right click restores the display angle")))return;
            }
            else
            {
                if(!Check(!Menu.Open()&&H->RoundAngle.Equals(FVector2D(25,13))&&Webbing.Pouches.Num()==2,
                    TEXT("reset never opens an item menu or transfers stock")))return;
                Seed({Partial,Other},{3,4});
                W.Layout.Reset();W.Spares={Twin,Twin};Run->ApplyCargo(W);
                Advance(202);return;
            }
            Advance();return;
        }
        if(Stage==235)
        {
            if(!Check(Slot(EKeys::F7,1),TEXT("open the second partially filled magazine in the rig")))return;
        }
        auto NoLoad=[&](){return !Menu.Lines.ContainsByPredicate([](const auto& L){return L.Label.Contains(TEXT("压入"));});};
        if(Stage==252)
        {
            if(Elapsed<.3f)return;
            if(!Check(Slot(EKeys::F7,0),TEXT("open the full thirty-round rig magazine by its grid cell")))return;
        }
        if(Stage==253)
        {
            if(Elapsed<.3f)return;
            if(!Check(Fits()&&Menu.bSide&&Menu.Width<=254.f&&Menu.Expanded&&Menu.Index==0&&NoLoad()&&
                Menu.Tile.Kind==Rifle(1)&&Menu.Tile.State.Layers==Webbing.LayersAt(0)&&Menu.Tile.State.Layers>MAX_int32,
                TEXT("thirty-round side detail keeps the full stack outside the compact menu")))return;
            int Shell=Menu.Tile.Kind;
            int64 Order=Menu.Tile.State.Layers;
            bool Correct=true;
            for(int I=29;I>=0;--I)
                Correct&=Unseat(Shell,Order)==(I<2?I:I<10?2:I<20?0:1);
            if(!Check(Correct&&Shell==RifleMag&&!Order,TEXT("detail shows every round in feed order through the last one")))return;
            Photo(TEXT("ammo-menu-thirty"));
        }
        if(Stage==254)
        {
            if(Elapsed<.15f)return;
            EndBench();return;
        }
        if(Stage==236||Stage==241)
        {
            if(!Check(Fits()&&Menu.Expanded&&Menu.Index==(Stage==236?1:0)&&NoLoad()&&Find(Action::Strip)>=0,
                TEXT("visible chamber order, strip only and no text-based load actions")))return;
            if(!Check(H->ItemMenuKey(this,EKeys::Escape)&&!Menu.Open(),TEXT("close magazine inspection before drag")))return;
        }
        if(Stage==237||Stage==241)
        {
            const auto Cells=Webbing.PocketGrid();
            const int Target=Stage==237?1:0;
            auto Position=[&](int I){return H->PocketSites[Cells.Tiles[I].Cell]+FVector2D(.45,.55)*H->QuickSide;};
            if(!Check(Cells.Tiles.Num()==4&&H->PocketSites.Num()==Cells.Capacity&&
                DragItem(Position(2),Position(Target)),
                TEXT("drag only the red stack to the chosen rig magazine through the viewport")))return;
        }
        if((Stage==238||Stage==242)&&Elapsed<.2f)
        {
            const auto Cells=Webbing.PocketGrid();
            if(!Packing&&Elapsed<.085f)return;
            if(!Check(Packing&&Job.Done==0&&Cells.Tiles.Num()==4&&Job.Mag==Cells.Tiles[Stage==238?1:0]&&
                Job.Packets.Num()==1&&Job.Packets[0]==Cells.Tiles[2],
                TEXT("released pointer resolves to exact shell and packet before first press")))return;
            return;
        }
        if(Stage==238)
        {
            if(Packing&&Job.Done==1&&KitPeak<.25f)
            {
                if(!Check(P.PressHold>.95f&&P.PressHand>.95f&&P.ReloadPhase<0&&P.InPalm>0&&
                    Ch->HandMagazine&&Ch->HandMagazine->IsVisible()&&Ch->LooseUnit&&Ch->LooseUnit->IsVisible()&&
                    GetNameSafe(Ch->LooseUnit->GetStaticMesh())==TEXT("SM_RoundClay")&&
                    W.Charge==0&&W.bMagazine&&Webbing.Pouches[0]==Supply(0,2)&&Webbing.Pouches[1]==Supply(2,3),
                    TEXT("hands hold the separate spare and rounds, mounted magazine and twin unaffected")))return;
                KitPeak=.5f;Photo(TEXT("ammo-drag-live"));
            }
            if(Packing&&Job.Done<2&&Elapsed<4.)return;
            if(!Check(KitPeak==.5f&&Packing&&Job.Done==2&&Webbing.Pouches[1]==Mixed&&Webbing.LayersAt(1)==6,
                TEXT("exactly two impact rounds seated above two penetrators")))return;
            Tap(EKeys::F);
        }
        if(Stage==239)
        {
            if(!Check(!Packing&&Count(0)==3&&Count(1)==2&&Count(2)==4,
                FString::Printf(TEXT("interruption preserves each type std=%d pierce=%d heavy=%d"),
                    Count(0),Count(1),Count(2)))||
                !Check(Slot(EKeys::F7,1),TEXT("reopen the partial mixed magazine through its actual slot")))return;
        }
        if(Stage==240)
        {
            if(!bObserved)
            {
                if(!Check(Menu.Width<=254.f&&Menu.bSide&&Menu.Top()==Menu.Header&&Menu.Height()<=Menu.Header+Menu.Step*Menu.Lines.Num()+6.f,FString::Printf(TEXT("compact inspection width %.0f detail %.0f"),Menu.Width,Menu.Top()-Menu.Header)))return;
                if(!Check(Fits()&&H->SectionSurface&&H->PendingDisplays.IsEmpty()&&Menu.Index==1&&Menu.Expanded&&NoLoad(),TEXT("inspect the interrupted physical magazine")))return;
                bObserved=true;return;
            }
            if(KitPeak<1.f&&!Check(Fits()&&Menu.Expanded&&Menu.Tile.State.Layers==6,TEXT("mixed round detail stays attached to the selected magazine")))return;
            if(Elapsed<.25f)return;
            if(KitPeak<1.f){Photo(TEXT("ammo-menu-mixed"));KitPeak=1.f;return;}
            if(Menu.Open()){if(Elapsed>2.f){Check(false,TEXT("escape must dismiss the detail panel"));return;}Tap(EKeys::Escape);return;}
            if(!Check(Slot(EKeys::F7,0),TEXT("target the other magazine")))return;
        }
        if(Stage==242)
        {
            if(Packing&&Elapsed<4.)return;
            if(!Check(!Packing&&Webbing.Pouches[0]==Mixed&&Webbing.Pouches[1]==Mixed&&
                Webbing.LayersAt(0)==3&&Webbing.LayersAt(1)==6&&Count(0)==3&&Count(1)==2&&Count(2)==4,
                TEXT("two magazines share top and count but not lower layers")))return;
            if(!Check(Run->ReorderReserve(0,1)==1&&Webbing.LayersAt(0)==6&&Webbing.LayersAt(1)==3&&
                Run->MoveReserve(Mixed,0),TEXT("swap identical-looking magazines and move only the chosen one")))return;
        }
        if(Stage==243)
        {
            const int Idx=W.Layout.IndexOfByPredicate([&](const auto& T){return T.Kind==Mixed&&T.State.Layers==6;});
            if(!Check(Idx>=0&&Webbing.LayersAt(0)==3&&Run->ReleaseExtra(Mixed,INDEX_NONE,INDEX_NONE,Idx),
                TEXT("drop the mixed magazine at the operator's feet")))return;
            SetControlRotation(FRotator(-78,0,0));Ch->ResetCamera();
        }
        if(Stage==202)
        {
            int First=-1,Second=-1;
            for(const auto& T:W.Layout)if(T.Kind==Twin){if(First<0)First=T.Cell;else Second=T.Cell;}
            if(!Check(First>=0,TEXT("bag anchor exists for the isolated quest menu")))return;
            {
                const int Anchor=H->Board.At(First);
                if(!Check(W.Layout.IsValidIndex(Anchor)&&H->Board.Tiles==W.Layout,TEXT("quest menu fixture uses the live visible grid")))return;
                for(int Quest:{FogStore::Echo,FogStore::Mail})
                {
                    const FFogTile Parcel(Quest,First);
                    TGuardValue<FFogTile> ModelSlot(W.Layout[Anchor],Parcel);
                    TGuardValue<FFogTile> VisibleSlot(H->Board.Tiles[Anchor],Parcel);
                    if(!Check(H->OpenItemMenu(this,H->BoardAt+H->CellSide*FVector2D(First%BagWidth+.5,First/BagWidth+.5))&&
                        Fits()&&Menu.Tile==Parcel&&Find(Action::Inspect)>=0&&Find(Action::Offer)<0&&
                        Find(Action::Reload)<0&&Find(Action::Use)<0&&Find(Action::Strip)<0&&
                        (Quest==FogStore::Mail||Find(Action::Discard)<0),TEXT("quest item menu excludes trade, weapon, care and protected discard actions")))return;
                    H->ItemMenuKey(this,EKeys::Escape);
                }
                const FFogTile Dressing(FogStore::FirstCare,First);
                TGuardValue<FFogTile> MedicalSlot(W.Layout[Anchor],Dressing);
                TGuardValue<FFogTile> MedicalView(H->Board.Tiles[Anchor],Dressing);
                if(!Check(H->OpenItemMenu(this,H->BoardAt+H->CellSide*FVector2D(First%BagWidth+.5,First/BagWidth+.5))&&
                    Fits()&&Menu.Tile==Dressing&&Find(Action::Use)==0&&Find(Action::Reload)<0&&
                    Find(Action::Strip)<0&&Find(Action::Offer)<0,TEXT("first aid item starts with use and has no firearm or market commands")))return;
                H->ItemMenuKey(this,EKeys::Escape);
            }
            KitOrigin.X=First;KitOrigin.Y=Second;KitOrigin.Z=Run->R().Elapsed;
            if(!Check(First>=0&&Second>=0&&Open(Second,true),TEXT("open lower cell of second identical magazine through viewport")))return;
        }
        if(Stage==203)
        {
            if(!Check(Fits()&&Menu.Place==EFogItemPlace::Pack&&Menu.Tile.Cell==B&&Find(Action::Strip)>=0&&
                Menu.Expanded&&NoLoad()&&Find(Action::Discard)>=0&&!H->Dragging(),TEXT("magazine diagram, strip and discard on the exact cell")))return;
            const int Risk=Find(Action::Discard);
            if(!Check(Risk==Menu.Lines.Num()-1&&Menu.Row(Menu.At+FVector2D(44,Menu.Top()+Risk*Menu.Step+1))<0&&
                Menu.Width<=236&&(Menu.Origin.X+Menu.Extent.X<=Menu.At.X||Menu.At.X+Menu.Width<=Menu.Origin.X),TEXT("compact menu clear of magazine with a protected last row")))return;
            Photo(TEXT("ammo-menu-pack"));
            KitMin=-1.f;
            if(!Check(Choose(Action::Inspect),TEXT("collapse inline diagram")))return;
        }
        if(Stage==204)
        {
            if(KitMin<0.f)
            {
                if(!Check(Menu.Active==INDEX_NONE&&Menu.Tile.Cell==B&&BagPick==Menu.Index&&H->Board.Tiles.IsValidIndex(BagPick)&&H->Board.Tiles[BagPick]==Menu.Tile,
                    TEXT("collapse keeps the same physical bag tile selected with no armed action")))return;
                if(!Check(Fits()&&!Menu.Expanded&&Choose(Action::Inspect),TEXT("reopen inline diagram")))return;
                KitMin=0;
                return;
            }
            if(!Check(Fits()&&Menu.Expanded&&Choose(Action::Strip),TEXT("expanded item menu fits and accepts unload")))return;
        }
        if(Stage==205)
        {
            if(Packing&&Job.Done<2&&Elapsed<3.f)return;
            if(!Check(Packing&&Job.bUnload&&Job.Done==2&&Has(A,Twin)&&Has(B,Supply(1,4))&&
                Webbing.Pouches==TArray<int32>{Supply(1,60,true),Other}&&Count(1)==70&&Count(2)==3&&Run->R().Elapsed>KitOrigin.Z+.6,
                TEXT("two beats merge into the matching stack as the raid clock advances")))return;
            if(KitPeak<1.f){KitPeak=1.f;Photo(TEXT("ammo-menu-progress"));return;}
            Tap(EKeys::F);
        }
        if(Stage==206)
        {
            if(!Check(!Packing&&Has(A,Twin)&&Has(B,Supply(1,4))&&Count(1)==70&&Open(B),TEXT("F keeps completed rounds and leaves the selected shell usable")))return;
        }
        if(Stage==207)
        {
            if(!Check(Choose(Action::Strip),TEXT("resume stripping via the same menu")))return;
        }
        if(Stage==208)
        {
            if(Packing&&Elapsed<4.f)return;
            if(!Check(!Packing&&Has(A,Twin)&&Has(B,Mag)&&W.Spares.Contains(Supply(1,4,true))&&Count(1)==70&&Open(B),
                TEXT("empty shell remains in place while new loose stack fits beside it")))return;
        }
        if(Stage==209)
        {
            const int I=Find(Action::Strip);
            if(!Check(I>=0&&!Menu.Lines[I].Enabled&&Choose(Action::Strip),TEXT("empty magazine visibly disables unload")))return;
        }
        if(Stage==210)
        {
            const auto* Loose=H->Board.Tiles.FindByPredicate([](const auto& T){return T.Kind==Supply(1,4,true);});
            auto BagSpot=[&](int Cell){return H->BoardAt+FVector2D(Cell%BagWidth+.5,Cell/BagWidth+.5)*H->CellSide;};
            if(!Check(Menu.Open()&&!Packing&&Has(A,Twin)&&Has(B,Mag)&&NoLoad()&&Menu.Expanded&&Loose,
                TEXT("disabled unload prevents click-through on the empty shell")))return;
            Photo(TEXT("ammo-empty"));
            if(!Check(H->ItemMenuKey(this,EKeys::Escape)&&DragItem(BagSpot(Loose->Cell),BagSpot(B+BagWidth)),
                TEXT("drag loose rounds onto the lower half of only the second empty magazine")))return;
        }
        if(Stage==211)
        {
            if(Packing&&Elapsed<5.f)return;
            if(!Check(!Packing&&Has(A,Twin)&&Has(B,Supply(1,4))&&!W.Spares.Contains(Supply(1,4,true))&&Count(1)==70&&
                Open(B,true),TEXT("reload reuses the right empty shell and consumes the actual packet")))return;
        }
        if(Stage==212)
        {
            if(!Check(Choose(Action::MoveQuick),TEXT("context action moves the marked shell to a rig")))return;
        }
        if(Stage==213)
        {
            if(!Check(!Has(B,Supply(1,4))&&Has(A,Twin)&&Webbing.Pouches.Num()==3&&Webbing.Pouches[2]==Supply(1,4)&&
                Count(1)==70&&Slot(EKeys::F7,2),TEXT("magazine belongs to one carrier, right click the rig hotspot")))return;
        }
        if(Stage==214)
        {
            if(!Check(Fits()&&Menu.Place==EFogItemPlace::Pocket&&Menu.Index==2&&Find(Action::Stow)>=0,
               TEXT("right edge rig menu stays on screen and targets its own pouch")))return;
            Photo(TEXT("ammo-menu-rig"));
            if(!Check(Choose(Action::Strip),TEXT("empty the selected rig magazine")))return;
        }
        if(Stage==215)
        {
            if(Packing&&Elapsed<4.f)return;
            if(!Check(!Packing&&Webbing.Pouches[2]==Mag&&Has(A,Twin)&&Count(1)==70&&Count(2)==3&&
                Slot(EKeys::F7,2),TEXT("rig unload retains empty shell and both calibres")))return;
        }
        if(Stage==216)
        {
            if(!Check(Choose(Action::Stow),TEXT("return empty shell to pack")))return;
        }
        if(Stage==217)
        {
            if(!Check(W.Spares.Contains(Mag)&&!Webbing.Pouches.Contains(Mag)&&Count(1)==70&&Open(A),
                TEXT("return from rig leaves no duplicate")))return;
        }
        if(Stage==218)
        {
            if(!Check(Fits()&&Menu.Tile.Cell==A,TEXT("a known magazine is selected before a layout change")))return;
            const auto Stale=W.Layout;
            if(!Check(Run->MoveReserve(Twin,INDEX_NONE,Menu.Index),TEXT("legitimate transfer changes menu source")))return;
            H->ChooseItemAction(this,Find(Action::Discard));
            if(!Check(!Menu.Open()&&W.Layout.Num()+1==Stale.Num()&&Webbing.Pouches.Contains(Twin)&&Count(1)==70,
                TEXT("stale menu cannot discard the new occupant")))return;
            Seed({Long,Long},{0,1});W.Layout.Reset();Run->ApplyCargo(W);
        }
        if(Stage==219)
        {
            if(!Check(Slot(EKeys::F7,1),TEXT("open second long magazine")))return;
        }
        if(Stage==220)
        {
            if(!Check(Choose(Action::Strip),TEXT("unload eighteen from a long magazine")))return;
        }
        if(Stage==221)
        {
            if(Packing&&Elapsed<6.f)return;
            if(!Check(!Packing&&Webbing.Pouches[0]==Long&&Webbing.Pouches[1]==WideMag&&Count(2)==36&&
                Webbing.Pouches.Num()==3&&Webbing.Pouches.Contains(Supply(2,18,true)),
                TEXT("18 form one packet without touching the identical long magazine")))return;
            // Leave one free cell. Mixed rounds still require two different free cells.
        int TwoTypes=Long;
        int64 MixedOrder=0;
        int Add=Supply(1,1,true);
        if(!Check(Feed(TwoTypes,MixedOrder,Add)==1,TEXT("add one distinct top round")))return;
        Seed({TwoTypes,Mag,Mag,Box},{0,1,2,3});
        Webbing.SetLayers(0,MixedOrder);
            W.Layout.Reset();W.Spares.Reset();Run->ApplyCargo(W);
            FFogGrid FullBag(BagWidth,Ch->Pack()->Capacity);
            if(!Check(FullBag.Restore(W.Layout),TEXT("preserve issued water and dressings in the fixture")))return;
            while(FullBag.Insert(Box))W.Spares.Add(Box);
            W.Layout=FullBag.Tiles;
            Run->ApplyCargo(W);
            const auto Old=Webbing.PocketGrid().Tiles;
            const auto OldStock=W.Spares;
            if(!Check(W.bHasPack&&FullBag.Used()==FullBag.Capacity&&FullBag.Tiles==W.Layout&&
                Webbing.Used()==7&&Old.Num()==4,TEXT("backpack full, one of eight rig cells remains")))return;
            if(!Check(!Run->UnloadMag(W,0,INDEX_NONE)&&W.Activity==EFogActivity::None&&Webbing.PocketGrid().Tiles==Old&&
                W.Layout==FullBag.Tiles&&W.Spares==OldStock&&Count(2)==18&&Count(1)==1,TEXT("one free pocket cannot merge two families, failed planning changes nothing")))return;
            if(!Check(Slot(EKeys::BackSpace,Pack),TEXT("right click equipped backpack")))return;
        }
        if(Stage==222)
        {
            if(!Check(Fits()&&Menu.Place==EFogItemPlace::Outfit&&Choose(Action::Discard),
                TEXT("dropping a worn backpack first asks for confirmation")))return;
        }
        if(Stage==223)
        {
            if(!Check(Menu.Open()&&Find(Action::DiscardPack)>=0&&W.bHasPack,TEXT("dangerous action did not drop on first click")))return;
            Tap(EKeys::Escape);
            if(!Check(Menu.Open()&&Find(Action::DiscardPack)<0&&Find(Action::Discard)>=0&&W.bHasPack,
                TEXT("Escape cancels only the drop confirmation and leaves the backpack selected")))return;
            Tap(EKeys::Escape);
        }
        if(Stage==224)
        {
            if(!Check(!Menu.Open()&&Page==EFogPage::Inventory&&W.bHasPack&&W.Charge==0&&!H->Dragging(),
                TEXT("Escape closes only the popover and no field shot escaped")))return;
            Seed({Twin,Twin},{0,1});W.Layout.Reset();Run->ApplyCargo(W);
        }
        if(Stage==225)
        {
            if(!Check(Slot(EKeys::F7,1),TEXT("open second matching rig magazine for a directed swap")))return;
        }
        if(Stage==226)
        {
            if(!Check(Menu.Tile.Cell==1&&Choose(Action::Reload),TEXT("choose a specific rig magazine to load the primary")))return;
        }
        if(Stage==228)
        {
            if(!Check(Slot(EKeys::F7,1),TEXT("open the second throwable")))return;
        }
        if(Stage==229)
        {
            if(!Check(Menu.Index==1&&Choose(Action::Ready),TEXT("select ready on the second throwable")))return;
        }
        if(Stage==231)
        {
            const auto* Bottle=W.Layout.FindByPredicate([](const auto& T){return T.Kind==Water;});
            if(!Check(Bottle&&Open(Bottle->Cell,true),TEXT("open the issued water bottle from its lower cell")))return;
            KitOrigin.X=Bottle->Cell;
        }
        if(Stage==232)
        {
            if(!Check(Menu.Lines.Num()&&Menu.Lines[0].Op==Action::Use,TEXT("drink is the first command on a water bottle")))return;
            if(!Check(Menu.Tile.Kind==Water&&NoLoad()&&Find(Action::Strip)==INDEX_NONE&&
                Choose(Action::Use),TEXT("medical actions replace ammunition commands")))return;
        }
        Advance();return;
    }
    if(H&&H->Board.Tiles!=W.Layout&&Elapsed<4.f)return;
    if((Stage==8||!H||Page!=EFogPage::Inventory||H->Board.Tiles!=W.Layout||H->PocketSites.Num()!=8)&&
       !Check(H&&Page==EFogPage::Inventory&&H->Board.Tiles==W.Layout&&H->PocketSites.Num()==8,
        TEXT("live pack and toolbar use the actual pocket and bag layouts")))return;
    auto Spot=[&](int K,int Skip=0)
    {
        for(const auto& T:H->Board.Tiles)if(T.Kind==K&&!Skip--)
            return H->BoardAt+FVector2D(T.Cell%BagWidth+.5,T.Cell/BagWidth+.5)*H->CellSide;
        return FVector2D(-100,-100);
    };
    auto Quick=[&](int I){return H->PocketSites[I]+FVector2D(.44,.44)*H->QuickSide;};
    const int Trio=Supply(1,3,true);
    if(Stage==8)
    {
        const auto A=Spot(Trio),B=Spot(Trio,1);
        if(!Check(A.X>0&&B.X>0&&A!=B,TEXT("two identical packets remain separate physical tiles")))return;
        KitOrigin.X=H->DropAt(A);KitOrigin.Y=H->DropAt(B);
        if(!Check(DragItem(B,Quick(Webbing.PocketGrid().Width+1)),TEXT("release second packet over second lower cell")))return;
        Advance(81);return;
    }
    if(Stage==81)
    {
        if(!Check(W.Activity==EFogActivity::PackRounds&&Job.Mag.Cell==1&&Job.Packets.Num()==1&&
            Job.Packets[0].Cell==int(KitOrigin.Y)&&Job.Goal==3&&!Job.bAuto,
            TEXT("dragging the second pack to the lower cell of the second magazine selects both exactly")))return;
        Advance(9);return;
    }
    if(Stage==9)
    {
        if(Packing&&Elapsed<5.f)
        {
            if(Job.Done==1&&!bObserved)
            {
                if(!Check(H->Board.At(int(KitOrigin.X))>=0&&W.Layout[H->Board.At(int(KitOrigin.X))].Kind==Trio&&
                    Webbing.Pouches[0]==Mag&&Webbing.Pouches[1]==Supply(1,1)&&H->Board.At(int(KitOrigin.Y))>=0&&
                    W.Layout[H->Board.At(int(KitOrigin.Y))].Kind==Supply(1,2,true),TEXT("one real transfer changes only the dragged pair")))return;
                Photo(TEXT("ammo-04-manual"));bObserved=true;
            }
            return;
        }
        if(!Check(bObserved&&!Packing&&W.Spares.Num()==3&&Webbing.Pouches[1]==Supply(1,3)&&
            H->Board.At(int(KitOrigin.Y))<0&&W.Layout.Contains(FFogTile(Trio,int(KitOrigin.X))),
            TEXT("selected packet vanished after three beats while its twin stayed in place")))return;
        if(!Check(DragItem(Quick(3),Quick(1)),TEXT("drag a different type onto a partially loaded magazine")))return;
        Advance(91);return;
    }
    if(Stage==91)
    {
        if(!Check(Packing&&Job.Mag.Cell==1&&Job.Goal==4&&Job.Done==0&&Job.Packets.Num()==1&&
            Job.Packets[0].Kind==Supply(2,4,true),TEXT("mixed load starts from the selected packet in the same rig")))return;
        Run->Abort(W);
        if(!Check(W.Activity==EFogActivity::None&&Webbing.Pouches[1]==Supply(1,3)&&!Webbing.LayersAt(1)&&
            Webbing.Pouches[2]==Supply(2,4,true),TEXT("interrupt before first seating preserves the two original stacks")))return;
        Advance(10);return;
    }
    if(Stage==10)
    {
        if(!Check(DragItem(Quick(3),Spot(WideMag)),TEXT("release quick packet over the extended shell")))return;
        Advance(102);return;
    }
    if(Stage==102)
    {
        if(!Check(W.Activity==EFogActivity::PackRounds&&
            !Job.bBagSource&&Job.bBagTarget&&Job.Goal==4,TEXT("manual quick packet to an extended magazine in the bag")))return;
        Advance(11);return;
    }
    if(Stage==11)
    {
        if(Packing&&Job.Done<2&&Elapsed<4.f)return;
        if(!Check(Packing&&Job.Done==2&&Webbing.Pouches[2]==Supply(2,2,true)&&W.Spares.Contains(Supply(2,2,false,WideSize)),
            TEXT("reverse transfer seated two before closing")))return;
        Tap(EKeys::Tab);
        Advance();return;
    }
}
#endif
