    // Nine visits to the same centre target. Warm up before timing, and
    // capture afterwards so saving a frame isn't measured as normal play.
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeGaleLane")))
    {
        if(Stage==0)
        {
            if(Elapsed<.9f)return;
            if(!Test(V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_Gale"))&&V->Slot<0,
                TEXT("isolated paired range trial")))return;
            Subtest=SamplePatches=0;MaxZ=0;Advance();return;
        }
        const int RifleRank=Subtest%3==0?2:Subtest%3+3,Optic=Subtest/3;
        const bool Hvy=RifleRank==5;
        const int ExpectedFull=Hvy?BattleMag(0):RifleFull;
        const int Capacity=Hvy?20:30,Stored=Hvy?BattleMag(0,5):Rifle(0,5);
        if(Stage==1)
        {
            if(Elapsed<.45f)return;
            V->Selected={};
            V->Selected.Rank[Primary]=RifleRank;
            V->Selected.Details[Primary].Sight=Optic;
            V->Selected.Details[Primary].Seated=Stored;
            if(!Test(AFogRun::EnterSighting(this),TEXT("enter from the cabin with a personal partial magazine")))return;
            ProbeOrigin=Fog()->GetActorLocation()+FVector(2500,0,150);
            Advance();return;
        }
        auto* Range=Fog();
        if(!Range||!Range->Sighting()){Test(false,TEXT("range no longer active"));return;}
        auto& Actor=Range->Player();
        if(Stage==2)
        {
            if(Elapsed<.85f)return;
            if(!Test(Range->SightingSupply()==ExpectedFull&&Rounds(Range->SightingSupply())==Capacity,
                TEXT("range refill label uses the actual 20 or 30 round issue")))return;
            if(!Test(Actor.MountedSupply(Primary)==ExpectedFull&&Actor.Charge==Capacity&&Actor.ActiveCapacity==Capacity&&
                Actor.Worn.Assigned(ExpectedFull)==1&&Actor.Worn.Assigned(PacketLike(ExpectedFull,Capacity))==1&&
                Actor.Worn.GunAt(Primary)==Kind(Primary,RifleRank),TEXT("matching fresh, reserve and loose training stock")))return;
            SetControlRotation((ProbeOrigin-Ch->FieldEye()).Rotation());
            Key(EKeys::RightMouseButton);Advance();return;
        }
        if(Stage==3)
        {
            if(Elapsed<1.f)return;
            if(!Test(Ch->Pose.Focus>.99f&&Range->LaneClear()&&Actor.Worn.ViewStyle()==Optic&&Range->LaneZero==25,
                TEXT("same centre target, fully aimed")))return;
            SetControlRotation((ProbeOrigin-Ch->FieldEye()).Rotation());Advance();return;
        }
        if(Stage==4)
        {
            if(Elapsed<.5f)return;
            const double Now=FPlatformTime::Seconds();
            if(!bObserved){FrameTimes.Reset();ClockProbe=Now;bObserved=true;return;}
            FrameTimes.Add(float(1000.*(Now-ClockProbe)));ClockProbe=Now;
            if(FrameTimes.Num()<90)return;
            FrameTimes.Sort();
            UE_LOG(LogTemp,Display,TEXT("GALE_LANE model=%d optic=%d samples=90 wall_median=%.3f wall_p95=%.3f"),RifleRank,Optic,FrameTimes[45],FrameTimes[85]);
            TakeFrame(*FString::Printf(TEXT("gale-%d-sight-%d"),RifleRank,Optic));Advance();return;
        }
        if(Stage==5)
        {
            if(Elapsed<.30f)return;
            Hotkey(EKeys::J);Advance();return;
        }
        if(Stage==6)
        {
            if(Elapsed<.7f)return;
            if(!Test(Range->R().Sent==1&&Range->R().Hits==1&&Actor.Charge==Capacity-1,TEXT("centred shot registered on the intended practice plate")))return;
            Key(EKeys::J);Advance();return;
        }
        if(Stage==7)
        {
            if(Actor.Charge>0&&Elapsed<5.f)return;
            KeyUp(EKeys::J);KeyUp(EKeys::RightMouseButton);
            if(!Test(!Actor.Charge&&Range->R().Sent==Capacity&&Actor.MountedSupply(Primary)==(Hvy?HeavyEmpty:RifleMag),
                TEXT("empty shell keeps its calibre")))return;
            Hotkey(EKeys::R);
            if(!Test(Actor.Activity==EFogActivity::Charge&&Actor.MagPass.bFromEmpty,TEXT("full reload from empty started")))return;
            Advance();return;
        }
        if(Stage==8)
        {
            if(Elapsed<3.5f)return;
            if(!Test(Actor.Activity==EFogActivity::None&&Actor.MountedSupply(Primary)==ExpectedFull&&
              Actor.Worn.Assigned(Hvy?HeavyEmpty:RifleMag)==1,TEXT("full exchange and return of empty")))return;
            Hotkey(EKeys::F);
            if(!Test(Actor.Worn.Assigned(ExpectedFull)==1&&Actor.Worn.Pouches.Num()==2,TEXT("F restores the same shell type only")))return;
            Hotkey(EKeys::Escape);
            if(!Test(!Fog()&&V->Selected.Details[Primary].Seated==Stored&&V->Selected.Rank[Primary]==RifleRank&&
               !Ch->TrialKit,TEXT("personal rifle and partial returned untouched")))return;
            if(++Subtest<9){Advance(1);return;}
            if(!Test(SamplePatches==240&&MaxZ<.5f,TEXT("all 240 shots use the active sight")))return;
            EndBench();return;
        }
        Test(false,TEXT("unexpected range stage"));return;
    }
