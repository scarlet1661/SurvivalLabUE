#include "RidgeController.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Algo/Count.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeRival.h"
#include "FogRun.h"
#include "FogService.h"
#include "FogStockModels.h"
#include "FogStockSites.h"
#include "FogWatch.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
// Real model, render and input. Skip long walks between the two shipping
// stops to compare all three views from the same point in an ordinary map.
void ARidgeController::VisorBench()
{
    using namespace FogStore;
    using FogService::ETask;
    auto* Ch=Runner();auto* V=Voyage();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    const bool East=FParse::Param(FCommandLine::Get(),TEXT("RidgeKitBasin"));
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeVisorRead"));
    const auto& L=V->Ledger;
    const int Window=LensKind(1),Far=LensKind(2),Tool=Kind(Primary,1),SpareTool=Kind(Primary,3);
    FFogSpec SpareSpec;SpareSpec.Mod=2;SpareSpec.Sight=1;
    auto OK=[&](bool Good,const FString& Text)
    {
        Require(Good,Text);
        if(!Good)
        {
            UE_LOG(LogTemp,Error,TEXT("VISOR_FAIL stage=%d page=%d slot=%d glass=%d pick=%d tile=%d cr=%d a=%d b=%d report=%s note=%s"),
                Stage,int(Page),ServicePage,bSightPage,ServicePick,ServiceTile,L.Credits,L.Count(Window),L.Count(Far),*V->Report,*ServiceNote);
            EndBench();
        }
        return Good;
    };
    auto Tap=[&](FKey Key){BenchTaps.Add(Key);};
    auto Click=[&](FKey Key,int Item=INDEX_NONE)
    {
        if(H)for(const auto& Button:H->Buttons)
        {
            if(Button.bNav||Button.Key!=Key||Button.Index!=Item)continue;
            const auto P=Button.P+Button.Size*.5;
            return H->DispatchClick(H->Left+P.X*H->Scale,H->Top+P.Y*H->Scale);
        }
        return false;
    };
    // Capture only a short uninterrupted interactive clip on explicit request.
    // All poses are evaluated by the real graph at the supplied fixed frame rate.
    const bool Reel=Stage>=41&&Stage<=44&&InFog()&&FParse::Param(FCommandLine::Get(),TEXT("RidgeMotionClip"));
    if(Reel)TakeFrame(FString::Printf(TEXT("visor-film-%04d"),Subtest++));
    auto Photo=[&](const TCHAR* Key){if(!Reel)TakeFrame(FString(TEXT("visor-"))+Key);};
    auto IsView=[&](int Id)
    {
        const auto* Prop=Ch->LinkProp.Get();
        const int Index=OutfitModel(Primary,1,1,Id);
        return Prop&&Prop->IsVisible()&&Prop->GetStaticMesh()&&((Ch->WornCode>>26)&3)==Id&&
            Prop->GetStaticMesh()->GetName()==FString(TEXT("SM_"))+Dispatch::Names[Index];
    };
    // Nonzero base-three digits well past the previous 32-bit limit in all three locations.
    constexpr int64 PrimaryOrder=2541865830516LL,OtherOrder=5083731656660LL,PouchOrder=282429536482LL;
    auto Receipt=[&]()
    {
        const auto Spec=L.PreferredPiece(Tool);
        return L.Placed()&&L.SaveFormat()==14&&L.Expeditions==1&&L.Returns==1&&L.Count(Tool)==1&&
            Spec.Mod==1&&Spec.Sight==2&&L.Count(Window)==2&&L.Count(Far)==1&&
            L.Count(SpareTool)==1&&L.HasPiece(SpareTool,SpareSpec)&&L.Count(RifleFull)==2&&L.Count(Rifle(0,29))==1;
    };
    if(!InFog())
    {
        const auto& Fit=V->Selected;
        if(!V->SlotName(0).StartsWith(TEXT("Test_Fog_Visor_"))||V->bWriteBlocked)
        {OK(false,TEXT("visor checks require isolated save slots"));return;}
        if(Read&&FParse::Param(FCommandLine::Get(),TEXT("RidgePreviousClips")))
        {
            // Run twice against a separate copy of the v10 east VisorRead A/B pair.
            // The first pass migrates, the second verifies both the old and new containers.
            const auto* File=V->Slot>=0?Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(V->Slot),0)):nullptr;
            if(!OK(File&&L.Expeditions==2&&L.Returns==2&&L.Placed()&&V->FitReady()&&
                Fit.MainShell==Supply(0,5)&&Fit.ReserveShell==Full&&Fit.Pouches==TArray<int32>{Supply(0,11)}&&
                Fit.MainLayers==1&&Fit.ReserveLayers==2&&Fit.LayersAt(0)==1&&
                L.Count(Full)==1&&L.Count(Supply(0,5))==1&&L.Count(Supply(0,11))==1,
                TEXT("v10 extraction restores all three 12-capacity magazines and distinct orders")))return;
            if(File->Format==10)
            {
                auto Next=L;
                const int Before=L.Revision;
                if(!OK(L.Count(RifleFull)==0&&Next.Deposit(RifleFull,FFogSpec::Magazine(PrimaryOrder))&&
                    V->Commit(Next)&&L.Revision==Before+1&&L.Count(RifleFull)==1&&L.Placed(),
                    TEXT("migration adds exactly one mixed 30 magazine without replacing old gear")))return;
            }
            else if(!OK(File->Format==14&&File->Stamp==L.Key()&&L.Count(RifleFull)==1&&
                L.HasStored(RifleFull,FFogSpec::Magazine(PrimaryOrder))&&L.Wearing.Pockets==Fit.PocketGrid().Tiles,
                TEXT("cold reopen finds old partials plus the new full order and valid digest")))return;
            EndBench();return;
        }
        if(Read)
        {
            if(East&&!OK(ViewDegrees==105&&!bCompass,TEXT("fresh process restores wide lens with hidden compass")))return;
            const auto* File=V->Slot>=0?Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(V->Slot),0)):nullptr;
            if(!OK(File&&Receipt()&&L.Listings.IsEmpty(),TEXT("after closing the game, recover mounted and loose pieces exactly")))return;
            if(File->Format<9)
            {
                if(!OK(Fit.Empty()&&!L.Wearing.Num(),TEXT("old profiles keep their stored gear on shelves without guessing a loadout")))return;
            }
            else
            {
                if(!OK(Fit.Rank[Primary]==1&&Fit.Rank[OtherPrimary]==3&&Fit.Details[OtherPrimary]==SpareSpec&&
                    Fit.ViewStyle()==2&&Fit.MainShell==RifleFull&&Fit.ReserveShell==RifleFull&&Fit.Pouches==TArray<int32>{Rifle(0,29)}&&
                    Fit.PocketGrid().Tiles==L.Wearing.Pockets&&V->FitReady()&&!L.HasStored(Tool,Fit.Details[Primary])&&
                    !L.HasStored(SpareTool,SpareSpec)&&!L.HasStored(RifleFull,{})&&!L.HasStored(Rifle(0,29),{}),
                    TEXT("cold return keeps both mounted rifles, both full magazines and the partial in just one pocket")))return;
                if(East&&!OK(Fit.MainLayers==PrimaryOrder&&Fit.ReserveLayers==OtherOrder&&Fit.LayersAt(0)==PouchOrder,
                    TEXT("cold reopen distinguishes both full mixed magazines and the partial spare")))return;
                auto Empty=Fit;
                Empty.MainLayers=Empty.ReserveLayers=0;
                Empty.MainShell=INDEX_NONE;
                Empty.ReserveShell=WideMag;
                const auto NoMagazineMass=Empty.Load();
                if(!OK(Empty.PlannedMagazine(Primary)==INDEX_NONE&&Empty.PlannedMagazine(OtherPrimary)==WideMag&&
                    Empty.LoadedRounds()==0&&Empty.HasMountedMagazine(),TEXT("absent feeding device and empty wide magazine remain distinct")))return;
                Empty.MainShell=Supply(2,14,false,WideSize);
                const auto HeavyMag=Empty.MainShell;
                Empty.FlipPrimaries();
                if(!OK(Empty.PlannedMagazine(OtherPrimary)==HeavyMag&&Empty.PlannedMagazine(Primary)==WideMag&&
                    Empty.LoadedRounds()==14&&FMath::IsNearlyEqual(Empty.Load()-NoMagazineMass,Mass(HeavyMag),.001f),
                    TEXT("both mounts retain extended shell, family, true round count and weight when swapped")))return;
                auto Duplicated=Fit;
                Duplicated.MainShell=Rifle(0,29);
                const auto Prior=L.Key();
                if(!OK(!V->SetFit(Duplicated)&&Prior==L.Key(),TEXT("one partial magazine cannot be both in the rifle and a pocket")))return;
            }
            if(!OK(V->Choose(Primary,1)&&Fit.ViewStyle()==2&&Fit.RifleStyle()==1,
                TEXT("reequip the specific modified object after a cold start")))return;
            if(!OK(V->Choose(OtherPrimary,3)&&Fit.Details[OtherPrimary]==SpareSpec&&V->FitReady(),
                TEXT("cold start restores both distinct objects with their own attached items")))return;
            const int Before=L.Revision;
            if(!OK(!V->Trade(Tool)&&V->Report.Contains(TEXT("瞄具"))&&L.Revision==Before,
                TEXT("the seller cannot consume an attached piece")))return;
            if(!OK(FogService::Submit(*V,ETask::SetSight,Primary,0,INDEX_NONE,Before)&&L.Count(Far)==2&&
                L.Count(Window)==2&&Fit.ViewStyle()==0&&Fit.RifleStyle()==1&&L.Placed(),
                TEXT("detaching returns one unit without changing finish")))return;
            if(!OK(!FogService::Submit(*V,ETask::SetSight,Primary,0,INDEX_NONE,Before)&&L.Count(Far)==2&&
                L.Revision==Before+1,TEXT("duplicate receipt cannot mint another item")))return;
            if(File->Format<9){EndBench();return;}
            V->MapId=int(East);
            V->Expected=L.Revision;
            Tap(EKeys::Enter);Advance(91);return;
        }
        if(Stage==0)
        {
            if(!OK(H&&V->Slot<0&&Fit.Empty()&&Page==EFogPage::Depot&&L.Revision==0,
                TEXT("start only on the empty test profile")))return;
            TSet<int> Unique;
            for(int Tier=1;Tier<=3;++Tier)for(int Finish=0;Finish<3;++Finish)for(int Glass=0;Glass<3;++Glass)
            {
                const int I=OutfitModel(Primary,Tier,Finish,Glass);
                if(!OK(I>=0&&I<int(UE_ARRAY_COUNT(Dispatch::Names))&&H->Samples.IsValidIndex(I)&&
                    H->Samples[I]&&H->Samples[I]->GetStaticMesh()&&H->Samples[I]->GetNumMaterials()>=3,
                    TEXT("each style uses a real three-material mesh from the atlas")))return;
                Unique.Add(I);
            }
            if(!OK(Unique.Num()==27&&OutfitModel(Primary,-1)==42&&Area(Window)==1&&Area(Far)==1&&
                !IsMag(Window)&&!IsBox(Far)&&!Rounds(Window)&&Family(Far)==0,
                TEXT("optics never alias legacy rounds, icons or loan silhouettes")))return;
            FFogSpec Bad;Bad.Sight=3;
            if(!OK(!Bad.Valid(Tool),TEXT("unknown sight index rejected")))return;
            Bad.Sight=2;
            if(!OK(!Bad.Valid(Kind(Vest,1))&&!Bad.Valid(Far),TEXT("only a primary may retain fitted optics")))return;
            auto Seed=L;Seed.Credits=8000;
            Seed.Parts={1,1,1,2};
            if(!OK(Seed.Deposit(SpareTool,SpareSpec),TEXT("seed an independent third-grade piece for the second mount")))return;
            if(!OK(V->Commit(Seed)&&V->Choose(Pack,1)&&V->Choose(Rig,1)&&V->Choose(Primary,1)&&V->AddSupply(RifleFull)&&V->AddSupply(RifleFull)&&
                FogService::Submit(*V,ETask::Finish,Primary,1,INDEX_NONE,L.Revision)&&Fit.RifleStyle()==1&&L.Credits==7880,
                TEXT("use a finished rifle, no gifted glass")))return;
            V->Contract=-1;V->MapId=int(East);V->Kit=0;V->bPractice=false;V->Module=-1;V->Level=0;
            Tap(EKeys::E);Tap(EKeys::L);Tap(EKeys::Three);Advance();return;
        }
        if(Stage==1)
        {
            if(!OK(Page==EFogPage::Service&&ServicePage==2&&!bSightPage&&Click(EKeys::D),
                TEXT("visible sight tab inside the existing equipment screen")))return;
            Advance();return;
        }
        if(Stage==2)
        {
            if(!OK(bSightPage&&ServicePick==0&&Click(EKeys::SpaceBar),TEXT("an optional sight preview opens from the desk")))return;
            Advance(41);return;
        }
        if(Stage>=41&&Stage<=43)
        {
            if(Elapsed<.31f)return;
            const int Pick=Stage-41;
            const int ModelIndex=OutfitModel(Primary,1,1,Pick);
            if(!OK(ServicePick==Pick&&bTrySight&&H->TrySample==ModelIndex&&H->TryLens&&H->TryObject&&
                H->TryObject->GetStaticMesh()==H->Samples[ModelIndex]->GetStaticMesh()&&
                !H->TryLens->bCaptureEveryFrame&&FMath::IsNearlyEqual(H->TryLens->FOVAngle,Pick==2?46.84706f:81.77706f,.0001f)&&
                !Fit.ViewStyle()&&L.Credits==7880&&!L.Count(Window)&&!L.Count(Far)&&IsView(0),
                TEXT("trial uses the selected real model without charges or changing the worn one")))return;
            Photo(Pick==0?TEXT("try-open"):Pick==1?TEXT("try-window"):TEXT("try-far"));
            Advance(Stage+3);return;
        }
        if(Stage>=44&&Stage<=46)
        {
            if(Stage==46)
            {
                if(!OK(Click(EKeys::F9,1),TEXT("select the window card while keeping the finish")))return;
                Tap(EKeys::SpaceBar);
            }
            else Tap(EKeys::Down);
            Advance(Stage==46?3:Stage-2);return;
        }
        if(Stage==3)
        {
            if(!OK(!bTrySight&&ServicePick==1&&!Fit.ViewStyle()&&!L.Count(Window)&&Click(EKeys::B),
                TEXT("preview is free, buy a separate item")))return;
            Advance();return;
        }
        if(Stage==4)
        {
            if(!OK(L.Count(Window)==1&&L.Credits==7500&&ServiceTile>=0&&Click(EKeys::Enter),
                TEXT("use one actual warehouse cell")))return;
            Advance();return;
        }
        if(Stage==5)
        {
            if(!OK(Fit.RifleStyle()==1&&Fit.ViewStyle()==1&&IsView(1)&&!L.Count(Window)&&L.Placed(),
                TEXT("window visible in the loadout without changing the finish")))return;
            Photo(TEXT("desk"));Advance();return;
        }
        if(Stage==6){Tap(EKeys::Down);Tap(EKeys::C);Advance();return;}
        if(Stage==7)
        {
            if(!OK(L.Count(Far)==1&&L.Credits==7330&&!L.Count(Regulator)&&!L.Count(Optics)&&Click(EKeys::Enter),
                TEXT("make a low-power model using the workshop stores")))return;
            Advance();return;
        }
        if(Stage==8)
        {
            const int Row=FindPiece(L.Shelves,Window,{});
            if(!OK(L.Count(Window)==1&&!L.Count(Far)&&Fit.ViewStyle()==2&&IsView(2)&&Row>=0&&
                !FogService::Submit(*V,ETask::SetSight,Primary,2,Row,L.Revision)&&L.Count(Window)==1&&L.Credits==7330,
                TEXT("old glass returns in the freed cell, stale type cannot switch again")))return;
            Photo(TEXT("desk-far"));Tap(EKeys::Down);Tap(EKeys::Enter);Advance();return;
        }
        if(Stage==9)
        {
            if(!OK(Fit.ViewStyle()==0&&IsView(0)&&Fit.RifleStyle()==1&&L.Count(Window)==1&&L.Count(Far)==1&&L.Placed(),
                TEXT("restore open view with both optional items loose")))return;
            Tap(EKeys::Escape);Advance();return;
        }
        if(Stage==10)
        {
            if(!OK(Page==EFogPage::Loadout&&V->FitReady(),TEXT("loadout remains deployable")))return;
            if(!OK(Click(EKeys::F9,OtherPrimary)&&bEditOther&&Choice==Primary,
                TEXT("loadout card selects the empty second mount")))return;
            Advance(101);return;
        }
        if(Stage==101)
        {
            if(!OK(Click(EKeys::K),TEXT("open the empty second mount from the actual modification control")))return;
            Advance();return;
        }
        if(Stage==102)
        {
            if(!OK(Page==EFogPage::Service&&ServicePage==2&&bOtherService&&!Fit.Rank[OtherPrimary]&&Fit.Rank[Primary]==1,
                TEXT("an empty second mount never silently targets the first rifle")))return;
            Tap(EKeys::Escape);Advance();return;
        }
        if(Stage==103)
        {
            if(!OK(Page==EFogPage::Loadout&&bEditOther&&Choice==Primary,TEXT("back preserves the vacant mount")))return;
            Tap(EKeys::Three);Tap(EKeys::G);Advance(11);return;
        }
        if(Stage==11)
        {
            if(!OK(Fit.Rank[Primary]==1&&Fit.Rank[OtherPrimary]==3&&Fit.Details[OtherPrimary]==SpareSpec&&
                Fit.Used()==6&&Fit.OwnsPair(L)&&V->FitReady()&&Ch->Slung&&Ch->SlungModel==OutfitModel(Primary,3,2,1),
                TEXT("depot reserves two real objects and three separate supply units")))return;
            Photo(TEXT("dual-depot"));Tap(EKeys::Y);Advance();return;
        }
        if(Stage==12)
        {
            if(!OK(Fit.bSecondActive&&Fit.Details[Primary]==SpareSpec&&Ch->LinkProp&&Ch->LinkProp->GetStaticMesh()&&((Ch->WornCode>>26)&3)==1,
                TEXT("other mount can be selected in the depot before deployment")))return;
            if(!OK(Click(EKeys::K),TEXT("one click from second weapon to its own service panel")))return;
            Advance(104);return;
        }
        if(Stage==104)
        {
            if(!OK(Page==EFogPage::Service&&ServicePage==2&&!bOtherService&&Fit.PrimaryAt(1)==Primary&&
                Fit.Details[Primary]==SpareSpec&&L.Credits==7330,TEXT("second slot in hand retains original optics and physical slot number")))return;
            Photo(TEXT("desk-secondary"));Tap(EKeys::Escape);Advance();return;
        }
        if(Stage==105)
        {
            if(!OK(Page==EFogPage::Loadout&&Fit.bSecondActive&&!bEditOther,TEXT("exit does not swap or spend")))return;
            Tap(EKeys::Y);Advance(13);return;
        }
        if(Stage==13)
        {
            if(!OK(!Fit.bSecondActive&&Fit.Rank[Primary]==1&&Fit.Details[OtherPrimary]==SpareSpec&&V->FitReady(),
                TEXT("return to original mount without a second withdrawal")))return;
            if(East)
            {
                auto Stock=L;
                const auto Offer=FFogSpec::Magazine(6);
                const auto K=Supply(2,4);
                if(!OK(Stock.Deposit(K,Offer)&&V->Commit(Stock)&&
                    V->Trade(K,FindPiece(L.Shelves,K,Offer),true)&&L.Listings.Num()==1&&
                    L.Listings[0].State==Offer&&L.Credits==7330&&V->FitReady(),
                    TEXT("consigning the mixed spare before departure pays nothing and cannot touch the outfit")))return;
            }
            Tap(EKeys::E);Tap(EKeys::Enter);Advance();return;
        }
        return;
    }
    auto* Run=Fog();if(!Run||!Run->bReady||!PlayerCameraManager)return;
    auto& S=Run->R();auto& W=Run->Player();
    if(Read)
    {
        if(Elapsed<.56f)return;
        if(Stage==0&&!OK(!S.bPractice&&L.Revision==V->Expected+1&&L.Expeditions==2&&L.Returns==1&&
            W.bHasPack&&W.Worn.Rank[Primary]==1&&W.Worn.Rank[OtherPrimary]==3&&W.Worn.Details[OtherPrimary]==SpareSpec&&
            W.Worn.ViewStyle()==0&&W.Worn.RifleStyle()==1&&W.MountedSupply(Primary)==RifleFull&&W.OtherMagazine==RifleFull&&
            W.Worn.Pouches==TArray<int32>{Rifle(0,29)}&&!L.Count(Tool)&&!L.Count(SpareTool)&&!L.Count(RifleFull)&&
            !L.Count(Rifle(0,29))&&!L.Wearing.Num(),TEXT("normal next deployment carries both magazines, sight change and spare once")))return;
        if(Stage==0)
        {
            if(East&&!OK(W.LoadedLayers==PrimaryOrder&&W.OtherLayers==OtherOrder&&W.Worn.LayersAt(0)==PouchOrder,
                TEXT("enter again with the three distinct mixed stacks")))return;
            int TestShell=W.MountedSupply(Primary);
            for(int I=0;I<7;++I)
                if(!OK(Unseat(TestShell,W.LoadedLayers)==0,TEXT("spend one of the first seven standard rounds")))return;
            W.Charge=Rounds(TestShell);W.LoadedType=Family(TestShell);
            Run->EndRound(EFogOutcome::Evacuated);Advance(1);return;
        }
        if(!OK(S.bSaved&&L.Returns==2&&V->Selected.MainShell==Rifle(0,23)&&V->Selected.ReserveShell==RifleFull&&
            L.Count(RifleFull)==1&&L.Count(Rifle(0,23))==1&&(!East||(V->Selected.MainLayers==1162261468LL&&
            V->Selected.ReserveLayers==OtherOrder&&V->Selected.LayersAt(0)==PouchOrder)),TEXT("a second extraction preserves partially spent rounds")))return;
        EndBench();return;
    }
    auto* Motion=Ch->GetCharacterMovement();
    auto Move=[&](const FVector& Place)
    {
        Motion->StopMovementImmediately();
        Ch->SetActorLocation(Place,false,nullptr,ETeleportType::TeleportPhysics);
        Ch->SetActorRotation(FRotator::ZeroRotator);SetControlRotation(FRotator::ZeroRotator);
        Motion->SetMovementMode(MOVE_Walking);
    };
    // Approach the actual opening. On the basin route the motor blocks
    // the old world-X offset behind the consignment test's source case.
    auto ApproachCase=[&](int SourceId)
    {
        const FRotator Face(0,FogStock::Sites[S.MapId][SourceId].Yaw,0);
        Move(Run->Spot(SourceId)+Face.RotateVector(FVector(-124,0,92)));
        Ch->SetActorRotation(Face);SetControlRotation(Face);
    };
    auto Look=[&](int Glass,const TCHAR* Label,double Expected=0.)
    {
        const double Fov=PlayerCameraManager->GetFOVAngle();
        if(!OK(Page==EFogPage::Field&&Ch->bClose&&!Ch->bSingleAim&&Ch->Pose.Focus>.99&&
            IsView(Glass)&&W.Worn.ViewStyle()==Glass&&W.Worn.RifleStyle()==1&&Ch->ActionDistance<.001&&
            FMath::IsNearlyEqual(Fov,Expected>0.?Expected:Glass==2?36.:66.,.75),
            FString::Printf(TEXT("mode %d active first-person view %.2f"),Glass,Fov)))return false;
        const auto Frame=Ch->LinkProp->GetComponentTransform();
        const auto Eye=Ch->LastCam;
        double Error=0;
        for(const double XPos:{-6.1,0.,31.})
        {
            const auto Seen=Ch->LastHeading.UnrotateVector(Frame.TransformPosition(FVector(XPos,0,14.85))-Eye);
            Error=FMath::Max(Error,640.*FMath::Sqrt(FMath::Square(Seen.Y)+FMath::Square(Seen.Z))/
                (FMath::Max(.01,Seen.X)*FMath::Tan(FMath::DegreesToRadians(Fov*.5))));
        }
        UE_LOG(LogTemp,Display,TEXT("VISOR_VIEW %s stage=%d fov=%.2f error1280=%.3f crowd=%.3f camera=%s"),
            Label,Stage,Fov,Error,Ch->Pose.Crowded,*Eye.ToCompactString());
        if(Error>1.)UE_LOG(LogTemp,Warning,TEXT("VISOR_SAMPLE level=%.3f feet=%s actual=%s heading=%s model=%s phase=%.3f"),
            Ch->Pose.EyeLevel,*Ch->FootPoint().ToCompactString(),*Ch->FieldEye().ToCompactString(),
            *Ch->LastHeading.ToCompactString(),*Frame.Rotator().ToCompactString(),Ch->Pose.Phase);
        const auto* Body=Ch->GetMesh();
        auto At=[&](const TCHAR* Bone){return Ch->LastHeading.UnrotateVector(Body->GetSocketLocation(Bone)-Eye);};
        const bool LeftArm=Ch->Pose.HandSide<0;
        UE_LOG(LogTemp,Display,TEXT("VISOR_JOINT a=%s h=%s eye=%s basis=%s"),
            *At(LeftArm?TEXT("Arm_L"):TEXT("Arm_R")).ToCompactString(),*At(LeftArm?TEXT("Hand_L"):TEXT("Hand_R")).ToCompactString(),
            *At(TEXT("Head")).ToCompactString(),*Ch->LastHeading.UnrotateVector(Frame.GetLocation()-Eye).ToCompactString());
        if(!OK(Error<2.0,FString::Printf(TEXT("framing error for %s at reference width %.2fpx"),Label,Error)))return false;
        if(Glass&&Ch->SightMaterial)
        {
            const auto Aim=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("Aim"));
            const auto EyeBox=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("EyeBox"));
            if(!OK(EyeBox.B>.98f&&FMath::Abs(Aim.R)<.02f&&FMath::Abs(Aim.G)<.02f&&
               Aim.B==(Glass==2?1.f:0.f),FString::Printf(TEXT("lit reticle centered on glass for %s at %.3f %.3f level %.3f"),
               Label,Aim.R,Aim.G,EyeBox.B)))return false;
        }
        if(!OK(Glass?(Ch->SightGlass&&Ch->SightGlass->IsVisible()&&Ch->SightMaterial&&
               Ch->SightGlass->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&
               FVector::Dist(Ch->SightGlass->GetComponentLocation(),Frame.TransformPosition(FVector(Glass==2?-2.93:-1.49,0,14.85)))<.2)
               :(!Ch->SightGlass||!Ch->SightGlass->IsVisible()),TEXT("optical plane follows the equipped lens, irons remain clear")))return false;
        Photo(Label);return true;
    };
    const int Id=Stage<7?11:27;
    if(Stage==0)
    {
        if(Elapsed<.59f)return;
        if(!OK(S.MapId==int(East)&&W.bHasPack&&W.bEquipped&&W.bMagazine&&!S.bPractice&&L.Count(Window)==1&&L.Count(Far)==1&&
            S.Cache(11)&&S.Cache(27)&&S.Cache(11)->StockCount(Window)==1&&S.Cache(27)->StockCount(Far)==1,
            TEXT("physical supplies on the map separate from unopened warehouse units")))return;
        if(!OK(L.Count(Tool)==0&&L.Count(SpareTool)==0&&L.Count(RifleFull)==0&&W.Worn.Rank[OtherPrimary]==3&&
            W.Worn.Details[OtherPrimary]==SpareSpec&&W.OtherMagazine==RifleFull&&Ch->Slung&&Ch->SlungMagazine&&
            W.Worn.Pouches==TArray<int32>{RifleFull},TEXT("departure withdraws two pieces and three supplies exactly once")))return;
        for(int I=1;I<S.Runners.Num();++I)
        {
            auto& Other=S.Runners[I];
            if(Other.Pilot.IsValid())Other.Pilot->StopRace();
            if(Other.Body.IsValid())Other.Body->SetActorEnableCollision(false);
            Other.Outcome=EFogOutcome::Lost;
        }
        KitOrigin=Ch->GetActorLocation();
        Move(KitOrigin);
        Inject(EKeys::RightMouseButton,true);Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<.7f)return;
        if(!Look(0,TEXT("open")))return;
        Advance(51);return;
    }
    if(Stage>=51&&Stage<=56)
    {
        // Send the very same coalesced diagonal motion through the actual input
        // path once per fitted sight, after the screenshot has been consumed.
        const int Glass=(Stage-51)/2;
        if(Stage%2)
        {
            bCaptured=true;
            KitMin=GetControlRotation().Yaw;KitPeak=GetControlRotation().Pitch;
            InjectLook(80,40,8);Advance();return;
        }
        if(Elapsed<.16f)return;
        const double X=FMath::FindDeltaAngleDegrees(double(KitMin),GetControlRotation().Yaw);
        const double Y=FMath::FindDeltaAngleDegrees(double(KitPeak),GetControlRotation().Pitch);
        const double Target=Sensitivity*(Glass==2?4.36:8.72);
        if(!OK(FMath::Abs(X-Target)<.04&&FMath::Abs(Y-.5*Target)<.04&&RemainingLook.IsNearlyZero(),
            FString::Printf(TEXT("lens %d diagonal mouse travel %.3f / %.3f degrees"),Glass,X,Y)))return;
        bCaptured=false;
        Move(KitOrigin);
        if(!Glass)SetViewDegrees(110);
        Advance(!Glass?49:Glass==1?14:19);return;
    }
    if(Stage==49)
    {
        if(Elapsed<.21f||!Look(0,TEXT("iron-wide"),95.7263))return;
        SetViewDegrees(70);Advance();return;
    }
    if(Stage==50)
    {
        if(Elapsed<.21f||!Look(0,TEXT("iron-narrow"),56.9078))return;
        SetViewDegrees(80);Advance(2);return;
    }
    if(Stage==2)
    {
        Tap(EKeys::H);Tap(EKeys::LeftShift);Advance();return;
    }
    if(Stage==3)
    {
        if(Elapsed<.83f)return;
        if(!OK(Ch->Stance==ERidgeStance::Low&&Ch->Pose.HandSide<0,TEXT("left and crouched"))||
            !Look(0,TEXT("low")))return;
        Advance();return;
    }
    if(Stage==4)
    {
        Inject(EKeys::RightMouseButton,false);Tap(EKeys::H);Tap(EKeys::LeftShift);Advance();return;
    }
    if(Stage==5||Stage==7)
    {
        if(Elapsed<.59f)return;
        ApproachCase(Id);
        if(!OK(!S.Cache(Id)->bSearched&&Run->Near(W)==Id,FString::Printf(TEXT("the source box %d is physically reachable"),Id)))return;
        Hotkey(EKeys::F);
        if(!OK(W.Activity==EFogActivity::Search,TEXT("a source requires a timed search")))return;
        Advance();return;
    }
    if(Stage==6||Stage==8)
    {
        if(W.Activity==EFogActivity::Search)return;
        const int K=Stage==6?Window:Far;
        if(!OK(S.Cache(Id)->bSearched&&Run->CollectExtra(Id,K,false)&&!S.Cache(Id)->StockCount(K)&&
            !Run->CollectExtra(Id,K,false)&&W.Spares.Contains(K)&&FindPiece(W.Layout,K,{})>=0,
            TEXT("take exactly one item; the box really empties and a retry cannot duplicate")))return;
        if(!OK(Page==EFogPage::Transfer,TEXT("search stays in the physical inventory until closed")))return;
        Hotkey(EKeys::G);
        if(Stage==8)Move(KitOrigin);
        Advance();return;
    }
    if(Stage==9)
    {
        if(Elapsed<.55f)return;
        Tap(EKeys::Tab);Tap(EKeys::L);Tap(EKeys::Three);Tap(EKeys::D);Tap(EKeys::Down);
        Advance();return;
    }
    if(Stage==10||Stage==15)
    {
        const int Pick=Stage==10?1:2;
        if(!OK(Page==EFogPage::Service&&ServicePage==2&&bSightPage&&ServicePick==Pick&&ServiceTile>=0&&
            W.Layout[ServiceTile].Kind==LensKind(Pick)&&Click(EKeys::Enter),
            TEXT("install a searched optic via the live field control")))return;
        Advance();return;
    }
    if(Stage==11||Stage==16)
    {
        const bool Second=Stage==16;
        if(!OK(W.Worn.ViewStyle()==(Second?2:1)&&IsView(Second?2:1)&&
            Algo::Count(W.Spares,Window)==(Second?2:0)&&Algo::Count(W.Spares,Far)==(Second?0:1)&&
            W.Worn.Details[OtherPrimary]==SpareSpec&&L.Count(Window)==1&&L.Count(Far)==1,
            TEXT("field sight and mounted mesh update immediately, original glass returns once")))return;
        SelectService(2,Second?1:0);
        if(!OK(ServiceKey(EKeys::Enter)&&W.Worn.ViewStyle()==(Second?1:0)&&IsView(Second?1:0)&&
            Algo::Count(W.Spares,Window)==1&&Algo::Count(W.Spares,Far)==1&&
            L.Count(Window)==1&&L.Count(Far)==1,
            TEXT("field service restores exact optic ownership without touching the locker")))return;
        // Also retain the whole-weapon exchange regression with both sights.
        const auto Prior=W.Worn.Details[Primary];
        FFogSpec Found;Found.Mod=1;Found.Sight=Second?2:1;
        const FFogTile Whole(Tool,INDEX_NONE,false,Found);
        ApproachCase(27);
        auto* Source=S.Cache(27);
        Source->AddExtra(Tool,Found);
        if(!OK(Run->Near(W)==27&&Run->ChangeWear(Tool,27,false,INDEX_NONE,nullptr,false,&Whole,Primary)&&
            W.Worn.Details[Primary]==Found&&W.Worn.Details[OtherPrimary]==SpareSpec&&
            (Source->HasExtra(Tool,Prior)||(Source->Rank(Primary)==1&&Source->Rating.Details[Primary]==Prior))&&
            !Source->HasExtra(Tool,Found)&&IsView(Found.Sight),
            TEXT("only whole finds can be swapped, old copy returns to source intact")))return;
        if(Second&&!OK(Run->ReleaseExtra(Far,27,INDEX_NONE,FindPiece(W.Layout,Far,{}))&&!W.Spares.Contains(Far),
            TEXT("the recovered loose spare is put back separately")))return;
        Move(KitOrigin);
        Tap(EKeys::Tab);Tap(EKeys::Tab);Advance();return;
    }
    if(Stage==12||Stage==17)
    {
        Inject(EKeys::RightMouseButton,true);Advance();return;
    }
    if(Stage==13||Stage==18)
    {
        if(Elapsed<.72f)return;
        if(!Look(Stage==13?1:2,Stage==13?TEXT("window"):TEXT("far")))return;
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeSightLight"))){Advance(Stage==13?53:55);return;}
        Subtest=Stage==13?1:2;Advance(410);return;
    }
    if(Stage>=410&&Stage<=413)
    {
        auto* Card=FindObjectFast<UStaticMeshComponent>(Run,TEXT("LensTestCard"));
        if(!Card)
        {
            auto* Ink=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_ServiceIndicator.M_ServiceIndicator"));
            auto* PlateMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
            if(!OK(Ink&&PlateMesh,TEXT("optical contrast target available")))return;
            Card=NewObject<UStaticMeshComponent>(Run,TEXT("LensTestCard"));
            Card->SetMobility(EComponentMobility::Movable);
            Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);Card->SetGenerateOverlapEvents(false);
            Card->SetCanEverAffectNavigation(false);Card->SetCastShadow(false);Card->SetAffectDistanceFieldLighting(false);
            Card->SetStaticMesh(PlateMesh);Card->SetMaterial(0,UMaterialInstanceDynamic::Create(Ink,Card));
            Card->SetWorldScale3D(FVector(.02,2.,2.));Card->RegisterComponent();
        }
        auto* Ink=Cast<UMaterialInstanceDynamic>(Card->GetMaterial(0));
        if(!Ink||!Run->Sun.IsValid()||!Run->Fill.IsValid()||!Run->Valley.IsValid()||!Run->Horizon.IsValid())
        {OK(false,TEXT("lighting test requires both lights, atmosphere and horizon"));return;}
        if(Stage==413)
        {
            // Leave the authored sky and weather in charge after each pass.
            Run->SceneBlend=-1.f;
            if(Elapsed<.24f)return;
            const auto Corner=Subtest==1?FVector(0.,1.91,1.66):FVector(0.,1.85,1.85);
            Ch->UpdateGlass(Ch->LastCam+Ch->LinkProp->GetComponentQuat().RotateVector(Corner));
            const auto Diagonal=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("EyeBox"));
            Ch->UpdateGlass(Ch->LastCam);
            if(!OK(Diagonal.B<.01f,TEXT("diagonal displacement beyond lens extinguishes the whole reticle")))return;
            for(const auto D:{FVector(0,1,0),FVector(0,0,1),FVector(0,-.707,-.707)})
            {
                const auto Offset=Ch->LastHeading.RotateVector(D);
                Ch->UpdateGlass(Ch->LastCam+Offset*.72);
                const auto Mark=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("Aim"));
                const auto Near=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("EyeBox"));
                Ch->UpdateGlass(Ch->LastCam+Offset*5.);
                const auto Rim=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("EyeBox"));
                Ch->UpdateGlass(Ch->LastCam);
                if(!OK(FMath::Abs(Mark.R)+FMath::Abs(Mark.G)>.23f&&Near.B>.97f&&Rim.B<.01f,
                    FString::Printf(TEXT("lens %d parallax and rim opacity %.3f %.3f %.3f"),Subtest,Mark.R,Mark.G,Rim.B)))return;
            }
            if(Subtest==2)Require(IsView(2),TEXT("completed both contrast and low light passes"));
            Advance(Subtest==1?53:55);return;
        }
        Card->SetWorldLocation(Ch->LastCam+FVector(350.,0.,0.));
        Card->SetVisibility(Stage!=412);
        const float Level=Stage==410?3.5f:.001f;
        Ink->SetVectorParameterValue(TEXT("Condition"),FLinearColor(Level,Level,Level));
        if(Stage==412)
        {
            // Isolated low-light proxy on the same level, never saved to the map.
            Run->Sun->SetIntensity(.055f);Run->Fill->SetIntensity(.012f);Run->Horizon->SetIntensity(.021f);
            Run->Valley->SetFogInscatteringColor(FLinearColor(.008f,.014f,.026f));
            Run->Valley->SetDirectionalInscatteringColor(FLinearColor(.002f,.004f,.008f));
        }
        if(Elapsed<.65f)return;
        if(!Look(Subtest,*FString::Printf(TEXT("contrast-%d-%d"),Subtest,Stage-410)))return;
        Advance();return;
    }
    if(Stage==14)
    {
        const auto Across=Ch->LastHeading.RotateVector(FVector::RightVector);
        Ch->UpdateGlass(Ch->LastCam+Across*.8);
        const auto NearAim=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("Aim"));
        const auto NearBox=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("EyeBox"));
        Ch->UpdateGlass(Ch->LastCam+Across*4.);
        const auto Outside=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("Aim"));
        const auto OutsideBox=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("EyeBox"));
        Ch->UpdateGlass(Ch->LastCam);
        if(!OK(NearAim.R>.26f&&NearAim.R<.47f&&NearBox.B>.98f&&Outside.R>1.f&&OutsideBox.B<.01f,
            FString::Printf(TEXT("reticle moves across glass and disappears outside aperture %.3f %.3f %.3f %.3f"),
                NearAim.R,NearBox.B,Outside.R,OutsideBox.B)))return;
        Inject(EKeys::RightMouseButton,false);
        Tap(EKeys::Tab);Tap(EKeys::L);Tap(EKeys::Three);Tap(EKeys::D);Tap(EKeys::Down);
        Advance();return;
    }
    if(Stage==19)
    {
        Tap(EKeys::H);Tap(EKeys::LeftShift);Advance();return;
    }
    if(Stage==20)
    {
        if(Elapsed<.8f)return;
        if(!Look(2,TEXT("far-low")))return;
        Advance();return;
    }
    if(Stage==21)
    {
        Inject(EKeys::RightMouseButton,false);Tap(EKeys::Z);Advance();return;
    }
    if(Stage==22)
    {
        if(Elapsed<1.2f)return;
        Inject(EKeys::RightMouseButton,true);Advance();return;
    }
    if(Stage==23)
    {
        if(Elapsed<.7f)return;
        if(!OK(Ch->Pose.Prone>.9f,TEXT("prone view is stable"))||!Look(2,TEXT("prone")))return;
        Advance();return;
    }
    if(Stage==24)
    {
        SetControlRotation(FRotator(27,0,0));Advance();return;
    }
    if(Stage==25)
    {
        if(Elapsed<.66f)return;
        if(!OK(Ch->Pose.Prone>.9f&&Ch->LastHeading.Pitch>25,TEXT("prone looking up"))||!Look(2,TEXT("prone-high")))return;
        // A frame request renders at the end of the tick. Do not reset
        // the camera in the tick whose sight alignment we just measured.
        Advance(225);return;
    }
    if(Stage==225)
    {
        Inject(EKeys::RightMouseButton,false);Tap(EKeys::Z);SetControlRotation(FRotator::ZeroRotator);Advance(26);return;
    }
    if(Stage==26)
    {
        if(Elapsed<1.3f)return;
        SetControlRotation(FRotator(-32,0,0));Inject(EKeys::RightMouseButton,true);Advance();return;
    }
    if(Stage==27)
    {
        if(Elapsed<.82f)return;
        if(!OK(Ch->Pose.Prone<.1f&&Ch->LastHeading.GetNormalized().Pitch<-30,TEXT("looking down on foot"))||
            !Look(2,TEXT("tilt-down")))return;
        Advance(227);return;
    }
    if(Stage==227)
    {
        SetControlRotation(FRotator(5,0,0));Inject(EKeys::D,true);Advance(28);return;
    }
    if(Stage==28)
    {
        if(Elapsed<.37f)return;
        if(!OK(Ch->GetVelocity().Size2D()>40,TEXT("moving laterally under keyboard input"))||!Look(2,TEXT("step")))return;
        Advance(228);return;
    }
    if(Stage==228)
    {
        Inject(EKeys::D,false);Inject(EKeys::RightMouseButton,false);SetControlRotation(FRotator::ZeroRotator);
        if(Ch->Pose.HandSide<0.f)Tap(EKeys::H);
        Advance(40);return;
    }
    if(Stage==40)
    {
        if(Elapsed<.64f)return;
        if(!OK(W.Charge==30&&W.Worn.Pouches==TArray<int32>{RifleFull}&&Ch->MagazineProp&&Ch->MagazineProp->IsVisible()&&
            Ch->Pose.HandSide>0.f&&Ch->Pose.Focus<.01f,TEXT("right hand ready, two real items, lens lowered")))return;
        Move(KitOrigin);Advance(38);return;
    }
    if(Stage==38)
    {
        if(Elapsed<.34f)return;
        Run->Pulse(0);
        if(!OK(W.Charge==29,TEXT("ordinary action establishes the partial item in hand")))return;
        if(!OK(Ch->FlameMesh&&Ch->FlameMesh->IsVisible()&&Ch->FlameLight&&Ch->FlameLight->IsVisible()&&
            Ch->FlameMesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&
            FVector::Dist(Ch->SignalPoint(),Ch->FlameMesh->GetComponentLocation())<.001,
            TEXT("accepted shot produces light and nonblocking geometry at the real muzzle")))return;
        Photo(TEXT("bloom"));Advance(39);return;
    }
    if(Stage==39)
    {
        if(GFrameCounter==Ch->FlameFrame+1)Photo(TEXT("bloom-one"));
        if(GFrameCounter==Ch->FlameFrame+2)Photo(TEXT("bloom-two"));
        if(Elapsed<.14f)return;
        if(!OK(!Ch->FlameMesh->IsVisible()&&!Ch->FlameLight->IsVisible(),
            TEXT("the brief muzzle effect clears without a second input")))return;
        Tap(EKeys::R);Advance(45);return;
    }
    if(Stage==45)
    {
        if(Elapsed<.48f)return;
        if(!OK(!W.MagPass.bFromEmpty&&Ch->Pose.BoltPhase<0.f&&W.Activity==EFogActivity::Charge&&Ch->Pose.ReloadPhase>.3f&&Ch->Pose.ReloadPhase<.5f&&
            W.Charge==29&&W.Worn.Pouches==TArray<int32>{RifleFull},TEXT("starting the animation spends nothing")))return;
        Tap(EKeys::F);Advance(46);return;
    }
    const auto Seated=[&]()
    {
        const auto Parent=Ch->LinkProp->GetComponentTransform();
        const auto Unit=Ch->MagazineProp->GetComponentTransform();
        return Ch->MagazineProp->IsVisible()&&
            Unit.GetLocation().Equals(Parent.TransformPosition(FVector(8.23,0,-1.75)),.03)&&
            Unit.GetRotation().Equals(Parent.GetRotation(),.0001);
    };
    if(Stage==46)
    {
        if(Elapsed<.41f)return;
        if(!OK(W.OtherMagazine==RifleFull&&W.Worn.Details[OtherPrimary]==SpareSpec&&W.Activity==EFogActivity::None&&W.Charge==29&&W.Worn.Pouches==TArray<int32>{RifleFull}&&
            Ch->Pose.ReloadPhase<0&&Seated(),TEXT("F cancels and restores the visible original without duplication")))return;
        Subtest=0;KitPeak=0;KitMin=0;KitHand=Ch->LinkProp->GetComponentTransform();
        Advance(41);return;
    }
    if(Stage>=41&&Stage<=44)
    {
        const auto& Pose=Ch->Pose;
        const auto Model=Ch->LinkProp->GetComponentTransform();
        const auto Item=(Ch->Pose.ReloadPhase>=.62f&&Ch->Pose.ReloadPhase<.9f&&Ch->HandMagazine?Ch->HandMagazine:Ch->MagazineProp)->GetComponentTransform();
        const auto Off=Ch->GetMesh()->GetSocketLocation(TEXT("Hand_L"));
        const auto Delta=FMath::Max(.001f,GetWorld()->GetDeltaSeconds());
        const double Speed=FVector::Dist(Model.GetLocation(),KitHand.GetLocation())/Delta;
        KitHand=Model;
        KitPeak=FMath::Max(KitPeak,float(Speed));
        const auto Fov=PlayerCameraManager->GetFOVAngle();
        const float T=Pose.ReloadPhase;
        const double Gap=FVector::Dist(Off,Item.TransformPosition(FVector(-6.4,-3.7,-5.9)));
        const double Apart=FVector::Dist(Item.GetLocation(),Model.TransformPosition(FVector(8.23,0,-1.75)));
        // The free hand must separate from the old shell between these two grips.
        if((T>=.44f&&T<.50f)||(T>=.625f&&T<=.70f))KitMin=FMath::Max(KitMin,float(Gap));
        UE_LOG(LogTemp,Display,TEXT("VISOR_MOTION st=%d t=%.3f focus=%.3f fov=%.1f phase=%.3f offset=%.2f gap=%.2f frame=%.2f speed=%.2f"),
            Stage,Elapsed,Pose.Focus,Fov,T,Apart,Gap,Delta,Speed);
        if(Stage==41)
        {
            if(Elapsed<.32f)return;
            if(!Seated()){OK(false,TEXT("the ready model has its own item"));return;}
            if(!OK(Ch->GetMesh()->GetMorphTarget(TEXT("Grip_R"))>.97f&&Ch->GetMesh()->GetMorphTarget(TEXT("Cup_L"))>.96f,
                TEXT("right-handed ready pose has a closed and a cupped glove")))return;
            if(!OK(Ch->GetMesh()->GetMorphTarget(TEXT("Wield_R"))>.97f&&Ch->GetMesh()->GetMorphTarget(TEXT("IndexOut_R"))>.97f,
                TEXT("right hand rests its index along the lowered receiver")))return;
            Photo(TEXT("ready"));Inject(EKeys::RightMouseButton,true);Advance();return;
        }
        if(Stage==42)
        {
            if(!bObserved&&Pose.Focus>=.47f&&Pose.Focus<.85f)
            {
                if(!OK(Fov>36.4f&&Fov<80.1f&&Seated(),TEXT("pose and camera travel through intermediate frames")))return;
                bObserved=true;Photo(TEXT("raising"));
            }
            if(Elapsed<.80f)return;
            if(!OK(bObserved&&Pose.Focus>.99f&&FMath::IsNearlyEqual(Fov,36.f,.75f),TEXT("settled before reload")))return;
            {
                const auto Actual=Ch->SightDrift();
                const FRotator Relative=(Ch->WeaponHeading()-Ch->AimHeading()).GetNormalized();
                TGuardValue<float> Time(Ch->Pose.IdleTime,Pose.IdleTime+.71f);
                const double Change=FVector::Dist(Ch->SightDrift(),Actual);
                if(!OK(Change>.003&&Change<.42&&Relative.Equals((Ch->WeaponHeading()-Ch->AimHeading()).GetNormalized(),.001),
                    TEXT("a settled sight breathes with its viewing ray, never sliding the reticle off the lens")))return;
                TGuardValue<float> Steady(Ch->FieldSteadiness,.90f);
                const double BaseDrift=Ch->SightDrift().Size();
                Ch->FieldSteadiness=.22f;
                const double LooseDrift=Ch->SightDrift().Size();
                TGuardValue<float> Effort(Ch->FieldFatigue,1.f);
                if(!OK(BaseDrift>0.&&LooseDrift>BaseDrift*2.&&Ch->SightDrift().Size()>LooseDrift*1.5,
                    TEXT("a less stable weapon and tired arms each increase the apparent arc")))return;
            }
            if(!OK(Ch->GetMesh()->GetMorphTarget(TEXT("IndexOut_R"))<.02f&&Ch->GetMesh()->GetMorphTarget(TEXT("Wield_R"))>.97f,
                TEXT("main index folds into the aimed pose without releasing the grip")))return;
            Inject(EKeys::R,true);Inject(EKeys::R,false);Advance();return;
        }
        if(Stage==43)
        {
            // Track the same model landmarks in screen-height fractions.
            // Art/pose edits must leave the centre of the view readable.
            if(T>=.26f&&T<=.76f)
            {
                int32 ViewX=0,ViewY=0;
                GetViewportSize(ViewX,ViewY);
                FVector2D Tip=FVector2D::ZeroVector,Middle=FVector2D::ZeroVector;
                const bool Visible=ViewY>0&&ProjectWorldLocationToScreen(Model.TransformPosition(FVector(31.,0.,14.85)),Tip)&&
                    ProjectWorldLocationToScreen(Model.TransformPosition(FVector(3.,0.,14.85)),Middle);
                if(T>=.445f&&T<.488f&&!bObserved&&
                    !OK(Visible&&Tip.Y>.465*ViewY&&Middle.Y>.47*ViewY&&Middle.Y<.65*ViewY,
                        TEXT("the tilted receiver clears the target but remains visible during the transfer")))return;
                if(Visible)UE_LOG(LogTemp,Display,TEXT("RELOAD_FRAME phase=%.3f front=%.4f rear=%.4f pitch=%.2f"),
                    T,Tip.Y/ViewY,Middle.Y/ViewY,Model.Rotator().Pitch);
            }
            if(T>=.10f&&T<.18f&&!bObserved)Photo(TEXT("unfocus"));
            if(T>=.25f&&T<.31f)Photo(TEXT("catch"));
            if(!bObserved&&T>=.445f&&T<.488f)
            {
                if(!OK(Ch->bClose&&W.Activity==EFogActivity::Charge&&W.Charge==29&&W.Worn.Pouches==TArray<int32>{RifleFull}&&
                    Pose.Focus<.01f&&FMath::IsNearlyEqual(Fov,80.f,.5f)&&Apart>16.&&Gap<.6,TEXT("hold right, view opens, item rides with the solved hand, inventory unchanged")))return;
                if(!OK(Ch->GetMesh()->GetMorphTarget(TEXT("Cradle_L"))>.97f&&Ch->GetMesh()->GetMorphTarget(TEXT("Grip_L"))<.03f&&Ch->GetMesh()->GetMorphTarget(TEXT("Grip_R"))>.97f&&
                    Ch->GetMesh()->GetMorphTarget(TEXT("Cup_L"))<.03f,TEXT("hand contact changes glove shape on the moving copy")))return;
                bObserved=true;Photo(TEXT("transfer"));
                if(!OK(Ch->GetMesh()->GetMorphTarget(TEXT("IndexOut_R"))>.97f&&Ch->GetMesh()->GetMorphTarget(TEXT("Wield_L"))<.01f,
                    TEXT("main index leaves the guard while the other hand retrieves the magazine")))return;
            }
            if(T>=.542f&&T<.577f)
            {
                if(!OK(W.MagPass.bStored&&!W.MagPass.bDrawn&&!W.bMagazine&&W.Worn.Pouches.Contains(Rifle(0,29))&&
                    W.Worn.Pouches.Contains(RifleFull)&&Ch->GetMesh()->GetMorphTarget(TEXT("Grip_L"))<.2f&&Ch->GetMesh()->GetMorphTarget(TEXT("Cradle_L"))<.2f&&Gap>3.,
                    TEXT("open hand leaves the retained shell while both magazines are in the chest rig")))return;
                Photo(TEXT("release"));
            }
            if(T>=.658f&&T<.71f)Photo(TEXT("back"));
            if(T>=.80f&&T<.86f)Photo(TEXT("seat"));
            if(Elapsed<1.94f)return;
            if(!OK(bObserved&&KitMin<.6f&&Seated()&&W.Charge==30&&W.Worn.Pouches==TArray<int32>{Rifle(0,29)}&&
                W.Activity==EFogActivity::None&&T<0&&Ch->bClose&&IsView(2),
                TEXT("commit once, return the old item to the rig and recover the held view"))||!Look(2,TEXT("recover")))return;
            Inject(EKeys::RightMouseButton,false);KitMin=0;Advance();return;
        }
        if(!bObserved&&Pose.Focus>.15f&&Pose.Focus<.58f){Photo(TEXT("lowering"));bObserved=true;}
        if(Elapsed<.68f)return;
        if(!OK(bObserved&&Pose.Focus<.001f&&FMath::IsNearlyEqual(Fov,80.f,.2f)&&Seated()&&KitPeak<315.f&&
            W.Charge==30&&W.Worn.Pouches==TArray<int32>{Rifle(0,29)},
            FString::Printf(TEXT("normal release eases out, no doubled transaction, max travel %.2f"),KitPeak)))return;
        SetViewDegrees(70);Inject(EKeys::RightMouseButton,true);Advance(47);return;
    }
    if(Stage==47)
    {
        if(Elapsed<.8f)return;
        if(!Look(2,TEXT("fov-narrow"),30.34059))return;
        SetViewDegrees(110);Advance();return;
    }
    if(Stage==48)
    {
        if(Elapsed<.34f)return;
        if(!Look(2,TEXT("fov-wide"),57.88637))return;
        Inject(EKeys::RightMouseButton,false);
        SetViewDegrees(105);CompassSetting(true);Advance(29);return;
    }
    if(Stage==29)
    {
        if(Elapsed<.6f)return;
        const int StoredView=FindPiece(W.Layout,Window,{});
        FString Why;
        const auto Before=W.Layout;
        if(!OK(!FogService::InField(*Run,false,StoredView,Why)&&Before==W.Layout&&W.Worn.ViewStyle()==2,
            TEXT("cannot mount a lens in a vest plate socket")))return;
        auto Original=W;
        FFogGrid FilledGrid(BagWidth,Ch->Pack()->Capacity);
        if(!OK(StoredView>=0&&Run->FitBag(W,FilledGrid)&&FilledGrid.Tiles==W.Layout,TEXT("physical bag before capacity check")))return;
        const int Filler=Supply(0,1,true);
        while(FilledGrid.Insert(Filler))W.Spares.Add(Filler);
        W.Layout=FilledGrid.Tiles;Run->ApplyCargo(W);
        const auto Spares=W.Spares;
        if(!OK(FilledGrid.Used()==FilledGrid.Capacity&&!FogService::InField(*Run,false,INDEX_NONE,Why,true)&&
            Why.Contains(TEXT("背包"))&&W.Spares==Spares&&W.Layout==FilledGrid.Tiles&&W.Worn.ViewStyle()==2&&IsView(2),
            TEXT("a full bag blocks removal without losing the model or contents")))return;
        const FFogTile Chosen=FilledGrid.Tiles[StoredView];
        if(!OK(FogService::InField(*Run,false,StoredView,Why,true)&&W.Worn.ViewStyle()==1&&IsView(1)&&
            W.Layout[StoredView].Kind==Far&&W.Layout[StoredView].Cell==Chosen.Cell&&
            !FogService::Refit(*Run,Primary,FFogGunTarget::Glass,&Chosen,Why)&&W.Worn.ViewStyle()==1&&
            FogService::InField(*Run,false,StoredView,Why,true)&&W.Worn.ViewStyle()==2&&IsView(2)&&
            W.Spares.Num()==Spares.Num()&&Algo::Count(W.Spares,Window)==Algo::Count(Spares,Window)&&
            Algo::Count(W.Spares,Far)==Algo::Count(Spares,Far)&&W.Layout==FilledGrid.Tiles,
            TEXT("two full-bag swaps restore every cell, rejecting a stale repeat")))return;
        W=MoveTemp(Original);
        if(East)
        {
            // Four penetrators followed by eight standard rounds. The other
            // rifle and pocket have different underlying rounds at equal top.
            W.LoadedLayers=PrimaryOrder; W.OtherLayers=OtherOrder; W.Worn.SetLayers(0,PouchOrder);
            if(!OK(CountOf(W.MountedSupply(Primary),W.LoadedLayers,1)==19&&
                CountOf(W.OtherMagazine,W.OtherLayers,2)==26&&CountOf(W.Worn.Pouches[0],W.Worn.LayersAt(0),1)==24,
                TEXT("three physical magazine orders before evacuation")))return;
        }
        Run->ApplyCargo(W);
        V->Expected=L.Credits;
        Run->EndRound(EFogOutcome::Evacuated);Advance();return;
    }
    if(Stage==30)
    {
        const int Paid=East?72:0,Snapshot=L.Revision;
        if(!OK(S.MarketIncome==Paid&&L.Listings.IsEmpty()&&L.Credits==V->Expected+S.Bonus+Paid&&
            Run->Settle()&&L.Credits==V->Expected+S.Bonus+Paid&&L.Revision==Snapshot,
            TEXT("the exchange pays for the actual mixed rounds exactly once at extraction")))return;
        if(!OK(S.bSaved&&Receipt(),TEXT("withdrawn gear and cargo are returned once after the controlled exit")))return;
        EndBench();
    }
}
#endif
