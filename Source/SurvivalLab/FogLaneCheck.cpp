#include "FogRun.h"
#include "FogCabin.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

#if !UE_BUILD_SHIPPING
// Compare the last rendered mark (not an assumed screen centre) and the
// instantaneous bore at a fixed target plane, before applying the new impulse.
static FVector SightMark(const ARidgeCharacter* Ch,int Glass)
{
    const auto& Frame=Ch->LinkProp->GetComponentTransform();
    FVector Mark=Frame.TransformPosition(FVector(31.,0.,14.85));
    if(Glass&&Ch->SightMaterial)
    {
        const auto UV=Ch->SightMaterial->K2_GetVectorParameterValue(TEXT("Aim"));
        const bool Far=Glass==2;
        Mark=Frame.TransformPosition(FVector(Far?-2.93:-1.49,UV.R*(Far?2.38:2.145),14.85-UV.G*(Far?2.38:1.865)));
    }
    return Mark;
}

void ARidgeController::LaneSample(const FVector& Start,const FVector& Axis,const FVector& Shot)
{
    const auto* Ch=Runner();
    if(Ch->bSideOut)return; // The optical axis below is specific to the rifle.
    const auto Eye=Ch->LastCam;
    const int Glass=Fog()->Player().Worn.ViewStyle();
    const auto Mark=SightMark(Ch,Glass);
    const double X=ProbeOrigin.X;
    const auto At=[&](FVector P,FVector D){return P+D*((X-P.X)/D.X);};
    const auto Look=At(Eye,Mark-Eye);
    const auto Aim=At(Start,Axis);
    const auto Actual=At(Start,Shot);
    const auto Camera=At(Eye,Ch->LastHeading.Vector());
    const auto Diff=Aim-Look;
    const auto Gap=Actual-Look;
    const auto Screen=Aim-Camera;
    UE_LOG(LogTemp,Display,TEXT("LANE shot=%d visit=%d optic=%d range=%.0f dy=%.3f dz=%.3f actual=%.3f screen=%.3f pitch=%.3f glass=%.3f"),
        Fog()->R().Sent+1,Subtest,Glass,(X-Fog()->GetActorLocation().X)*.01,
        Diff.Y,Diff.Z,Gap.Z,Screen.Z,Axis.Rotation().Pitch,(Mark-Eye).Rotation().Pitch);
    if(Subtest<9)
        MaxZ=FMath::Max(MaxZ,float(1000.*Diff.Size()/(X-Eye.X)));
    else if(Fog()->R().Sent==0)
    {
        // The 32 m field setting still intersects below the mark up close
        // and above it at distance. A ray from the camera cannot pass this.
        const double Offset[]={-4.8,-1.57,3.92};
        Require(FMath::Abs(Diff.Z-Offset[Subtest%3])<.35,TEXT("preserve real muzzle offset at the field zero"));
    }
    KitOrigin=Aim;
    ++SamplePatches;
}

