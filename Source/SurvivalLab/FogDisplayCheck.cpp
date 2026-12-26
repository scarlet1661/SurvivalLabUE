#include "RidgeController.h"
#include "FogKeyHints.h"
#include "FogStockModels.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogGoal.h"
#include "FogContractChoice.h"
#include "FogPoint.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "Sound/SoundWave.h"
#include "FogPointerCheck.h"
#include "Components/SceneCaptureComponent2D.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/PointLight.h"
#include "Engine/Texture2D.h"
#include "Components/LightComponent.h"
#include "EngineUtils.h"
#include "PhysicsEngine/BodySetup.h"
#include "Misc/PackageName.h"
#if !UE_BUILD_SHIPPING
#include "Components/DirectionalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "ProceduralMeshComponent.h"
#endif

#if !UE_BUILD_SHIPPING
// Uses normal input routing into the Canvas hotspots. No desktop input,
// profile access or synthetic item grants. A seeded practice session uses
// the real equipment cache at the western arrival point.
void ARidgeController::DisplayBench()
{
    using namespace FogProbe;
    auto* V=Voyage();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    auto* Ch=Runner();
    // In the live key-binding drill, waiting 180 ms after every key made the
    // result depend on surviving a second ambush. Still allow >=2 UI frames,
    // and keep all damage, navigation, visibility and end-state checks live.
    const bool KeyDrill=Stage>=3801&&Stage<=3912;
    if(!V||!H||!Ch||bChangingWorld||Stage==9999||Elapsed<(KeyDrill?.066f:.18f))return;
    auto Check=[&](bool OK,const FString& What)
    {
        Require(OK,What);
        if(!OK)EndBench();
        return OK;
    };
    auto Press=[&](FKey K){Inject(K,true);Inject(K,false);};
    const bool ReadCheck=FParse::Param(FCommandLine::Get(),TEXT("RidgeReadCheck"))&&
        FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))&&V->SlotName(0).StartsWith(TEXT("Test_Fog_"));
    auto Physical=[&](FVector2D Point){return Point*H->Scale+FVector2D(H->Left,H->Top);};
    auto Click=[&](FKey K,int Item=-1,bool Nav=false)
    {
        for(const auto& B:H->Buttons)
        {
            if(B.Key!=K||B.bNav!=Nav||B.Index!=Item)continue;
            const auto P=Physical(B.P+B.Size*.5);
            const bool Down=ProbePointer(GetWorld(),P,EProbe::Down,P);
            const bool Up=ProbePointer(GetWorld(),P,EProbe::Up,P);
            return Check(Down&&Up,FString::Printf(TEXT("one mouse down/up: %s stage=%d capture=%d"),*K.ToString(),Stage,int(GetWorld()->GetGameViewport()->GetMouseCaptureMode())));
        }
        return Check(false,FString::Printf(TEXT("missing control %s item=%d stage=%d page=%d"),*K.ToString(),Item,Stage,int(Page)));
    };
    auto Drag=[&](FVector2D A,FVector2D B)
    {
        return ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A)&&
               ProbePointer(GetWorld(),B,EProbe::Up,B);
    };
    auto Frame=[&](bool OK,const TCHAR* Name,int32 NextStage=INDEX_NONE)
    {
        if(!Check(OK,Name))return;
        for(const auto& B:H->Buttons)
        {
            if(B.P.X<-.1||B.P.Y<-.1||B.Size.X<1||B.Size.Y<1||
               B.P.X+B.Size.X>H->Width+.1||B.P.Y+B.Size.Y>H->Height+.1)
            {
                Check(false,FString::Printf(TEXT("control outside frame %s %s"),Name,*B.Key.ToString()));return;
            }
        }
        if(!Check(GetWorld()->GetGameViewport()&&!GetWorld()->GetGameViewport()->EngineShowFlags.Wireframe,TEXT("ordinary shaded view")))return;
        TakeFrame(Name);Advance(NextStage);
    };
