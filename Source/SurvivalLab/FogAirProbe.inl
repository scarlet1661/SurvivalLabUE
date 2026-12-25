// Fly both 05 routes with independent arrival and boarding tests.
int FlightMap=-1;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeAirStop="),FlightMap))
{
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank110"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&(FlightMap==0||FlightMap==1)&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated air check")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=FlightMap;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    const int Gate=Fog::Air;
    auto& W=Run->Player();
    const auto At=Run->Spot(Gate);
    auto P=[&](double X,double Y,double Z=0.){return At+FVector(X,Y,Z);};
    auto Stand=[&](FVector Start,FVector Aim)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Start+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation((Aim-Start-FVector(0,0,161)).Rotation());
    };
    auto Pad=[&](){Stand(P(-16,0),P(-128,0,243));};
    auto Idle=[&](){return W.Exit<0&&W.Waiting==0&&!S.bEnded;};
    auto Signals=[&](int Index)
    {
        return Run->AirSignals[0]&&Run->AirSignals[1]&&
            Run->AirSignals[0]->IsVisible()==(Index==0)&&Run->AirSignals[1]->IsVisible()==(Index==1);
    };
    auto* Latch=Run->TaxiHoist.Get();
    auto* Line=Run->TaxiLine.Get();
    auto* Taxi=Run->AirTaxi.Get();
    if(Stage==0)
    {
        if(Elapsed<.5f)return;
        if(!Guard(S.MapId==FlightMap&&S.bPractice&&!S.bEnded,TEXT("actual airfield district loaded")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
            if(Other.Body.IsValid()){Other.Body->SetActorEnableCollision(false);Other.Body->SetActorHiddenInGame(true);}
        }
        W.Spares.Reset();W.Cargo.Reset();W.Order=0;W.bMail=W.bEcho=W.bRelayRead=false;S.Watch.bCopied=false;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;Run->UpdateCapacity(W);Run->ApplyCargo(W);
        W.Cargo.Add(0);Run->ApplyCargo(W);
        if(!Guard(Taxi&&Latch&&Line&&Latch!=Run->Hook&&Line!=Run->Sling&&Signals(-1),TEXT("separate pickup winch and dark approach lights")))return;
        S.Elapsed=17;Pad();Advance();return;
    }
    if(Elapsed<.18f)return;
    const float Phase=S.Elapsed-S.AirAt;
    // Use the synchronous binding when changing fixtures within a frame. Real
    // viewport key input is intentionally delayed one frame in stages 12 and 21.
    if(Stage==1)
    {
        Hotkey(EKeys::F);
        if(!Guard(Run->Near(W)==Gate&&Idle()&&!W.bEcho&&S.AirAt<0&&Signals(-1),TEXT("ordinary cargo cannot call pickup")))return;
        W.bEcho=true;S.EchoBy=0;Run->ApplyCargo(W);
        Stand(P(-124,0),P(0,0,150));Advance();return;
    }
    if(Stage==2||Stage==10)
    {
        if(!Guard(Run->OnBoardingPad(Gate,W)&&Run->Near(W)==Gate,TEXT("valid pad with clear approach")))return;
        auto* Panel=NewObject<UBoxComponent>(Run,NAME_None,RF_Transient);
        Panel->SetBoxExtent(FVector(4,95,130));
        Panel->SetWorldLocation(P(-62,0,127));
        Panel->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Panel->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Panel->SetCanEverAffectNavigation(false);
        Panel->RegisterComponent();
        const float Start=S.AirAt;
        auto Refused=[&]()
        {
            Hotkey(EKeys::F);
            return Idle()&&Start==S.AirAt&&!Run->OnBoardingPad(Gate,W);
        };
        const bool Wall=Refused();
        Panel->SetWorldLocation(P(-62,0,32));Panel->SetBoxExtent(FVector(4,95,32));
        const bool Sill=Refused();
        Panel->SetWorldLocation(P(-62,0,110));Panel->SetBoxExtent(FVector(4,95,80));
        Panel->SetCollisionResponseToAllChannels(ECR_Ignore);
        Panel->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        const bool Glazing=Refused();
        Panel->DestroyComponent();
        if(!Guard(Wall&&Sill&&Glazing,TEXT("block wall, window sill and visibility-only glazing")))return;
        Ch->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        Hotkey(EKeys::F);
        if(!Guard(Idle()&&Start==S.AirAt,TEXT("no airborne interaction")))return;
        Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Pad();Advance();return;
    }
    if(Stage==3)
    {
        Hotkey(EKeys::F);
        UE_LOG(LogTemp,Display,TEXT("AIR_CALL time=%.7f at=%.7f gate=%d pad=%d ground=%d held=%d echo=%d active=%d page=%d exit=%d"),
            S.Elapsed,S.AirAt,Run->Near(W),Run->OnBoardingPad(Gate,W),Ch->GetCharacterMovement()->IsMovingOnGround(),
            Held.Contains(EKeys::F),W.bEcho,W.IsActive(),int(Page),W.Exit);
        if(!Guard(Idle()&&FMath::IsNearlyEqual(S.AirAt,S.Elapsed+14.f),TEXT("echo box schedules real flight")))return;
        const float Accepted=S.AirAt;
        Hotkey(EKeys::F);
        if(!Guard(Accepted==S.AirAt&&Idle(),TEXT("repeating F keeps original call")))return;
        Stand(P(-630,-94),P(0,0,227));Advance();return;
    }
    if(Stage==4)
    {
        if(!Guard(!Taxi->IsVisible()&&!Line->IsVisible()&&Signals(0),TEXT("visible ground acknowledgment before aircraft arrives")))return;
        Capture(TEXT("01-called"));Advance();return;
    }
    if(Stage==5)
    {
        const float Saved=S.Elapsed;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(FogAirPath),false,Ch);
        for(const auto& Other:S.Runners)if(Other.Body.IsValid())Q.AddIgnoredActor(Other.Body.Get());
        FVector Prev=At,PrevHook=At;
        for(int I=0;I<=232;++I)
        {
            S.Elapsed=S.AirAt-11.f+I*.25f;Run->SkyTravel(0);
            const auto A=Taxi->GetComponentLocation(),B=Latch->GetComponentLocation();
            if(I&&I<232)
            {
                FHitResult Hit;
                auto Clear=[&](FVector From,FVector To,FVector Half)
                {
                    if(!GetWorld()->SweepSingleByChannel(Hit,From,To,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeBox(Half),Q))return true;
                    UE_LOG(LogTemp,Error,TEXT("AIR_PATH_BLOCK at %.2f %s %s"),S.Elapsed-S.AirAt,*GetNameSafe(Hit.GetActor()),*Hit.Location.ToString());
                    return false;
                };
                if(!Guard(Clear(Prev,A,FVector(192,249,144))&&Clear(PrevHook,B,FVector(34,44,33))&&
                    (Line->GetComponentTransform().TransformPosition(FVector(0,0,-100))).Equals(B+FVector(0,0,24),.2)&&
                    B.Z>=At.Z+244&&Taxi->IsVisible()&&Line->IsVisible()&&Latch->IsVisible(),
                    TEXT("whole airframe and winch path clear and connected")))return;
            }
            Prev=A;PrevHook=B;
        }
        S.Elapsed=Saved;Run->SkyTravel(0);
        auto* Eye=GetWorld()->SpawnActor<ACameraActor>();
        if(!Guard(Eye!=nullptr,TEXT("isolated roof view")))return;
        Eye->GetCameraComponent()->bConstrainAspectRatio=false;
        Eye->GetCameraComponent()->SetFieldOfView(81.f);
        Ch->View=ERidgeCamera::Follow;SetViewTarget(Eye);
        Eye->SetActorLocationAndRotation(P(-915,-850,722),FVector(1460,1054,-182).Rotation());
        S.Elapsed=S.AirAt-4.71f;Advance();return;
    }
    if(Stage==6||Stage==7||Stage==8||Stage==17||Stage==18)
    {
        const bool Enter=Stage==6,Feed=Stage==7,Docked=Stage==8,Raise=Stage==17;
        const auto D=Taxi->GetComponentLocation()-At;
        const double Height=Latch->GetComponentLocation().Z-At.Z;
        UE_LOG(LogTemp,Display,TEXT("AIR_VIEW phase=%.2f location=%s hoist=%.1f"),Phase,*D.ToString(),Height);
        const bool Geometry=Enter?(D.X>300&&D.Y>200):Stage==18?(D.X<-160&&D.Y>160):
            (D.Size2D()<.1&&(Docked?Height<250:Height>255&&Height<650));
        if(!Guard(Geometry&&Signals(Enter||Feed?0:Docked?1:-1)&&Run->GateReady(Gate,W)==Docked&&Idle(),
            TEXT("inbound, payout, available, retract and leave in order")))return;
        Capture(Enter?TEXT("02-in"):Feed?TEXT("03-lower"):Docked?TEXT("04-down"):Raise?TEXT("08-raise"):TEXT("09-out"));
        Advance(Enter?31:Feed?32:Raise?34:Stage==18?35:9);return;
    }
    if(Stage==31){S.Elapsed=S.AirAt-1.65f;Advance(7);return;}
    if(Stage==32){S.Elapsed=S.AirAt+.25f;Advance(8);return;}
    if(Stage==33)
    {
        auto* Eye=GetWorld()->SpawnActor<ACameraActor>();
        if(!Guard(Eye!=nullptr,TEXT("return to roof view")))return;
        Ch->View=ERidgeCamera::Follow;SetViewTarget(Eye);
        Eye->GetCameraComponent()->bConstrainAspectRatio=false;
        Eye->SetActorLocationAndRotation(P(-1050,-680,628),FVector(812,825,105).Rotation());
        S.Elapsed=S.AirAt+39.1f;Advance(17);return;
    }
    if(Stage==34){S.Elapsed=S.AirAt+41.5f;Advance(18);return;}
    if(Stage==35){SetViewTarget(Ch);Stand(P(-117,0),P(16,0,188));S.Elapsed=S.AirAt+48.f;Advance(19);return;}
    if(Stage==9)
    {
        SetViewTarget(Ch);Stand(P(-124,0),P(0,0,140));Advance();return;
    }
    if(Stage==11)
    {
        if(Elapsed<3.1f)return;
        if(!Guard(Run->GateReady(Gate,W)&&Run->OnBoardingPad(Gate,W),TEXT("boardable below raised pickup")))return;
        Capture(TEXT("05-under"));Advance();return;
    }
    if(Stage==12){Press(EKeys::F);Advance();return;}
    if(Stage==13)
    {
        if(Elapsed<1.1f)return;
        if(!Guard(W.Exit==Gate&&W.Waiting>=1.f&&!S.bEnded&&Run->Frames[4]->IsVisible(),TEXT("full three seconds still required")))return;
        Stand(P(-550,0),P(0,0,208));Advance();return;
    }
    if(Stage==14)
    {
        if(!Guard(Idle()&&!Run->Frames[4]->IsVisible()&&Signals(1),TEXT("leaving pad cancels only this person's boarding")))return;
        Capture(TEXT("06-ready"));Advance();return;
    }
    if(Stage==15){Pad();S.Elapsed=S.AirAt+35.2f;Advance();return;}
    if(Stage==16||Stage==19)
    {
        const bool Late=Stage==16;
        Hotkey(EKeys::F);
        const auto Note=Run->GateNote(Gate,W,true);
        if(!Guard(Idle()&&!Run->GateReady(Gate,W)&&Note.Contains(TEXT("02 东门"))&&
            Note.Contains(Late?TEXT("来不及"):TEXT("离场"))&&Signals(Late?1:-1)&&
            Taxi->IsVisible()==Late&&Line->IsVisible()==Late&&Latch->IsVisible()==Late,
            TEXT("no shortened dwell or phantom flight; east gate still offered")))return;
        Capture(Late?TEXT("07-late"):TEXT("10-gone"));Advance(Late?33:20);return;
    }
    if(Stage==20){Stand(P(-117,0),P(17,0,9));S.AirAt=S.Elapsed-2.f;Advance();return;}
    if(Stage==21){Press(EKeys::F);Advance();return;}
    if(Stage==22)
    {
        if(Elapsed<2.1f)return;
        if(!Guard(W.Exit==Gate&&W.Waiting>=2&&W.Waiting<3&&!S.bEnded,TEXT("no early commit")))return;
        Capture(TEXT("11-boarding"));Advance();return;
    }
    if(!S.bEnded&&Elapsed<2.f)return;
    Require(S.bEnded&&S.ExitUsed==Gate&&W.Outcome==EFogOutcome::Evacuated&&W.Waiting>=3&&W.Waiting<3.1f,
        TEXT("full three second boarding evacuee"));
    EndBench();return;
}