void ARidgeController::LaneBench()
{
    auto* V=Voyage();auto* Ch=Runner();
    using namespace FogStore;
    // Borrow the same operator, including old profiles with a short shell,
    // a partly filled extended shell, a bare magazine well, or a relief rifle.
    const int Original=Subtest==1?Full:Subtest==2?Supply(1,9,false,WideSize):
        Subtest==3?Mag:Subtest==4?Rifle(2,7):Subtest==5?INDEX_NONE:FFogEquipment::AutoLoad;
    const int Expected=Rifle(Family(Original));
    auto Test=[&](bool OK,const TCHAR* Label){Require(OK,Label);if(!OK)EndBench();return OK;};
#include "FogGaleLane.inl"
    // Exercise the same cabin menu and F/R inputs with no personal rig.
    // The first twelve visits below are still exclusively rifle sight tests.
    if(Stage>=30)
    {
        const bool Pair=Subtest==13;
        const int ShortKind=Pair?2:1;
        const int Personal=Supply(ShortKind,5),Fresh=Supply(ShortKind,12);
        if(Stage==30)
        {
            if(Elapsed<.45f)return;
            V->Selected=FFogEquipment{};
            auto& Plan=V->Selected;
            Plan.Rank[SideSlot]=Pair?2:1;
            Plan.Details[SideSlot].Seated=Personal;
            Plan.Details[SideSlot].SeatedLayers=1;
            if(Pair)
            {
                Plan.Rank[Primary]=1;Plan.Rank[OtherPrimary]=2;
                Plan.Details[Primary].Seated=Full;
                Plan.Details[OtherPrimary].Seated=Rifle(1,3);
            }
            Quarters->Show(ECabinPage::Passage);
            Hotkey(EKeys::Two);
            if(!Test(Fog()&&Fog()->Sighting(),Pair?TEXT("pair and sidearm enter via passage"):TEXT("sidearm alone enters via passage")))return;
            Advance();return;
        }
        if(!Fog()||!Fog()->Sighting()){Test(false,TEXT("pistol lesson remains on deck"));return;}
        auto& W=Fog()->Player();
        auto& Kit=W.Worn;
        const auto& Well=Kit.Details[SideSlot];
        if(Stage==31)
        {
            if(Elapsed<.86f)return;
            if(!Test(Well.Seated==Fresh&&!Well.SeatedLayers&&Kit.Assigned(Fresh)==1&&
                W.bEquipped==Pair&&Ch->bSideOut!=Pair&&W.Charge==(Pair?30:0)&&
                (!Pair||(W.OtherMagazine==Rifle(1)&&Kit.Assigned(RifleFull)==1)),
                TEXT("borrow one full short plus spare without changing either primary")))return;
            if(Pair)
            {
                TakeFrame(TEXT("lane-rifle-side-key"));
                Inject(EKeys::Nine,true);
            }
            Advance();return;
        }
        if(Stage==32)
        {
            if(Elapsed<1.21f)return;
            if(Pair)Inject(EKeys::Nine,false);
            if(!Test(Rounds(Fog()->SightingSupply())==12,TEXT("sidearm practice issues the displayed 12 rounds")))return;
            TakeFrame(Pair?TEXT("lane-side-drawn"):TEXT("lane-side-solo"));
            UE_LOG(LogTemp,Display,TEXT("LANE_SIDE pair=%d out=%d kind=%d draw=%.3f frame=%d packing=%d carry=%.2f sling=%.2f aim=%d fit=%d"),
                int(Pair),int(Ch->bSideOut),int(Ch->Pose.Pistol),Ch->Pose.SideDraw,int(Ch->SideFrame!=nullptr),
                int(Ch->Pose.PackStyle),Ch->Pose.Carry,Ch->Pose.Sling,int(Ch->Pack()->bScanner),int(Ch->bFitting));
            if(!Test(Ch->bSideOut&&Ch->Pose.SideDraw>.99f&&Ch->Pose.Pistol==Kit.Rank[SideSlot]&&
                Ch->SideFrame&&Ch->SideFrame->IsVisible(),TEXT("short weapon ready on firing line")))return;
            Advance();return;
        }
        if(Stage==33)
        {
            const int Shots=Fog()->R().Sent;
            if(Shots<12)
            {
                if(Elapsed<.36f*(Shots+1))return;
                Hotkey(EKeys::J);
                if(!Test(Fog()->R().Sent==Shots+1&&Rounds(Well.Seated)==11-Shots,TEXT("one training pistol round fired")))return;
                return;
            }
            if(Elapsed<4.83f)return;
            Hotkey(EKeys::R);
            if(!Test(Ch->Pose.PistolReload>=0.f&&W.SideSupply==Fresh,TEXT("R reserves a matching short shell")))return;
            const auto Pending=Kit.Pouches;
            Hotkey(EKeys::F);
            if(!Test(Pending==Kit.Pouches&&Ch->Pose.PistolReload>=0.f&&W.SideSupply==Fresh,
                TEXT("F cannot disturb a magazine in transit")))return;
            Advance();return;
        }
        if(Elapsed<1.55f)return;
        const int Empty=Kit.Pouches.IndexOfByKey(Mag);
        const auto Cells=Kit.PocketCells;
        if(!Test(Ch->Pose.PistolReload<0.f&&Well.Seated==Fresh&&Empty>=0,TEXT("spent short returned to the rig")))return;
        Hotkey(EKeys::F);
        if(!Test(Kit.Pouches.IsValidIndex(Empty)&&Kit.Pouches[Empty]==Fresh&&Kit.PocketCells==Cells&&
            !Kit.LayersAt(Empty)&&Kit.Assigned(Fresh)==1&&Well.Seated==Fresh&&
            (Pair?(W.Charge==30&&W.OtherMagazine==Rifle(1)&&Kit.Assigned(RifleFull)==1):!W.bEquipped),
            Pair?TEXT("F replaces only the short with both rifles carried"):TEXT("F supplies a short without any rifle")))return;
        const auto Supplies=Kit.Pouches;
        Hotkey(EKeys::F);
        if(!Test(Kit.Pouches==Supplies,TEXT("repeated F cannot evict a loaded magazine")))return;
        Hotkey(EKeys::Escape);
        if(!Test(!Fog()&&Quarters->Inside()&&Ch==Runner()&&!Ch->bSideOut&&!Ch->TrialKit&&
            !Ch->SideFrame->IsVisible()&&!Ch->Pose.Pistol&&
            !V->Selected.Rank[Rig]&&V->Selected.Pouches.IsEmpty()&&V->Selected.Details[SideSlot].Seated==Personal&&
            V->Selected.Details[SideSlot].SeatedLayers==1&&(!Pair||(V->Selected.Details[Primary].Seated==Full&&
            V->Selected.Details[OtherPrimary].Seated==Rifle(1,3))),TEXT("pistol lesson restores original mags, order and clothing")))return;
        if(++Subtest==13){Advance(30);return;}
        EndBench();return;
    }
    if(Stage==0)
    {
        if(Elapsed<.9f)return;
        if(!Test(V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&V->Choose(FogStore::Primary,1),TEXT("range test uses a disposable operator")))return;
        Subtest=SamplePatches=0;KitMin=KitPeak=MaxZ=0;
        Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<.4f)return;
        V->Selected.Details[Primary].Sight=(Subtest/3)%3;
        V->Selected.Details[Primary].Seated=Original;
        V->Selected.Details[Primary].SeatedLayers=Subtest==1?1:0;
        if(Subtest==9)V->Selected.Rank[Primary]=V->Selected.Rank[Pack]=-1;
        if(Subtest==10)V->Selected.Rank[Primary]=V->Selected.Rank[Pack]=1;
        if(!Test(AFogRun::EnterSighting(this),TEXT("re-enter the live deck from the same cabin")))return;
        if(!Test(!Fog()->R().Sent&&!Fog()->R().Hits,TEXT("re-entering from cabin resets both practice counters")))return;
        const FVector Goals[]={{1000,-210,150},{2500,0,150},{5000,210,150}};
        ProbeOrigin=Fog()->GetActorLocation()+Goals[Subtest%3];ClockProbe=0;
        Advance();return;
    }
    if(!Fog()||!Fog()->Sighting()){Test(false,TEXT("real range required"));return;}
    auto& S=Fog()->R();
    if(ClockProbe<S.Sent)
    {
        const auto Eye=Ch->LastCam;
        const auto D=SightMark(Ch,Fog()->Player().Worn.ViewStyle())-Eye;
        const auto Screen=Eye+D*((ProbeOrigin.X-Eye.X)/D.X);
        UE_LOG(LogTemp,Display,TEXT("LANE_FRAME shot=%d visit=%d dz=%.3f dt=%.4f"),S.Sent,Subtest,KitOrigin.Z-Screen.Z,Ch->Clock()-Ch->LastFieldSend);
        if(Subtest<9)
        {
            const double Error=FMath::Abs(KitOrigin.Z-Screen.Z);
            KitPeak=FMath::Max(KitPeak,float(Error));
            KitMin=FMath::Max(KitMin,float(1000.*Error/(ProbeOrigin.X-Eye.X)));
        }
        ClockProbe=S.Sent;
    }
    if(Stage==2)
    {
        if(Elapsed<.72f)return;
        const auto& Shooter=Fog()->Player();
        if(!Test(Shooter.Charge==30&&Shooter.ActiveCapacity==30&&Shooter.MountedSupply(Primary)==Expected&&
            !Shooter.bLoanMagazine,TEXT("deck lends one full 30 round rifle magazine")))return;
        if(!Test(Shooter.Worn.Assigned(Expected)==1&&Shooter.Worn.Assigned(Supply(Family(Expected),30,true))==1,
            TEXT("30 in reserve and a matching practice packet")))return;
        if(!Test(Fog()->LaneZero==25,TEXT("the deck opens at the centre lane graduation")))return;
        const int Steps=Subtest>=9?2:Subtest%3==2?3:Subtest%3;
        for(int I=0;I<2;++I){Inject(EKeys::PageDown,true);Inject(EKeys::PageDown,false);}
        for(int I=0;I<Steps;++I){Inject(EKeys::PageUp,true);Inject(EKeys::PageUp,false);}
        SetControlRotation((ProbeOrigin-Ch->FieldEye()).Rotation());
        Key(EKeys::RightMouseButton);Advance();return;
    }
    if(Stage==3)
    {
        if(Elapsed<.9f)return;
        if(!Test(Ch->Pose.Focus>.99f&&Fog()->LaneClear()&&Fog()->Player().Worn.ViewStyle()==(Subtest/3)%3&&S.Sent==0&&
            Fog()->LaneZero==(Subtest>=9?32:Subtest%3==0?10:Subtest%3==1?25:50),
            TEXT("fully seated, live sight on the intended lane")))return;
        SetControlRotation((ProbeOrigin-Ch->FieldEye()).Rotation());Advance();return;
    }
    if(Stage==4)
    {
        if(Elapsed<.26f)return;
        if(!bObserved){TakeFrame(*FString::Printf(TEXT("lane-%d-rest"),Subtest));bObserved=true;return;}
        if(Elapsed<.36f)return;
        Hotkey(EKeys::J);Advance();return;
    }
    if(Stage==5)
    {
        if(Elapsed<1.35f)return;
        if(!Test(S.Sent==1&&S.Hits==1,TEXT("the cold shot strikes the intended gong")))return;
        Key(EKeys::J);Advance();return;
    }
    if(Stage==6)
    {
        if(S.Sent<29&&Elapsed<4.55f)return;
        KeyUp(EKeys::J);
        if(!Test(S.Sent==29,TEXT("one tap then 28 live automatic shots")))return;
        TakeFrame(*FString::Printf(TEXT("lane-%d-rise"),Subtest));
        Advance();return;
    }
    if(Stage==7)
    {
        if(Elapsed<1.95f)return;
        Hotkey(EKeys::J);Advance();return;
    }
    if(Stage==8)
    {
        if(Elapsed<.3f)return;
        if(!Test(S.Sent==30&&S.Pulses.IsEmpty()&&!Fog()->Player().Charge&&ClockProbe==30,TEXT("settled shot after release and recovery")))return;
        KeyUp(EKeys::RightMouseButton);
        Hotkey(EKeys::R);
        if(!Test(Fog()->Player().Activity==EFogActivity::Charge,TEXT("R exchanges the empty training mag")))return;
        Advance();return;
    }
    if(Elapsed<3.8f)return;
    auto& Shooter=Fog()->Player();
    if(!Test(Shooter.Activity==EFogActivity::None&&Shooter.Charge==30&&Shooter.ActiveCapacity==30&&
        Shooter.Worn.Assigned(RifleMag)==1,TEXT("30 live after reload, one spent shell parked")))return;
    Hotkey(EKeys::F);
    if(!Test(Shooter.Worn.Assigned(Expected)==1&&!Shooter.Worn.Assigned(RifleMag)&&Shooter.Charge==30&&
        Shooter.Worn.Pouches.Num()==2,TEXT("F exchanges only the empty shell for one 30-round magazine")))return;
    Hotkey(EKeys::Escape);
    if(!Test(V->Selected.Details[Primary].Seated==Original&&V->Selected.Details[Primary].SeatedLayers==(Subtest==1?1:0)&&
        V->Selected.Borrowed()==(Subtest==9),TEXT("personal shell, round order and loan unchanged on return")))return;
    if(!Test(!Fog()&&Ch==Runner()&&!Ch->TrialKit,TEXT("no pawn replacement or borrowed gear on return")))return;
    if(++Subtest<12){Advance(1);return;}
    Require(SamplePatches==360,TEXT("all 360 launched projectiles measured"));
    Require(MaxZ<.5f,FString::Printf(TEXT("trigger frame sight error %.4f mrad"),MaxZ));
    Require(KitMin<.5f,FString::Printf(TEXT("same frame sight error %.4f mrad peak %.4f cm"),KitMin,KitPeak));
    Advance(30);
}
#endif
