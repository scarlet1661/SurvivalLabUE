// One isolated placement before the first sample. All subsequent travel uses
// ordinary movement, floor checks, sprint input and the local player camera.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeFreightProbe")))
{
    const auto* Cmd=FCommandLine::Get();
    const bool Whole=FParse::Param(Cmd,TEXT("FreightWhole"));
    const bool Sprint=FParse::Param(Cmd,TEXT("FreightSprint"));
    const bool Through=FParse::Param(Cmd,TEXT("FreightRoute"));
    const bool FromYard=Through&&FParse::Param(Cmd,TEXT("FreightWestbound"));
    const bool CarryAcross=FParse::Param(Cmd,TEXT("FreightCarry"));
    const bool Delay=FParse::Param(Cmd,TEXT("FreightSlow"));
    const bool AbortLoad=FParse::Param(Cmd,TEXT("FreightNoPackage"))||FParse::Param(Cmd,TEXT("FreightNoFloor"));
    const bool Turn=FParse::Param(Cmd,TEXT("FreightTurn"));
    static double Began=0.;
    static uint64 BaseMemory=0;
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(V->Phase==798&&FParse::Param(Cmd,TEXT("FreightStay")))
        {
            if(!Guard(V->Suspended()&&S.bPractice&&S.Districts.Contains(Fog::Tiger),
                TEXT("F6 suspended the same yard expedition")))return;
            V->Phase=799;Deploy();return;
        }
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Span"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&
            FParse::Param(Cmd,TEXT("RenderOffscreen"))&&
            (!Through||!FParse::Param(Cmd,TEXT("RidgeFreightPilot"))),
            TEXT("fresh isolated freight run, regular route without pilot flag")))return;
        V->bPractice=!Through;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=(Whole||FromYard)?Fog::Tiger:0;
        if(Through)
        {
            FFogLedger Fixture;
            Fixture.Stock[0]=1;Fixture.Cabin.Issued=0;
            if(!Guard(V->Commit(Fixture)&&V->DepartureBlock(true).IsEmpty(),TEXT("normal field departure accepted")))return;
        }
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night)V->CycleShift();
        BaseMemory=FPlatformMemory::GetStats().UsedPhysical;
        Began=FPlatformTime::Seconds();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    struct FProbe
    {
        TWeakObjectPtr<ARidgeCharacter> Pawn;
        TWeakObjectPtr<AFogFreightSpan> Span;
        TWeakObjectPtr<UWorld> World;
        FVector Last=FVector::ZeroVector;
        double Clock=0.,Worst=0.,PeakSpeed=0.,MaxGap=0.,LoadFrame=0.;
        uint64 Idle=0,Peak=0;
        float Round=0.f;
        int Frames=0,Leg=0;
        bool WasLoading=false,Blocked=false,SawLock=false;
    };
    static FProbe P;
    static FFogCarryProbe Manifest;
    static FFogClockProbe Schedule;
    FString ClockCase;
    const bool Timeline=FParse::Value(Cmd,TEXT("FreightSchedule="),ClockCase);
    if(!Stage)
    {
        if(!Guard(S.MapId==((Whole||FromYard)?Fog::Tiger:0)&&S.bPractice==!Through&&!S.bEnded&&Began>0.,TEXT("correct expedition mode")))return;
        const auto Mem=FPlatformMemory::GetStats();
        UE_LOG(LogTemp,Display,TEXT("FREIGHT_TRAVEL map=%d elapsed_ms=%.1f rss_delta_mb=%.1f"),
            S.MapId,(FPlatformTime::Seconds()-Began)*1000.,(double(Mem.UsedPhysical)-BaseMemory)/1048576.);
        if(Whole){EndBench();return;}
        P=FProbe{};
        P.Pawn=Ch;P.World=GetWorld();
        for(TActorIterator<AFogFreightSpan> It(GetWorld());It;++It)P.Span=*It;
        if(!Guard(P.Span.IsValid()&&P.Span->IsActorTickEnabled(),TEXT("prepared bridge installed in the persistent level")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        if(V->Phase==799&&FParse::Param(Cmd,TEXT("FreightStay")))
        {
            if(!Guard(P.Span->IsOpen()&&Run->InFreightYard()&&!S.bAway,
                TEXT("resident landing is safe before actor restoration")))return;
            P.Last=Ch->FootPoint();Advance(38);return;
        }
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(FromYard?FVector(730.,179.,92.):Through?FVector(9600.,-1880.,92.):FVector(11400.,0.,92.),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation(FRotator(-4.,Through?89.:0.,0.));
        Advance();return;
    }
    if(Timeline&&S.bEnded)
    {
        Require(Schedule.Due&&P.World==GetWorld()&&P.Pawn==Ch&&Schedule.Complete(*Run),
            TEXT("deadline expires through the return crossing with no extra settlement"));
        EndBench();return;
    }
    const bool ReturnCase=FParse::Param(Cmd,TEXT("FreightRevisit"));
    const bool Searching=ReturnCase&&(Stage==12||Stage==13);
    const bool ExpectedPage=Searching?(Page==EFogPage::Transfer&&S.Cache(SearchId)&&
        S.Districts.FindChecked(Fog::Tiger).Cases.FindChecked(1)==SearchId):Page==EFogPage::Field;
    if(!(P.Span.IsValid()&&P.World==GetWorld()&&P.Pawn==Ch&&S.MapId==(FromYard?Fog::Tiger:0)&&
        !S.bEnded&&Run->Player().Body==Ch&&S.Elapsed>=P.Round&&ExpectedPage&&
        !bChangingWorld&&PlayerCameraManager&&PlayerCameraManager->FadeAmount<.98f))
    {
        Require(false,TEXT("one pawn, field, clock and uninterrupted camera"));EndBench();return;
    }
    P.Round=S.Elapsed;
    auto& Bridge=*P.Span.Get();
    const auto Feet=Ch->FootPoint();
    const double Now=FPlatformTime::Seconds();
    const bool Out=(P.Leg%2)==0;
    const int Total=Turn||Delay||AbortLoad||FParse::Param(Cmd,TEXT("FreightOnce"))?2:10;
    #include "FogFreightRoute.inl"
    if(Stage==1)
    {
        if(Elapsed<.55f)return;
        if(!Guard(Feet.X>11360.&&Feet.X<11440.&&FMath::Abs(Feet.Z)<4.&&
            !Bridge.IsOpen()&&Bridge.Requests==0,TEXT("standing on source street before request")))return;
        if(CarryAcross&&!Guard(Manifest.Prepare(*Run)&&Total==2,TEXT("task items, mixed feeds, damaged plate, secure grid, clinical and excess load fixture")))return;
        if(Timeline&&!Guard(Total==2&&!CarryAcross&&Schedule.Prepare(*Run,ClockCase),
            TEXT("dispatch, receipt and air requests register once in the correct order")))return;
        if(ReturnCase)
        {
            auto& Shopper=Run->Player();
            Shopper.bEquipped=Shopper.bHasPack=Shopper.bMagazine=Ch->Pack()->bScanner=true;
            Shopper.Worn.Rank[FogStore::Primary]=1;Shopper.Worn.Rank[FogStore::Pack]=2;
            Shopper.Charge=12;Shopper.ActiveCapacity=12;Shopper.LoadedType=0;Shopper.LoadedLayers=0;
            Run->UpdateCapacity(Shopper);
            if(!Ch->Pack()->Pieces(ERidgeItem::Scanner)&&!Guard(Ch->Pack()->Change(ERidgeItem::Scanner,1),
                TEXT("live primary issued for the receiver trial")))return;
            Run->ApplyCargo(Shopper);Ch->RefreshFieldProp();
        }
        P.Last=Feet;P.Clock=Now;P.Idle=P.Peak=FPlatformMemory::GetStats().UsedPhysical;
        Capture(TEXT("departure"));Advance();return;
    }
    #include "FogRevisit.inl"
    const double Frame=(Now-P.Clock)*1000.;
    P.Clock=Now;
    P.Worst=FMath::Max(P.Worst,Frame);
    if(Bridge.IsPending()||P.WasLoading)P.LoadFrame=FMath::Max(P.LoadFrame,Frame);
    P.WasLoading=Bridge.IsPending();
    ++P.Frames;
    if(P.Frames%5==1||P.WasLoading)P.Peak=FMath::Max(P.Peak,FPlatformMemory::GetStats().UsedPhysical);
    P.MaxGap=FMath::Max(P.MaxGap,FVector::Dist(P.Last,Feet));
    if(!Ch->GetCharacterMovement()->IsMovingOnGround()||FMath::Abs(Feet.Z)>4.||P.MaxGap>36.||
        FMath::Abs(Feet.Y)>115.||(Feet.X>=14901.&&!Bridge.IsOpen())||Run->Player().Exit!=INDEX_NONE)
    {
        UE_LOG(LogTemp,Display,TEXT("FREIGHT_BREAK feet=%s last=%s gap=%.1f"),*Feet.ToString(),*P.Last.ToString(),P.MaxGap);
        Require(false,TEXT("ground, contiguous position, open path and no evacuation"));EndBench();return;
    }
    if(Timeline&&!Schedule.Tick(*Run))
    {
        Require(false,TEXT("absolute appointments and progress through the actual floor change"));EndBench();return;
    }
    if(CarryAcross&&!Manifest.Sample(*Run,P.Leg))
    {
        Require(false,TEXT("no loss or resets, one continuous action at the real floor seam"));EndBench();return;
    }

    P.Last=Feet;
    if(Stage==2)
    {
        SetControlRotation(FRotator(-4.,Out?0.:180.,0.));
        if(Elapsed<.42f)return;
        // Cross during the aircraft stop, after also sampling the inbound countdown.
        if(Timeline&&Schedule.Order==2&&Out&&Elapsed<3.f)return;
        if(Timeline&&Schedule.Order==2&&!Out&&S.Elapsed<Schedule.Air+39.f)return;
        if(Sprint!=bSprintLock)Press(EKeys::CapsLock);
        Inject(EKeys::W,true);
        P.PeakSpeed=0.;
        Advance();return;
    }
    if(Stage==3)
    {
        P.PeakSpeed=FMath::Max(P.PeakSpeed,Ch->GetVelocity().Size2D());
        if(Elapsed>28.f)
        {
            UE_LOG(LogTemp,Display,TEXT("FREIGHT_STUCK foot=%s open=%d failed=%d count=%d"),
                *Feet.ToString(),Bridge.IsOpen(),Bridge.IsFailed(),Bridge.Requests);
            Capture(TEXT("stuck"));Require(false,TEXT("cross in the movement budget"));EndBench();return;
        }
        const double X=Feet.X;
        if(!bObserved&&X>13000.&&X<13200.&&P.Leg<2)
        {
            Capture(Out?TEXT("route"):TEXT("return"));bObserved=true;
        }
        if(X>14750.&&!Bridge.IsOpen())
        {
            if(!P.SawLock)Capture(TEXT("waiting"));
            P.SawLock=true;
            if(Ch->GetVelocity().Size2D()<5.)P.Blocked=true;
        }
        if(Out)
        {
            if(Turn){if(X<13600.)return;}
            else if(AbortLoad){if(!Bridge.IsFailed()||!P.Blocked)return;}
            else if(X<15850.)return;
        }
        else if(X>(Turn?7950.:11400.))return;
        Inject(EKeys::W,false);
        UE_LOG(LogTemp,Display,TEXT("FREIGHT_LEG n=%d out=%d x=%.1f speed=%.1f t=%.2f"),
            P.Leg+1,int(Out),Feet.X,P.PeakSpeed,Elapsed);
        if(!Guard(P.PeakSpeed>(Sprint?410.:200.)&&(Sprint||P.PeakSpeed<390.)&&
            (Turn||AbortLoad||Bridge.IsOpen()),TEXT("requested gait, continuous road and successful turnaround")))return;
        if(!P.Leg)Capture(TEXT("west"));
        if(++P.Leg==Total)Advance(4);else Advance(2);
        return;
    }
    if(Elapsed<.6f)return;
    if(CarryAcross&&!Guard(Manifest.Complete(),TEXT("both floors crossed mid-action, one swapped pair and one spent dressing")))return;
    if(Timeline&&!Guard(Schedule.Complete(*Run),TEXT("return board reports the original remaining time and completion")))return;
    if(!Guard(Bridge.Requests==(Turn?0:1)&&(!Delay||Turn||P.Blocked)&&(!AbortLoad||(P.Blocked&&Bridge.IsFailed()))&&
        (!Turn||(!Bridge.IsPending()&&!Bridge.HasChunk()))&&Feet.X<=11402&&
        P.Leg==Total&&P.Frames>300,TEXT("single instance or safe cancellation, returned to source")))return;
    UE_LOG(LogTemp,Display,TEXT("FREIGHT_END legs=%d frames=%d max_step=%.2f worst_ms=%.2f stream_frame_ms=%.2f peak_mb=%.2f delta_mb=%.2f blocked=%d"),
        P.Leg,P.Frames,P.MaxGap,P.Worst,P.LoadFrame,P.Peak/1048576.,(double(P.Peak)-P.Idle)/1048576.,int(P.Blocked));
    EndBench();return;
}
