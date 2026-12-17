#include "RidgeController.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogPointerCheck.h"
#include "RidgeRival.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::AmmoBench()
{
    using namespace FogStore;
    auto* Ch=Runner();
    auto* Run=Fog();
    if(!Ch||!Ch->LinkProp||!Run||!Run->bReady)return;
    const bool Reel=FParse::Param(FCommandLine::Get(),TEXT("RidgeMotionClip"));
    if(Reel&&(Stage==101||Stage==1))
        TakeFrame(FString::Printf(TEXT("hand-film-%04d"),SamplePatches++));
    auto Photo=[&](const TCHAR* Key){if(!Reel)TakeFrame(Key);};
    auto& W=Run->Player();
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
    auto Seed=[&](TArray<int32> Items,TArray<int32> Cells)
    {
        W.Charge=0;W.bMagazine=true;W.bLoanMagazine=false;W.ActiveCapacity=12;
        W.LoadedType=0;W.NextSupply=INDEX_NONE;W.CountView={};
        W.Spares.Reset();Webbing.Pouches=MoveTemp(Items);Webbing.PocketCells=MoveTemp(Cells);
        Run->ApplyCargo(W);
        KitPeak=0;KitMin=999;
        KitOrigin.X=W.WornMass();KitOrigin.Y=0;
    };
    const bool Packing=W.Activity==EFogActivity::PackRounds;
    if(Stage==0)
    {
        if(Elapsed<.76f)return;
        if(!Check(Run->R().bPractice&&Page==EFogPage::Field&&W.bEquipped&&W.Charge==12&&
            Webbing.Rank[Rig]==2,TEXT("isolated practice loadout with 8-cell chest rig")))return;
        // Keep this close-up stationary. A controlled, real hit is applied
        // below after the uninterrupted clip, including the in-hand case.
        for(auto& Rival:Run->R().Runners)if(Rival.Id)
        {
            if(auto* AI=Rival.Pilot.Get()){AI->StopRace();AI->SetActorTickEnabled(false);}
            Rival.NextPlan=1.e5f;
        }
        SetControlRotation(FRotator(0,0,0));MessageEnd=0;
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
            return;
        }
        if(!Check(bObserved&&KitPeak==Expected&&W.Charge==Expected&&W.Bullets()==(Stage==1?10:0)&&
            W.Activity==EFogActivity::None&&Webbing.PocketCells[0]==(Stage==1?2:0)&&Webbing.PocketCells[1]==1&&
            Webbing.Pouches[0]==Mag&&Webbing.Pouches[1]==Mag&&Webbing.Pouches.Num()==(Stage==1?3:2)&&
            (Stage==3||Webbing.PocketCells.Last()==4),TEXT("exact new shell seated, old shell goes into its cell and packets vanish only when empty")))return;
        if(!Check(KitOrigin.Y<1.,FString::Printf(TEXT("no gap on pickup, travel or return, worst wrist error %.3f cm"),KitOrigin.Y)))return;
        if(Stage==1){Tap(EKeys::H);Advance();return;}
        Advance(4);return;
    }
    if(Stage==2)
    {
        if(Elapsed<.48f)return;
        if(W.Charge){Run->Pulse(0);return;}
        if(!Check(P.HandSide<0&&Run->R().Sent==12&&W.Bullets()==10,TEXT("actual use of all twelve leaves ten loose rounds")))return;
        KitPeak=0;KitOrigin.X=W.WornMass();Tap(EKeys::R);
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
        if(!Check(Packing&&Job.Goal==6&&Job.Done==3&&Job.Mag.Kind==Supply(2,3,false,WideSize)&&!W.bMagazine,
            TEXT("partial extended shell will not mix two families")))return;
        Tap(EKeys::F);
        if(!Check(W.Activity==EFogActivity::None&&Webbing.Pouches[0]==Supply(2,3,false,WideSize)&&Webbing.Pouches[1]==Supply(2,3,true)&&W.Bullets()==15,
            TEXT("interruption retains three loaded and three loose, without repeating the last step")))return;
        Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::Charge&&W.Charge==0,TEXT("partially loaded spare takes priority on R")))return;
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
        if(Elapsed<1.68f)return;
        if(!Check(W.Charge==3&&W.LoadedType==2&&W.ActiveCapacity==WideSize&&Webbing.Pouches[0]==Mag&&W.Bullets()==12,
            TEXT("ordinary exchange retained shell size, type and count")))return;
        Seed({Supply(1,2,true)},{3});
        W.bMagazine=false;Run->ApplyCargo(W);Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::None&&W.Bullets()==2,TEXT("loose rounds cannot create a missing magazine")))return;
        W.bMagazine=true;W.bLoanMagazine=true;Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::None&&W.Bullets()==2,TEXT("loan shell cannot swallow player property")))return;
        W.bLoanMagazine=false;W.Spares.Add(Box);Run->ApplyCargo(W);Tap(EKeys::R);
        if(!Check(Job.bMounted&&Job.Goal==2,TEXT("reuse an owned empty mounted shell with no spares")))return;
        Advance();return;
    }
    if(Stage==7)
    {
        if(Elapsed<4.9f)return;
        if(!Check(W.Activity==EFogActivity::None&&W.Charge==2&&W.LoadedType==1&&W.Bullets()==0&&
            W.Spares==TArray<int32>{Box}&&Ch->MagazineProp->IsVisible()&&!Ch->HandMagazine->IsVisible(),
            TEXT("R leaves backpack packet untouched and returns the magazine to its original mount")))return;
        W.Charge=0;Tap(EKeys::R);
        if(!Check(W.Activity==EFogActivity::None&&W.Spares==TArray<int32>{Box},TEXT("backpack is not a quick supply source")))return;
        Seed({Mag,Mag,Supply(2,4,true)},{0,1,3});
        W.Spares={Supply(1,3,true),Supply(1,3,true),Box,WideMag};
        W.Layout.Reset();
        Run->ApplyCargo(W);
        Tap(EKeys::Tab);Advance();return;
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
        EndBench();return;
    }
    using namespace FogProbe;
    auto* H=Cast<ARidgeHUD>(GetHUD());
    if(H&&H->Board.Tiles!=W.Layout&&Elapsed<4.f)return;
    if((Stage==8||!H||Page!=EFogPage::Inventory||H->Board.Tiles!=W.Layout||H->PocketSites.Num()!=8)&&
       !Check(H&&Page==EFogPage::Inventory&&H->Board.Tiles==W.Layout&&H->PocketSites.Num()==8,
        TEXT("live pack and toolbar use the actual pocket and bag layouts")))return;
    auto DragItem=[&](FVector2D From,FVector2D To)
    {
        const FVector2D A=FVector2D(H->Left,H->Top)+From*H->Scale;
        const FVector2D B=FVector2D(H->Left,H->Top)+To*H->Scale;
        return ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A)&&
            ProbePointer(GetWorld(),B,EProbe::Up,A);
    };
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
        if(!Check(DragItem(Quick(3),Quick(1)),TEXT("try an incompatible packet in the same rig")))return;
        Advance(91);return;
    }
    if(Stage==91)
    {
        if(!Check(W.Activity==EFogActivity::None&&Webbing.Pouches[1]==Supply(1,3)&&
            Webbing.Pouches[2]==Supply(2,4,true),TEXT("incompatible packet will not replace contents")))return;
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
