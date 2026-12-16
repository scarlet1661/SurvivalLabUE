#include "RidgeController.h"
#include "FogStockModels.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Sound/SoundWave.h"
#include "Engine/GameViewportClient.h"
#include "Components/SceneCaptureComponent2D.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
// Exercises the same Canvas hotspots that a pointer hits. No desktop input,
// profile access or synthetic item grants. A seeded practice session uses
// the real equipment cache at the western arrival point.
void ARidgeController::DisplayBench()
{
    auto* V=Voyage();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    auto* Ch=Runner();
    if(!V||!H||!Ch||bChangingWorld||Stage==9999||Elapsed<.18f)return;
    auto Check=[&](bool OK,const FString& What)
    {
        Require(OK,What);
        if(!OK)EndBench();
        return OK;
    };
    auto Press=[&](FKey K){Inject(K,true);Inject(K,false);};
    auto Click=[&](FKey K,int Item=-1,bool Nav=false)
    {
        for(const auto& B:H->Buttons)
        {
            if(B.Key!=K||B.bNav!=Nav||B.Index!=Item)continue;
            const auto P=(B.P+B.Size*.5)*H->Scale;
            return Check(H->DispatchClick(P.X+H->Left,P.Y+H->Top),FString(TEXT("click: "))+K.ToString());
        }
        return Check(false,FString::Printf(TEXT("missing control %s item=%d stage=%d page=%d"),*K.ToString(),Item,Stage,int(Page)));
    };
    auto Frame=[&](bool OK,const TCHAR* Name)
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
        TakeFrame(Name);Advance();
    };
    if(!InFog())
    {
        if(Stage==0&&Elapsed<.69f)return;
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
        switch(Stage)
        {
        case 0:
            if(!Check(Page==EFogPage::Depot&&V->Slot<0&&V->Ledger.Revision==0&&!bCaptured,TEXT("fresh isolated desktop-free display proof")))return;
            if(!Check(H->DispatchFont&&H->Symbols&&H->RidgePlan&&H->BasinPlan&&H->RackSurface&&H->CloseSurface&&H->Rack&&H->Samples.Num()==43&&UE_ARRAY_COUNT(Dispatch::Names)==43&&H->Views.Num()==4&&H->DetailLens,TEXT("all cooked display assets resolved")))return;
            for(auto* Key:{TEXT("fasten"),TEXT("loosen"),TEXT("clasp"),TEXT("place")})
                if(!Check(Ch->Sounds.FindRef(Key)!=nullptr,TEXT("live outfit foley ")+FString(Key)))return;
            for(int I=-1;I<H->Views.Num();++I)
            {
                auto* Target=I<0?H->Rack.Get():H->Views[I].Get();
                TArray<FColor> Pixels;
                if(!Check(Target&&Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels)&&Pixels.Num()==Target->SizeX*Target->SizeY,TEXT("capture readable")))return;
                const int N=I<0?Dispatch::Side:1;
                for(int A=0;A<(I<0?43:1);++A)
                {
                    const int W=Target->SizeX/N,D=Target->SizeY/N;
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
        case 1: if(Click(EKeys::E,-1,true))Advance(100);break;
        case 100:Frame(Page==EFogPage::Loadout&&V->Selected.Empty()&&Ch->WornMask==0,TEXT("ui-20-empty-fit"));break;
        case 101:if(Click(EKeys::X))Advance();break;
        case 102:Frame(Page==EFogPage::Loadout&&V->Selected.Rank[0]==1&&V->Selected.Rank[1]==1&&
            V->Selected.Rank[2]==1&&V->Selected.Rank[3]==1&&V->Selected.Rank[7]==1&&
            V->Selected.Pouches.Num()==3&&Ch->bPreviewPrimary&&Ch->LinkProp&&Ch->LinkProp->IsVisible()&&Ch->bWearingPack&&
            V->Ledger.Revision==0,TEXT("ui-21-ready"));break;

        case 103:
        case 120:case 121:case 122:case 123:case 124:case 125:case 126:
        {
            // At all eight detents each body hotspot has its own clickable centre.
            TArray<FVector2D> Pins;
            for(const auto& B:H->Buttons)
                if(B.Key==EKeys::F9&&B.Size.X==22&&B.Size.Y==22)Pins.Add(B.P+B.Size*.5);
            double Gap=1.e5;
            for(int I=0;I<Pins.Num();++I)for(int J=0;J<I;++J)
                Gap=FMath::Min(Gap,FVector2D::Distance(Pins[I],Pins[J]));
            if(!Check(Pins.Num()==8&&Gap>=19.9&&V->Selected.Wardrobe()==143&&
                OutfitTurn==(Stage==103?0:Stage-119),FString::Printf(TEXT("8 distinct body pins at detent %d gap %.1f"),OutfitTurn,Gap)))return;
            if(Click(EKeys::D))Advance(Stage==103?120:Stage+1);
            break;
        }
        case 127:
            if(!Check(!OutfitTurn&&V->Ledger.Revision==0,TEXT("orbit returns to front without spending inventory")))return;
            if(Click(EKeys::E))Advance(104);break;
        case 104:Frame(Page==EFogPage::Depot&&!V->Selected.Empty(),TEXT("ui-22-equipped"));break;
        case 105:if(Click(EKeys::B,-1,true))Advance();break;
        case 106:Frame(Page==EFogPage::Market&&V->Ledger.Credits==1800,TEXT("ui-23-market"));break;
        case 107:if(Click(EKeys::K))Advance();break;
        case 108:Frame(Page==EFogPage::Bench&&UpgradeTo==2,TEXT("ui-24-upgrade"));break;
        case 109:if(Click(EKeys::E))Advance();break;
        case 110:if(Click(EKeys::N))Advance();break;
        case 111:
            if(!Check(V->Selected.Empty()&&!Ch->bPreviewPrimary&&!Ch->bWearingPack&&V->Ledger.Revision==0,TEXT("fitting is reversible before deployment")))return;
            if(Click(EKeys::Tab,-1,true))Advance(2);break;
        case 2: Frame(Page==EFogPage::Warehouse,TEXT("ui-01-stores"));break;
        case 3: if(Click(EKeys::R,-1,true))Advance();break;
        case 4: Frame(Page==EFogPage::Workshop,TEXT("ui-02-shop"));break;
        case 5: if(Click(EKeys::Q,-1,true))Advance();break;
        case 6: Frame(Page==EFogPage::Contracts,TEXT("ui-03-jobs"));break;
        case 7: if(Click(EKeys::M,-1,true))Advance();break;
        case 8: Frame(Page==EFogPage::LinePlan,TEXT("ui-04-line"));break;
        case 9: if(Click(EKeys::P,-1,true))Advance();break;
        case 10:Frame(Page==EFogPage::Settings,TEXT("ui-05-settings"));break;
        case 11:Press(EKeys::Escape);Advance();break;
        case 12:if(Click(EKeys::F6,-1,true))Advance();break;
        case 13:Frame(Page==EFogPage::Field&&!bCaptured,TEXT("ui-06-court"));break;
        case 14:if(Click(EKeys::Tab))Advance();break;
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
    if(!Run||!Run->bReady)return;
    auto& S=Run->R();auto& Me=Run->Player();
    auto* Bag=Ch->Pack();
    auto Empty=[&](){return !Me.bHasPack&&!Me.bEquipped&&!Me.Shield&&!Ch->bWearingPack&&!Bag->Occupied()&&
        !Bag->bScanner&&Ch->LinkProp&&!Ch->LinkProp->IsVisible()&&!Me.Charge&&Me.Module<0;};
    switch(Stage)
    {
    case 0:
        if(Elapsed<.61f)return;
        if(!Check(Empty()&&S.bPractice&&S.Caches[0].Equipment==Fog::FieldSet,TEXT("new round: no cargo, kit, charges, shield or backpack")))return;
        Run->Pulse(0);Run->Action(0,EFogActivity::Charge);Run->Isolate(0);Run->Tool(0);
        if(!Check(!S.Sent&&Me.Activity==EFogActivity::None&&Me.ToolReady<=0&&!Run->EquipFound(0,Fog::FieldSet)&&Empty(),
            TEXT("no equipment operations before searching")))return;
        MessageEnd=0;Advance();break;
    case 1:Frame(Empty(),TEXT("ui-09-empty"));break;
    case 2:if(Click(EKeys::M))Advance();break;
    case 3:Frame(Page==EFogPage::District&&UGameplayStatics::IsGamePaused(this),TEXT("ui-10-chart"));break;
    case 4:if(Click(EKeys::F8,Fog::East))Advance();break;
    case 5:
        if(!Check(S.MarkNode==Fog::East&&Run->Objective()==Fog::East,TEXT("explicit gate click on the plan")))return;
        if(Click(EKeys::F8,0))Advance();break;
    case 6:
        if(!Check(S.MarkNode==0&&Run->Objective()==0,TEXT("clicking the entry crate replaces the gate")))return;
        if(Click(EKeys::M))Advance();break;
    case 7: Inject(EKeys::W,true);Advance();break;
    case 8:
        if(Ch->GetActorLocation().X<-4240)
        {
            if(Elapsed>4)Check(false,TEXT("cannot reach crate"));return;
        }
        Inject(EKeys::W,false);Advance();break;
    case 9:
        if(Elapsed<.39f)return;
        if(!Check(Run->Near(Me)==0&&Empty()&&!Run->EquipFound(0,Fog::FieldSet),TEXT("an unopened crate grants nothing")))return;
        Press(EKeys::F);Advance();break;
    case 10:if(Elapsed<.95f)return;Frame(Empty()&&S.Caches[0].bSearched,TEXT("ui-11-discovery"));break;
    case 11: Press(EKeys::G);Advance();break;
    case 12:Frame(Empty()&&Page==EFogPage::Transfer,TEXT("ui-12-transfer"));break;
    case 13:if(Click(EKeys::One))Advance();break;
    case 14:
        if(!Check(Me.bEquipped&&Bag->bScanner&&Me.Charge==12&&!Me.bHasPack&&S.Caches[0].Equipment==Fog::FieldPack&&
            !Run->EquipFound(0,Fog::LinkUnit),TEXT("single tool pickup does not issue a bag or duplicate a tool")))return;
        Press(EKeys::Enter);Advance();break;
    case 15:
        if(!Check(Me.Cargo.IsEmpty()&&Bag->Pieces(ERidgeItem::Scanner)==1,TEXT("held tool is not a backpack")))return;
        if(Click(EKeys::Two))Advance();break;
    case 16:
        if(!Check(Me.bHasPack&&Me.bEquipped&&Bag->Capacity==20&&Bag->Pieces(ERidgeItem::Canteen)==1&&
            !Run->EquipFound(0,Fog::FieldSet)&&!S.Caches[0].Equipment,TEXT("explicit backpack, one pack of supplies only")))return;
        if(Click(EKeys::F))Advance();break;
    case 17:
        if(Elapsed<.48f)return;
        if(!Check(Page==EFogPage::Field&&Ch->LinkProp->IsVisible()&&!Me.Cargo.IsEmpty(),TEXT("equipped live mesh and physical cargo")))return;
        MessageEnd=0;Press(EKeys::N);Advance();break;
    case 18:if(Elapsed<.4f)return;Frame(Ch->View==ERidgeCamera::Eye,TEXT("ui-13-first"));break;
    case 19:
        if(!Check(Ch->Pose.bFirst&&Ch->View==ERidgeCamera::Eye,TEXT("actual eye-view pose entering the bag")))return;
        Press(EKeys::Tab);Advance(190);break;
    case 190:
        if(!Check(Page==EFogPage::Inventory,TEXT("live Tab inventory")))return;
        V->CheckClock=S.Elapsed;V->Sample=Ch->GetActorLocation();Press(EKeys::E);Advance();break;
    case 191:
        if(!Check(Page==EFogPage::Loadout&&Ch->Pose.bFirst&&H->Stand&&H->FitSurface&&H->StandItem&&
            H->Stand->GetSocketTransform(TEXT("Head")).GetScale3D().GetMin()>.001&&
            Ch->GetMesh()->GetSocketTransform(TEXT("Head")).GetScale3D().GetMax()<.001,
            TEXT("field diagram has a complete head without unhiding the first-person body")))return;
        if(Click(EKeys::F9,FogStore::Helmet))Advance();break;
    case 192:Press(EKeys::C);Advance();break;
    case 193:Frame(bInspectFit&&H->FitDetail==FogStore::Helmet&&Ch->View==ERidgeCamera::Eye&&
        H->StandCode==Me.Worn.Appearance(),TEXT("ui-13-visor"));break;
    case 194:
        if(!Check(Ch->GetActorLocation().Equals(V->Sample,.01f)&&FMath::Abs(S.Elapsed-V->CheckClock)<.001f,
            TEXT("field inspection cannot advance movement or the raid clock")))return;
        Press(EKeys::Escape);Advance();break;
    case 195:
        if(!Check(Page==EFogPage::Inventory&&UGameplayStatics::IsGamePaused(this),TEXT("escape returns to bag, still paused")))return;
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
    case 22: if(Elapsed<.45f)return;Frame(Ch->View==ERidgeCamera::Front,TEXT("ui-15-rig"));break;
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
    case 29:if(Elapsed<.45f)return;Frame(Ch->View==ERidgeCamera::Follow,TEXT("ui-18-carry"));break;
    case 30:if(Click(EKeys::Tab))Advance();break;
    case 31:Frame(Page==EFogPage::Inventory,TEXT("ui-19-bag"));break;
    case 32:if(Click(EKeys::Tab))Advance();break;
    case 33:if(Click(EKeys::P))Advance();break;
    case 34:Frame(Page==EFogPage::Pause,TEXT("ui-20-pause"));break;
    case 35:if(Click(EKeys::F1))Advance();break;
    case 36:Frame(Page==EFogPage::Instructions,TEXT("ui-21-guide"));break;
    case 37:Press(EKeys::Escape);Advance();break;
    case 38:Press(EKeys::P);Advance();break;
    case 39:if(Click(EKeys::Home))Advance();break;
    case 40:Frame(Page==EFogPage::Confirm,TEXT("ui-22-abandon"));break;
    case 41:Press(EKeys::Escape);Advance();break;
    case 42:if(!Check(Page==EFogPage::Pause&&!S.bEnded,TEXT("back cancels abandon")))return;
        Press(EKeys::Home);Advance();break;
    case 43:if(Click(EKeys::Enter))Advance();break;
    case 44:if(Elapsed<.49f)return;Frame(S.bEnded&&Me.Outcome==EFogOutcome::Abandoned&&V->Ledger.Revision==0,TEXT("ui-23-report"));break;
    default:EndBench();break;
    }
}
#endif