#include "FogScreenCheck.inl"
    if(!InFog())
    {
        if(Stage==0&&Elapsed<.69f)return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFaultAudit"))&&V->Expected==3047)
        {
            if(!Check(Page==EFogPage::Depot&&!bStartDepot&&V->Ledger.Revision==0&&V->Slot<0&&
                GetWorld()->GetMapName().EndsWith(TEXT("Fogline")),TEXT("fault return reached action base without changing rehearsal stock")))return;
            TakeFrame(TEXT("ui-25-recovered-base"));Advance(3048);V->Expected=0;return;
        }
        if(Stage==3048){EndBench();return;}
        if(Stage==0&&H->PendingDisplays.Num())
        {
            if(Elapsed>6.f)
            {
                for(auto& Lens:H->PendingDisplays)for(auto& Ref:Lens->ShowOnlyComponents)
                    if(!Ref.IsValid()||!Ref->GetSceneProxy())UE_LOG(LogTemp,Error,TEXT("DISPLAY_WAIT %s"),*GetNameSafe(Ref.Get()));
                Check(false,TEXT("render proxies failed to arrive"));
            }
            return;
        }
        #include "FogTabsCheck.inl"
        #include "FogHintCheck.inl"
        #include "FogSurfaceCheck.inl"
        #include "FogFabCheck.inl"
        #include "FogHomeCheck.inl"
#include "FogReadCheck.inl"
        switch(Stage)
        {
        case 0:
            if(!Check(Page==EFogPage::Depot&&V->Slot<0&&V->Ledger.Revision==0&&!bCaptured,TEXT("fresh isolated desktop-free display proof")))return;
            if(!Check(H->DispatchFont&&H->Symbols&&H->TideChart&&H->ReadoutFalloff&&H->RidgePlan&&H->BasinPlan&&H->RackSurface&&H->CloseSurface&&H->Rack&&H->Samples.Num()==185&&Dispatch::SourceCells==117&&UE_ARRAY_COUNT(Dispatch::Names)==117&&H->Views.Num()==4&&H->DetailLens,TEXT("all cooked display assets resolved")))return;
            for(int J=0;J<UE_ARRAY_COUNT(Dispatch::PrimaryCells);++J)
            {
                const int Source=Dispatch::PrimaryCells[J];
                const auto* Bare=H->Samples[Source].Get();
                if(!Check(Bare&&Bare->GetAttachChildren().IsEmpty(),FString::Printf(TEXT("bare rack %d has no phantom magazine"),Source)))return;
                for(int Form=0;Form<2;++Form)
                {
                    const auto* Loaded=H->Samples[117+2*J+Form].Get();
                    const auto* Shell=Loaded&&Loaded->GetAttachChildren().Num()==1?
                        Cast<UStaticMeshComponent>(Loaded->GetAttachChildren()[0]):nullptr;
                    if(!Check(Shell&&Loaded->GetStaticMesh()==Bare->GetStaticMesh()&&
                        Shell->GetStaticMesh()==H->Samples[Source>=113&&Source<=115?116:Form?91:22]->GetStaticMesh()&&
                        Shell->GetRelativeLocation().Equals(FRidgePose::MagazineHome(),.01),
                        FString::Printf(TEXT("one matched magazine rack %d form %d"),Source,Form)))return;
                }
            }
            // Check the displayed mesh, not just an FBX on disk. A stale asset
            // can still pass a non-empty thumbnail check after a stock update.
            struct FToolSize { int Id; const TCHAR* Name; double Long,Short; };
            for(const auto& Tool : {FToolSize{3,TEXT("SM_PrismCell"),11.62,7.},
                                    FToolSize{5,TEXT("SM_Porcelain"),23.,9.3},
                                    FToolSize{6,TEXT("SM_DawnQuartz"),22.3,4.94}})
            {
                const UStaticMesh* Mesh=H->Samples[Tool.Id]?H->Samples[Tool.Id]->GetStaticMesh():nullptr;
                if(!Check(Mesh&&Mesh->GetName()==Tool.Name,TEXT("correct utility mesh in stock slot ")+FString(Tool.Name)))return;
                if(Tool.Id==6)
                {
                    // Reimport keeps previous material slots. Check the one rendered section.
                    const auto* Data=Mesh->GetRenderData();
                    if(!Check(Data&&Data->LODResources.Num()&&Data->LODResources[0].Sections.Num()==1,
                        TEXT("the IC model has one physical section")))return;
                    const auto* Skin=Mesh->GetMaterial(Data->LODResources[0].Sections[0].MaterialIndex);
                    if(!Check(Skin&&Skin->GetName()==TEXT("M_HarbourSilica"),
                        TEXT("IC atlas uses the textured thermal pack and keeps slot six")))return;
                }
                const FVector Size=Mesh->GetBoundingBox().GetSize();
                if(!Check(FMath::Abs(Size.GetMax()-Tool.Long)<.4&&FMath::Abs(Size.GetMin()-Tool.Short)<.4,
                    FString::Printf(TEXT("stock tool %s measured cm %s"),Tool.Name,*Size.ToCompactString())))return;
            }
            for(auto* Key:{TEXT("fasten"),TEXT("loosen"),TEXT("clasp"),TEXT("place")})
                if(!Check(Ch->Sounds.FindRef(Key)!=nullptr,TEXT("live outfit foley ")+FString(Key)))return;
            for(int I=-1;I<H->Views.Num();++I)
            {
                auto* Target=I<0?H->Rack.Get():H->Views[I].Get();
                if(I<0)
                {
                    // ReadPixels on the floating-point atlas normalizes the entire
                    // rack to its brightest glint. Inspect the actual inventory
                    // material after its exposure, film curve and coverage instead.
                    if(!Check(Target&&H->RackSurface&&H->RackSurface->K2_GetTextureParameterValue(TEXT("Capture"))==Target,
                        TEXT("inventory material uses this live stock atlas")))return;
                    auto* Display=NewObject<UTextureRenderTarget2D>(this);
                    Display->ClearColor=FLinearColor::Black;
                    Display->InitCustomFormat(Target->SizeX,Target->SizeY,PF_B8G8R8A8,false);
                    Display->UpdateResourceImmediate(true);
                    UKismetRenderingLibrary::DrawMaterialToRenderTarget(this,Display,H->RackSurface);
                    Target=Display;
                }
                TArray<FColor> Pixels;
                if(!Check(Target&&Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels)&&Pixels.Num()==Target->SizeX*Target->SizeY,TEXT("capture readable")))return;
                const int N=I<0?Dispatch::Side:1;
                for(int A=0;A<(I<0?H->Samples.Num():1);++A)
                {
                    const int W=Target->SizeX/N,D=Target->SizeY/N;
                    if(I<0&&A==6)
                    {
                        // The wrapped IC pack's red lot stripe faces the inventory camera.
                        int Mark=0;
                        for(int Y=D/4;Y<3*D/4;++Y)
                            for(int X=W/4;X<3*W/4;++X)
                            {
                                const FColor C=Pixels[((A/N)*D+Y)*Target->SizeX+W*(A%N)+X];
                                Mark+=C.R>C.G+32&&C.R>C.B+32;
                            }
                        if(!Check(Mark>6,FString::Printf(TEXT("IC label faces the atlas (%d red samples)"),Mark)))return;
                    }
                    int Min=255,Max=0,Edges=0;
                    for(int Y=D/8;Y<7*D/8;Y+=2)
                        for(int X=W/8;X<7*W/8;X+=2)
                        {
                            const int P=((A/N)*D+Y)*Target->SizeX+W*(A%N)+X;
                            int G=Pixels[P].G;
                            Max=FMath::Max(G,Max);Min=FMath::Min(G,Min);
                            Edges+=FMath::Abs(G-int(Pixels[P-2].G))>12;
                        }
                    if(!Check(Max-Min>24&&Edges>80,FString::Printf(TEXT("non-empty geometry target=%d cell=%d contrast=%d edges=%d"),I,A,Max-Min,Edges)))return;
                }
            }
            Frame(H->Width>=1365&&H->Height>=767,TEXT("ui-00-depot"));break;
        case 1:
            KitOrigin=Ch->GetMesh()->GetSocketLocation(TEXT("Chest"));
            ProbeOrigin=Ch->GetMesh()->GetSocketLocation(TEXT("Hand_R"));
            KitPeak=Ch->Pose.IdleTime;
            ClockProbe=GetWorld()->GetTimeSeconds();
            Advance(970);break;
        case 970:
        {
            if(Elapsed<1.45f)return;
            const auto Shift=FVector::Dist(KitOrigin,Ch->GetMesh()->GetSocketLocation(TEXT("Chest")));
            const auto Fingers=FVector::Dist(ProbeOrigin,Ch->GetMesh()->GetSocketLocation(TEXT("Hand_R")));
            if(!Check(Shift>.21&&Fingers>.24&&Ch->Pose.IdleTime-KitPeak>.55&&
                FMath::Abs(GetWorld()->GetTimeSeconds()-ClockProbe)<.001&&UGameplayStatics::IsGamePaused(this),
                FString::Printf(TEXT("depot actor lives independently of world, chest %.2f hand %.2f in %.2fs"),Shift,Fingers,Ch->Pose.IdleTime-KitPeak)))return;
            const auto A=Physical({H->Width*.5,H->Height*.5});
            ProbeOrigin=Ch->LastCam;
            KitOrigin=Ch->GetMesh()->GetForwardVector();
            if(Check(Drag(A,A-FVector2D(181*H->Scale,0)),TEXT("drag starting on the actual lobby model")))Advance();
            break;
        }
        case 971:
            // The preview travels at 450 deg/s. Check the motion now and the end pose
            // after the requested 113 degrees plus input dispatch at either refresh rate.
            if(!bObserved)
            {
                const double Dot=FVector::DotProduct(KitOrigin,Ch->GetMesh()->GetForwardVector());
                if(!Check(!bFitDrag&&FMath::Abs(FitYaw)>98&&Dot<.75&&Ch->LastCam.Equals(ProbeOrigin,.05),
                    FString::Printf(TEXT("depot turns with fixed camera after %.3f seconds (dot %.3f)"),Elapsed,Dot)))return;
                bObserved=true;
            }
            if(Elapsed<.32f)break;
            if(!Check(FMath::Abs(FitYaw)>98&&Ch->LastCam.Equals(ProbeOrigin,.05)&&Page==EFogPage::Depot&&!bFitDrag&&
                FVector::DotProduct(KitOrigin,Ch->GetMesh()->GetForwardVector())<-.1,
                FString::Printf(TEXT("depot turntable yaw %.2f camera %.2f"),FitYaw,FVector::Dist(ProbeOrigin,Ch->LastCam))))return;
            TakeFrame(TEXT("ui-00-orbit"));Press(EKeys::Home);Advance();break;
        case 972:
            if(Elapsed<.32f)break;
            if(!Check(FMath::Abs(FitYaw)<.01f&&Ch->LastCam.Equals(ProbeOrigin,.05)&&KitOrigin.Equals(Ch->GetMesh()->GetForwardVector(),.01)&&V->Ledger.Revision==0,TEXT("home restores the original view and leaves the outfit untouched")))return;
            if(ReadCheck){Press(EKeys::P);Advance(4920);break;}
            if(Click(EKeys::F3))Advance(1250);
            break;
        case 1250:
            if(!Check(PersonalVitals&&PersonalVitals->Sim.S.Ready()&&PersonalVitals->Food==90&&
                PersonalVitals->Sim.S.HP==100&&V->Selected.Empty()&&H->Buttons.Num()==1&&Page==EFogPage::Depot,
                TEXT("F3 from depot shows starting patient with empty outfit")))return;
            Press(EKeys::Enter);Press(EKeys::B);
            Frame(PersonalVitals&&V->Ledger.Revision==0&&Page==EFogPage::Depot,TEXT("personal-depot"));
            break;
        case 1251:if(Click(EKeys::Escape))Advance();break;
        case 1252:
            if(!Check(!PersonalVitals&&Page==EFogPage::Depot,TEXT("personal close leaves depot unchanged")))return;
            if(Click(EKeys::E,-1,true))Advance(100);
            break;
        case 100:Frame(Page==EFogPage::Loadout&&V->Selected.Empty()&&Ch->WornMask==0,TEXT("ui-20-empty-fit"));break;
        case 101:
            Press(EKeys::C);
            if(!Check(!bInspectFit&&H->FitDetail<0,TEXT("empty primary inspection keeps full-body framing")))return;
            if(Click(EKeys::X))Advance();break;
        case 102:Frame(Page==EFogPage::Loadout&&V->Report.IsEmpty()&&V->Selected.Rank[0]==1&&V->Selected.Rank[1]==1&&
            V->Selected.Rank[2]==1&&V->Selected.Rank[3]==1&&V->Selected.Rank[7]==1&&
            FMath::IsNearlyEqual(H->StagedSide,22.5f)&&FMath::IsNearlyEqual(H->QuickSide,H->StagedSide)&&
            FMath::IsNearlyEqual(H->CellSide,H->StagedSide)&&V->Selected.Pouches.Num()==3&&Ch->bPreviewPrimary&&Ch->LinkProp&&Ch->LinkProp->IsVisible()&&Ch->bWearingPack&&
            V->Ledger.Revision==0,TEXT("ui-21-ready"),1253);break;
        case 1253:Press(EKeys::F3);Advance();break;
        case 1254:
            if(!Check(PersonalVitals&&Page==EFogPage::Loadout&&H->FitSurface&&Ch->bWearingPack&&
                H->FitCode==Ch->WornCode&&H->FitDetail<0,TEXT("personal view follows fitted body and exact gear")))return;
            Press(EKeys::G);Press(EKeys::Delete);Press(EKeys::Tab);
            Frame(PersonalVitals&&Page==EFogPage::Loadout&&V->Ledger.Revision==0&&V->Selected.Pouches.Num()==3,
                TEXT("personal-dressed"));break;
        case 1255:Press(EKeys::Escape);Advance(103);break;

        case 103:
        {
            if(!Check(!H->Buttons.ContainsByPredicate([](const auto& B){return B.Key==EKeys::A||B.Key==EKeys::D;}),
                      TEXT("mouse orbit without turn buttons")))return;
            // Exercise a genuine press on the leg, then continue outside the
            // silhouette. All points below travel through the scene viewport.
            const FVector2D P=Physical({H->Width*.5-34,H->Height*.5+132});
            if(Check(ProbePointer(GetWorld(),P,EProbe::Down,P),TEXT("press on model")))Advance(120);
            break;
        }
        case 120:case 121:case 122:case 123:case 124:case 125:case 126:case 127:case 128:
        {
            const int N=Stage-120;
            if(N==2)
            {
                Press(EKeys::MouseScrollUp);
                if(!Check(!bInspectFit&&bFitDrag,TEXT("a wheel tick cannot zoom while orbiting")))return;
            }
            TArray<FVector2D> Pins;
            for(const auto& B:H->Buttons)if(B.bPin)Pins.Add(B.P+B.Size*.5);
            double Gap=1.e5;
            for(int I=0;I<Pins.Num();++I)for(int J=0;J<I;++J)
                Gap=FMath::Min(Gap,FVector2D::Distance(Pins[I],Pins[J]));
            if(!Check(bFitDrag&&PendingPin==INDEX_NONE&&Pins.Num()==8&&Gap>=19.9&&V->Selected.Wardrobe()==143&&
                FMath::Abs(FRotator::NormalizeAxis(FitYaw-N*45.f))<1.4f&&FMath::Abs(FRotator::NormalizeAxis(H->FitAzimuth-N*45.f-19.f))<1.4f,
                FString::Printf(TEXT("eight anchors while dragging step %d angle %.2f lens %.2f gap %.1f"),N,FitYaw,H->FitAzimuth,Gap)))return;
            const FVector2D A=Physical(FitGrab+FVector2D(N*72,0));
            const FVector2D B=Physical(FitGrab+FVector2D((N+1)*72,0));
            if(Check(N==8?ProbePointer(GetWorld(),A,EProbe::Up,A):ProbePointer(GetWorld(),B,EProbe::Move,A),
                     N==8?TEXT("release pointer"):TEXT("drag step")))Advance();
            break;
        }
        case 129:
        {
            if(!Check(!bFitDrag&&FMath::Abs(FitYaw)<1.4&&V->Ledger.Revision==0,TEXT("one uninterrupted revolution, no debit")))return;
            const auto* Pin=H->Buttons.FindByPredicate([](const auto& B){return B.bPin&&B.Index==FogStore::Safe;});
            if(!Check(Pin&&Choice!=FogStore::Safe,TEXT("rear pin available on front view")))return;
            const FVector2D P=Physical(Pin->P+Pin->Size*.5);
            if(Check(ProbePointer(GetWorld(),P,EProbe::Down,P),TEXT("press on safe pin")))Advance();
            break;
        }
        case 130:
            if(!Check(bFitDrag&&PendingPin==FogStore::Safe&&Choice!=FogStore::Safe,TEXT("pin waits for release before selecting")))return;
            if(Check(ProbePointer(GetWorld(),Physical(FitGrab-FVector2D(159,0)),EProbe::Move,Physical(FitGrab)),TEXT("drag from pin")))Advance();
            break;
        case 131:
        {
            if(!Check(bFitDrag&&bFitMoved&&FMath::Abs(FitYaw+99.375f)<2.f,TEXT("free drag reaches a non-preset angle")))return;
            const auto P=Physical(FitGrab-FVector2D(159,0));
            if(Check(ProbePointer(GetWorld(),P,EProbe::Up,P),TEXT("end pin drag")))Advance();
            break;
        }
        case 132:
            if(!Check(!bFitDrag&&Choice!=FogStore::Safe&&FMath::Abs(FitYaw+99.375f)<2.f&&V->Ledger.Revision==0,
                      TEXT("no accidental selection or snap after release")))return;
            Press(EKeys::A);Advance();break;
        case 133:
            if(!Check(FMath::Abs(FitYaw+99.375f)<2.f,TEXT("movement key A does not rotate body")))return;
            Press(EKeys::D);Advance();break;
        case 134:
            if(!Check(FMath::Abs(FitYaw+99.375f)<2.f,TEXT("movement key D does not rotate body")))return;
            if(Click(EKeys::Home))Advance();break;
        case 135:
            if(!Check(FitYaw==0&&V->Ledger.Revision==0,TEXT("single click recenters the model")))return;
            Advance(136);break;
        case 136:
        {
            // A short flick can begin and finish between two player input ticks.
            const auto A=Physical({H->Width*.5-34,H->Height*.5+132});
            const auto B=Physical({H->Width*.5+62,H->Height*.5+132});
            if(Check(ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A)&&
                     ProbePointer(GetWorld(),B,EProbe::Up,B),TEXT("down/move/up in one tick")))Advance();
            break;
        }
        case 137:
            if(!Check(!bFitDrag&&FMath::Abs(FitYaw-60.f)<1.4f,FString::Printf(TEXT("short flick keeps its original starting point (%.2f)"),FitYaw)))return;
            if(Click(EKeys::E))Advance(104);break;
        case 104:Frame(Page==EFogPage::Depot&&!V->Selected.Empty(),TEXT("ui-22-equipped"));break;
        case 105:if(Click(EKeys::B,-1,true))Advance();break;
        case 106:
        case 1062:
        {
            using namespace FogStore;
            const bool Care=Stage==1062;
            int Shown=0,StockCount=0,PriceTagCount=0;
            for(const auto& B:H->Buttons)
            {
                const bool Personal=B.Key==EKeys::F8&&V->Ledger.Shelves.IsValidIndex(B.Index);
                if(!Personal&&B.Key!=EKeys::F10&&B.Key!=EKeys::F9)continue;
                if(!Personal&&B.Size.Equals(FVector2D(86,34),.01))
                {
                    ++PriceTagCount;
                    continue;
                }
                const int K=Personal?V->Ledger.Shelves[B.Index].Kind:Care?CounterProduct(B.Index):
                    B.Key==EKeys::F10?Kind(Primary,B.Index):B.Index==Slots?RifleFull:B.Index==Slots+1?FogStore::Box:
                    B.Index==Slots+2?BattleMag(0):B.Index==Slots+3?KeyPacket(3,12):Kind(B.Index,1);
                const auto Size=Shape(K,Personal&&V->Ledger.Shelves[B.Index].bTurned);
                if(!Check(B.Size.Equals(FVector2D(Size.X,Size.Y)*22.5,.01),
                    FString::Printf(TEXT("shop physical cell %.2f px kind %d matches locker and loadout"),22.5*H->Scale,K)))return;
                if(Personal)++StockCount;else ++Shown;
            }
            if(!Check(Shown==(Care?12:16)&&PriceTagCount==(Care?12:16)&&StockCount==2,TEXT("all offers and both owned items keep their own hit boxes")))return;
            Frame(Page==EFogPage::Market&&V->Ledger.Credits==1800,Care?TEXT("ui-23-care"):TEXT("ui-23-market"),Care?1063:1060);
            break;
        }
        case 1060:
            if(Click(EKeys::Three))Advance(4068);
            break;
        case 4068:
            Frame(Page==EFogPage::Market&&CompareTier==3&&Choice==FogStore::Primary&&V->Ledger.Credits==1800&&
                H->DeskId==FogStore::Model(FogStore::Kind(FogStore::Primary,3)),TEXT("ui-23-weigh"),4069);
            break;
        case 4069:case 1063:
        {
            const int Last=Stage==4069?FogStore::Slots+1:FogStore::CounterRow(FogStore::CareTobacco);
            const auto* Edge=H->Buttons.FindByPredicate([&](const auto& B){return B.Key==EKeys::F9&&B.Index==Last;});
            if(!Check(Edge!=nullptr,TEXT("rightmost counter item exists")))return;
            const auto P=Physical(Edge->P+Edge->Size)-FVector2D(1,1);
            const bool Down=ProbePointer(GetWorld(),P,EProbe::Down,P);
            const bool Up=ProbePointer(GetWorld(),P,EProbe::Up,P);
            if(Check(Down&&Up,TEXT("physical down/up one pixel inside lower right")))Advance(Stage==4069?1061:1064);
            break;
        }
        case 1061:
        {
            const auto Start=Physical(H->RoundAt+H->RoundSize*.5);
            V->Sample.Y=H->RoundAngle.X;
            if(!Check(H->RoundSize.X>0&&H->RoundProp&&H->RoundKind==0,TEXT("one standard cartridge on the counter")))return;
            if(Check(Drag(Start,Start+FVector2D(.25*H->Scale*H->RoundSize.X,0)),TEXT("rotate real counter model without a purchase")))Advance(1067);
            break;
        }
        case 1067:
            if(!Check(!H->bRoundGrab&&FMath::Abs(FMath::FindDeltaAngleDegrees(V->Sample.Y,H->RoundAngle.X)-60.)<1.5,
                    TEXT("market completes quarter-width drag of projectile")))return;
            Frame(!bSelling&&Choice==FogStore::Slots+1&&V->Ledger.Credits==1800,TEXT("ui-23-round"),1068);
            break;
        case 1068:case 1064:
        {
            const int Last=Stage==1068?FogStore::Slots+1:FogStore::CounterRow(FogStore::CareTobacco);
            if(!Check(!bSelling&&Choice==Last&&V->Ledger.Credits==1800,FString::Printf(
                TEXT("edge selects last item without spending got %d expected %d"),Choice,Last)))return;
            const int First=Stage==1068?1:FogStore::CounterStart;
            const auto Key=Stage==1068?EKeys::F10:EKeys::F9;
            const auto* Tag=H->Buttons.FindByPredicate([&](const auto& B){return B.Key==Key&&B.Index==First&&B.Size.Y==34;});
            if(!Check(Tag!=nullptr,TEXT("counter caption is selectable")))return;
            const auto P=Physical(Tag->P+Tag->Size*.5);
            const bool Down=ProbePointer(GetWorld(),P,EProbe::Down,P);
            const bool Up=ProbePointer(GetWorld(),P,EProbe::Up,P);
            if(Check(Down&&Up,TEXT("single caption press and release")))Advance(Stage==1068?1065:1066);
            break;
        }
        case 1065:case 1066:
        {
            const int First=Stage==1065?FogStore::Primary:FogStore::CounterStart;
            if(!Check(Choice==First&&!bSelling&&V->Ledger.Credits==1800,TEXT("caption selects same offer without purchase")))return;
            if(Click(EKeys::J))Advance(Stage==1065?1062:107);
            break;
        }
        case 107:if(Click(EKeys::F3))Advance(1256);break;
        case 1256:
            if(!Check(PersonalVitals&&Page==EFogPage::Market,TEXT("market offers personal page")))return;
            Press(EKeys::Enter);Press(EKeys::H);Press(EKeys::Y);
            Frame(PersonalVitals&&!bSelling&&V->Ledger.Revision==0&&V->Ledger.Credits==1800&&Choice==0,
                TEXT("personal-market"));break;
        case 1257:Press(EKeys::F3);Advance();break;
        case 1258:
            if(!Check(!PersonalVitals&&!bSelling&&V->Ledger.Credits==1800&&Page==EFogPage::Market,
                TEXT("market returns to identical purchase selection")))return;
            if(Click(EKeys::K))Advance(108);break;
        case 108:Frame(Page==EFogPage::Bench&&Choice==FogStore::Pack&&UpgradeTo==2,TEXT("ui-24-upgrade"));break;
        case 109:Press(EKeys::Up);Advance(1808);break;
        case 1808:
            if(!Check(Choice==FogStore::Safe,FString::Printf(TEXT("up wraps past guns to last wearable, got %d"),Choice)))return;
            Press(EKeys::Down);Advance();break;
        case 1809:
            if(!Check(Choice==FogStore::Pack,FString::Printf(TEXT("down wraps to first wearable, got %d"),Choice)))return;
            if(Click(EKeys::Y))Advance(1810);break;
        case 1810:
            if(!Check(Page==EFogPage::Service&&ServicePage==2,TEXT("weapon shortcut goes to real fittings")))return;
            if(ReadCheck)TakeFrame(TEXT("read-gunsmith"));
            Press(EKeys::Escape);Advance();break;
        case 1811:
            if(!Check(Page==EFogPage::Bench&&Choice==FogStore::Pack,TEXT("return to chosen wearable without a purchase")))return;
            if(Click(EKeys::E))Advance(110);break;
        case 110:if(Click(EKeys::N))Advance();break;
        case 111:
            if(!Check(V->Selected.Empty()&&!Ch->bPreviewPrimary&&!Ch->bWearingPack&&V->Ledger.Revision==0,TEXT("fitting is reversible before deployment")))return;
            if(Click(EKeys::Tab,-1,true))Advance(2);break;
        case 2: Frame(Page==EFogPage::Warehouse,TEXT("ui-01-stores"),ReadCheck?4930:3);break;
        case 3:
        {
            if(!Check(H->Board.Tiles.Num()>=2&&H->CellSide>0&&H->DragIndex<0,TEXT("first stash selection starts idle")))return;
            const auto Cell=H->Board.Tiles[1].Cell;
            const auto P=Physical(H->BoardAt+FVector2D(Cell%H->Board.Width+.5,Cell/H->Board.Width+.5)*H->CellSide);
            if(Check(ProbePointer(GetWorld(),P,EProbe::Down,P)&&ProbePointer(GetWorld(),P,EProbe::Up,P),
                TEXT("one press and release on stash item")))Advance(138);
            break;
        }
        case 138:
            if(!Check(Choice==1&&H->DragIndex==INDEX_NONE&&V->Ledger.Revision==0,TEXT("select once without moving an item or saving")))return;
            if(Click(EKeys::R,-1,true))Advance(3130);break;
        case 3130:
            if(!Check(Page==EFogPage::Presets&&!H->Buttons.ContainsByPredicate([](const auto& B){return B.Key==EKeys::X||B.Key==EKeys::Z||B.Key==EKeys::N;}),
                TEXT("navigation offers presets without a craft, pin or workshop action")))return;
            Frame(true,TEXT("ui-02-presets"));break;
        case 3131:
            Press(EKeys::X);
            if(!Check(V->Ledger.Revision==0&&V->Module<0&&Page==EFogPage::Presets,TEXT("old craft hotkey cannot spend in a preset")))return;
            OpenOrder(FogStore::Device+Fog::Carrier);Advance(4);break;
        case 4: Frame(Page==EFogPage::Workshop,TEXT("ui-02-shop"));break;
        case 5:
            if(!Check(Choice==Fog::Carrier&&V->Module<0,TEXT("browse devices from unequipped workshop")))return;
            if(Click(EKeys::F10,1))Advance(4982);break;
        case 4982:
        {
            const auto P=Physical({H->Width*.5-648.+464.+217.+433.,H->Height*.5-384.+165.+309.});
            if(Check(WorkMaterial==1&&ProbePointer(GetWorld(),P,EProbe::Hover,P),TEXT("point at the basin fixture pair")))Advance();
            break;
        }
        case 4983:
            Frame(Page==EFogPage::Workshop&&Choice==Fog::Carrier&&WorkMaterial==1&&V->Ledger.Revision==0,
                TEXT("ui-02-map-pair"));break;
        case 4984:if(Click(EKeys::F10,0))Advance(980);break;
        case 980:
            if(Check(WorkMaterial==0&&WorkMore==0,TEXT("focus cloth in component needs"))&&Click(EKeys::F8,3))Advance();break;
        case 981:
            if(!Check(WorkMore==3&&V->Ledger.Revision==0,TEXT("page through uses without spending")))return;
            Press(EKeys::Down);Advance(973);break;
        case 973:
            Frame(Page==EFogPage::Workshop&&Choice==Fog::Scope&&Fog::Recipe(Choice).A==3&&WorkMaterial<0&&WorkMore==0,TEXT("ui-02-prism"));break;
        case 974:if(Click(EKeys::F10,2))Advance(982);break;
        case 982:Frame(Page==EFogPage::Workshop&&WorkMaterial==2&&WorkMore==0,TEXT("ui-02-cell"));break;
        case 983:if(Click(EKeys::F11,102))Advance();break;
        case 984:
            if(!Check(Page==EFogPage::Fabricate&&WorkGroup==0&&Choice==2&&WorkMaterial==2&&
                      WorkTrail==TArray<int32>{FogStore::Device+Fog::Scope},TEXT("cell leads to regulator and remembers probe")))return;
            if(Click(EKeys::BackSpace))Advance();break;
        case 985:
            if(!Check(Page==EFogPage::Workshop&&Choice==Fog::Scope&&WorkMaterial==2&&WorkTrail.IsEmpty(),TEXT("return to same component and cell")))return;
            if(Click(EKeys::F10,3))Advance();break;
        case 986:if(Click(EKeys::F11,103))Advance();break;
        case 987:
            if(!Check(Page==EFogPage::Fabricate&&WorkGroup==0&&Choice==3&&WorkMaterial==3,TEXT("prism leads to optics")))return;
            Press(EKeys::Escape);Advance();break;
        case 988:
            if(!Check(Page==EFogPage::Workshop&&Choice==Fog::Scope&&WorkMaterial==3&&WorkTrail.IsEmpty()&&
                      V->Ledger.Recipe<0&&V->Ledger.Revision==0,TEXT("escape keeps materials, leaves pin and save alone")))return;
            Press(EKeys::Up);Advance(975);break;
        case 975:Press(EKeys::Up);Advance();break;
        case 976:
            Frame(Page==EFogPage::Workshop&&Choice==Fog::Coupler&&Fog::Recipe(Choice).A==5,TEXT("ui-02-coils"));break;
        case 977:case 4979:
        {
            const auto P=Physical({H->Width*.5-648.+464.+217.+(Stage==977?142.:433.),H->Height*.5-384.+165.+309.});
            if(Check(ProbePointer(GetWorld(),P,EProbe::Hover,P),TEXT("read printed supply location without clicking")))
                Advance(Stage==977?4978:4980);
            break;
        }
        case 4978:case 4980:
        {
            const bool Second=Stage==4980;
            const float X=H->Width*.5f-648.f+464.f+217.f+(Second?292.5f:0.f),Y=H->Height*.5f-384.f+165.f+280.f;
            Frame(Page==EFogPage::Workshop&&Choice==Fog::Coupler&&H->RidgePlan&&H->BasinPlan&&
                  H->Over(X,Y,288.f,58.f)&&V->Ledger.Revision==0,Second?TEXT("ui-02-map-bay"):TEXT("ui-02-map-ridge"),Second?4981:4979);
            break;
        }
        case 4981:Press(EKeys::Down);Advance(978);break;
        case 978:
            if(Check(Choice==Fog::Carrier&&V->Module<0&&V->Ledger.Revision==0,TEXT("browsing components did not equip, craft or save"))&&
               Click(EKeys::Q,-1,true))Advance(6);break;
        case 6: Frame(Page==EFogPage::Contracts,TEXT("ui-03-jobs"));break;
        case 7: if(Click(EKeys::M,-1,true))Advance();break;
        case 8: Frame(Page==EFogPage::LinePlan,TEXT("ui-04-line"));break;
        case 9: if(Click(EKeys::P,-1,true))Advance();break;
        case 10:
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeQuietUI")))
            {
                if(Click(EKeys::Y))Advance(7180);
                break;
            }
            Frame(Page==EFogPage::Settings,TEXT("ui-05-settings"));break;
        case 7180:
            Frame(Page==EFogPage::Settings&&bReduceMotion&&H->OpenPaper==1.f,TEXT("ui-05-settings"),11);break;
        case 11:if(Check(ViewDegrees==80,TEXT("default is horizontal 80"))&&Click(EKeys::Equals))Advance(630);break;
        case 630:if(Check(ViewDegrees==85,TEXT("one click changes the view by five degrees"))&&Click(EKeys::Equals,105))Advance();break;
        case 631:if(Check(ViewDegrees==105,TEXT("direct FOV scale selection"))) {Press(EKeys::Escape);Advance(12);}break;
        case 12:if(Click(EKeys::F6,-1,true))Advance();break;
        case 13:Frame(Page==EFogPage::Field&&!bCaptured,TEXT("ui-06-court"));break;
        case 14:Press(EKeys::Escape);Advance(632);break;
        case 632:if(Check(bMenu&&ViewDegrees==105,TEXT("same setting at training menu"))&&Click(EKeys::Hyphen))Advance();break;
        case 633:if(Check(ViewDegrees==100,TEXT("minus button from training"))&&Click(EKeys::Equals,80))Advance();break;
        case 634:if(Check(ViewDegrees==80,TEXT("restore by scale"))) {Press(EKeys::Escape);Advance();}break;
        case 635:if(Click(EKeys::Tab))Advance(15);break;
        case 15:if(Click(EKeys::Right))Advance();break;
        case 16:Frame(bBag&&bHealth&&Ch->Partner()&&Ch->Partner()->bMannequin&&H->HealthSurface&&H->LastSubject.Get()==Ch->Partner(),TEXT("ui-07-dummy"));break;
        case 17:if(Click(EKeys::Tab))Advance();break;
        case 18:if(Click(EKeys::F1))Advance();break;
        case 19:Frame(bHelp,TEXT("ui-08-keys"));break;
        case 20:Press(EKeys::F1);Advance();break;
        case 21:if(Click(EKeys::F6))Advance();break;
        case 22:if(!V->bPractice){if(!Click(EKeys::G))return;}Advance();break;
        case 23:
            if(!Check(V->bPractice&&Page==EFogPage::Depot&&V->Ledger.Revision==0,TEXT("no billing in the depot")))return;
            if(Click(EKeys::Enter))Advance();break;
        default:if(Elapsed>5)Check(false,TEXT("deployment timed out"));break;
        }
        return;
    }
    auto* Run=Fog();
    // Simulate the fault only after the isolated rehearsal has ended. No assets or profile files are removed.
    if(Run&&Stage==3046)
    {
        if(!Check(!Run->bReady&&Run->bMapFault&&!bCaptured&&H->Buttons.ContainsByPredicate(
            [](const auto& B){return B.Key==EKeys::F6;}),TEXT("unavailable field offers an actionable uncaptured return")))return;
        TakeFrame(TEXT("ui-24-missing-map"));Advance(3047);return;
    }
    if(Run&&Stage==3047)
    {
        // Pointer events dispatch on the next input tick. Check the actual destination after travel.
        if(Click(EKeys::F6)){V->Expected=3047;Advance(3048);}
        return;
    }
    if(Stage==3048){Check(false,TEXT("fault action did not start level travel"));return;}
    if(!Run||!Run->bReady)return;
    auto& S=Run->R();auto& Me=Run->Player();
    auto* Bag=Ch->Pack();
    auto Crate=[&](int I){return Physical(H->SearchAt+FVector2D(I%7+.5,I/7+.5)*H->SearchSide);};
    auto Satchel=[&](int I){return Physical(H->BoardAt+FVector2D(I%5+.5,I/5+.5)*H->CellSide);};
    auto Empty=[&](){return !Me.bHasPack&&!Me.bEquipped&&!Me.CarrierLeft()&&!Ch->bWearingPack&&!Bag->Occupied()&&
        !Bag->bScanner&&Ch->LinkProp&&!Ch->LinkProp->IsVisible()&&!Me.Charge&&Me.Module<0;};
    switch(Stage)
    {
    case 0:
        if(Elapsed<.61f)return;
        if(!Check(Empty()&&S.bPractice&&S.Caches[0].Equipment==Fog::FieldSet,TEXT("new round: no cargo, kit, charges, vest or backpack")))return;
        Run->Pulse(0);Run->Action(0,EFogActivity::Charge);Run->Tool(0);
        {
            const float Rested=Ch->Vitals->Status.Stamina;
            Ch->Vitals->Status.Stamina=12;Run->BreakAway(0);
            if(!Check(Me.RushUntil<S.Elapsed&&Me.RushReady<=S.Elapsed&&Ch->Vitals->Status.Stamina==12,
                TEXT("empty kit and insufficient stamina cannot start a burst or create gear")))return;
            Ch->Vitals->Status.Stamina=Rested;
        }
        if(!Check(!S.Sent&&Me.Activity==EFogActivity::None&&Me.ToolReady<=0&&!Run->EquipFound(0,Fog::FieldSet)&&Empty(),
            TEXT("no equipment operations before searching")))return;
        MessageEnd=0;Advance();break;
    case 1:Frame(Empty(),TEXT("ui-09-empty"));break;
    case 2:
        if(!Check(Page==EFogPage::Field&&!H->Buttons.ContainsByPredicate([](const auto& B){return B.Key==EKeys::M;}),TEXT("minimal field leaves M as a keyboard shortcut")))return;
        Press(EKeys::M);Advance();break;
    case 3:Frame(Page==EFogPage::District&&!UGameplayStatics::IsGamePaused(this),TEXT("ui-10-chart"));break;
    case 4:if(Click(EKeys::F8,Fog::East))Advance();break;
    case 5:
        if(!Check(S.MarkNode==Fog::East&&Run->Objective()==Fog::East,TEXT("explicit gate click on the plan")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeTurnCheck")))
        {
            if(Click(EKeys::BackSpace))Advance(4301);
            break;
        }
        if(Click(EKeys::F8,0))Advance();break;
    case 4301:
        if(!Check(Page==EFogPage::District&&S.bRouteMuted&&Run->Hint.IsEmpty()&&!Run->NextTurn.IsSet()&&Run->Objective()==Fog::East,
            TEXT("mouse cancel keeps the gate on the plan, without a route")))return;
        if(Click(EKeys::BackSpace))Advance(4302);break;
    case 4302:
        if(!Check(Page==EFogPage::District&&!S.bRouteMuted&&Run->NextTurn.IsSet()&&Run->Objective()==Fog::East,
            TEXT("mouse restore keeps the same gate and brings back a real first step")))return;
        if(Click(EKeys::F8,0))Advance(6);break;
    case 6:
        if(!Check(S.MarkNode==0&&Run->Objective()==0,TEXT("clicking the entry crate replaces the gate")))return;
        if(Click(EKeys::M))Advance();break;
    case 7:
        SetControlRotation(FRotator(-2.,(Run->Spot(0)-Ch->FootPoint()).Rotation().Yaw,0.));
        Inject(EKeys::W,true);Advance();break;
    case 8:
        // The supply stop can move sideways with the district fixtures.
        // Walk to the measured stop and verify that the real prompt wins.
        if(FVector::Dist2D(Ch->FootPoint(),Run->Spot(0))>168.)
        {
            if(Elapsed>5)Check(false,FString::Printf(TEXT("cannot reach crate %s from %s"),
                *Run->Spot(0).ToCompactString(),*Ch->FootPoint().ToCompactString()));
            return;
        }
        Inject(EKeys::W,false);Advance();break;
    case 9:
        if(Elapsed<.39f)return;
        if(!Check(Run->Near(Me)==0,FString::Printf(TEXT("sealed case in reach: near=%d feet=%s at=%s heading=%s"),
            Run->Near(Me),*Ch->FootPoint().ToCompactString(),*Run->Spot(0).ToCompactString(),*Ch->AimHeading().ToCompactString())))return;
        if(!Check(Empty(),TEXT("no cargo before interacting with sealed case"))||
           !Check(!Run->EquipFound(0,Fog::FieldSet),TEXT("an unopened crate grants nothing")))return;
        if(!Check(FieldBindings.IsEmpty()&&V->SlotName(0).StartsWith(TEXT("Test_Fog_")),TEXT("isolated interaction keys")))return;
        FieldBindings.Add(EKeys::F,EKeys::NumPadZero);
        Press(EKeys::F);Advance(3900);break;
    case 3900:
        if(!Check(Page==EFogPage::Field&&Me.Activity==EFogActivity::None&&!S.Caches[0].bSearched&&
            FogKeys::Prompt(this,Run->Prompt()).StartsWith(TEXT("Num0 ")),TEXT("vacated interact does nothing at a sealed cache")))return;
        Inject(EKeys::NumPadZero,true);Advance(10);break;
    case 10:
        if(Elapsed<.18f)return;
        Inject(EKeys::NumPadZero,false);
        FieldBindings.Remove(EKeys::F);
        if(!Check(!PressedBindings.Contains(EKeys::NumPadZero)&&!Held.Contains(EKeys::F),
            TEXT("releasing after switching to the loot panel clears the original logical key")))return;
        if(!Check(Page==EFogPage::Transfer&&Me.Activity==EFogActivity::Search&&!S.Caches[0].bSearched&&
            !H->SearchBoard.Tiles.Num()&&H->SearchSide==0,TEXT("first F opens a sealed panel immediately")))return;
        {
            using namespace FogStore;
            FFogCache Probe;
            if(!Check(Probe.SearchSeconds(false,false)==0.f,TEXT("empty container needs no wait")))return;
            Probe.Extras.Add(Box);
            if(!Check(FMath::IsNearlyEqual(Probe.SearchSeconds(false,false),.35f),TEXT("one ammunition stack is one item")))return;
            Probe.Contents={1,1};Probe.Equipment=Fog::LinkUnit;
            const auto Layout=Probe.Shelf(false);
            if(!Check(Layout.Tiles.Num()==4&&Layout.Used()>4&&FMath::IsNearlyEqual(Probe.SearchSeconds(false,false),1.4f)&&
                FMath::IsNearlyEqual(Probe.SearchSeconds(false,true),.91f)&&FMath::IsNearlyEqual(Probe.SearchSeconds(true,false),1.75f),
                TEXT("four mixed items take 1.40 s regardless of cells; coupler 0.91 s; one parcel adds 0.35 s")))return;
            Probe.Extras.Append({RifleFull,RifleFull,Box,Box});
            if(!Check(FMath::IsNearlyEqual(Probe.SearchSeconds(false,false),2.8f),TEXT("eight pieces take twice as long as four")))return;
            Probe.bSearched=true;
            if(!Check(Probe.SearchSeconds(true,false)==0.f,TEXT("a reopened cache never charges twice")))return;
            auto Snapshot=S.Caches[0];
            const int Total=Snapshot.Shelf(Run->MailAt(0)).Tiles.Num();
            if(!Check(FMath::IsNearlyEqual(Me.ActivityTime,.35f*Total*(Me.Module==Fog::Coupler?.65f:1.f),.0001f),
                FString::Printf(TEXT("field case %d pieces, actual clock %.4f s"),Total,Me.ActivityTime)))return;
        }
        Press(EKeys::F);
        Frame(Empty(),TEXT("ui-11-discovery"));break;
    case 11:
    {
        if(H->SearchItems.IsEmpty()&&Elapsed<3.f)return;
        auto& Entry=S.Caches[0];
        if(!Check(Me.Activity==EFogActivity::Search&&H->SearchItems.Num()==1&&H->SearchItems[0].Cell==0&&
            Entry.PendingFinds.Num()==5&&!Run->TakeTile(0,Entry.PendingFinds[0].Tile,nullptr,true,false),
            TEXT("only the first physical item is visible and an undiscovered item cannot be taken")))return;
        TakeFrame(TEXT("ui-11-first"));
        const auto A=Crate(0);
        if(Check(ProbePointer(GetWorld(),A,EProbe::Down,A),TEXT("start dragging before the second reveal")))Advance(690);
        break;
    }
    case 690:
    {
        if(H->SearchItems.Num()<2&&Elapsed<3.f)return;
        if(!Check(Me.Activity==EFogActivity::Search&&H->SearchItems.Num()==2&&H->Dragging()&&
            H->SearchBoard.Tiles.IsValidIndex(H->DragSearch)&&H->SearchBoard.Tiles[H->DragSearch].Cell==0,
            TEXT("the next item appears without losing the original drag or changing its identity")))return;
        const auto A=Crate(0);
        if(!Check(ProbePointer(GetWorld(),A,EProbe::Up,A),TEXT("release original item in place")))return;
        TakeFrame(TEXT("ui-11-next"));Advance(691);break;
    }
    case 691:
        if(Elapsed<.96f||Me.Activity==EFogActivity::Search||(!H->SearchSide&&Elapsed<4.f))return;
        if(!Check(S.Caches[0].bSearched&&Page==EFogPage::Transfer&&Empty(),TEXT("second F cannot cancel or take anything")))return;
        Press(EKeys::F);Advance(12);break;
    case 12:Frame(Empty()&&Page==EFogPage::Transfer,TEXT("ui-12-transfer"));break;
    case 13:
    {
        const auto& Grid=H->SearchBoard;
        const int First=Grid.Tiles.IndexOfByPredicate([](const auto& T){return T.Kind==FogStore::RifleFull;});
        const int Second=Grid.Tiles.IndexOfByPredicate([](const auto& T){return T.Kind==FogStore::RifleFull&&T.Cell!=6;});
        if(!Check(H->SearchSerial==0&&H->CellSide==0&&Grid.Width==7&&Grid.Capacity==35&&
            Grid.Tiles.IsValidIndex(First)&&Grid.Tiles.IsValidIndex(Second)&&First!=Second&&
            Grid.Tiles[First].Cell==6&&Grid.Tiles[Second].Cell==14&&Grid.Fits({FogStore::RifleFull,33,true}),
            TEXT("two separate copies, container accessible before acquiring a backpack")))return;
        const auto A=Crate(21),B=Crate(34);
        if(Check(ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A),
            TEXT("grab the lower half of the second world item")))Advance(580);
        break;
    }
    case 580:
        if(!Check(H->Dragging()&&H->DragSearch>=0&&H->GrabCell==FIntPoint(0,1)&&BagPick==INDEX_NONE&&
            H->SearchBoard.Tiles[H->DragSearch].Cell==14,TEXT("box selection retains the grabbed cell and copy")))return;
        Press(EKeys::R);Advance();break;
    case 581:
        if(!Check(H->bTurnTile&&H->GrabCell==FIntPoint(1,0),TEXT("R rotates the dragged copy around its held cell")))return;
        TakeFrame(TEXT("ui-12a-turn"));Advance();break;
    case 582:
        if(Check(ProbePointer(GetWorld(),Crate(34),EProbe::Up,Crate(34)),TEXT("drop the rotated item at the right edge")))Advance();
        break;
    case 583:
        if(!Check(!H->Dragging()&&H->SearchBoard.Tiles.Contains(FFogTile(FogStore::RifleFull,33,true))&&
            H->SearchBoard.Tiles.Contains(FFogTile(FogStore::RifleFull,6))&&H->SearchBoard.At(14)<0&&S.Caches[0].StockCount(FogStore::RifleFull)==2,
            TEXT("only the selected item moved and no quantity was created")))return;
        Press(EKeys::G);Advance();break;
    case 584:
        if(!Check(Page==EFogPage::Field&&Run->Near(Me)==0,TEXT("closed over same supply point")))return;
        Press(EKeys::G);Advance();break;
    case 585:
        if(!Check(Page==EFogPage::Transfer&&H->SearchBoard.Tiles.Contains(FFogTile(FogStore::RifleFull,33,true)),
            TEXT("a rotated container piece persists after closing and reopening")))return;
        if(Check(Drag(Crate(34),Physical(H->QuickAt+FVector2D(23,24))),TEXT("drag from a container to bare pockets")))Advance();
        break;
    case 586:
        if(!Check(Me.Worn.Pouches==TArray<int32>{FogStore::RifleFull}&&H->SearchBoard.At(34)<0&&
            H->SearchBoard.Tiles.Contains(FFogTile(FogStore::RifleFull,6)),TEXT("the untouched copy stays in cell six")))return;
        if(Check(Drag(Physical(H->QuickAt+FVector2D(25,24)),Crate(0)),TEXT("release pocket item on occupied world cells")))Advance();
        break;
    case 587:
        if(!Check(Me.Worn.Pouches.Num()==1&&S.Caches[0].StockCount(FogStore::RifleFull)==1,
            TEXT("occupied return keeps the exact pocket item")))return;
        if(Check(Drag(Physical(H->QuickAt+FVector2D(25,24)),Crate(14)),TEXT("drag pocket item back to a free pair")))Advance();
        break;
    case 588:
        if(!Check(Me.Worn.Pouches.IsEmpty()&&S.Caches[0].StockCount(FogStore::RifleFull)==2&&
            H->SearchBoard.Tiles.Contains(FFogTile(FogStore::RifleFull,14)),TEXT("two-way search transfer without a bag")))return;
        if(Click(EKeys::One))Advance(14);
        break;
    case 14:
        if(!Check(Me.bEquipped&&Bag->bScanner&&Me.Charge==30&&!Me.bHasPack&&S.Caches[0].Equipment==Fog::FieldPack&&
            !Run->EquipFound(0,Fog::LinkUnit),TEXT("single tool pickup does not issue a bag or duplicate a tool")))return;
        if(!Check(Me.Worn.Pouches==TArray<int32>{FogStore::RifleFull},TEXT("one pocket item before finding a bag")))return;
        if(Click(EKeys::F7,0))Advance(140);break;
    case 140:
        if(!Check(ReservePick==0&&BagPick==INDEX_NONE&&!H->Dragging(),TEXT("a single pocket click selects the physical item")))return;
        if(Click(EKeys::V))Advance();break;
    case 141:
        if(!Check(ReservePick==0&&Me.Worn.Used()==2&&Me.Spares.IsEmpty(),TEXT("no backpack keeps the selected pocket item")))return;
        if(Click(EKeys::Delete))Advance();break;
    case 142:
        if(!Check(ReservePick==INDEX_NONE&&Me.Worn.Used()==0&&S.Caches[0].StockCount(FogStore::RifleFull)==1,
            TEXT("direct pocket return to searched container without a backpack")))return;
        PickRow(FogStore::RifleFull);Press(EKeys::Enter);Advance();break;
    case 143:
        if(!Check(Me.Worn.Pouches==TArray<int32>{FogStore::RifleFull}&&S.Caches[0].StockCount(FogStore::RifleFull)==0,
            TEXT("returned pocket item can be collected exactly once")))return;
        PickRow(0);Press(EKeys::Enter);Advance(15);break;
    case 15:
        if(!Check(Me.Cargo.IsEmpty()&&Bag->Pieces(ERidgeItem::Scanner)==1,TEXT("held tool is not a backpack")))return;
        if(Click(EKeys::Two))Advance();break;
    case 16:
        if(!Check(Me.bHasPack&&Me.bEquipped&&Bag->Capacity==20&&Bag->Pieces(ERidgeItem::Canteen)==1&&
            !Run->EquipFound(0,Fog::FieldSet)&&!S.Caches[0].Equipment,TEXT("explicit backpack, one pack of supplies only")))return;
        Subtest=S.Caches[0].StockCount(1);
        if(!Check(H->SearchBoard.At(16)>=0&&H->SearchBoard.Tiles[H->SearchBoard.At(16)].Kind==1&&
            H->Board.At(19)<0,TEXT("actual one-cell discovery and a free corner")))return;
        if(Check(Drag(Crate(16),Satchel(19)),TEXT("drag from the field container into the last bag cell")))Advance(590);
        break;
    case 590:
        if(!Check(H->Board.Tiles.Contains(FFogTile(1,19))&&H->SearchBoard.At(16)<0&&Me.Count(1)==1&&Me.CountAreas()==1,
            TEXT("precise drag also grants the genuine discovery")))return;
        if(!Check(H->ItemSignals.Strength(FFogLanding::Bag,{1,19})>0.f&&H->ItemSignals.VisibleMarks>0,
            TEXT("feedback is painted on exact bag cell 19")))return;
        TakeFrame(TEXT("ui-12b-loaded"));Advance();break;
    case 591:
        if(Check(Drag(Satchel(19),Crate(15)),TEXT("return over a neighbouring object")))Advance();
        break;
    case 592:
        if(!Check(H->Board.Tiles.Contains(FFogTile(1,19))&&S.Caches[0].StockCount(1)==Subtest-1,
            TEXT("occupied return cannot remove or swap cargo")))return;
        if(Check(Drag(Satchel(19),Crate(34)),TEXT("return to another free corner")))Advance();
        break;
    case 593:
        if(!Check(H->Board.At(19)<0&&H->SearchBoard.Tiles.Contains(FFogTile(1,34))&&Me.Count(1)==0&&
            S.Caches[0].Returned.Contains(1),TEXT("container and backpack share one physical item and no duplicate stamp")))return;
        if(!Check(H->ItemSignals.Strength(FFogLanding::Container,{1,34})>0.f&&H->ItemSignals.VisibleMarks>0,
            TEXT("return marks the chosen container cell")))return;
        TakeFrame(TEXT("ui-12c-return"));
        if(Check(Drag(Crate(34),Satchel(0)),TEXT("attempt world-to-bag placement over an occupied cell")))Advance();
        break;
    case 594:
        if(!Check(H->SearchBoard.Tiles.Contains(FFogTile(1,34))&&Me.Count(1)==0&&S.Caches[0].StockCount(1)==Subtest,
            TEXT("invalid bag target leaves the world item in its chosen cell")))return;
        if(!Check(H->ItemSignals.Strength(FFogLanding::Bag,{1,0})==0.f,TEXT("reject never lights an invalid target")))return;
        Press(EKeys::F);Advance(595);
        break;
    case 595:
        if(!Check(Page==EFogPage::Transfer&&Me.Count(1)==0&&S.Caches[0].StockCount(1)==Subtest,
            TEXT("F still has no take-all path after a failed drag")))return;
        if(!Check(H->Board.At(18)<0&&Drag(Crate(34),Satchel(18)),TEXT("explicit drag to cell 18, leaving the right pocket column free")))return;
        Advance(596);break;
    case 596:
        if(!Check(Me.Count(1)==1&&H->SearchBoard.At(34)<0&&H->Board.At(18)>=0&&H->Board.At(19)<0,
            TEXT("selected cargo is in the bag before closing")))return;
        if(!Check(H->ItemSignals.Strength(FFogLanding::Bag,{1,18})>0.f&&H->ItemSignals.VisibleMarks>0,
            TEXT("exit command accepted while arrival indicator is live")))return;
        if(Click(EKeys::G))Advance(17);
        break;
    case 17:
        if(Elapsed<.48f)return;
        if(!Check(Page==EFogPage::Field&&Ch->LinkProp->IsVisible()&&!Me.Cargo.IsEmpty(),FString::Printf(TEXT("equipped live mesh and physical cargo page %d visible %d items %d"),int(Page),int(Ch->LinkProp->IsVisible()),Me.Cargo.Num())))return;
        MessageEnd=0;Press(EKeys::N);Advance();break;
    case 18:if(Elapsed<.4f)return;Frame(Ch->View==ERidgeCamera::Eye&&!Ch->bActionView&&Ch->ActionDistance<.01f,TEXT("ui-13-first"));break;
    case 19:
        if(!Check(Ch->Pose.bFirst&&Ch->View==ERidgeCamera::Eye,TEXT("actual eye-view pose entering the bag")))return;
        Press(EKeys::Tab);Advance(190);break;
    case 190:
        if(!Check(Page==EFogPage::Inventory,TEXT("live Tab inventory")))return;
        if(!Check(Me.Worn.Pouches==TArray<int32>{FogStore::RifleFull}&&H->CellSide>0&&H->QuickWidth>0,
            TEXT("ready for viewport transfer from the live pocket")))return;
        {
            const auto A=Physical(H->QuickAt+FVector2D(26,27));
            const auto B=Physical(H->BoardAt+FVector2D(.5,.5)*H->CellSide);
            if(!Check(H->Board.At(0)!=INDEX_NONE&&Drag(A,B),TEXT("drag quick item over an occupied bag cell")))return;
        }
        Advance(380);break;
    case 380:
        if(!Check(ReservePick==0&&Me.Worn.Used()==2&&!H->Dragging()&&!Me.Spares.Contains(FogStore::RifleFull),
            TEXT("occupied target preserves selection and contents")))return;
        {
            const auto A=Physical(H->QuickAt+FVector2D(26,27));
            const auto B=Physical(H->BoardAt+FVector2D(4.5,2.5)*H->CellSide);
            if(!Check(H->Board.Fits({FogStore::RifleFull,14})&&Drag(A,B),TEXT("drag pocket item to exact bag cells 14 and 19")))return;
        }
        Advance();break;
    case 381:
        if(!Check(ReservePick==INDEX_NONE&&Me.Worn.Used()==0&&Me.Spares.Contains(FogStore::RifleFull)&&
            H->Board.Tiles.Contains(FFogTile(FogStore::RifleFull,14))&&!H->Dragging(),
            TEXT("viewport drop releases both pocket cells and respects the chosen bag position")))return;
        {
            const auto A=Physical(H->BoardAt+FVector2D(4.5,3.5)*H->CellSide);
            const auto B=Physical(H->QuickAt+FVector2D(22,24));
            if(!Check(Drag(A,B),TEXT("drag the other half of the two-cell item back to the pocket")))return;
        }
        Advance();break;
    case 382:
        if(!Check(Me.Worn.Pouches==TArray<int32>{FogStore::RifleFull}&&Me.Worn.Used()==2&&!Me.Spares.Contains(FogStore::RifleFull)&&
            H->Board.At(14)==INDEX_NONE&&H->Board.At(19)==INDEX_NONE&&!H->Dragging(),TEXT("one physical item after a drag round trip")))return;
        if(!Check(H->ItemSignals.VisibleMarks>0&&!H->ItemSignals.Zones[FFogLanding::Quick].Marks.IsEmpty(),
            TEXT("quick slot highlights actual returned magazine")))return;
        TakeFrame(TEXT("ui-13-pocket"));
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgePulse")))
        {
            for(int32 I=0;I<6;++I){Hotkey(EKeys::B);Hotkey(EKeys::Tab);}
            if(!Check(Page==EFogPage::Inventory&&Me.Count(1)==1&&Me.Worn.Pouches.Num()==1&&!H->Dragging(),
                TEXT("rapid tab changes retain focus and single items")))return;
            Hotkey(EKeys::B);Advance(7181);break;
        }
        V->CheckClock=S.Elapsed;V->Sample=Ch->GetActorLocation();Press(EKeys::E);Advance(191);break;
    case 7181:
        if(!Check(Page==EFogPage::Health&&H->ItemSignals.VisibleMarks==0&&(!bReduceMotion||H->OpenPaper==1.f),
                TEXT("other page has no stale arrivals")))return;
        Hotkey(EKeys::Escape);Advance();break;
    case 7182:
        if(!Check(Page==EFogPage::Field&&Me.Count(1)==1&&Me.Worn.Pouches.Num()==1&&H->ItemSignals.VisibleMarks==0,
                TEXT("rapid exit has no deferred commands")))return;
        EndBench();break;
    case 191:
        if(!Check(Page==EFogPage::Loadout&&Ch->Pose.bFirst&&H->Stand&&H->FitSurface&&H->StandItem&&
            H->Stand->GetSocketTransform(TEXT("Head")).GetScale3D().GetMin()>.001&&
            Ch->GetMesh()->GetSocketTransform(TEXT("Head")).GetScale3D().GetMax()<.001,
            FString::Printf(TEXT("separate visible head: page=%d first=%d stand=%d capture=%d prop=%d head=%.4f player=%.4f"),
                int(Page),int(Ch->Pose.bFirst),int(!!H->Stand),int(!!H->FitSurface),int(!!H->StandItem),
                H->Stand?H->Stand->GetSocketTransform(TEXT("Head")).GetScale3D().GetMin():0.,
                Ch->GetMesh()->GetSocketTransform(TEXT("Head")).GetScale3D().GetMax())))return;
        if(Click(EKeys::F9,FogStore::Helmet))Advance();break;
    case 192:Press(EKeys::C);Advance();break;
    case 193:Frame(bInspectFit&&H->FitDetail==FogStore::Helmet&&Ch->View==ERidgeCamera::Eye&&
        H->StandCode==Me.Worn.Appearance(),TEXT("ui-13-visor"));break;
    case 194:
    {
        const auto P=Physical({H->Width*.5-40,H->Height*.5+36});
        if(Check(ProbePointer(GetWorld(),P,EProbe::Down,P),TEXT("press on zoomed field model")))Advance(370);
        break;
    }
    case 370:
        if(!Check(bFitDrag&&bInspectFit,TEXT("same drag path in the live raid")))return;
        if(Check(ProbePointer(GetWorld(),Physical(FitGrab+FVector2D(136,0)),EProbe::Move,Physical(FitGrab)),
            TEXT("field drag move")))Advance();
        break;
    case 371:
        if(!Check(FMath::Abs(FitYaw-85.f)<1.4f&&H->FitDetail==FogStore::Helmet,TEXT("close-up orbits while held")))return;
        if(Check(ProbePointer(GetWorld(),Physical(FitGrab+FVector2D(164,0)),EProbe::Up,Physical(FitGrab+FVector2D(136,0))),
            TEXT("move and release in one tick")))Advance();
        break;
    case 372:
        if(!Check(!bFitDrag&&FMath::Abs(FitYaw-102.5f)<1.4f&&FMath::Abs(H->FitAzimuth-121.5f)<1.4f&&Choice==FogStore::Helmet,
            TEXT("last move applied on release without changing item")))return;
        if(!Check(Ch->GetActorLocation().Equals(V->Sample,.01f)&&S.Elapsed>V->CheckClock+.4f,
            TEXT("field inspection captures input while the raid clock advances")))return;
        Press(EKeys::Escape);Advance(195);break;
    case 195:
        if(!Check(Page==EFogPage::Inventory&&!UGameplayStatics::IsGamePaused(this),TEXT("escape returns to bag, still running")))return;
        Press(EKeys::Tab);Advance();break;
    case 196:
        if(Elapsed<.21f)return;
        if(!Check(Page==EFogPage::Field&&Ch->View==ERidgeCamera::Eye&&!UGameplayStatics::IsGamePaused(this),
            TEXT("exit inventory in the original eye camera")))return;
        Inject(EKeys::K,true);Advance(20);break;
    case 20:if(Elapsed<.42f)return;Frame(Ch->bClose,TEXT("ui-14-focus"));break;
    case 21:
    {
        const FVector Tip=Ch->SignalPoint();
        const int Before=Me.Charge;
        Run->Pulse(0);
        if(!Check(Me.Charge==Before-1&&S.Pulses.Num()&&S.Pulses.Last().Source==0&&
            FVector::Dist(S.Pulses.Last().At,Tip)<.01&&FVector::Dist(Tip,Ch->LastCam)>20,
            TEXT("pulse starts at the animated terminal, never at the viewpoint")))return;
        Inject(EKeys::K,false);Inject(EKeys::S,true);Advance(210);break;
    }
    case 210:
        if(Ch->GetActorLocation().X>-4580)
        {
            if(Elapsed>4)Check(false,TEXT("cannot clear the crate in front of the camera"));
            return;
        }
        Inject(EKeys::S,false);Press(EKeys::N);Advance(22);break;
    case 22: if(Elapsed<.45f)return;Frame(Ch->View==ERidgeCamera::Eye&&Ch->bActionView&&Ch->ActionDistance<.01f&&Ch->Pose.bFirst,TEXT("ui-15-rig"));break;
    case 23:Inject(EKeys::LeftAlt,true);Inject(EKeys::D,true);Advance();break;
    case 24:
        if(Elapsed<.65f)return;
        Frame(Ch->Reach==1&&Ch->Pose.Reach>.95f&&Ch->Pose.Ankle[1].Y>72,TEXT("ui-16-step"));break;
    case 25:Press(EKeys::LeftShift);Advance();break;
    case 26:if(Elapsed<.48f)return;Frame(Ch->Reach==1&&Ch->Stance==ERidgeStance::Low,TEXT("ui-17-low"));break;
    case 27:Inject(EKeys::D,false);Press(EKeys::H);Inject(EKeys::LeftAlt,false);Press(EKeys::LeftShift);Advance();break;
    case 28:
        if(Elapsed<.71f)return;
        if(!Check(Bag->bLeftHand&&Ch->Pose.HandSide<0&&Ch->Pose.SwitchHands==0&&
            FVector::Dist(Ch->LinkProp->GetComponentLocation(),Ch->GetMesh()->GetSocketLocation(TEXT("Hand_L")))<9&&
            Ch->Pose.Reach==0,TEXT("pose withdraws smoothly and the other glove receives the prop")))return;
        Press(EKeys::N);Advance();break;
    case 29:if(Elapsed<.45f)return;Frame(Ch->View==ERidgeCamera::Eye&&!Ch->bActionView&&Ch->ActionDistance<.01f&&Ch->Pose.bFirst,TEXT("ui-18-carry"));break;
    case 30:
        if(!Check(Page==EFogPage::Field&&!H->Buttons.ContainsByPredicate([](const auto& B){return B.Key==EKeys::Tab;}),TEXT("minimal field leaves Tab as a keyboard shortcut")))return;
        Press(EKeys::Tab);Advance();break;
    case 31:Frame(Page==EFogPage::Inventory,TEXT("ui-19-bag"));break;
    case 32:
    {
        const int I=H->Board.Tiles.IndexOfByPredicate([](const auto& Tile){return Tile.Kind==FogStore::Water;});
        if(!Check(I!=INDEX_NONE&&H->Stand&&H->StandItem&&H->LiveSpan>0&&H->FitCode==Ch->WornCode,
            TEXT("live left model and exact carried meshes")))return;
        const int Cell=H->Board.Tiles[I].Cell+5;
        const auto Point=Physical(H->BoardAt+FVector2D(Cell%5+.5,Cell/5+.5)*H->CellSide);
        if(Check(ProbePointer(GetWorld(),Point,EProbe::Down,Point,EKeys::RightMouseButton)&&
                 ProbePointer(GetWorld(),Point,EProbe::Up,Point,EKeys::RightMouseButton),TEXT("right click lower cell of water")))Advance(450);
        break;
    }
    case 450:Frame(Page==EFogPage::Inventory&&bItemInfo&&Choice==FogStore::Water&&Me.Layout.IsValidIndex(BagPick)&&
             Me.Layout[BagPick].Kind==FogStore::Water&&!H->Dragging()&&Bag->Pieces(ERidgeItem::Canteen)==1,TEXT("ui-19-water"));break;
    case 451:
        for(const auto& Button:H->Buttons)if(Button.Key==EKeys::F12)
        {
            const auto P=Physical(Button.P+Button.Size*.5);
            V->Sample.X=FitYaw;
            if(Check(Drag(P,P-FVector2D(193*H->Scale,0)),TEXT("drag live model from left column")))Advance();
            return;
        }
        Check(false,TEXT("missing live model drag area"));break;
    case 452:
        if(!Check(FMath::Abs(FMath::FindDeltaAngleDegrees(V->Sample.X, double(FitYaw))+193*.625)<1.4&&FMath::IsNearlyEqual(H->FitAzimuth,FRotator::NormalizeAxis(FitYaw+49),.09f)&&!bFitDrag&&
            bItemInfo&&Choice==FogStore::Water&&Bag->Pieces(ERidgeItem::Canteen)==1,FString::Printf(TEXT("orbit preserves tile and rotates by pointer delta (start %.2f end %.2f lens %.2f pick %d)"),V->Sample.X,FitYaw,H->FitAzimuth,Choice)))return;
        if(Click(EKeys::B))Advance();break;
    case 453:Frame(Page==EFogPage::Health&&H->CellSide==0&&H->QuickWidth==0&&H->LiveSpan>0&&
        H->Buttons.ContainsByPredicate([](const auto& Button){return Button.Key==EKeys::Four;})&&
        !H->Buttons.ContainsByPredicate([](const auto& Button){return Button.Key==EKeys::BackSpace;}),TEXT("ui-19-health"));break;
    case 454:if(Click(EKeys::Tab))Advance();break;
    case 455:
        if(!Check(Page==EFogPage::Inventory&&!bItemInfo&&H->QuickWidth>0,TEXT("return from health to the bag")))return;
        if(!Check(H->AuditIndex(this),TEXT("each live id resolves to exactly one distinct design with sources, use and model")))return;
        V->Sample.X=S.Elapsed;
        if(Click(EKeys::F2))Advance(4551);break;
    case 4551:
        Frame(H->IndexItem==FogStore::Gear&&Page==EFogPage::Inventory&&H->CellSide==0&&LiveExpedition(),TEXT("ui-19-index-guns"));break;
    case 4552:
        if(Click(EKeys::F2,FogStore::Sidearms+1))Advance(45521);break;
    case 45521:
        Frame(H->IndexItem==FogStore::Sidearms+1,TEXT("ui-19-index-sidearm"));break;
    case 45522:
        if(Click(EKeys::F2,FogStore::Lenses))Advance(4553);break;
    case 4553:
        Frame(H->IndexItem==FogStore::Lenses,TEXT("ui-19-index-parts"),45531);break;
    case 45531:
        if(Click(EKeys::F2,FogStore::WideMag-1))Advance();break;
    case 45532:
        Frame(H->IndexItem==FogStore::WideMag-1,TEXT("ui-19-index-fitting"));break;
    case 45533:
        if(Click(EKeys::F2,FogStore::Plates))Advance();break;
    case 45534:
        if(Click(EKeys::F2,FogStore::PlateKind(3)))Advance();break;
    case 45535:
        Frame(H->IndexItem==FogStore::PlateKind(3),TEXT("ui-19-index-plate"),45536);break;
    case 45536:
        if(Click(EKeys::F2,FogStore::Kind(FogStore::Vest,2)))Advance();break;
    case 45537:
        Frame(H->IndexItem==FogStore::Kind(FogStore::Vest,2),TEXT("ui-19-index-vest"));break;
    case 45538:
        if(Click(EKeys::F2,FogStore::Kind(FogStore::Rig,3)))Advance();break;
    case 45539:
        Frame(H->IndexItem==FogStore::Kind(FogStore::Rig,3),TEXT("ui-19-index-rig"),45540);break;
    case 45540:
        Press(EKeys::Left);Advance();break;
    case 45541:
        if(!Check(H->IndexItem==FogStore::Plates,FString::Printf(TEXT("empty armored rig group is skipped backwards actual=%d"),H->IndexItem)))return;
        Press(EKeys::Right);Advance(45547);break;
    case 45547:
        if(!Check(H->IndexItem==FogStore::Kind(FogStore::Rig,1),TEXT("empty armored rig group is skipped forwards")))return;
        Press(EKeys::Right);Press(EKeys::Up);Advance(45542);break;
    case 45542:
        Frame(H->IndexItem==FogStore::Kind(FogStore::Helmet,3),TEXT("ui-19-index-helmet"));break;
    case 45543:
        if(Click(EKeys::F2,FogStore::Kind(FogStore::Mask,2)))Advance();break;
    case 45544:
        Frame(H->IndexItem==FogStore::Kind(FogStore::Mask,2),TEXT("ui-19-index-mask"));break;
    case 45545:
        if(Click(EKeys::F2,FogStore::Kind(FogStore::Headset,3)))Advance();break;
    case 45546:
        if(!Check(H->IndexItem==FogStore::Kind(FogStore::Headset,3),TEXT("independent mask links to actual headset")))return;
        Press(EKeys::Left);Advance(45548);break;
    case 45548:
        if(Check(H->IndexItem==FogStore::Kind(FogStore::Helmet,1),TEXT("head catalog skips unattached designs")))Advance(4554);
        break;
    case 4554:
        Press(EKeys::Five);Press(EKeys::Down);Advance();break;
    case 4555:
        Frame(H->IndexItem==FogStore::Supply(1,1,true),TEXT("ui-19-index-ammo"));break;
    case 4556:
    {
        const auto A=Physical(H->RoundAt+H->RoundSize*.5);
        V->Sample.Y=H->RoundAngle.X;
        if(Check(H->RoundSize.X>0&&Drag(A,A+FVector2D(H->RoundSize.X*.25*H->Scale,0)),TEXT("drag 3D round inside the guide")))Advance(45561);
        break;
    }
    case 45561:
        if(!Check(!H->bRoundGrab&&FMath::Abs(FMath::FindDeltaAngleDegrees(V->Sample.Y,H->RoundAngle.X)-60.)<1.5,
            TEXT("guide bullet rotates independently and releases capture")))return;
        Press(EKeys::Two);Advance(4557);break;
    case 4557:
        Frame(H->IndexItem==0,TEXT("ui-19-index-raw"));break;
    case 4558:
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgePurpose")))
        {
            if(H->OpenIndex(this,7))Advance(455801);
            break;
        }
        Press(EKeys::Three);Advance(45581);break;
    case 455801:Frame(H->IndexItem==7,TEXT("ui-purpose-rare"));break;
    case 455802:if(H->OpenIndex(this,FogStore::Clasps))Advance(455811);break;
    case 455811:Frame(H->IndexItem==FogStore::Clasps,TEXT("ui-purpose-clasps"));break;
    case 455812:if(H->OpenIndex(this,FogStore::Kind(FogStore::Safe,2)))Advance(455803);break;
    case 455803:Frame(H->IndexItem==FogStore::Kind(FogStore::Safe,2),TEXT("ui-purpose-safe"));break;
    case 455804:if(H->OpenIndex(this,FogStore::HeavyEmpty))Advance();break;
    case 455805:Frame(H->IndexItem==FogStore::HeavyEmpty,TEXT("ui-purpose-heavy"));break;
    case 455806:if(H->OpenIndex(this,FogStore::Mail))Advance();break;
    case 455807:Frame(H->IndexItem==FogStore::Mail,TEXT("ui-purpose-relay"));break;
    case 455808:
        if(!Check(!H->OpenIndex(this,FogStore::Kinds)&&H->IndexItem==FogStore::Mail,TEXT("unknown item refused without replacing last choice")))return;
        Advance();break;
    case 455809:Frame(H->IndexItem==FogStore::Mail,TEXT("ui-purpose-unknown"));break;
    case 455810:Press(EKeys::Three);Advance(45581);break;
    case 45581:
        if(!Check(H->IndexItem==FogStore::Echo,TEXT("mission items are separate from materials")))return;
        Press(EKeys::Four);Advance(4559);break;
    case 4559:
        Frame(H->IndexItem==FogStore::CareBrace,TEXT("ui-19-index-medical"));break;
    case 4560:
        if(Click(EKeys::Escape))Advance();break;
    case 4561:
        if(!Check(Page==EFogPage::Inventory&&H->IndexItem<0&&H->QuickWidth>0&&S.Elapsed>V->Sample.X+.7&&
            Bag->Pieces(ERidgeItem::Canteen)==1&&V->Ledger.Revision==0&&H->Board.Tiles==Me.Layout,
            TEXT("guide returns to the same live bag without pausing, spending, equipping or revealing a container")))return;
        Inject(EKeys::LeftAlt,true);Advance();break;
    case 4562:
    {
        const auto* Bottle=H->Board.Tiles.FindByPredicate([](const FFogTile& Tile){return Tile.Kind==FogStore::Water;});
        if(!Check(Bottle!=nullptr,TEXT("bottle still accessible after dismissing guide")))return;
        const auto P=Satchel(Bottle->Cell+5);
        if(!Check(ProbePointer(GetWorld(),P,EProbe::Down,P,EKeys::RightMouseButton)&&
                  ProbePointer(GetWorld(),P,EProbe::Up,P,EKeys::RightMouseButton),TEXT("Alt right-click a specific item")))return;
        Advance();break;
    }
    case 4563:
        Inject(EKeys::LeftAlt,false);
        if(!Check(H->IndexItem==FogStore::Water&&!H->ItemMenu.Open()&&Bag->Pieces(ERidgeItem::Canteen)==1,
            TEXT("Alt right-click shows the exact design without using it")))return;
        Press(EKeys::Escape);Advance();break;
    case 4564:
        if(!Check(Page==EFogPage::Inventory&&H->IndexItem<0&&bItemInfo&&Me.Layout.IsValidIndex(BagPick)&&
            Me.Layout[BagPick].Kind==FogStore::Water&&H->Board.Tiles==Me.Layout,TEXT("guide returns with inspected item selected")))return;
        if(Click(EKeys::Tab))Advance(33);break;
    case 33:
        if(!Check(Page==EFogPage::Field&&!H->Buttons.ContainsByPredicate([](const auto& B){return B.Key==EKeys::P;}),TEXT("minimal field leaves P as a keyboard shortcut")))return;
        Press(EKeys::P);Advance();break;
    case 34:Frame(Page==EFogPage::Pause,TEXT("ui-20-pause"));break;
    case 35:if(Click(EKeys::F1))Advance();break;
    case 36:Frame(Page==EFogPage::Instructions,TEXT("ui-21-guide"));break;
    case 37:Press(EKeys::Escape);Advance();break;
    case 38:
        if(!Check(Page==EFogPage::Pause&&!S.bEnded&&UGameplayStatics::IsGamePaused(this),
            TEXT("Esc from the pause guide keeps the parent and the world paused")))return;
        Press(EKeys::P);Advance(3801);break;
    case 3801:
        if(!Check(Page==EFogPage::Field,TEXT("resume from parent")))return;
        Press(EKeys::U);Advance();break;
    case 3802:
        if(!Check(Page==EFogPage::FieldOrders,TEXT("field orders before chart drilldown")))return;
        V->SampleCount=S.MarkNode;
        if(Click(EKeys::M))Advance();break;
    case 3803:Frame(Page==EFogPage::District&&PanelReturn==EFogPage::FieldOrders,TEXT("map-from-orders"));break;
    case 3804:if(Click(EKeys::M))Advance();break;
    case 3805:
        if(!Check(Page==EFogPage::FieldOrders&&V->SampleCount==S.MarkNode,TEXT("map corner returns to orders and keeps the mark")))return;
        Press(EKeys::M);Advance();break;
    case 3806:Press(EKeys::ThumbMouseButton);Advance();break;
    case 3807:
        if(!Check(Page==EFogPage::FieldOrders&&V->SampleCount==S.MarkNode,TEXT("Mouse Back returns to orders")))return;
        Press(EKeys::Escape);Advance();break;
    case 3808:
        if(!Check(Page==EFogPage::Field&&!S.bEnded,TEXT("last layer resumes the live field")))return;
        if(!Check(FieldBindings.IsEmpty()&&V->SlotName(0).StartsWith(TEXT("Test_Fog_")),
            TEXT("use remapped input in an isolated clean profile only")))return;
        FieldBindings={{EKeys::M,EKeys::NumPadTwo},{EKeys::Tab,EKeys::NumPadOne},{EKeys::U,EKeys::NumPadThree},
            {EKeys::Escape,EKeys::NumPadFour},{EKeys::F,EKeys::V},{EKeys::V,EKeys::F},
            {EKeys::R,EKeys::NumPadFive},{EKeys::B,EKeys::NumPadSix}};
        if(!Check(FogKeys::Prompt(this,TEXT("F   搜索    /    按住 V 拖动箱子"))==TEXT("V   搜索    /    按住 F 拖动箱子")&&
            FogKeys::Prompt(this,TEXT("B 站 · 06 门禁台"))==TEXT("B 站 · 06 门禁台")&&
            FogKeys::Prompt(this,TEXT("去 R 开启中继台，按 R 压弹，按 B 检查伤势"))==TEXT("去 R 开启中继台，按 Num5 压弹，按 Num6 检查伤势"),
            TEXT("remap composite prompt once, preserving names and numbers")))return;
        Press(EKeys::NumPadOne);Advance(3901);break;
    case 3901:Frame(Page==EFogPage::Inventory,TEXT("bindings-pack"));break;
    case 3902:Press(EKeys::Tab);Advance();break;
    case 3903:
        if(!Check(Page==EFogPage::Inventory,TEXT("vacated tab cannot close a rebound pack")))return;
        Press(EKeys::NumPadThree);Advance();break;
    case 3904:Frame(Page==EFogPage::FieldOrders,TEXT("bindings-orders"),
        FParse::Param(FCommandLine::Get(),TEXT("RidgeGoalSwitch"))?3880:3905);break;
    case 3880:
        if(!Check(!Me.bMail&&S.Contract>=0&&!S.Line.bGone,TEXT("independent commission and unclaimed parcel")))return;
        if(Click(EKeys::Eight))Advance();break;
    case 3881:
        Frame(Page==EFogPage::FieldOrders&&FogGoal::Following(S,7)&&!Me.bMail&&
            FogGoal::Title(S).StartsWith(TEXT("复线"))&&FogGoal::Next(*Run)==Run->ParcelBrief()&&
            Run->Objective()==Run->LineTarget(Me),TEXT("goals-01-relay"));break;
    case 3882:Press(EKeys::NumPadTwo);Advance();break;
    case 3883:Frame(Page==EFogPage::District&&FogGoal::Following(S,7),TEXT("goals-02-chart"));break;
    case 3884:Press(EKeys::BackSpace);Advance();break;
    case 3885:
        if(!Check(S.bRouteMuted&&FogGoal::Title(S).IsEmpty()&&FogGoal::Next(*Run).IsEmpty()&&!Run->NextTurn.IsSet(),
            TEXT("cancel removes both directions and task highlight")))return;
        Press(EKeys::BackSpace);Advance();break;
    case 3886:
        if(!Check(FogGoal::Following(S,7),TEXT("restore the chosen parcel")))return;
        Run->Track(7,Fog::West,true);Advance();break;
    case 3887:
        if(!Check(S.MarkNode==Fog::West&&Run->Objective()==Fog::West&&FogGoal::Title(S).IsEmpty(),TEXT("custom pin overrides task")))return;
        Press(EKeys::Eight);Advance();break;
    case 3888:Press(EKeys::Enter);Advance();break;
    case 3889:Frame(Page==EFogPage::Field&&!Me.bMail&&FogGoal::Following(S,7),TEXT("goals-03-before-box"));break;
    case 3890:Press(EKeys::NumPadThree);Advance();break;
    case 3891:if(Click(EKeys::Seven))Advance();break;
    case 3892:Frame(Page==EFogPage::FieldOrders&&FogGoal::Following(S,6)&&!Me.bMail&&
        FogGoal::Title(S).StartsWith(TEXT("委托"))&&FogGoal::Next(*Run)==Run->OrderBrief()&&
        Run->Objective()==Run->Assignment(),TEXT("goals-04-contract"));break;
    case 3893:Press(EKeys::NumPadTwo);Advance();break;
    case 3894:Frame(Page==EFogPage::District&&FogGoal::Following(S,6),TEXT("goals-05-contract-chart"));break;
    case 3895:Press(EKeys::Enter);Advance();break;
    case 3896:Frame(Page==EFogPage::Field&&FogGoal::Following(S,6),TEXT("goals-06-live"));break;
    case 3897:Press(EKeys::NumPadThree);Advance(3905);break;
    case 3905:Press(EKeys::NumPadTwo);Advance();break;
    case 3906:Frame(Page==EFogPage::District,TEXT("bindings-chart"));break;
    case 3907:Press(EKeys::NumPadFour);Advance();break;
    case 3908:
        if(!Check(Page==EFogPage::FieldOrders,TEXT("extra back key returns exactly one layer")))return;
        Press(EKeys::Escape);Advance();break;
    case 3909:
        if(!Check(Page==EFogPage::Field&&!S.bEnded&&PressedBindings.IsEmpty(),TEXT("bare Escape stays available")))return;
        Press(EKeys::F1);Advance();break;
    case 3910:Frame(Page==EFogPage::Instructions,TEXT("bindings-guide"));break;
    case 3911:
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeFirstHelp"))){Press(EKeys::Escape);Advance();break;}
        if(Click(EKeys::PageDown))Advance(3913);
        break;
    case 3913:
        if(!Check(FirstSteps.bGuide&&Page==EFogPage::Instructions&&KeyName(EKeys::F)==TEXT("V")&&
            KeyName(EKeys::M)==KeyName(EKeys::NumPadTwo),TEXT("four steps in action use current key bindings")))return;
        TakeFrame(TEXT("steps-bound"));Advance(3914);break;
    case 3914:Press(EKeys::Escape);Advance(3915);break;
    case 3915:
        if(!Check(!FirstSteps.bGuide&&Page==EFogPage::Instructions,TEXT("dismiss guide without dismissing controls")))return;
        Press(EKeys::Escape);Advance(3912);break;
    case 3912:
        if(!Check(Page==EFogPage::Field&&!S.bEnded,TEXT("closing the guide cannot abandon")))return;
        FieldBindings.Reset();
        Press(EKeys::P);Advance(39);break;
    case 39:
            if(ReadCheck&&!Check(bLargePrint&&H->bReadLarge&&Page==EFogPage::Pause,TEXT("large labels survived field travel and guide hotkeys")))return;
            if(ReadCheck)TakeFrame(TEXT("read-pause"));
            if(Click(EKeys::Home))Advance();break;
    case 40:Frame(Page==EFogPage::Confirm,TEXT("ui-22-abandon"));break;
    case 41:Press(EKeys::Escape);Advance();break;
    case 42:if(!Check(Page==EFogPage::Pause&&!S.bEnded,TEXT("back cancels abandon")))return;
        Press(EKeys::Home);Advance();break;
    case 43:if(Click(EKeys::Enter))Advance();break;
    case 44:if(Elapsed<.49f)return;Frame(S.bEnded&&Me.Outcome==EFogOutcome::Abandoned&&V->Ledger.Revision==0,TEXT("ui-23-report"));break;
    case 45:
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFaultAudit")))
        {
            if(!Check(S.bEnded&&S.bPractice&&V->Slot<0,TEXT("inject field fault in an empty isolated rehearsal only")))return;
            UGameplayStatics::SetGamePaused(this,false);
            Run->bMapFault=true;Run->bReady=false;Advance(3046);break;
        }
        EndBench();break;
    default:Check(false,FString::Printf(TEXT("unexpected UI test stage %d"),Stage));break;
    }
}
#endif
