// Player camera by default. A separate survey run can check the exterior and wheel mounts.
int RideMap=INDEX_NONE;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeRide="),RideMap))
{
    const TFunction<void()> RideTrial=[&]()
    {
    int Gate=0;
    FParse::Value(FCommandLine::Get(),TEXT("RideGate="),Gate);
    const bool Double=FParse::Param(FCommandLine::Get(),TEXT("RideAgain"));
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.75f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank148"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&RideMap>=0&&RideMap<=5&&RideMap!=Fog::Lab&&
            (Gate==Fog::West||Gate==Fog::East||(RideMap<=1&&Gate==Fog::Train))&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated departure slot")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=RideMap;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night&&!FParse::Param(FCommandLine::Get(),TEXT("RideNight")))V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    auto& D=Run->Ride;
    const int I=Gate-Fog::West;
    auto& Terminal=D.Stops[I];
    auto* Car=Terminal.Body.Get();
    auto& W=Run->Player();
    const auto Base=Run->Spot(Gate);
    const FRotator Look(-3.,Gate==Fog::West?180.:Gate==Fog::Train?90.:0.,0);
    const auto Out=FRotator(0,Look.Yaw,0).Vector();
    auto Stand=[&](float Dist)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Base+Dist*Out+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;SetControlRotation(Look);
    };
    auto Idle=[&](){return W.Exit<0&&!W.Waiting&&!S.bEnded&&D.Index<0;};
    auto Load=[&](bool Has)
    {
        W.Cargo.Reset();if(Has)W.Cargo.Add(0);Run->ApplyCargo(W);
        W.AreaMask=3;W.Order=Gate==Fog::Train?2:0;
    };
    const bool Film=FParse::Param(FCommandLine::Get(),TEXT("RideFilm"));
    if(Film&&Stage>=9&&Stage<=17&&(W.Waiting>Run->GateTime(Gate)-.6f||S.bEnded))
        Capture(*FString::Printf(TEXT("ride-%06llu"),static_cast<unsigned long long>(GFrameCounter)));
    auto Snap=[&](const TCHAR* Name){if(!Film&&V->Phase!=148)Capture(Name);};
    if(Stage==0)
    {
        if(Elapsed<.65f)return;
        if(S.City()&&!(RideMap==Fog::Campus?Run->bCourtOpen:Run->bWharfOpen)&&Elapsed<32.f)return;
        if(!Guard(S.MapId==RideMap&&S.bPractice&&Car&&Idle()&&Terminal.Door[0].IsValid()&&Terminal.Door[1].IsValid()&&
            (!S.City()||(RideMap==Fog::Campus?Run->bCourtOpen:Run->bWharfOpen)),TEXT("actual stop and pristine state")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
            Other.Body->SetActorEnableCollision(false);Other.Body->SetActorHiddenInGame(true);
        }
        S.bIntroduction=false;S.Freight=0;S.Watch.bCopied=false;
        W.Spares.Reset();W.bMail=W.bEcho=W.bRelayRead=false;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;Run->UpdateCapacity(W);
        if(Gate==Fog::Train){S.Elapsed=10.f;S.TrainAt=7.f;}
        Load(true);Stand(-119.f);Advance();return;
    }
    if(Elapsed<.32f&&Stage<=6)return;
    if(Stage==1)
    {
        if(!Guard(Run->GateReady(Gate,W)&&Run->OnBoardingPad(Gate,W)&&Idle(),
            TEXT("no automatic boarding for passersby")))return;
        ProbeOrigin=Car->GetComponentLocation();
        Snap(TEXT("01-front"));Press(EKeys::F);Advance();return;
    }
    if(Stage==2)
    {
        if(!Guard(W.Exit==Gate&&W.Waiting>.1f&&!S.bEnded,TEXT("normal hold starts")))return;
        Stand(-300.f);Advance();return;
    }
    if(Stage==3)
    {
        if(!Guard(Idle()&&Car->GetComponentLocation().Equals(ProbeOrigin,.3),TEXT("withdrawal cancels and car stays")))return;
        Stand(-126.f);Advance();return;
    }
    if(Stage==4){Press(EKeys::F);Advance();return;}
    if(Stage==5)
    {
        if(!Guard(W.Exit==Gate&&W.Waiting>.1f&&W.Waiting<.5f,TEXT("fresh hold has no residual time")))return;
        Load(false);W.Order=0;W.AreaMask=0;Advance();return;
    }
    if(Stage==6)
    {
        if(!Guard(Idle()&&Car->GetComponentLocation().Equals(ProbeOrigin,.3),TEXT("lost eligibility keeps normal camera")))return;
        Load(true);Advance();return;
    }
    if(Stage==7){if(Elapsed>.4f){Press(EKeys::F);Advance();}return;}
    if(Stage==8)
    {
        if(W.Waiting<1.32f&&Elapsed<1.7f)return;
        if(!Guard(W.Exit==Gate&&W.Waiting>1&&!D.Showing()&&Car->GetComponentLocation().Equals(ProbeOrigin,.3),
            TEXT("the entire countdown belongs to the player")))return;
        Snap(TEXT("02-wait"));Advance();return;
    }
    if(Stage==9)
    {
        if(!S.bEnded&&Elapsed<9.f)
        {
            if(Terminal.Kind==FFogVehicle::Platform&&FParse::Param(FCommandLine::Get(),TEXT("RideInside"))&&W.Waiting>3.f)
                Forward=(Ch->FootPoint()-Base).Dot(Out)<205.?1:0;
            return;
        }
        Forward=0;
        if(!Guard(S.bEnded&&S.bSaved&&W.Outcome==EFogOutcome::Evacuated&&S.ExitUsed==Gate&&Page==EFogPage::Resolve&&
            D.Showing()&&!Run->ShowingLoss()&&D.Index==I&&W.Waiting>=Run->GateTime(Gate)&&
            W.Waiting<Run->GateTime(Gate)+.1f&&W.Cargo.Num()==1,TEXT("dwell completed and receipt sealed before boarding")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RideInside")))Require(D.Start.X>180.,TEXT("do not send a passenger back outside"));
        if(FParse::Param(FCommandLine::Get(),TEXT("RideOutside")))
        {
            auto* Camera=GetWorld()->SpawnActor<ACameraActor>();
            if(!Guard(Camera!=nullptr,TEXT("departure survey")))return;
            auto P=[&](double X,double Y,double Z){return D.Station.TransformPosition(FVector(X,Y,Z));};
            const bool Boat=Terminal.Kind==FFogVehicle::Ferry;
            const double C=D.Station.InverseTransformPosition(D.Vehicle.GetLocation()).X;
            const auto From=Boat?P(962,1660,631):Gate==Fog::Train?P(-224,834,857):P(-527,-985,515);
            const auto Aim=Boat?P(C,280,82):P(Terminal.IsTrain()?C:304,Gate==Fog::Train?370:-260,157);
            Camera->GetCameraComponent()->bConstrainAspectRatio=false;
            Camera->GetCameraComponent()->SetFieldOfView(81.f);
            Camera->SetActorLocationAndRotation(From,(Aim-From).Rotation());
            SetViewTarget(Camera);
        }
        ClockProbe=S.Elapsed;ProbeOrigin=D.Eye;KitPeak=0;
        Advance();return;
    }
    if(Stage<17)
    {
        const auto E=D.Station.InverseTransformPosition(D.Eye);
        const auto Pos=Car->GetComponentLocation();
        KitPeak=FMath::Max(KitPeak,float(FVector::Dist(ProbeOrigin,D.Eye)));ProbeOrigin=D.Eye;
        if(!D.Showing()||!FMath::IsNearlyEqual(ClockProbe,double(S.Elapsed),.001)||D.Eye.ContainsNaN()||D.Gaze.ContainsNaN())
        {Guard(false,TEXT("only departure presentation may advance"));return;}
        if(Stage==10&&D.Age>D.Walk*.42f)
        {
            Require(Pos.Equals(D.Vehicle.GetLocation(),.1)&&D.Stroke==0.f&&Run->BookStart<0.,TEXT("body parked, report held"));
            Snap(TEXT("03-approach"));Advance();return;
        }
        if(Stage==11&&D.Age>D.Walk*.83f){Snap(TEXT("04-in"));Advance();return;}
        if(Stage==12&&D.Age>D.Walk+.29f)
        {
            if(!Guard(E.Equals(D.Seat,6.)&&D.Stroke==0.f&&D.Metres==0.f&&
                Terminal.Door[0]->IsVisible()&&Terminal.Door[1]->IsVisible(),TEXT("passenger seated before leaves move")))return;
            Snap(TEXT("05-seat"));Advance();return;
        }
        if(Stage==13&&D.Age>D.DoorTime+.27f)
        {
            const float Gap=FVector::Dist(Terminal.Door[0]->GetComponentLocation(),Terminal.Door[1]->GetComponentLocation());
            Require(Gap>125.f&&Gap<265.f&&D.Stroke>0&&D.Stroke<1&&D.Metres==0.f,TEXT("symmetric intermediate stroke at rest"));
            if(FParse::Param(FCommandLine::Get(),TEXT("RideSkip")))
            {
                // InputKey queues the key pair for the next input pass.
                Press(EKeys::SpaceBar);
                Advance(24);return;
            }
            Snap(TEXT("06-latch"));Advance();return;
        }
        if(Stage==14&&D.Age>D.PullTime-.08f)
        {
            const float Gap=FVector::Dist(Terminal.Door[0]->GetComponentLocation(),Terminal.Door[1]->GetComponentLocation());
            Require(FMath::IsNearlyEqual(Gap,Terminal.IsTrain()?78.f:110.f,.5f)&&D.Stroke==1.f&&
                D.Metres==0.f&&Pos.Equals(D.Vehicle.GetLocation(),.1),TEXT("doors meet before pulling away"));
            if(Terminal.Kind==FFogVehicle::Ferry)
                Require(Terminal.Bridge->GetComponentLocation().X>-6000.&&Terminal.Chain->GetComponentLocation().Z>-.1,
                    TEXT("boat releases only after gangway and chain return"));
            Snap(TEXT("07-closed"));Advance();return;
        }
        if(Stage==15&&D.Age>D.PullTime+1.23f)
        {
            KitMin=D.Metres;
            const auto Initial=D.Vehicle.InverseTransformPosition(D.Station.TransformPosition(D.Seat));
            if(!Guard(D.Metres>.8f&&Car->GetComponentTransform().InverseTransformPosition(D.Eye).Equals(Initial,2.),
                TEXT("passenger follows moving vehicle in local space")))return;
            Snap(TEXT("08-rolling"));Advance();return;
        }
        if(Stage==16&&D.Age>D.End-.14f)
        {
            const auto Offset=D.Station.InverseTransformVectorNoScale(Pos-D.Vehicle.GetLocation());
            const bool Boat=Terminal.Kind==FFogVehicle::Ferry,Rail=Terminal.IsTrain();
            Require(D.Metres>KitMin*2.&&KitPeak<44.f&&
                (Boat?Offset.X>130&&Offset.Y>550:Gate==Fog::Train?Offset.Y>1300:Offset.Y<-525),
                TEXT("smooth continuous displacement toward live route"));
            Require(Terminal.Wheels.Num()==(Boat?0:Rail?Gate==Fog::Train?24:8:4),TEXT("all expected running wheels attached"));
            if(!Boat)
            {
                const float Radius=Rail?44.f:Terminal.Kind==FFogVehicle::Coach?46.f:30.f;
                auto* Tire=Terminal.Wheels[0].Get();
                const FVector RimTop=Tire->GetRelativeTransform().GetRotation().RotateVector(FVector::UpVector);
                Require(FMath::IsNearlyEqual(RimTop.Z,FMath::Cos(D.Metres*100./Radius),.002),TEXT("wheel angle follows distance over radius"));
            }
            FCollisionQueryParams Q(SCENE_QUERY_STAT(DepartureRoute),false,Run);
            for(auto& Also:S.Runners)if(Also.Body.IsValid())Q.AddIgnoredActor(Also.Body.Get());
            if(auto* Line=Run->Node(Fog::Shuttle))Q.AddIgnoredActor(Line);
            const FVector Centre=Boat?FVector(0,0,61):Rail?FVector(0,0,169):
                Terminal.Kind==FFogVehicle::Coach?FVector(350,0,160):FVector(255,0,160);
            const FVector Half=Boat?FVector(180,560,55):Rail?FVector(Gate==Fog::Train?2264.:777.,148,123):
                Terminal.Kind==FFogVehicle::Coach?FVector(112,310,143):FVector(81,310,146);
            FHitResult Hit;
            const bool Block=GetWorld()->SweepSingleByChannel(Hit,D.Vehicle.TransformPosition(Centre),
                Car->GetComponentTransform().TransformPosition(Centre),D.Vehicle.GetRotation(),ECC_Pawn,
                FCollisionShape::MakeBox(Half),Q);
            UE_LOG(LogTemp,Display,TEXT("RIDE_PROOF field=%d gate=%d age=%.2f wheels=%d delta=%s peak=%.2f obstacle=%s at=%s"),
                RideMap,Gate,D.Age,Terminal.Wheels.Num(),*Offset.ToString(),KitPeak,*GetNameSafe(Hit.GetActor()),*Hit.ImpactPoint.ToString());
            Require(!Block,TEXT("outgoing swept vehicle clears fixed walls and fences"));
            Snap(TEXT("09-away"));Advance();return;
        }
        return;
    }
    if(Stage==24&&Elapsed>=.1f)
    {
        if(!Guard(!D.Showing()&&D.Age==D.End&&D.Metres==0.f&&D.Stroke>0.f&&D.Stroke<1.f&&
            S.bSaved&&Page==EFogPage::Resolve&&W.Outcome==EFogOutcome::Evacuated&&W.Cargo.Num()==1,
            TEXT("space skips in mid-close with the original return")))return;
        Advance(17);return;
    }
    if(Stage==17)
    {
        if(D.Showing()||Run->ReportAge()<1.08f)return;
        auto Key=V->Ledger.Key();
        if(!Guard(!Run->ShowingLoss()&&S.bSaved&&Run->Settle()&&V->Ledger.Key()==Key&&
            S.Elapsed==ClockProbe&&W.Cargo.Num()==1&&UGameplayStatics::IsGamePaused(this)&&!bChangingWorld&&
            Page==EFogPage::Resolve,TEXT("one result and unchanged load in paused debrief")))return;
        Snap(TEXT("10-result"));Advance();return;
    }
    if(Stage==18&&Elapsed>.31f)
    {
        if(Double&&V->Phase!=148){V->Phase=148;Press(EKeys::Enter);Advance();return;}
        if(Double)Require(V->Phase==148,TEXT("a second level rebuilds all vehicle state"));
        EndBench();return;
    }
    };
    RideTrial();
    return;
}
