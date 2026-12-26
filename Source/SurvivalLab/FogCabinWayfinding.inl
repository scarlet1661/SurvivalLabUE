// Separate opt-in editor pass. Rotate a fitted pack at the normal camera,
// then return to the original floor and approach each station on foot.
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinWayfinding")))
    {
        static FRotator EyeAngles;
        static FVector LockedEye;
        static float Fov;
        static double Closest=1.e6;
        static double Arc=0.,PreviousFacing;
        if(Stage==0)
        {
            if(Elapsed<1.f)return;
            if(!Check(Page==EFogPage::Field&&Room->Inside()&&V->Selected.Empty()&&
               V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
               TEXT("offscreen wayfinding in an empty isolated cabin")))return;
            if(!bObserved){Shot(TEXT("01-inside"));bObserved=true;return;}
            V->Expected=L.Revision;
            Hotkey(EKeys::Escape);Advance();return;
        }
        if(Stage==1)
        {
            if(Elapsed<.65f)return;
            if(!Check(Page==EFogPage::Depot&&Ch->bFitting,TEXT("entry desk has a free-standing figure")))return;
            V->Selected.Rank[FogStore::Pack]=V->Selected.Rank[FogStore::Rig]=V->Selected.Rank[FogStore::Vest]=3;
            FitYaw=0;SyncFitting();Subtest=0;Advance();return;
        }
        if(Stage==2)
        {
            if(Elapsed<.60f)return;
            const auto Eye=PlayerCameraManager->GetCameraLocation();
            const auto Aim=PlayerCameraManager->GetCameraRotation();
            const auto Lens=PlayerCameraManager->GetFOVAngle();
            auto* Pack=Ch->Wearables[FogStore::Pack].Get();
            auto* Body=Ch->GetMesh();
            if(!Subtest){LockedEye=Eye;EyeAngles=Aim;Fov=Lens;PreviousFacing=Body->GetComponentRotation().Yaw;}
            if(!Check(Pack&&Pack->IsVisible()&&Pack->GetSceneProxy()&&
                      Eye.Equals(LockedEye,.02)&&Aim.Equals(EyeAngles,.02)&&FMath::Abs(Fov-Lens)<.01,
                      TEXT("fixed view and live fitted backpack")))return;
            const double Facing=Body->GetComponentRotation().Yaw;
            Arc+=FMath::FindDeltaAngleDegrees(PreviousFacing,Facing);PreviousFacing=Facing;
            for(USkeletalMeshComponent* Piece:{Body,Pack})
            {
                TArray<FFinalSkinVertex> Skin;
                Piece->GetCPUSkinnedVertices(Skin,0);
                FBox Occupied(ForceInit);
                for(const auto& Vert:Skin)Occupied+=Piece->GetComponentTransform().TransformPosition(FVector(Vert.Position))-Base;
                if(!Check(Skin.Num()>100&&Occupied.IsValid,TEXT("fitted silhouette includes actual animated vertices")))return;
                for(const auto& Block:Cabin06::Blocks)
                {
                    if(Block.At.Z+Block.Half.Z<1)continue;
                    const FVector Gap=(Occupied.GetCenter()-Block.At).GetAbs()-Occupied.GetExtent()-Block.Half;
                    if(Gap.GetMax()<=0)
                    {
                        UE_LOG(LogTemp,Display,TEXT("CABIN_TOUCH %d %s %s"),Subtest,Block.Name,*Occupied.ToString());
                        Check(false,TEXT("fitted body or pack touches a furnishing"));return;
                    }
                    Closest=FMath::Min(Closest,Gap.GetMax());
                }
            }
            if(Subtest%6==0)TakeFrame(FString::Printf(TEXT("02-turn-%03d"),Subtest*15));
            if(++Subtest<=24){FitYaw=Subtest*15.f;Advance(2);return;}
            UE_LOG(LogTemp,Display,TEXT("CABIN_CLEARANCE cm=%.2f arc=%.1f"),Closest,Arc);
            if(!Check(FMath::Abs(Arc)>352.&&Closest>1.,TEXT("one complete loaded turn clear of bunks and lockers")))return;
            Advance(201);return;
        }
        if(Stage==201)
        {
            V->Selected=FFogEquipment{};SyncFitting();Hotkey(EKeys::Escape);Subtest=0;Advance(3);return;
        }
        struct FVisit{FVector Floor;int32 Target;const TCHAR* Label;};
        const FVisit Visits[]={
            {{-125,62,0},8,TEXT("03-lockers")},{{-108,9,0},1,TEXT("04-bunk")},
            {{132,58,0},5,TEXT("05-arms")},{{204,-58,0},3,TEXT("06-bench")},
            {{216,39,0},0,TEXT("07-hatch")}};
        if(Stage==3)
        {
            const auto Step=Visits[Subtest].Floor-Feet;
            if(Elapsed>7.||!Room->Inside()||Page!=EFogPage::Field)
            {Forward=0;Check(false,TEXT("walk stalled in the cabin"));return;}
            if(Step.Size2D()>8.)
            {
                SetControlRotation({0.,Step.Rotation().Yaw,0.});
                Forward=Elapsed<.22f?0.f:FMath::Clamp(Step.Size2D()/84.,.12,1.);return;
            }
            Forward=0;Advance();return;
        }
        if(Stage==4)
        {
            const auto& Visit=Visits[Subtest];
            SetControlRotation((Cabin06::Interact[Visit.Target].At-Feet-FVector(0,0,157)).Rotation());
            if(Elapsed<.65f)return;
            UE_LOG(LogTemp,Display,TEXT("CABIN_WALK %d target=%d at=%s"),Subtest,Room->Target(),*Feet.ToString());
            if(!Check(Move->IsMovingOnGround()&&Room->Target()==Visit.Target,TEXT("station readable at standing reach")))return;
            Shot(Visit.Label);
            if(++Subtest<UE_ARRAY_COUNT(Visits)){Advance(3);return;}
            Hotkey(EKeys::F);Advance();return;
        }
        if(Elapsed<2.1f)return;
        if(!Check(Room->Aperture>.99f&&Room->Door->GetRelativeLocation().Equals(Cabin06::Slide,.01)&&
           L.Revision==V->Expected&&V->Selected.Empty(),TEXT("open sliding door, unchanged personal ledger")))return;
        Shot(TEXT("08-passage"));EndBench();return;
    }
#endif
