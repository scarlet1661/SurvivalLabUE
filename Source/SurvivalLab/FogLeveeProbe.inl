// Routes 04 and 05. There is one placement per departure, then ordinary input only.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeLeveeProbe")))
{
    const auto* Options=FCommandLine::Get();
    const bool FromPump=FParse::Param(Options,TEXT("LeveeBay"));
    const bool South=FParse::Param(Options,TEXT("SouthRoad"));
    const bool Reverse=South?!FromPump:FromPump;
    const bool Laden=FParse::Param(Options,TEXT("SouthCargo"));
    const int Home=FromPump?1:South?Fog::Campus:0;
    const bool Heavy=FParse::Param(Options,TEXT("LeveeHeavy"));
    const bool Sprint=FParse::Param(Options,TEXT("LeveeSprint"));
    const bool Broken=FParse::Param(Options,TEXT("LeveeNoFloor"));
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(!Guard(Page==EFogPage::Depot&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank"))&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(Options,TEXT("RenderOffscreen")),
            TEXT("fresh isolated pump route")))return;
        V->bPractice=false;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Home;
        FFogLedger Fixture;
        Fixture.Stock[0]=1;Fixture.Cabin.Issued=0;
        if(!Guard(V->Commit(Fixture)&&V->DepartureBlock(true).IsEmpty(),TEXT("real depot to pump route")))return;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    struct FStep { FVector Point; const TCHAR* Shot; };
    const FStep NorthStops[]={
        {{-5000,2140,0},TEXT("01-north")},{{-5700,2140,0},TEXT("02-down")},
        {{-6440,2140,-192},nullptr},{{-7660,2140,-384},TEXT("03-underpass")},
        {{-7660,4330,-384},nullptr},{{-7660,5600,-384},TEXT("04-ramp")},
        {{-7660,8800,-128},nullptr},{{-7660,11130,-128},nullptr},
        {{-8060,11130,-128},TEXT("05-bypass")},{{-7660,11130,-128},TEXT("06-crest")},
        {{-7660,17030,-128},TEXT("07-approach")},{{-5700,17030,-128},TEXT("08-bay")},
        {{-5000,17030,-128},TEXT("09-turn")}
    };
    const FStep SouthStops[]={
        {{4690,20916,-128},TEXT("01-pump")},{{5940,20916,-128},TEXT("02-sidewalk")},
        {{8060,20916,-125.6},TEXT("03-tide")},{{11450,20916,0},TEXT("04-school")},
        {{14100,20916,0},TEXT("05-campus")},{{20800,21016,0},TEXT("06-freight")},
        {{24700,21016,0},nullptr},{{26370,21016,0},TEXT("07-yard")},
        {{27120,21016,0},nullptr},{{27120,21850,0},TEXT("08-sidings")},
        {{27120,22700,0},TEXT("09-dock")}
    };
    const auto* Stops=South?SouthStops:NorthStops;
    const int Last=(South?UE_ARRAY_COUNT(SouthStops):UE_ARRAY_COUNT(NorthStops))-1;
    static TWeakObjectPtr<ARidgeCharacter> Subject;
    static TWeakObjectPtr<UWorld> World;
    static int Mark=0,Frames=0;
    static double Peak=0.,Gap=0.,Dry=0.,High=-999.,Low=999.;
    static FVector Prior;
    static float Pause=0,Weight=0;
    static bool Moving=false;
    static int Windows=0;
    const FVector Offset=Run->BayOrigin()-AFogRun::BayAt();
    const FVector Here=Ch->FootPoint()-Offset;
    const auto* Move=Ch->GetCharacterMovement();
    if(!Stage)
    {
        if(!Guard(S.MapId==Home&&!S.bPractice&&V->Ledger.Expeditions==1,TEXT("correct map and live round")))return;
        Subject=Ch;World=GetWorld();
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        if(Heavy)
        {
            auto& W=Run->Player();
            W.bHasPack=true;W.Worn.Rank[FogStore::Pack]=2;
            for(int Slot:{FogStore::Vest,FogStore::Rig,FogStore::Helmet,FogStore::Headset})
                W.Worn.Rank[Slot]=2;
            W.Worn.Details[FogStore::Vest].Front.Rank=2;
            W.Worn.Details[FogStore::Vest].Back.Rank=2;
            Run->UpdateCapacity(W);
            for(int K:{FogStore::Plates+2,FogStore::Parts+2,0})
                for(int N=0;N<25&&Run->FitsExtra(W,K);++N)
                {
                    if(K==0)W.Cargo.Add(K);else W.Spares.Add(K);
                    Run->ApplyCargo(W);
                }
        }
        if(South)
        {
            auto& RunnerState=Run->Player();
            RunnerState.Order=0;
            RunnerState.bMail=Laden;
            S.TrainAt=S.Elapsed+9.f;
            if(!Guard(Run->HasLoad(RunnerState)==Laden,TEXT("walk with and without freight")))return;
        }
        Weight=Run->Player().WornMass()+Ch->Pack()->Kg();
        UE_LOG(LogTemp,Display,TEXT("LEVEE_WEIGHT total=%.2f pack=%.2f"),Weight,Ch->Pack()->Kg());
        if(!Guard(!Heavy||Weight>=24.f,TEXT("intended gear weight")))return;
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Stops[Reverse?Last:0].Point+Offset+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation(FRotator(-4.,180.,0.));
        Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<.7f||(!Run->bLeveeOpen&&!Run->bLeveeFailed&&Elapsed<35.f))return;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(LeveeSurvey),false,Ch);
        auto Blocked=[&](FVector A,FVector B)
        {
            FHitResult H;
            return GetWorld()->LineTraceSingleByChannel(H,A+Offset,B+Offset,ECC_Pawn,Q)&&Cast<ARidgeBarrier>(H.GetActor());
        };
        if(South)
        {
            const double X=FromPump?5370.:12800.;
            const double H=FromPump?-45.:83.;
            if(!Guard(Run->bLeveeFailed==Broken&&Run->bLeveeOpen!=Broken&&
                Blocked({X-150,20916,H},{X+150,20916,H})==Broken,TEXT("safe failure on either freight mouth")))return;
            if(Broken){EndBench();return;}
            extern bool CheckLeveeSightline(UWorld*,FVector,FVector,double);
            bool Clear=true;
            for(auto GatePos:{FVector(5370,20916,-128),FVector(12800,20916,0)})
                for(double CrossOffset:{-57.,0.,57.})for(double Height:{91.,170.})
                    Clear&=CheckLeveeSightline(GetWorld(),GatePos+Offset+FVector(0,CrossOffset,Height),FVector::ForwardVector,195.);
            for(double LaneY:{20870.,20916.,20962.,21115.,21300.})
                Clear&=CheckLeveeSightline(GetWorld(),FVector(9090,LaneY,76)+Offset,
                    FVector(1.,0.,.018).GetSafeNormal(),3715.);
            Require(Clear,TEXT("portals and bridge free of wall film and scenery at head and shoulder height"));
            for(double P:{5980.,9600.,12100.})
            {
                const double D=P<8000.?-51.:P<11200.?13.:77.;
                if(!Guard(Blocked({P,20916,D},{P,20780,D})&&Blocked({P,20916,D},{P,21160,D}),
                    TEXT("pedestrian barrier between footpath, water and rails")))return;
            }
        }
        else
        {
            const double Gate=FromPump?17030.:2140.;
            const double Z=FromPump?-43.:85.;
            if(!Guard(Run->bLeveeFailed==Broken&&Run->bLeveeOpen!=Broken&&
                Blocked({-5200,Gate,Z},{-5500,Gate,Z})==Broken,TEXT("physical west gate follows real floor readiness")))return;
            if(Broken){EndBench();return;}
            extern bool CheckLeveeSightline(UWorld*,FVector,FVector,double);
            bool Closed=false;
            for(const auto Mouth:{FVector(-5370,2140,0),FVector(-5370,17030,-128)})
                for(double Across:{-97.,0.,97.})
                    for(double TestZ:{89.,175.})
                        Closed|=!CheckLeveeSightline(GetWorld(),Mouth+Offset+FVector(0,Across,TestZ),FVector::ForwardVector,170.);
            Require(!Closed,TEXT("mesh and collision agree at both entrances"));
            for(double Y:{10770.,11130.,11490.})
                if(!Guard(Blocked({-8040,Y,-49},{-8390,Y,-49})&&!Blocked({-7660,Y,-49},{-8010,Y,-49}),
                   TEXT("side refuge has closed edge and open mouth")))return;
            for(double Y:{6000.,9200.,13900.})
            {
                const double H=Y==6000.?-277.:-44.;
                if(!Guard(Blocked({-7660,Y,H},{-7930,Y,H})&&Blocked({-7660,Y,H},{-7380,Y,H}),
                    TEXT("guardrail above the channel and pressure mains")))return;
            }
        }
        if(!Guard(Run->Water[0].IsValid()&&Run->Water[1].IsValid()&&Run->LeveeCanal.IsValid(),
            TEXT("two bay channels and connected spillway")))return;
        if(Sprint!=bSprintLock)Press(EKeys::CapsLock);
        Prior=Here;Advance();return;
    }
    ++Frames;
    Peak=FMath::Max(Peak,Ch->GetVelocity().Size2D());
    Gap=FMath::Max(Gap,FVector::Dist(Prior,Here));Prior=Here;
    const double WaterZ=Run->LeveeCanal->GetActorLocation().Z-Offset.Z;
    Low=FMath::Min(Low,WaterZ);High=FMath::Max(High,WaterZ);
    const double West=Run->Water[0]->GetActorLocation().Z-Offset.Z;
    const double East=Run->Water[1]->GetActorLocation().Z-Offset.Z;
    // A school start translates both X and Z. Check actual water actors, not
    // just the clock used to calculate their expected positions.
    auto* Surface=Run->BasinDrains.Get();
    auto* Trace=Run->EbbTrace.Get();
    const auto Depth=Trace?Trace->K2_GetVectorParameterValue(TEXT("BasinDepth")):FLinearColor::Transparent;
    const auto BayCentre=Run->BayOrigin();
    if(!Surface||!Trace||Surface->IsCollisionEnabled()||!Surface->IsVisible()||
       !Surface->GetComponentLocation().Equals(BayCentre,.02)||
       FMath::Abs(Depth.B-BayCentre.X)>.02||FMath::Abs(Depth.R-West-Offset.Z)>.05||
       FMath::Abs(Depth.G-East-Offset.Z)>.05)
    {
        Capture(TEXT("tide-contact"));Guard(false,TEXT("wet marks must follow both loaded water planes"));return;
    }
    if(Frames==1)UE_LOG(LogTemp,Display,TEXT("LEVEE_DAMP at=%s height=%.2f,%.2f"),*BayCentre.ToString(),Depth.R,Depth.G);
    if(South)
    {
        auto& W=Run->Player();
        const bool Present=S.Elapsed>=S.TrainAt&&S.Elapsed<S.TrainAt+60.f;
        Windows|=Present?1:S.Elapsed<S.TrainAt?2:4;
        const auto Before=W.Order;
        if(FromPump)W.Order=2;
        const bool Availability=FromPump?Run->Open(Fog::Train,W)==Present:Run->GateReady(Fog::East,W)==Laden;
        W.Order=Before;
        if(!Availability||Run->OnBoardingPad(Fog::East,W)||Run->OnBoardingPad(Fog::Train,W))
        {Guard(false,TEXT("loading pad eligibility and train window stay separate from pedestrian lane"));return;}
    }
    const double Ground=South?FMath::Clamp((Here.X-11200.)*.04,-128.,0.):Here.Y>15000.?-128.:
        Here.X>-5840.?0.:Here.X>-6296.?(Here.X+5840.)*192./456.:
        Here.X>-6576.?-192.:Here.X>-7032.?-192.+(Here.X+6576.)*192./456.:
        -384.+FMath::Clamp((Here.Y-5600.)*.08,0.,256.);
    Dry=FMath::Max(Dry,FMath::Abs(Here.Z-Ground));
    if(Elapsed>245.f||Gap>34.||Dry>36.||Subject!=Ch||World!=GetWorld()||S.bEnded||!Run->bLeveeOpen||
        Run->Player().Exit!=INDEX_NONE||Run->Player().Waiting>0.f||Ch->WadeDrag>0||
        !Move->IsMovingOnGround()||Ch->View!=ERidgeCamera::Eye||
        FMath::Abs(West-WaterZ-342.)>.05||FMath::Abs(West+East+256.-16.7)>.06)
    {
        UE_LOG(LogTemp,Display,TEXT("LEVEE_BREAK mark=%d here=%s gap=%.1f floor=%.1f wet=%.1f mode=%d water=%.1f,%.1f,%.1f time=%.2f"),
            Mark,*Here.ToString(),Gap,Dry,Ch->WadeDrag,int(Move->MovementMode),WaterZ,West,East,Elapsed);
        Capture(TEXT("defect"));Guard(false,TEXT("dry uninterrupted ground, same round, correct tide"));return;
    }
    if(Mark>2*Last)
    {
        UE_LOG(LogTemp,Display,TEXT("LEVEE_RETURN marks=%d frames=%d total=%.1f speed=%.1f gap=%.2f floor=%.2f high=%.1f low=%.1f time=%.2f"),
            Mark,Frames,Weight,Peak,Gap,Dry,High,Low,Elapsed);
        UE_LOG(LogTemp,Display,TEXT("LEVEE_STOP offset=%.2f kit=%.2f"),FVector::Dist2D(Here,Stops[Reverse?Last:0].Point),Run->Player().WornMass()+Ch->Pack()->Kg());
        if(South)UE_LOG(LogTemp,Display,TEXT("SOUTH_SERVICE home=%d laden=%d windows=%d"),Home,int(Laden),Windows);
        if(South)Require(Windows==7,TEXT("entered and left the rail service window during actual walk"));
        Require(FVector::Dist2D(Here,Stops[Reverse?Last:0].Point)<80.&&High-Low>15.&&
            FMath::Abs(Run->Player().WornMass()+Ch->Pack()->Kg()-Weight)<.05f,TEXT("walked both ways with same load at both tides"));
        EndBench();return;
    }
    const int Stop=Reverse?FMath::Abs(Last-Mark):Last-FMath::Abs(Last-Mark);
    const FStep& Goal=Stops[Stop];
    const FVector Delta=Goal.Point-Here;
    if((Mark==2*Last||(South&&Stop>=7))&&bSprintLock&&Delta.Size2D()<270.)Press(EKeys::CapsLock);
    if(!Pause&&Delta.Size2D()<36.)
    {
        if(Moving){Inject(EKeys::W,false);Moving=false;}
        if(!Goal.Shot){++Mark;return;}
        Pause=Elapsed+.46f;
    }
    if(Pause)
    {
        const int Step=(Reverse==(Mark>=Last))?1:-1;
        const bool AtValves=!South&&Stop==8;
        const auto Ahead=Stops[FMath::Clamp(Stop+Step,0,Last)].Point;
        SetControlRotation({AtValves?-14.:Stop==1?-10.:South&&Stop==8?0.:-4.,AtValves?180.:(Ahead-Here).Rotation().Yaw,0.});
        if(Elapsed>=Pause)
        {
            if(Goal.Shot&&Mark<2*Last)Capture(*FString::Printf(TEXT("%s-%s"),Mark>=Last?TEXT("in"):TEXT("out"),Goal.Shot));
            Pause=0;++Mark;
        }
        return;
    }
    SetControlRotation({-5.,Delta.Rotation().Yaw,0.});
    if(!Moving){Inject(EKeys::W,true);Moving=true;}
    return;
}
